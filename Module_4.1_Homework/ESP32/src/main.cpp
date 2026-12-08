// ДЗ 4.1: UART між ESP32-S3 і STM32 Black Pill — сторона ESP32
//
// Кнопка на ESP32 (GPIO4)  -> "TOGGLE" по UART -> STM32 перемикає свій світлодіод (PB0)
// Кнопка на STM32 (PB1)    -> "TOGGLE" по UART -> ESP32 перемикає свій світлодіод (GPIO15)
// Кнопки і світлодіоди зовнішні, на макетці.
//
// Протокол однаковий в обидва боки: текстові рядки, кожен закінчується '\n'.
//   TOGGLE              перемкни свій світлодіод
//   LED ON / LED OFF    відповідь: новий стан світлодіода
//   STM32 READY         STM32 запустився
//
// UART1: TX = GPIO10 -> PA3 (RX STM32), RX = GPIO9 <- PA2 (TX STM32), 115200 8N1, спільна GND.
// Консоль через USB показує все, що відправлено й отримано.

#include <Arduino.h>

const uint8_t  BUTTON_PIN  = 4;      // кнопка між GPIO4 і GND, внутрішній pull-up: натиснута = LOW
const uint8_t  LED_PIN     = 15;     // GPIO15 -> 220 Ом -> світлодіод -> GND
const uint8_t  UART_RX_PIN = 9;      // <- PA2 (TX STM32)
const uint8_t  UART_TX_PIN = 10;     // -> PA3 (RX STM32)
const uint32_t UART_BAUD   = 115200;
const uint32_t DEBOUNCE_MS = 30;     // стан кнопки має протриматись 30 мс

HardwareSerial &stmUart = Serial1;   // UART до STM32 (ім'я link зайняте функцією link() з unistd.h)

bool   ledOn = false;
char   line[32];
size_t lineLen = 0;

static void ledSet(bool on)
{
  ledOn = on;
  digitalWrite(LED_PIN, on ? HIGH : LOW);
}

static void sendLine(const char *text)
{
  stmUart.print(text);
  stmUart.print('\n');
  Serial.printf("ESP32 -> STM32: %s\n", text);
}

// Один отриманий рядок від STM32
static void handleLine(const char *text)
{
  Serial.printf("STM32 -> ESP32: %s\n", text);

  if (strcmp(text, "TOGGLE") == 0) {   // натиснули кнопку на STM32
    ledSet(!ledOn);
    Serial.printf("  світлодіод ESP32 %s\n", ledOn ? "увімкнено" : "вимкнено");
    sendLine(ledOn ? "LED ON" : "LED OFF");
  } else if (strcmp(text, "LED ON") == 0 || strcmp(text, "LED OFF") == 0) {
    Serial.printf("  світлодіод STM32 %s\n", strcmp(text, "LED ON") == 0 ? "увімкнено" : "вимкнено");
  } else if (strcmp(text, "STM32 READY") == 0) {
    Serial.println("  STM32 запустився");
  } else {
    Serial.println("  невідома команда");
  }
}

// Кнопка з відсіканням брязкоту: true один раз на кожне натискання
static bool buttonPressed()
{
  static int      stable    = HIGH;
  static int      lastRead  = HIGH;
  static uint32_t changedMs = 0;

  int now = digitalRead(BUTTON_PIN);
  if (now != lastRead) {
    lastRead  = now;
    changedMs = millis();
  }
  if (now != stable && millis() - changedMs >= DEBOUNCE_MS) {
    stable = now;
    return stable == LOW;
  }
  return false;
}

// Читання UART без блокування: збираємо байти в рядок до '\n'
static void pollUart()
{
  while (stmUart.available() > 0) {
    char c = (char)stmUart.read();
    if (c == '\n') {
      line[lineLen] = '\0';
      if (lineLen > 0) {
        handleLine(line);
      }
      lineLen = 0;
    } else if (c != '\r' && lineLen < sizeof(line) - 1) {
      line[lineLen++] = c;
    }
  }
}

void setup()
{
  Serial.begin(115200);                                       // консоль USB
  stmUart.begin(UART_BAUD, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN); // UART до STM32
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  ledSet(false);
  Serial.println("ДЗ 4.1: ESP32 готовий. Кнопка GPIO4 -> світлодіод STM32, кнопка PB1 на STM32 -> світлодіод GPIO15");
}

void loop()
{
  if (buttonPressed()) {
    Serial.println("Натиснуто кнопку на ESP32");
    sendLine("TOGGLE");
  }
  pollUart();
}
