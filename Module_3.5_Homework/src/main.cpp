// ДЗ 3.5: потенціометр керує сервоприводом 1:1 (STM32F411 Black Pill)
//
// ШІМ і АЦП налаштовані напряму через регістри (CMSIS), без бібліотек:
//   TIM3 канал 1 на PA6: 50 Гц, 1 такт = 1 мкс, CCR1 = тривалість імпульсу в мкс
//   ADC1 канал 1 на PA1: 12 біт, одиночне перетворення за командою
// Arduino-ядро використовується лише для USB-консолі (Serial) і millis().
//
// Потенціометр B10K повертається приблизно на 300°, сервопривод SG90 на 180°.
// Пропорція 1:1: поворот ручки на 1° повертає вал на 1°.
// Використовується лише спільна частина діапазонів (180°) посередині ходу
// потенціометра. За її межами вал стоїть на краю: зайве обрізається.
// У консоль виводиться кут валу від крайнього лівого положення.

#include <Arduino.h>

// ---------------- Піни ----------------
#define POT_PIN_NUM      1u   // PA1 = ADC1_IN1 (повзунок потенціометра)
#define POT_ADC_CHANNEL  1u
#define SERVO_PIN_NUM    6u   // PA6 = TIM3_CH1 (сигнал сервоприводу)
#define SERVO_PIN_AF     2u   // альтернативна функція AF2 = TIM3

// ---------------- Механіка ----------------
const int32_t POT_TRAVEL_DEG   = 300;   // повний хід потенціометра B10K
const int32_t SERVO_TRAVEL_DEG = 180;   // хід SG90
const int32_t SERVO_MIN_US     = 500;   // імпульс для 0° (крайнє ліве положення)
const int32_t SERVO_MAX_US     = 2400;  // імпульс для 180°
const bool    POT_INVERT       = false; // true, якщо ручка і вал крутяться в різні боки

// Спільна частина діапазонів і де вона лежить (посередині ходу)
const int32_t OVERLAP_DEG     = POT_TRAVEL_DEG < SERVO_TRAVEL_DEG ? POT_TRAVEL_DEG : SERVO_TRAVEL_DEG;
const int32_t POT_START_DEG   = (POT_TRAVEL_DEG - OVERLAP_DEG) / 2;    // 60°
const int32_t SERVO_START_DEG = (SERVO_TRAVEL_DEG - OVERLAP_DEG) / 2;  // 0°

// ---------------- ШІМ, АЦП, час ----------------
const uint32_t PWM_PERIOD_US = 20000;   // 50 Гц
const uint32_t ADC_MAX       = 4095;    // 12 біт
const uint8_t  ADC_SAMPLES   = 16;      // усереднення від шуму
const uint32_t UPDATE_MS     = 20;      // оновлення раз на період ШІМ

// Регістр спільних налаштувань АЦП має різні імена в різних серіях F4
#if defined(ADC1_COMMON)
  #define ADC_COMMON_REGS ADC1_COMMON
#elif defined(ADC123_COMMON)
  #define ADC_COMMON_REGS ADC123_COMMON
#else
  #define ADC_COMMON_REGS ADC
#endif

struct Position {
  int32_t  potX10;    // кут ручки, десяті частки градуса
  int32_t  servoX10;  // кут валу від лівого краю, десяті частки градуса
  uint32_t pulseUs;   // тривалість імпульсу
  bool     clipped;   // ручка за межами спільної зони
};

// Код АЦП -> кут ручки -> кут валу (1:1, з обрізанням) -> імпульс
Position mapPot(uint32_t raw) {
  Position p;
  if (raw > ADC_MAX) raw = ADC_MAX;
  int32_t pot = (int32_t)(raw * (uint32_t)(POT_TRAVEL_DEG * 10) / ADC_MAX);
  if (POT_INVERT) pot = POT_TRAVEL_DEG * 10 - pot;

  int32_t rel = pot - POT_START_DEG * 10;     // від початку спільної зони
  p.clipped = rel < 0 || rel > OVERLAP_DEG * 10;
  if (rel < 0) rel = 0;
  if (rel > OVERLAP_DEG * 10) rel = OVERLAP_DEG * 10;

  p.potX10   = pot;
  p.servoX10 = SERVO_START_DEG * 10 + rel;     // 1:1
  p.pulseUs  = SERVO_MIN_US + (uint32_t)(p.servoX10 * (SERVO_MAX_US - SERVO_MIN_US) / (SERVO_TRAVEL_DEG * 10));
  return p;
}

// Частота тактування TIM3 (шина APB1). Якщо дільник APB1 > 1,
// таймери отримують подвоєну частоту шини (так влаштовано RCC у STM32F4).
static uint32_t apb1TimerClockHz() {
  uint32_t ppre1 = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;   // 0xx: /1, 100: /2, 101: /4 …
  uint32_t div   = (ppre1 & 0x4u) ? (2u << (ppre1 & 0x3u)) : 1u;
  uint32_t pclk1 = SystemCoreClock / div;
  return div == 1u ? pclk1 : pclk1 * 2u;
}

