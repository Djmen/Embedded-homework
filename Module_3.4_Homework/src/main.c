// ДЗ 3.4: неблокуючий плеєр мелодії для зумера на ШІМ (STM32F411 Black Pill)
//
// Без Arduino і без RTOS: CMSIS і регістри.
//   SysTick   переривання раз на 1 мс, лічильник мілісекунд
//   TIM2_CH2  ШІМ на PA1, частота поточної ноти (buzzer.c)
//   плеєр     player_tick() рівно раз на 50 мс (player.c)
//
// Головний цикл нічого не чекає: на кожному проході він лише перевіряє,
// чи настав час для кожної задачі. Тому мелодія, кнопка і світлодіод
// працюють одночасно, і жодна задача не блокує інші.
//   KEY  (PA0)   зупинити мелодію або зіграти її спочатку
//   LED  (PC13)  блимає раз на секунду незалежно від мелодії

#include <stdbool.h>
#include <stdint.h>
#include "stm32f4xx.h"
#include "buzzer.h"
#include "player.h"
#include "melody.h"

#define OCTAVE_SHIFT    1u     // 0: 5-та октава (523–784 Гц), 1: 6-та (1047–1568 Гц), на зумері гучніше
#define LED_TOGGLE_MS   500u   // світлодіод перемикається раз на 0,5 с
#define KEY_POLL_MS     10u    // опитування кнопки раз на 10 мс заодно відсікає брязкіт контактів

#define LED_PIN  13u           // PC13: світлодіод на платі, світиться при LOW
#define KEY_PIN   0u           // PA0: кнопка KEY на платі, замикає на GND

static volatile uint32_t s_ms;   // мілісекунди від старту

void SysTick_Handler(void)
{
    s_ms++;
}

static uint32_t ms_now(void)
{
    return s_ms;   // 32-бітне читання на Cortex-M4 атомарне
}

// Тактування 96 МГц від кварцу 25 МГц: 25 / 25 × 192 / 2 = 96 МГц.
// AHB = 96 МГц, APB1 = 48 МГц (максимум 50), APB2 = 96 МГц, таймери на APB1 = 96 МГц.
// Якщо кварц не запустився, плата лишається на внутрішньому генераторі HSI 16 МГц:
// SysTick і таймер зумера все одно отримають правильні дільники із SystemCoreClock.
static void clock_init(void)
{
    RCC->CR |= RCC_CR_HSEON;
    uint32_t timeout = 500000u;
    while (!(RCC->CR & RCC_CR_HSERDY) && --timeout) {
    }
    if (timeout == 0u) {
        RCC->CR &= ~RCC_CR_HSEON;
        SystemCoreClockUpdate();   // 16 МГц
        return;
    }

    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_VOS;         // стабілізатор у режимі Scale 1: частота до 100 МГц

    // Флеш-пам'ять не встигає за 96 МГц: 3 такти очікування, кеш і передвибірка
    FLASH->ACR = FLASH_ACR_LATENCY_3WS | FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_PRFTEN;
    while ((FLASH->ACR & FLASH_ACR_LATENCY) != FLASH_ACR_LATENCY_3WS) {
    }

    RCC->PLLCFGR = (RCC->PLLCFGR & 0xF0000000u)     // зарезервовані біти без змін
                 | (25u  << RCC_PLLCFGR_PLLM_Pos)   // 25 МГц / 25 = 1 МГц
                 | (192u << RCC_PLLCFGR_PLLN_Pos)   // × 192 = 192 МГц
                 | (0u   << RCC_PLLCFGR_PLLP_Pos)   // / 2 = 96 МГц
                 | (4u   << RCC_PLLCFGR_PLLQ_Pos)   // / 4 = 48 МГц (для USB)
                 | RCC_PLLCFGR_PLLSRC_HSE;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) {
    }

    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2))
              | RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_PPRE2_DIV1;
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
    }

    SystemCoreClock = 96000000u;
}

static void led_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    (void)RCC->AHB1ENR;
    GPIOC->BSRR  = 1u << LED_PIN;                                                      // HIGH: вимкнено
    GPIOC->MODER = (GPIOC->MODER & ~(3u << (LED_PIN * 2u))) | (1u << (LED_PIN * 2u));  // вихід
}

static void led_toggle(void)
{
    GPIOC->ODR ^= 1u << LED_PIN;
}

static void key_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    (void)RCC->AHB1ENR;
    GPIOA->MODER &= ~(3u << (KEY_PIN * 2u));                                           // вхід
    GPIOA->PUPDR  = (GPIOA->PUPDR & ~(3u << (KEY_PIN * 2u))) | (1u << (KEY_PIN * 2u));  // підтяжка до 3,3 В
}

static bool key_is_down(void)
{
    return (GPIOA->IDR & (1u << KEY_PIN)) == 0u;   // натиснута = LOW
}

int main(void)
{
    clock_init();
    SysTick_Config(SystemCoreClock / 1000u);   // переривання SysTick раз на 1 мс

    led_init();
    key_init();
    buzzer_init();

    player_start(JINGLE_BELLS, JINGLE_BELLS_LENGTH, OCTAVE_SHIFT);   // грати одразу після ввімкнення

    uint32_t last_tick    = ms_now();
    uint32_t last_led     = last_tick;
    uint32_t last_key     = last_tick;
    bool     key_was_down = false;

    for (;;) {
        uint32_t now = ms_now();

        // Плеєр: фіксований тік 50 мс. "+=" тримає рівний крок без накопичення похибки.
        if (now - last_tick >= PLAYER_TICK_MS) {
            last_tick += PLAYER_TICK_MS;
            player_tick();
        }

        // Кнопка: реагуємо на момент натискання
        if (now - last_key >= KEY_POLL_MS) {
            last_key = now;
            bool down = key_is_down();
            if (down && !key_was_down) {
                if (player_is_playing()) {
                    player_stop();
                } else {
                    player_start(JINGLE_BELLS, JINGLE_BELLS_LENGTH, OCTAVE_SHIFT);
                }
            }
            key_was_down = down;
        }

        // Світлодіод: доказ, що програма не заблокована, поки грає мелодія
        if (now - last_led >= LED_TOGGLE_MS) {
            last_led += LED_TOGGLE_MS;
            led_toggle();
        }
    }
}
