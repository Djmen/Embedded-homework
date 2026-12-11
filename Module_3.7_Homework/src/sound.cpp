#include "sound.h"

#include <Arduino.h>

namespace {

struct Note {
  uint16_t hz;
  uint16_t ms;
};

constexpr uint16_t NOTE_GAP_MS = 30;

constexpr Note SUCCESS_MELODY[] = {
  { 880, 120 }, { 1109, 120 }, { 1319, 120 }, { 1760, 300 },
};

constexpr Note ALARM_MELODY[] = {
  { 1000, 220 }, { 600, 220 }, { 1000, 220 }, { 600, 220 }, { 1000, 220 },
  { 600, 220 },  { 1000, 220 }, { 600, 220 }, { 1000, 220 }, { 600, 220 },
};

uint32_t buzzerPin;

void playNote(const Note &note)
{
  tone((uint8_t)buzzerPin, note.hz, note.ms);
}

template <size_t N>
void playMelody(const Note (&melody)[N])
{
  for (const Note &note : melody) {
    playNote(note);
    delay(note.ms + NOTE_GAP_MS);
  }
}

}  // namespace

void soundBegin(uint32_t pin)
{
  buzzerPin = pin;
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);
}

void soundClick()
{
  playNote({ 2000, 20 });
}

void soundError()
{
  playNote({ 440, 300 });
}

void soundSuccess()
{
  playMelody(SUCCESS_MELODY);
}

void soundAlarm()
{
  playMelody(ALARM_MELODY);
}
