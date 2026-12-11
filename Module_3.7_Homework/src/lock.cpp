#include "lock.h"

#include <Arduino.h>
#include <Servo.h>

#include "config.h"

namespace {

Servo    servo;
uint32_t ledPin;

}  // namespace

void lockBegin(uint32_t servoPin, uint32_t led)
{
  ledPin = led;
  pinMode(ledPin, OUTPUT);
  lockLed(false);
  servo.attach(servoPin);
  servo.write(SERVO_LOCKED_DEG);
}

void lockOpen()
{
  servo.write(SERVO_UNLOCKED_DEG);
  lockLed(true);
}

void lockClose()
{
  servo.write(SERVO_LOCKED_DEG);
  lockLed(false);
}

void lockLed(bool on)
{
  digitalWrite(ledPin, on ? LOW : HIGH);   // PC13 світить при LOW
}