// ---------------- ШІМ: TIM3_CH1 на PA6 ----------------
static void pwmInit() {
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;   // тактування порту A
  RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;    // тактування TIM3
  (void)RCC->APB1ENR;                    // зачекати, поки тактування ввімкнеться

  // PA6: режим альтернативної функції (MODER = 10), AF2 = TIM3_CH1
  GPIOA->MODER   = (GPIOA->MODER & ~(3u << (SERVO_PIN_NUM * 2))) | (2u << (SERVO_PIN_NUM * 2));
  GPIOA->AFR[0]  = (GPIOA->AFR[0] & ~(0xFu << (SERVO_PIN_NUM * 4))) | (SERVO_PIN_AF << (SERVO_PIN_NUM * 4));

  TIM3->CR1  = 0;                                    // таймер зупинено
  TIM3->PSC  = apb1TimerClockHz() / 1000000u - 1u;   // 1 такт лічильника = 1 мкс
  TIM3->ARR  = PWM_PERIOD_US - 1u;                   // період 20000 мкс = 50 Гц
  TIM3->CCR1 = 1500;                                 // середина, поки не прочитали потенціометр

  // Канал 1: вихід (CC1S = 00), режим PWM 1 (OC1M = 110), буферизація CCR1 (OC1PE)
  TIM3->CCMR1 = (TIM3->CCMR1 & ~(TIM_CCMR1_CC1S | TIM_CCMR1_OC1M))
              | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1PE;
  TIM3->CCER |= TIM_CCER_CC1E;                       // увімкнути вихід, активний рівень HIGH

  TIM3->CR1 |= TIM_CR1_ARPE;                         // буферизація ARR
  TIM3->EGR  = TIM_EGR_UG;                           // завантажити PSC, ARR, CCR1 у робочі регістри
  TIM3->CR1 |= TIM_CR1_CEN;                          // запуск
}

// Новий імпульс почнеться з наступного періоду завдяки OC1PE
static inline void servoWriteUs(uint32_t us) {
  TIM3->CCR1 = us;
}

// ---------------- АЦП: ADC1_IN1 на PA1 ----------------
static void adcInit() {
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
  RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;    // тактування ADC1
  (void)RCC->APB2ENR;

  GPIOA->MODER |= (3u << (POT_PIN_NUM * 2));          // PA1: аналоговий режим (MODER = 11)

  // Тактування АЦП = PCLK2 / 4 (не більше 36 МГц за даташитом)
  ADC_COMMON_REGS->CCR = (ADC_COMMON_REGS->CCR & ~ADC_CCR_ADCPRE) | ADC_CCR_ADCPRE_0;

  ADC1->CR1   = 0;                                   // 12 біт, без режиму сканування
  ADC1->CR2   = 0;                                   // одиночне перетворення, результат праворуч
  ADC1->SMPR2 = (ADC1->SMPR2 & ~ADC_SMPR2_SMP1) | ADC_SMPR2_SMP1;   // канал 1: 480 тактів вибірки
  ADC1->SQR1  = 0;                                   // L = 0: одне перетворення в черзі
  ADC1->SQR3  = POT_ADC_CHANNEL;                     // перше в черзі: канал 1
  ADC1->CR2  |= ADC_CR2_ADON;                        // увімкнути АЦП
  delayMicroseconds(10);                             // час стабілізації після ADON
}

static uint16_t adcRead() {
  ADC1->CR2 |= ADC_CR2_SWSTART;                      // запустити перетворення
  while (!(ADC1->SR & ADC_SR_EOC)) {
    // чекаємо кінця перетворення (~20 мкс)
  }
  return (uint16_t)ADC1->DR;                         // читання DR скидає прапорець EOC
}

static uint32_t readPotRaw() {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < ADC_SAMPLES; i++) {
    sum += adcRead();
  }
  return sum / ADC_SAMPLES;
}

uint32_t lastUpdateMs   = 0;
int32_t  lastLoggedX10  = -1000;
bool     consoleWasOpen = false;

static void printHeader() {
  Serial.printf("\nСервопривод 1:1: ручка %ld°, вал %ld°, спільна зона %ld°\n",
                (long)POT_TRAVEL_DEG, (long)SERVO_TRAVEL_DEG, (long)OVERLAP_DEG);
  Serial.printf("Ручка %ld°…%ld° -> вал %ld°…%ld°, імпульс %ld…%ld мкс\n",
                (long)POT_START_DEG, (long)(POT_START_DEG + OVERLAP_DEG),
                (long)SERVO_START_DEG, (long)(SERVO_START_DEG + OVERLAP_DEG),
                (long)SERVO_MIN_US, (long)SERVO_MAX_US);
  Serial.printf("TIM3: тактування %lu Гц, PSC = %lu, ARR = %lu\n",
                (unsigned long)apb1TimerClockHz(), (unsigned long)TIM3->PSC, (unsigned long)TIM3->ARR);
}

void setup() {
  Serial.begin(115200);   // USB CDC: консоль через USB-C плати
  while (!Serial && millis() < 3000) {
    // чекаємо Serial Monitor не довше 3 с
  }
  adcInit();
  pwmInit();
}

void loop() {
  uint32_t now = millis();
  if (now - lastUpdateMs < UPDATE_MS) return;
  lastUpdateMs = now;

  // Щойно відкрили Serial Monitor: показати налаштування і поточний кут
  bool consoleOpen = static_cast<bool>(Serial);
  if (consoleOpen && !consoleWasOpen) {
    printHeader();
    lastLoggedX10 = -1000;
  }
  consoleWasOpen = consoleOpen;

  Position p = mapPot(readPotRaw());
  servoWriteUs(p.pulseUs);

  // Лог лише коли кут змінився хоча б на 1°
  if (abs(p.servoX10 - lastLoggedX10) >= 10) {
    lastLoggedX10 = p.servoX10;
    Serial.printf("Кут від крайнього лівого положення: %3ld°  (ручка %3ld°, імпульс %4lu мкс)%s\n",
                  (long)((p.servoX10 + 5) / 10), (long)((p.potX10 + 5) / 10),
                  (unsigned long)p.pulseUs, p.clipped ? "  межа" : "");
  }
}
