// ДЗ 3.7, мініпроєкт «Сейф»: код вводиться енкодером KY-040, замок — сервопривод SG90,
// звук — пасивний зумер. Плата STM32F411 Black Pill, консоль через USB-C.

#include <Arduino.h>

#include "button.h"
#include "config.h"
#include "encoder.h"
#include "lock.h"
#include "safe.h"
#include "sound.h"

namespace {

// Monitor (pyserial) очищує вхідний буфер одразу після відкриття порту, тому правила
// виводяться не в момент підключення, а трохи згодом
constexpr uint32_t CONSOLE_SETTLE_MS = 300;

Button   button(ENCODER_BUTTON_PIN, BUTTON_DEBOUNCE_MS);
Safe     safe(Serial);
bool     consoleOpen     = false;
bool     statusPending   = false;
uint32_t consoleOpenedAt = 0;
uint32_t clickCount      = 0;
uint32_t pressCount      = 0;
uint8_t  lastPins        = 0xFF;

// Поки консоль не відкрита, USB CDC відкидає вивід. Тому правила і поточний стан
// виводяться щоразу, коли Monitor підключається (сигнал DTR).
void printStatusOnConsoleOpen(uint32_t now)
{
  bool open = Serial.dtr();
  if (open && !consoleOpen) {
    statusPending   = true;
    consoleOpenedAt = now;
  }
  consoleOpen = open;

  if (statusPending && open && now - consoleOpenedAt >= CONSOLE_SETTLE_MS) {
    statusPending = false;
    safe.printStatus();
  }
}

// Діагностика: рівні на пінах енкодера (1 = HIGH), переривання, кліки і натискання
void printDebugLine(const char *reason, uint8_t pins)
{
  Serial.println();
  Serial.print("[debug] ");
  Serial.print(reason);
  Serial.print(" | CLK=");
  Serial.print((pins >> 2) & 1);
  Serial.print(" DT=");
  Serial.print((pins >> 1) & 1);
  Serial.print(" SW=");
  Serial.print(pins & 1);
  Serial.print(" | переривань: ");
  Serial.print(encoderEdgeCount());
  Serial.print(" | кліків: ");
  Serial.print(clickCount);
  Serial.print(" | натискань: ");
  Serial.println(pressCount);
  safe.reprintLine();
}

uint8_t readPins()
{
  return (uint8_t)(((digitalRead(ENCODER_CLK_PIN) == HIGH ? 1 : 0) << 2) |
                   ((digitalRead(ENCODER_DT_PIN) == HIGH ? 1 : 0) << 1) |
                   (digitalRead(ENCODER_BUTTON_PIN) == HIGH ? 1 : 0));
}

// Рядок [debug] при кожній зміні рівнів на пінах енкодера
void printDebug()
{
  if (!DEBUG_PIN_LOG) {
    return;
  }
  uint8_t pins = readPins();
  if (pins != lastPins) {
    lastPins = pins;
    printDebugLine("зміна пінів", pins);
  }
}

}  // namespace

void setup()
{
  Serial.begin(115200);
  soundBegin(BUZZER_PIN);
  lockBegin(SERVO_PIN, ACCESS_LED_PIN);
  encoderBegin(ENCODER_CLK_PIN, ENCODER_DT_PIN);
  button.begin();
}

void loop()
{
  printStatusOnConsoleOpen(millis());

  int8_t click;
  while ((click = encoderRead()) != 0) {
    clickCount++;
    safe.onClick(click);
  }
  if (button.pressed()) {
    pressCount++;
    safe.onButton();
  }
  safe.update(millis());
  printDebug();
}
