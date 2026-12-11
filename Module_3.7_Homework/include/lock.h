#pragma once

#include <stdint.h>

// Замок сейфа: сервопривод повертає засувку, світлодіод PC13 показує доступ (замість реле)

void lockBegin(uint32_t servoPin, uint32_t ledPin);

void lockOpen();
void lockClose();
void lockLed(bool on);
