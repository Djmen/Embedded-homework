// Сервопривод на LEDC: кут -> тривалість імпульсу -> заповнення ШІМ
#ifndef SERVO_H
#define SERVO_H

#include <stdint.h>
#include <esp_err.h>

esp_err_t servo_init(void);

// Повертає вал на кут у градусах; кут обрізається до SERVO_MIN_DEG..SERVO_MAX_DEG
esp_err_t servo_set_angle(int deg);

// Перерахунки, винесені окремо, щоб їх було видно в логах і зручно перевіряти
int      servo_angle_to_pulse_us(int deg);
uint32_t servo_pulse_us_to_duty(int pulse_us);

#endif
