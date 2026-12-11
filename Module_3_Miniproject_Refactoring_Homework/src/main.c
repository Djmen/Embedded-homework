// Мініпроєкт модуля 3: фоторезистор керує сервоприводом (ESP32-S3, ESP-IDF).
//
// Цикл раз на 20 мс:
//   1. АЦП: напруга подільника з фоторезистором, мВ
//   2. ковзна середня за 200 мс прибирає шум
//   3. мВ -> кут у робочому діапазоні 10…170°
//   4. кут змінився щонайменше на 2° -> новий імпульс на сервопривод
//   5. раз на 500 мс рядок у лог

#include <stdbool.h>
#include <stdlib.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_err.h>
#include <esp_log.h>

#include "app_config.h"
#include "ldr.h"
#include "mapping.h"
#include "servo.h"
#include "sma.h"

static const char *TAG = "miniproject";

#define SERVO_ANGLE_UNSET   (-1)

static int light_to_angle(int mv)
{
    return map_range(mv, LIGHT_MIN_MV, LIGHT_MAX_MV, SERVO_MIN_DEG, SERVO_MAX_DEG);
}

// Дрібні зміни кута ігноруються, але краї діапазону досягаються завжди
static bool servo_should_move(int current_deg, int target_deg)
{
    if (current_deg == SERVO_ANGLE_UNSET) {
        return true;
    }
    if (target_deg == current_deg) {
        return false;
    }
    if (target_deg == SERVO_MIN_DEG || target_deg == SERVO_MAX_DEG) {
        return true;
    }
    return abs(target_deg - current_deg) >= SERVO_DEADBAND_DEG;
}

void app_main(void)
{
    ESP_ERROR_CHECK(ldr_init());
    ESP_ERROR_CHECK(servo_init());

    static int sma_buffer[SMA_WINDOW];
    sma_t light_sma;
    sma_init(&light_sma, sma_buffer, SMA_WINDOW);

    int        servo_deg = SERVO_ANGLE_UNSET;
    TickType_t last_wake = xTaskGetTickCount();
    TickType_t last_log  = last_wake;

    ESP_LOGI(TAG, "старт: світло %d…%d мВ -> кут %d…%d°", LIGHT_MIN_MV, LIGHT_MAX_MV, SERVO_MIN_DEG, SERVO_MAX_DEG);

    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));

        int mv;
        esp_err_t err = ldr_read_mv(&mv);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "АЦП: %s", esp_err_to_name(err));
            continue;
        }

        int mv_avg     = sma_update(&light_sma, mv);
        int target_deg = light_to_angle(mv_avg);

        if (servo_should_move(servo_deg, target_deg)) {
            ESP_ERROR_CHECK(servo_set_angle(target_deg));
            servo_deg = target_deg;
        }

        if (last_wake - last_log >= pdMS_TO_TICKS(LOG_PERIOD_MS)) {
            last_log = last_wake;
            int pulse_us = servo_angle_to_pulse_us(servo_deg);
            ESP_LOGI(TAG, "світло %4d мВ (середнє %4d) -> кут %3d° -> імпульс %4d мкс, заповнення %5lu",
                     mv, mv_avg, servo_deg, pulse_us, (unsigned long)servo_pulse_us_to_duty(pulse_us));
        }
    }
}
