#include <Arduino.h>

#define LED_Pin        GPIO_PIN_13
#define LED_GPIO_Port  GPIOC
#define KEY_Pin        GPIO_PIN_0
#define KEY_GPIO_Port  GPIOA

#define LED_ON         GPIO_PIN_RESET
#define LED_OFF        GPIO_PIN_SET
#define KEY_PRESSED    GPIO_PIN_RESET

const uint32_t DEBOUNCE_MS = 30;

enum { MODE_SLOW, MODE_FAST, MODE_ON, MODE_OFF, MODE_COUNT };

const char *const MODE_NAMES[MODE_COUNT] = {
  "повільне блимання, 500 мс",
  "швидке блимання, 100 мс",
  "світиться постійно",
  "вимкнено",
};
const uint32_t BLINK_MS[MODE_COUNT] = {500, 100, 0, 0};

uint8_t  mode           = MODE_SLOW;
uint32_t lastToggleMs   = 0;
uint32_t pressCount     = 0;
bool     consoleWasOpen = false;

static void gpioInit() {
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, LED_OFF);

  GPIO_InitTypeDef gpio = {};
  gpio.Pin   = LED_Pin;
  gpio.Mode  = GPIO_MODE_OUTPUT_PP;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED_GPIO_Port, &gpio);

  gpio.Pin   = KEY_Pin;
  gpio.Mode  = GPIO_MODE_INPUT;
  gpio.Pull  = GPIO_PULLUP;
  HAL_GPIO_Init(KEY_GPIO_Port, &gpio);
}

static bool keyWasPressed() {
  static GPIO_PinState stableState = GPIO_PIN_SET;
  static GPIO_PinState lastRead    = GPIO_PIN_SET;
  static uint32_t      changedMs   = 0;

  GPIO_PinState now = HAL_GPIO_ReadPin(KEY_GPIO_Port, KEY_Pin);
  if (now != lastRead) {
    lastRead  = now;
    changedMs = HAL_GetTick();
  }
  if (now != stableState && HAL_GetTick() - changedMs >= DEBOUNCE_MS) {
    stableState = now;
    return stableState == KEY_PRESSED;
  }
  return false;
}

static void applyMode() {
  switch (mode) {
    case MODE_ON:
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, LED_ON);
      break;
    case MODE_OFF:
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, LED_OFF);
      break;
    default:
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, LED_ON);
      lastToggleMs = HAL_GetTick();
      break;
  }
}

static void printHelp() {
  Serial.println();
  Serial.println("ДЗ 2.8: кнопка KEY (PA0) керує світлодіодом (PC13)");
  Serial.println("Кожне натискання KEY перемикає режим:");
  for (uint8_t i = 0; i < MODE_COUNT; i++) {
    Serial.printf("  %u: %s\n", (unsigned)i, MODE_NAMES[i]);
  }
  Serial.printf("Зараз режим %u: %s, натискань: %lu\n",
                (unsigned)mode, MODE_NAMES[mode], (unsigned long)pressCount);
}

void setup() {
  Serial.begin(115200);
  gpioInit();
  applyMode();
}

void loop() {
  bool consoleOpen = static_cast<bool>(Serial);
  if (consoleOpen && !consoleWasOpen) {
    printHelp();
  }
  consoleWasOpen = consoleOpen;

  if (keyWasPressed()) {
    pressCount++;
    mode = (uint8_t)((mode + 1) % MODE_COUNT);
    applyMode();
    if (consoleOpen) {
      Serial.printf("Натискання %lu -> режим %u: %s\n",
                    (unsigned long)pressCount, (unsigned)mode, MODE_NAMES[mode]);
    }
  }

  uint32_t period = BLINK_MS[mode];
  if (period != 0 && HAL_GetTick() - lastToggleMs >= period) {
    lastToggleMs += period;
    HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
  }
}
