// Мелодія для плеєра: Jingle Bells (приспів)
#ifndef MELODY_H
#define MELODY_H

#include <stdint.h>
#include "player.h"

// Частоти нот 5-ї октави, Гц (рівномірна темперація, A4 = 440 Гц)
#define NOTE_C5  523u
#define NOTE_D5  587u
#define NOTE_E5  659u
#define NOTE_F5  698u
#define NOTE_G5  784u
#define REST       0u

extern const Note     JINGLE_BELLS[];
extern const uint16_t JINGLE_BELLS_LENGTH;

#endif
