// ДЗ 3.3: ШІМ. Потенціометр керує яскравістю світлодіода і швидкістю мотора (STM32F411 Black Pill, FreeRTOS)
//
// Одна ручка потенціометра (PA1, ADC1_IN1) задає і яскравість, і швидкість.
// Світлодіод і мотор не впливають одне на одного:
//   - окремі таймери з різною частотою: TIM4 (світлодіод, 1 кГц) і TIM3 (мотор, 5 кГц)
//   - окремі задачі FreeRTOS зі своєю логікою: світлодіод реагує миттєво,
//     мотор розганяється і гальмує плавно; повільний мотор не затримує світлодіод
//   - кожна задача отримує положення ручки зі своєї "поштової скриньки" (черга на 1 елемент)
//   - мотор живиться від 5 В модуля живлення через транзистор, а не від плати
//
// Задачі:
//   adcTask    раз на 20 мс читає потенціометр і кладе значення в обидві скриньки
//   ledTask    чекає нове значення, рахує яскравість з гамма-корекцією, пише TIM4->CCR1
//   motorTask  раз на 10 мс плавно веде шпаруватість мотора до цілі, пише TIM3->CCR2
//   logTask    раз на 0,5 с друкує стан у консоль USB
//
// ШІМ і АЦП налаштовані через регістри CMSIS. Arduino-ядро дає консоль USB, бібліотека STM32duino FreeRTOS дає ОС.

#include <Arduino.h>
#include <STM32FreeRTOS.h>
#include <math.h>

// ---------------- Піни ----------------
#define POT_PIN       1u    // PA1 = ADC1_IN1, повзунок потенціометра
#define POT_CHANNEL   1u
#define LED_PIN       6u    // PB6 = TIM4_CH1 (AF2), світлодіод
#define MOTOR_PIN     5u    // PB5 = TIM3_CH2 (AF2), база транзистора мотора
#define PIN_AF_TIM34  2u    // альтернативна функція AF2 = TIM3 / TIM4

// ---------------- ШІМ ----------------
const uint32_t LED_PWM_HZ   = 1000;   // світлодіод: 1 кГц, оку не помітно
const uint32_t MOTOR_PWM_HZ = 5000;   // мотор: 5 кГц, тихіше за 1 кГц; з діодом Шотткі можна 20000

// ---------------- Логіка ----------------
const uint16_t FULL           = 1000;  // усі відсотки рахуються в проміле: 1000 = 100 %
const float    LED_GAMMA      = 2.2f;  // гамма-корекція: яскравість на око росте рівномірно
const uint16_t LED_OFF_BELOW  = 10;    // ручка нижче 1 %: світлодіод вимкнено
const uint16_t MOTOR_DEADZONE = 50;    // ручка нижче 5 %: мотор стоїть
const uint16_t MOTOR_MIN      = 350;   // менше 35 % шпаруватості мотор не зрушує з місця
const uint16_t MOTOR_RAMP     = 10;    // розгін і гальмування: 1 % за 10 мс

const uint32_t ADC_PERIOD_MS   = 20;
const uint32_t MOTOR_PERIOD_MS = 10;
const uint32_t LOG_PERIOD_MS   = 500;
const uint32_t ADC_MAX         = 4095;
const uint8_t  ADC_SAMPLES     = 8;

// Регістр спільних налаштувань АЦП має різні імена в різних серіях F4
#if defined(ADC1_COMMON)
  #define ADC_COMMON_REGS ADC1_COMMON
#elif defined(ADC123_COMMON)
  #define ADC_COMMON_REGS ADC123_COMMON
#else
  #define ADC_COMMON_REGS ADC
#endif

// Поштові скриньки: черги на 1 елемент. xQueueOverwrite завжди кладе свіже значення.
static QueueHandle_t ledMailbox;
static QueueHandle_t motorMailbox;

// Стан для логу. Кожне поле пише лише одна задача, 16/32-бітні записи атомарні.
struct Status {
  volatile uint16_t pot;           // положення ручки, проміле
  volatile uint32_t ledCcr;        // TIM4->CCR1
  volatile uint16_t motorTarget;   // ціль мотора, проміле
  volatile uint16_t motorNow;      // поточна шпаруватість мотора, проміле
};
static Status status;

static uint32_t ledPeriod;     // ARR + 1 таймера світлодіода
static uint32_t motorPeriod;   // ARR + 1 таймера мотора

// ======================= Обчислення =======================

// Ручка -> CCR світлодіода. Око сприймає яскравість нелінійно, тому шпаруватість = x^2.2
static uint32_t ledCompare(uint16_t pot)
{
  if (pot < LED_OFF_BELOW) return 0;
  float x = (float)pot / FULL;
  return (uint32_t)lroundf(powf(x, LED_GAMMA) * (float)ledPeriod);
}

// Ручка -> цільова шпаруватість мотора, проміле.
// Мертва зона внизу, далі одразу з мінімальної шпаруватості, з якої мотор крутиться.
static uint16_t motorTargetFromPot(uint16_t pot)
{
  if (pot < MOTOR_DEADZONE) return 0;
  return (uint16_t)(MOTOR_MIN + (uint32_t)(pot - MOTOR_DEADZONE) * (FULL - MOTOR_MIN) / (FULL - MOTOR_DEADZONE));
}

