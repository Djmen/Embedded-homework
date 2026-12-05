// ДЗ 3.2: калібрування даних з АЦП (ESP32-S3, ESP-IDF / FreeRTOS)
//
// Потенціометр 10 кОм як подільник напруги, повзунок на GPIO7 (ADC1, канал 6).
//
// Дві задачі FreeRTOS і черга між ними:
//   adc_task    кожні 100 мс зчитує RAW і рахує дві напруги з того самого RAW:
//                 U_manual  за формулою U = RAW × 3100 мВ / 4095
//                 U_cali    через калібрування ESP-IDF (коефіцієнти, записані в eFuse чипа на заводі)
//   print_task  отримує виміри з черги, рахує похибку
//                 Error = (U_manual − U_cali) / U_cali × 100 %
//               і друкує рядок таблиці раз на секунду
//
// На старті програма друкує параметри АЦП і калібрувальну криву цього чипа:
// RAW від 0 до 4095 з кроком 256, задані програмою, без потенціометра.
// Ці дані йдуть на графік і для пошуку ділянок нелінійності.

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_err.h"

#define POT_ADC_UNIT      ADC_UNIT_1
#define POT_ADC_CHANNEL   ADC_CHANNEL_6   // GPIO7 на ESP32-S3
#define POT_ADC_ATTEN     ADC_ATTEN_DB_12
#define POT_ADC_BITWIDTH  ADC_BITWIDTH_12
#define ADC_MAX_RAW       4095            // 2^12 − 1
#define FULL_SCALE_MV     3100            // верх діапазону АЦП ESP32-S3 при атенюації 12 дБ

#define SAMPLE_PERIOD_MS  100             // зчитування раз на 100 мс
#define PRINT_EVERY       10              // рядок таблиці раз на 10 вимірів (1 с)
#define HEADER_EVERY      20              // заголовок таблиці раз на 20 рядків
#define SWEEP_STEP        256             // крок RAW для калібрувальної кривої

typedef struct {
    uint32_t index;        // номер виміру від старту
    int      raw;          // код АЦП
    float    u_manual_mv;  // напруга за формулою
    int      u_cali_mv;    // напруга після калібрування
    bool     has_cali;     // калібрування доступне
} measurement_t;

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t         s_cali;
static bool                      s_cali_ok;
static const char               *s_cali_scheme = "немає";
static QueueHandle_t             s_queue;

// ---------- Обчислення ----------

static void measure_raw(int raw, measurement_t *m)
{
    m->raw         = raw;
    m->u_manual_mv = (float)raw * FULL_SCALE_MV / ADC_MAX_RAW;
    m->u_cali_mv   = 0;
    m->has_cali    = s_cali_ok && adc_cali_raw_to_voltage(s_cali, raw, &m->u_cali_mv) == ESP_OK;
}

// Похибка у відсотках відносно каліброваної напруги. false, якщо порахувати не можна (U_cali = 0)
static bool error_percent(const measurement_t *m, float *out)
{
    if (!m->has_cali || m->u_cali_mv == 0) {
        return false;
    }
    *out = (m->u_manual_mv - (float)m->u_cali_mv) / (float)m->u_cali_mv * 100.0f;
    return true;
}

// ---------- Вивід ----------

