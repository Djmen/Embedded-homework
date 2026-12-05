// ШІМ для зумера: TIM2, канал 2, пін PA1. Регістри CMSIS, без бібліотек.
//
// Лічильник таймера рахує з частотою 1 МГц (1 тік = 1 мкс):
//   ARR + 1 = 1 000 000 / частота ноти     період звукової хвилі в мкс
//   CCR2    = (ARR + 1) × заповнення        скільки мкс із періоду на виході HIGH
// Наприклад, нота E6 (1319 Гц): ARR + 1 = 758, CCR2 = 379.
// Тиша: CCR2 = 0, імпульсів немає, вихід весь час у неактивному стані.

#include "stm32f4xx.h"
#include "buzzer.h"

#define BUZZER_PIN     1u         // PA1
#define BUZZER_AF      1u         // альтернативна функція AF1 = TIM2_CH2
#define TIMER_TICK_HZ  1000000u   // частота лічильника: 1 тік = 1 мкс
#define FREQ_MIN_HZ    20u
#define FREQ_MAX_HZ    20000u

// Частота тактування таймерів на шині APB1.
// Якщо дільник APB1 більший за 1, таймери отримують подвоєну частоту шини (так влаштовано RCC у STM32F4).
static uint32_t apb1_timer_clock_hz(void)
{
    uint32_t ppre1 = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;   // 0xx: /1, 100: /2, 101: /4 …
    uint32_t div   = (ppre1 & 0x4u) ? (2u << (ppre1 & 0x3u)) : 1u;
    uint32_t pclk1 = SystemCoreClock / div;
    return (div == 1u) ? pclk1 : pclk1 * 2u;
}

void buzzer_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;   // тактування порту A
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;    // тактування TIM2
    (void)RCC->APB1ENR;                    // дочекатися, поки тактування ввімкнеться

    // PA1: режим альтернативної функції (MODER = 10), AF1 = TIM2_CH2
    GPIOA->MODER  = (GPIOA->MODER & ~(3u << (BUZZER_PIN * 2u))) | (2u << (BUZZER_PIN * 2u));
    GPIOA->AFR[0] = (GPIOA->AFR[0] & ~(0xFu << (BUZZER_PIN * 4u))) | (BUZZER_AF << (BUZZER_PIN * 4u));

    TIM2->CR1  = 0;                                           // таймер зупинено
    TIM2->PSC  = apb1_timer_clock_hz() / TIMER_TICK_HZ - 1u;   // 96 МГц / 96 = 1 МГц
    TIM2->ARR  = 1000u - 1u;                                  // будь-який період, поки тиша
    TIM2->CCR2 = 0;                                           // тиша

    // Канал 2: вихід (CC2S = 00), режим PWM 1 (OC2M = 110), буферизація CCR2 (OC2PE)
    TIM2->CCMR1 = (TIM2->CCMR1 & ~(TIM_CCMR1_CC2S | TIM_CCMR1_OC2M))
                | TIM_CCMR1_OC2M_2 | TIM_CCMR1_OC2M_1 | TIM_CCMR1_OC2PE;
#if BUZZER_ACTIVE_LOW
    TIM2->CCER |= TIM_CCER_CC2P;                              // інверсія виходу: тиша = HIGH
#endif
    TIM2->CCER |= TIM_CCER_CC2E;                              // увімкнути вихід каналу 2

    TIM2->CR1 |= TIM_CR1_ARPE;                                // буферизація ARR
    TIM2->EGR  = TIM_EGR_UG;                                  // завантажити PSC, ARR, CCR2 у робочі регістри
    TIM2->CR1 |= TIM_CR1_CEN;                                 // запуск
}

// Завдяки буферизації нові ARR і CCR2 починають діяти з наступного періоду,
// тож перехід між нотами відбувається без обірваних імпульсів.
void buzzer_tone(uint32_t freq_hz)
{
    if (freq_hz < FREQ_MIN_HZ || freq_hz > FREQ_MAX_HZ) {
        buzzer_off();
        return;
    }
    uint32_t period = (TIMER_TICK_HZ + freq_hz / 2u) / freq_hz;   // мкс, з округленням
    TIM2->ARR  = period - 1u;
    TIM2->CCR2 = period * BUZZER_DUTY_PERCENT / 100u;
}

void buzzer_off(void)
{
    TIM2->CCR2 = 0;
}