// Один крок плавного розгону або гальмування
static uint16_t motorRampStep(uint16_t now, uint16_t target)
{
  if (target == 0) {                       // зупинка: плавно до мінімуму, потім вимкнути
    return (now > MOTOR_MIN) ? (uint16_t)(now - MOTOR_RAMP) : 0;
  }
  if (now < MOTOR_MIN) now = MOTOR_MIN;    // старт: одразу з мінімуму, щоб мотор зрушив
  if (now + MOTOR_RAMP < target) return (uint16_t)(now + MOTOR_RAMP);
  if (now > target + MOTOR_RAMP) return (uint16_t)(now - MOTOR_RAMP);
  return target;
}

// ======================= Периферія =======================

// Частота таймерів на шині APB1. Якщо дільник APB1 > 1, таймери отримують подвоєну частоту шини.
static uint32_t apb1TimerClockHz()
{
  uint32_t ppre1 = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;
  uint32_t div   = (ppre1 & 0x4u) ? (2u << (ppre1 & 0x3u)) : 1u;
  uint32_t pclk1 = SystemCoreClock / div;
  return div == 1u ? pclk1 : pclk1 * 2u;
}

// PSC і ARR для заданої частоти: найменший дільник, при якому ARR вміщається в 16 біт
static uint32_t timerSetFrequency(TIM_TypeDef *tim, uint32_t freqHz)
{
  uint32_t ticks = apb1TimerClockHz() / freqHz;   // тактів таймера на період без дільника
  uint32_t psc   = (ticks - 1u) / 65536u;         // 0, якщо вміщається одразу
  uint32_t period = ticks / (psc + 1u);
  tim->PSC = psc;
  tim->ARR = period - 1u;
  return period;
}

static void pinAlternate(GPIO_TypeDef *port, uint32_t pin, uint32_t af)
{
  port->MODER = (port->MODER & ~(3u << (pin * 2u))) | (2u << (pin * 2u));
  volatile uint32_t *afr = &port->AFR[pin / 8u];
  *afr = (*afr & ~(0xFu << ((pin % 8u) * 4u))) | (af << ((pin % 8u) * 4u));
}

// TIM4 канал 1 на PB6: світлодіод
static void ledPwmInit()
{
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
  RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
  (void)RCC->APB1ENR;
  pinAlternate(GPIOB, LED_PIN, PIN_AF_TIM34);

  TIM4->CR1 = 0;
  ledPeriod = timerSetFrequency(TIM4, LED_PWM_HZ);
  TIM4->CCR1 = 0;
  TIM4->CCMR1 = (TIM4->CCMR1 & ~(TIM_CCMR1_CC1S | TIM_CCMR1_OC1M))
              | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1PE;   // PWM 1, буферизація CCR1
  TIM4->CCER |= TIM_CCER_CC1E;
  TIM4->CR1  |= TIM_CR1_ARPE;
  TIM4->EGR   = TIM_EGR_UG;
  TIM4->CR1  |= TIM_CR1_CEN;
}

// TIM3 канал 2 на PB5: мотор (через транзистор)
static void motorPwmInit()
{
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
  RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
  (void)RCC->APB1ENR;
  pinAlternate(GPIOB, MOTOR_PIN, PIN_AF_TIM34);

  TIM3->CR1 = 0;
  motorPeriod = timerSetFrequency(TIM3, MOTOR_PWM_HZ);
  TIM3->CCR2 = 0;
  TIM3->CCMR1 = (TIM3->CCMR1 & ~(TIM_CCMR1_CC2S | TIM_CCMR1_OC2M))
              | TIM_CCMR1_OC2M_2 | TIM_CCMR1_OC2M_1 | TIM_CCMR1_OC2PE;   // PWM 1, буферизація CCR2
  TIM3->CCER |= TIM_CCER_CC2E;
  TIM3->CR1  |= TIM_CR1_ARPE;
  TIM3->EGR   = TIM_EGR_UG;
  TIM3->CR1  |= TIM_CR1_CEN;
}

// ADC1 канал 1 на PA1, як у ДЗ 3.5
static void adcInit()
{
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
  RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
  (void)RCC->APB2ENR;
  GPIOA->MODER |= (3u << (POT_PIN * 2u));                                // аналоговий режим
  ADC_COMMON_REGS->CCR = (ADC_COMMON_REGS->CCR & ~ADC_CCR_ADCPRE) | ADC_CCR_ADCPRE_0;   // PCLK2 / 4
  ADC1->CR1   = 0;
  ADC1->CR2   = 0;
  ADC1->SMPR2 = (ADC1->SMPR2 & ~ADC_SMPR2_SMP1) | ADC_SMPR2_SMP1;        // 480 тактів вибірки
  ADC1->SQR1  = 0;
  ADC1->SQR3  = POT_CHANNEL;
  ADC1->CR2  |= ADC_CR2_ADON;
}

