// ДЗ 3.1: фоторезистор, ковзна середня (SMA) і гістерезис (ESP32-S3, ESP-IDF)
//
// Подільник напруги з фоторезистором на GPIO7 (ADC1, канал 6), світлодіод на GPIO5.
// Раз на 50 мс:
//   1. одне зчитування АЦП у режимі oneshot (adc_oneshot_read)
//   2. ковзна середня за останні 16 значень (0,8 с), щоб прибрати шум і випадкові стрибки
//   3. гістерезис з двома порогами:
//        SMA < THRESHOLD_DARK   стало темно, світлодіод вмикається
//        SMA > THRESHOLD_LIGHT  стало світло, світлодіод вимикається
//      між порогами стан не змінюється, тому світлодіод не мерехтить

#include <stdbool.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"
#include "sma.h"

#define LDR_ADC_UNIT       ADC_UNIT_1
#define LDR_ADC_CHANNEL    ADC_CHANNEL_6   // GPIO7 на ESP32-S3
#define LDR_ADC_ATTEN      ADC_ATTEN_DB_12 // діапазон приблизно 0…3,1 В
#define LED_GPIO           GPIO_NUM_5

#define SAMPLE_PERIOD_MS   50              // 20 зчитувань за секунду
#define SMA_WINDOW         16              // вікно ковзної середньої: 16 × 50 мс = 0,8 с

// Пороги в одиницях АЦП (0…4095). У світлі значення ~2700–3500, у темряві ~1300.
#define THRESHOLD_DARK     1500            // SMA нижче: темно, світлодіод вмикається
#define THRESHOLD_LIGHT    1800            // SMA вище: світло, світлодіод вимикається

#define LOG_EVERY          10              // рядок стану в лог раз на 10 зчитувань (0,5 с)

static const char *TAG = "LDR";

// Гістерезис: стан змінюється, лише коли SMA перетнула "дальній" поріг
static bool led_next_state(bool led_on, int level)
{
    if (!led_on && level < THRESHOLD_DARK) {
        return true;
    }
    if (led_on && level > THRESHOLD_LIGHT) {
        return false;
    }
    return led_on;
}

void app_main(void)
{
    // Світлодіод
    gpio_config_t led_conf = {
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode         = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&led_conf));
    gpio_set_level(LED_GPIO, 0);

    // АЦП у режимі oneshot: одне перетворення за кожен виклик adc_oneshot_read
    adc_oneshot_unit_handle_t adc;
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = LDR_ADC_UNIT,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &adc));

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten    = LDR_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,   // 12 біт: 0…4095
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, LDR_ADC_CHANNEL, &chan_cfg));

    // Калібрування лише для того, щоб показати в лозі мілівольти. Логіка працює з кодами АЦП.
    adc_cali_handle_t cali = NULL;
    adc_cali_curve_fitting_config_t cali_cfg = {
        .unit_id  = LDR_ADC_UNIT,
        .chan     = LDR_ADC_CHANNEL,
        .atten    = LDR_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    bool cali_ok = (adc_cali_create_scheme_curve_fitting(&cali_cfg, &cali) == ESP_OK);

    static int sma_buffer[SMA_WINDOW];
    sma_t sma;
    sma_init(&sma, sma_buffer, SMA_WINDOW);

    ESP_LOGI(TAG, "SMA: вікно %d × %d мс, пороги: темно < %d, світло > %d",
             SMA_WINDOW, SAMPLE_PERIOD_MS, THRESHOLD_DARK, THRESHOLD_LIGHT);

    bool       led_on    = false;
    uint32_t   n         = 0;
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        int raw = 0;
        ESP_ERROR_CHECK(adc_oneshot_read(adc, LDR_ADC_CHANNEL, &raw));
        int level = sma_update(&sma, raw);

        bool next = led_next_state(led_on, level);
        if (next != led_on) {
            led_on = next;
            gpio_set_level(LED_GPIO, led_on);
            if (led_on) {
                ESP_LOGI(TAG, "Стало темно: SMA %d < %d, світлодіод увімкнено", level, THRESHOLD_DARK);
            } else {
                ESP_LOGI(TAG, "Стало світло: SMA %d > %d, світлодіод вимкнено", level, THRESHOLD_LIGHT);
            }
        }

        if (n % LOG_EVERY == 0) {
            int mv = 0;
            if (cali_ok) {
                adc_cali_raw_to_voltage(cali, level, &mv);
            }
            ESP_LOGI(TAG, "raw=%4d  SMA=%4d (%4d мВ)  LED=%s", raw, level, mv, led_on ? "ON" : "off");
        }
        n++;

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));   // рівний крок 50 мс
    }
}
