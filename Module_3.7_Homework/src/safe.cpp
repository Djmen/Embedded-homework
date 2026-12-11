#include "safe.h"

#include <string.h>

#include "lock.h"
#include "sound.h"

namespace {

constexpr uint32_t ALARM_BLINK_MS = 150;

}  // namespace

Safe::Safe(Print &console) : console_(console) {}

void Safe::printStatus()
{
  console_.println();
  console_.println("=== Сейф ===");
  console_.print("Цифр у коді: ");
  console_.print(CODE_LENGTH);
  console_.print(", спроб: ");
  console_.println(MAX_ATTEMPTS);
  console_.println("Обертання енкодера змінює цифру 0..9, зміна напрямку підтверджує її.");
  console_.println("Кнопка енкодера скидає набір, це теж спроба.");

  switch (state_) {
    case State::Entering:
      printCodeLine();
      break;
    case State::Open:
      console_.println("Сейф відкрито. Натисніть кнопку енкодера, щоб закрити.");
      break;
    case State::Blocked:
      console_.println("Сейф заблоковано. Перезавантажте плату кнопкою NRST.");
      break;
  }
}

void Safe::reprintLine()
{
  if (state_ == State::Entering) {
    printCodeLine();
  }
}

void Safe::onClick(int8_t direction)
{
  if (state_ != State::Entering || direction == 0) {
    return;
  }
  if (direction_ != 0 && direction != direction_) {
    direction_ = direction;
    confirmDigit();           // перший клік у протилежний бік підтверджує цифру
  } else {
    direction_ = direction;
    incrementDigit();
  }
}

void Safe::onButton()
{
  switch (state_) {
    case State::Entering:
      console_.println();
      console_.print("Скидання кнопкою");
      failAttempt();
      break;
    case State::Open:
      close();
      break;
    case State::Blocked:
      break;
  }
}

void Safe::update(uint32_t nowMs)
{
  if (state_ == State::Blocked && nowMs - blinkAt_ >= ALARM_BLINK_MS) {
    blinkAt_ = nowMs;
    ledOn_   = !ledOn_;
    lockLed(ledOn_);
  }
}

void Safe::startAttempt()
{
  length_    = 0;
  digit_     = 0;
  direction_ = 0;
  code_[0]   = '\0';
  console_.println();
  printCodeLine();
}

// "Спроба 1/3. Код: 2 5 8" — підтверджені цифри через пробіл, остання набирається
void Safe::printCodeLine()
{
  console_.print("Спроба ");
  console_.print(failed_ + 1);
  console_.print('/');
  console_.print(MAX_ATTEMPTS);
  console_.print(". Код: ");
  for (uint8_t i = 0; i < length_; i++) {
    console_.print(code_[i]);
    console_.print(' ');
  }
  console_.print(digit_);
}

void Safe::incrementDigit()
{
  digit_ = (uint8_t)((digit_ + 1) % 10);   // після 9 знову 0
  console_.print('\b');                    // стерти попередню цифру в консолі
  console_.print(digit_);
}

void Safe::confirmDigit()
{
  code_[length_++] = (char)('0' + digit_);
  code_[length_]   = '\0';
  digit_ = 0;

  if (length_ < CODE_LENGTH) {
    soundClick();
    console_.print(' ');
    console_.print(digit_);
    return;
  }
  console_.println();
  checkCode();
}

void Safe::checkCode()
{
  if (strcmp(code_, SECRET_CODE) == 0) {
    open();
    return;
  }
  console_.print("Невірний код ");
  console_.print(code_);
  failAttempt();
}

// Причину спроби (невірний код або скидання) вже виведено, тут лише лічильник
void Safe::failAttempt()
{
  failed_++;
  console_.print(". Невдалих спроб: ");
  console_.print(failed_);
  console_.print('/');
  console_.println(MAX_ATTEMPTS);

  if (failed_ >= MAX_ATTEMPTS) {
    block();
    return;
  }
  soundError();
  startAttempt();
}

void Safe::open()
{
  state_ = State::Open;
  lockOpen();
  console_.println("Код прийнято. Сейф відкрито.");
  soundSuccess();
  console_.println("Натисніть кнопку енкодера, щоб закрити сейф.");
}

void Safe::close()
{
  lockClose();
  failed_ = 0;
  state_  = State::Entering;
  console_.println("Сейф закрито.");
  startAttempt();
}

void Safe::block()
{
  state_ = State::Blocked;
  console_.println("Спроби вичерпано. Сейф заблоковано до перезавантаження (кнопка NRST на платі).");
  soundAlarm();
}
