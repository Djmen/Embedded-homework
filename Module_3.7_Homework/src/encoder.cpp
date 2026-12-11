#include "encoder.h"

#include <Arduino.h>

#include "config.h"

namespace {

// Стан енкодера = (CLK << 1) | DT. Повний цикл в один бік: 11 → 01 → 00 → 10 → 11.

// Крок для переходу [попередній стан][новий стан]: +1 в один бік, -1 в інший,
// 0 якщо стан не змінився або змінились обидві лінії одразу (такого переходу не буває)
constexpr int8_t STEP[4][4] = {
  //  00  01  10  11
  {   0, -1, +1,  0 },  // з 00
  {  +1,  0,  0, -1 },  // з 01
  {  -1,  0,  0, +1 },  // з 10
  {   0, +1, -1,  0 },  // з 11
};

// Клік зараховується у фіксованому положенні, якщо пройдено щонайменше половину кроків кліку.
// Брязкіт контакту — це перемикання туди-назад, кроки взаємно знищуються і дають 0.
constexpr int8_t MIN_STEPS_PER_CLICK = ENCODER_STEPS_PER_CLICK / 2;

bool isRestState(uint8_t s)
{
  return s == 0b11 || (ENCODER_STEPS_PER_CLICK == 2 && s == 0b00);
}

constexpr uint8_t QUEUE_SIZE = 16;

uint32_t clkPin;
uint32_t dtPin;

volatile uint8_t  state = 0b11;
volatile int8_t   steps;
volatile uint32_t edges;

// Черга кліків: пише переривання, читає головний цикл
volatile int8_t  queue[QUEUE_SIZE];
volatile uint8_t head;
volatile uint8_t tail;

uint8_t readState()
{
  return (uint8_t)((digitalRead(clkPin) << 1) | digitalRead(dtPin));
}

void pushClick(int8_t click)
{
  uint8_t next = (uint8_t)((head + 1) % QUEUE_SIZE);
  if (next != tail) {           // черга повна: клік губиться
    queue[head] = click;
    head = next;
  }
}

void onPinChange()
{
  edges++;
  uint8_t now = readState();
  steps += STEP[state][now];
  state = now;

  if (!isRestState(now)) {
    return;
  }
  if (steps >= MIN_STEPS_PER_CLICK) {
    pushClick(+1);
  } else if (steps <= -MIN_STEPS_PER_CLICK) {
    pushClick(-1);
  }
  steps = 0;
}

}  // namespace

void encoderBegin(uint32_t clk, uint32_t dt)
{
  clkPin = clk;
  dtPin  = dt;
  pinMode(clkPin, INPUT_PULLUP);
  pinMode(dtPin, INPUT_PULLUP);
  state = readState();
  attachInterrupt(digitalPinToInterrupt(clkPin), onPinChange, CHANGE);
  attachInterrupt(digitalPinToInterrupt(dtPin), onPinChange, CHANGE);
}

uint32_t encoderEdgeCount()
{
  return edges;
}

int8_t encoderRead()
{
  if (tail == head) {
    return 0;
  }
  int8_t click = queue[tail];
  tail = (uint8_t)((tail + 1) % QUEUE_SIZE);
  return click;
}
