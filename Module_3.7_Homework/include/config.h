#pragma once

#include <Arduino.h>

// Піни STM32F411 Black Pill
constexpr uint32_t ENCODER_CLK_PIN    = PA0;    // KY-040 CLK
constexpr uint32_t ENCODER_DT_PIN     = PA1;    // KY-040 DT
constexpr uint32_t ENCODER_BUTTON_PIN = PA2;    // KY-040 SW, натиснута = LOW
constexpr uint32_t SERVO_PIN          = PA8;    // SG90, сигнал
constexpr uint32_t BUZZER_PIN         = PB0;    // база транзистора зумера
constexpr uint32_t ACCESS_LED_PIN     = PC13;   // світлодіод на платі замість реле: світить, поки сейф відкритий

// Код сейфа
constexpr char    SECRET_CODE[] = "2580";
constexpr uint8_t CODE_LENGTH   = sizeof(SECRET_CODE) - 1;
constexpr uint8_t MAX_ATTEMPTS  = 3;            // скидання кнопкою теж спроба

static_assert(CODE_LENGTH >= 1 && CODE_LENGTH <= 8, "Код має містити від 1 до 8 цифр");

// Енкодер: скільки кроків квадратури на один клік.
//   2 — фіксовані положення і при 11, і при 00 (EC11 на 30 кліків / 15 імпульсів, як у цій збірці)
//   4 — фіксоване положення лише 11 (20 кліків / 20 імпульсів)
constexpr uint8_t ENCODER_STEPS_PER_CLICK = 2;
static_assert(ENCODER_STEPS_PER_CLICK == 2 || ENCODER_STEPS_PER_CLICK == 4, "Енкодер: 2 або 4 кроки на клік");

// Кнопка енкодера
constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;     // стан має протриматись 30 мс

// Замок
constexpr int SERVO_LOCKED_DEG   = 0;
constexpr int SERVO_UNLOCKED_DEG = 90;

// Діагностика: рядок [debug] при кожній зміні рівня на CLK, DT або SW (false = вимкнено)
constexpr bool DEBUG_PIN_LOG = true;
