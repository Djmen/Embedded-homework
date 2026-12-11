#include "servo.h"

#include <driver/ledc.h>

#include "app_config.h"
#include "mapping.h"

#define SERVO_PERIOD_US     (1000000 / SERVO_FREQ_HZ)       // 20000 мкс
#define SERVO_DUTY_STEPS    (1u << SERVO_RESOLUTION)        // кроків заповнення на один період

esp_err_t servo_init(void)
{
    const ledc_timer_config_t timer_cfg = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .duty_resolution = SERVO_RESOLUTION,
        .timer_num       = SERVO_LEDC_TIMER,
        .freq_hz         = SERVO_FREQ_HZ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    esp_err_t err = ledc_timer_config(&timer_cfg);
    if (err != ESP_OK) {
        return err;
    }

    const ledc_channel_config_t channel_cfg = {
        .gpio_num   = SERVO_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = SERVO_LEDC_CHANNEL,
        .timer_sel  = SERVO_LEDC_TIMER,
        .duty       = 0,                    // імпульсів немає, доки не задано перший кут
        .hpoint     = 0,
    };
    return ledc_channel_config(&channel_cfg);
}

int servo_angle_to_pulse_us(int deg)
{
    deg = clamp_int(deg, SERVO_MIN_DEG, SERVO_MAX_DEG);
    return map_range(deg, 0, SERVO_TRAVEL_DEG, SERVO_PULSE_MIN_US, SERVO_PULSE_MAX_US);
}

// Заповнення = імпульс / період × кількість кроків, з округленням
uint32_t servo_pulse_us_to_duty(int pulse_us)
{
    return (uint32_t)(((uint64_t)pulse_us * SERVO_DUTY_STEPS + SERVO_PERIOD_US / 2) / SERVO_PERIOD_US);
}

esp_err_t servo_set_angle(int deg)
{
    uint32_t duty = servo_pulse_us_to_duty(servo_angle_to_pulse_us(deg));

    esp_err_t err = ledc_set_duty(LEDC_LOW_SPEED_MODE, SERVO_LEDC_CHANNEL, duty);
    if (err != ESP_OK) {
        return err;
    }
    return ledc_update_duty(LEDC_LOW_SPEED_MODE, SERVO_LEDC_CHANNEL);
}
