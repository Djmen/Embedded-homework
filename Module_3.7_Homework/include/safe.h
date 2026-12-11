#pragma once

#include <Print.h>
#include <stdint.h>

#include "config.h"

// Логіка сейфа: введення коду енкодером, спроби, відкриття і блокування.
// Усе, що відбувається, виводиться в консоль.
class Safe {
public:
  explicit Safe(Print &console);

  void onClick(int8_t direction);   // один клік енкодера: +1 або -1
  void onButton();                  // натискання кнопки енкодера
  void update(uint32_t nowMs);      // миготіння світлодіода після блокування
  void printStatus();               // правила і поточний стан (коли відкрили консоль)
  void reprintLine();               // ще раз рядок поточної спроби (після стороннього виводу)

private:
  enum class State : uint8_t {
    Entering,   // набір коду
    Open,       // код прийнято, замок відкритий
    Blocked,    // спроби вичерпано, лише перезавантаження
  };

  void startAttempt();
  void printCodeLine();
  void incrementDigit();
  void confirmDigit();
  void checkCode();
  void failAttempt();
  void open();
  void close();
  void block();

  Print   &console_;
  State    state_ = State::Entering;
  char     code_[CODE_LENGTH + 1] = {};
  uint8_t  length_    = 0;   // підтверджених цифр
  uint8_t  digit_     = 0;   // цифра, що набирається
  int8_t   direction_ = 0;   // напрямок обертання; 0 до першого кліку в спробі
  uint8_t  failed_    = 0;   // невдалих спроб
  uint32_t blinkAt_   = 0;
  bool     ledOn_     = false;
};
