// Зумер на ШІМ: TIM2, канал 2, пін PA1 (A1 на платі)
#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>

// 0: зумер через NPN-транзистор (схема з README), звук при HIGH на PA1
// 1: готовий модуль зумера з PNP-транзистором, звук при LOW на виводі I/O
#define BUZZER_ACTIVE_LOW    0

// Заповнення ШІМ під час ноти, %. При 50 % тон найгучніший і найчистіший.
#define BUZZER_DUTY_PERCENT  50u

void buzzer_init(void);
void buzzer_tone(uint32_t freq_hz);   // грати тон заданої частоти, Гц
void buzzer_off(void);                // тиша (таймер продовжує рахувати)

#endif