// Підпис і значення в два стовпчики. Ширина рахується в символах, а не в байтах UTF-8.
static void print_param(const char *label, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

static void print_param(const char *label, const char *fmt, ...)
{
    int chars = 0;
    for (const char *p = label; *p; p++) {
        if (((unsigned char)*p & 0xC0) != 0x80) {
            chars++;
        }
    }
    printf("  %s", label);
    for (int i = chars; i < 22; i++) {
        putchar(' ');
    }
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    putchar('\n');
}

static void print_header(void)
{
    printf(" RAW   U_manual(mV)   U_cali(mV)   Error(%%)\n");
    printf("-------------------------------------------\n");
}

static void print_row(const measurement_t *m)
{
    float err;
    if (!m->has_cali) {
        printf("%4d   %12.1f   %10s   %8s\n", m->raw, m->u_manual_mv, "-", "-");
    } else if (!error_percent(m, &err)) {
        printf("%4d   %12.1f   %10d   %8s\n", m->raw, m->u_manual_mv, m->u_cali_mv, "-");
    } else {
        printf("%4d   %12.1f   %10d   %8.2f\n", m->raw, m->u_manual_mv, m->u_cali_mv, err);
    }
}

static void print_parameters(void)
{
    printf("\n==== ДЗ 3.2: калібрування даних з АЦП (ESP32-S3) ====\n");
    print_param("Вхід", "GPIO7 = ADC1, канал 6 (повзунок потенціометра)");
    print_param("Розрядність", "12 біт: RAW 0…%d", ADC_MAX_RAW);
    print_param("Атенюація", "12 дБ: вхід ослаблюється ~в 4 рази");
    print_param("Опорна напруга", "внутрішня, ~1100 мВ (у кожного чипа трохи своя)");
    print_param("Діапазон входу", "~0…%d мВ при 12 дБ", FULL_SCALE_MV);
    print_param("Формула вручну", "U = RAW × %d / %d мВ", FULL_SCALE_MV, ADC_MAX_RAW);
    print_param("Калібрування", "%s, %s", s_cali_scheme, s_cali_ok ? "коефіцієнти з eFuse" : "НЕДОСТУПНЕ");
    print_param("Період зчитування", "%d мс", SAMPLE_PERIOD_MS);
    print_param("Похибка", "(U_manual − U_cali) / U_cali × 100 %%");
}

// Калібрувальна крива: RAW задаються програмою, тож видно перетворення по всьому діапазону
static void print_sweep(void)
{
    printf("\nКалібрувальна крива цього чипа: RAW 0…%d з кроком %d, без потенціометра\n", ADC_MAX_RAW, SWEEP_STEP);
    print_header();
    for (int raw = 0; raw <= ADC_MAX_RAW + SWEEP_STEP - 1; raw += SWEEP_STEP) {
        measurement_t m = {0};
        measure_raw(raw > ADC_MAX_RAW ? ADC_MAX_RAW : raw, &m);
        print_row(&m);
    }
}

// ---------- Задачі FreeRTOS ----------

static void adc_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t   index     = 0;

    while (1) {
        int raw = 0;
        if (adc_oneshot_read(s_adc, POT_ADC_CHANNEL, &raw) == ESP_OK) {
            measurement_t m = { .index = index++ };
            measure_raw(raw, &m);   // обидві напруги з того самого RAW: похибка не залежить від шуму
            xQueueSend(s_queue, &m, 0);
        }
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));   // рівно раз на 100 мс
    }
}

static void print_task(void *arg)
{
    (void)arg;
    uint32_t      rows = 0;
    measurement_t m;

    while (1) {
        if (xQueueReceive(s_queue, &m, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (m.index % PRINT_EVERY != 0) {
            continue;
        }
        if (rows % HEADER_EVERY == 0) {
            printf("\nВиміри з потенціометра: зчитування кожні %d мс, рядок раз на секунду. Крутіть ручку.\n", SAMPLE_PERIOD_MS);
            print_header();
        }
        print_row(&m);
        rows++;
    }
}

// ---------- Старт ----------

static void calibration_init(void)
{
    esp_err_t err = ESP_ERR_NOT_SUPPORTED;
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t cfg = {
        .unit_id  = POT_ADC_UNIT,
        .chan     = POT_ADC_CHANNEL,
        .atten    = POT_ADC_ATTEN,
        .bitwidth = POT_ADC_BITWIDTH,
    };
    err = adc_cali_create_scheme_curve_fitting(&cfg, &s_cali);
    s_cali_scheme = "curve fitting";
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    adc_cali_line_fitting_config_t cfg = {
        .unit_id  = POT_ADC_UNIT,
        .atten    = POT_ADC_ATTEN,
        .bitwidth = POT_ADC_BITWIDTH,
    };
    err = adc_cali_create_scheme_line_fitting(&cfg, &s_cali);
    s_cali_scheme = "line fitting";
#endif
    s_cali_ok = (err == ESP_OK);
}

void app_main(void)
{
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = POT_ADC_UNIT,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &s_adc));

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten    = POT_ADC_ATTEN,
        .bitwidth = POT_ADC_BITWIDTH,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, POT_ADC_CHANNEL, &chan_cfg));

    calibration_init();

    vTaskDelay(pdMS_TO_TICKS(2000));   // час відкрити Serial Monitor після перезапуску
    print_parameters();
    print_sweep();

    s_queue = xQueueCreate(20, sizeof(measurement_t));
    xTaskCreate(adc_task, "adc", 4096, NULL, 5, NULL);
    xTaskCreate(print_task, "print", 4096, NULL, 4, NULL);
}
