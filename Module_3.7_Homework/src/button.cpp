#include "button.h"

#include <Arduino.h>

Button::Button(uint32_t pin, uint32_t debounceMs) : pin_(pin), debounceMs_(debounceMs) {}

void Button::begin()
{
  pinMode(pin_, INPUT_PULLUP);
}

bool Button::pressed()
{
  bool     isPressed = digitalRead(pin_) == LOW;
  uint32_t now       = millis();

  if (isPressed != lastPressed_) {
    lastPressed_ = isPressed;
    changedAt_   = now;
  }
  if (isPressed != stablePressed_ && now - changedAt_ >= debounceMs_) {
    stablePressed_ = isPressed;
    return stablePressed_;
  }
  return false;
}
