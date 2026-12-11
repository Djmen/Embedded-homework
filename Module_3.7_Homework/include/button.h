#pragma once

#include <stdint.h>

// Кнопка до GND з внутрішньою підтяжкою і відсіканням брязкоту
class Button {
public:
  Button(uint32_t pin, uint32_t debounceMs);

  void begin();
  bool pressed();     // true рівно один раз на кожне натискання

private:
  uint32_t pin_;
  uint32_t debounceMs_;
  bool     stablePressed_ = false;
  bool     lastPressed_   = false;
  uint32_t changedAt_     = 0;
};