static uint32_t adcReadAveraged()
{
  uint32_t sum = 0;
  for (uint8_t i = 0; i < ADC_SAMPLES; i++) {
    ADC1->CR2 |= ADC_CR2_SWSTART;
    while (!(ADC1->SR & ADC_SR_EOC)) {
    }
    sum += ADC1->DR;
  }
  return sum / ADC_SAMPLES;
}

// ======================= Задачі FreeRTOS =======================

static void adcTask(void *)
{
  uint32_t   filtered = adcReadAveraged() * 16u;   // експоненційне згладжування, ×16 для точності
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    uint32_t raw = adcReadAveraged();
    filtered += raw;                 // filtered = filtered × 15/16 + raw (у масштабі ×16)
    filtered -= filtered / 16u;
    uint16_t pot = (uint16_t)((filtered / 16u) * FULL / ADC_MAX);
    if (pot > FULL) pot = FULL;

    status.pot = pot;
    xQueueOverwrite(ledMailbox, &pot);     // кожна задача бере значення зі своєї скриньки
    xQueueOverwrite(motorMailbox, &pot);
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(ADC_PERIOD_MS));
  }
}

static void ledTask(void *)
{
  uint16_t pot;
  for (;;) {
    if (xQueueReceive(ledMailbox, &pot, portMAX_DELAY) == pdTRUE) {   // спить до нового значення
      uint32_t ccr = ledCompare(pot);
      TIM4->CCR1    = ccr;
      status.ledCcr = ccr;
    }
  }
}

static void motorTask(void *)
{
  uint16_t   target = 0, now = 0, pot;
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    if (xQueueReceive(motorMailbox, &pot, 0) == pdTRUE) {   // не чекає: розгін іде навіть без нових значень
      target = motorTargetFromPot(pot);
    }
    now = motorRampStep(now, target);
    TIM3->CCR2 = (uint32_t)now * motorPeriod / FULL;
    status.motorTarget = target;
    status.motorNow    = now;
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(MOTOR_PERIOD_MS));
  }
}

static void printHeader()
{
  Serial.printf("\nДЗ 3.3: ручка PA1 -> світлодіод PB6 (TIM4, %lu Гц) і мотор PB5 (TIM3, %lu Гц)\n",
                (unsigned long)LED_PWM_HZ, (unsigned long)MOTOR_PWM_HZ);
  Serial.printf("TIM4: PSC = %lu, ARR = %lu   TIM3: PSC = %lu, ARR = %lu\n",
                (unsigned long)TIM4->PSC, (unsigned long)TIM4->ARR, (unsigned long)TIM3->PSC, (unsigned long)TIM3->ARR);
  Serial.printf("Мотор: стоїть, поки ручка < %u.%u %%, рушає з %u %% шпаруватості, розгін %u -> 100 %% за %lu мс\n",
                MOTOR_DEADZONE / 10, MOTOR_DEADZONE % 10, MOTOR_MIN / 10, MOTOR_MIN / 10,
                (unsigned long)((FULL - MOTOR_MIN) / MOTOR_RAMP * MOTOR_PERIOD_MS));
}

static void logTask(void *)
{
  bool wasOpen = false;
  for (;;) {
    bool open = static_cast<bool>(Serial);
    if (open && !wasOpen) printHeader();
    wasOpen = open;

    if (open) {
      uint16_t pot = status.pot, target = status.motorTarget, now = status.motorNow;
      uint32_t led = status.ledCcr;
      uint32_t ledPermille = led * FULL / ledPeriod;
      Serial.printf("Ручка %3u.%u %%  |  LED %3lu.%lu %% (CCR1 %5lu/%lu)  |  мотор ціль %3u.%u %%, зараз %3u.%u %% (CCR2 %5lu/%lu)\n",
                    pot / 10, pot % 10,
                    (unsigned long)(ledPermille / 10), (unsigned long)(ledPermille % 10), (unsigned long)led, (unsigned long)ledPeriod,
                    target / 10, target % 10, now / 10, now % 10,
                    (unsigned long)((uint32_t)now * motorPeriod / FULL), (unsigned long)motorPeriod);
    }
    vTaskDelay(pdMS_TO_TICKS(LOG_PERIOD_MS));
  }
}

// ======================= Старт =======================

void setup()
{
  Serial.begin(115200);   // USB CDC: консоль через USB-C плати

  adcInit();
  ledPwmInit();
  motorPwmInit();

  ledMailbox   = xQueueCreate(1, sizeof(uint16_t));
  motorMailbox = xQueueCreate(1, sizeof(uint16_t));

  xTaskCreate(adcTask,   "adc",   256, nullptr, 3, nullptr);
  xTaskCreate(ledTask,   "led",   256, nullptr, 2, nullptr);
  xTaskCreate(motorTask, "motor", 256, nullptr, 2, nullptr);
  xTaskCreate(logTask,   "log",   512, nullptr, 1, nullptr);

  vTaskStartScheduler();   // далі працюють лише задачі, сюди програма не повертається
}

void loop()
{
}
