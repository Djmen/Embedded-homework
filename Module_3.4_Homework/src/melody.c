// Jingle Bells, приспів (16 тактів, розмір 4/4, до мажор)
//
// Тривалості в тіках плеєра по 50 мс. Темп 150 ударів за хвилину: чверть = 8 тіків = 400 мс.
// Один такт = 32 тіки = 1,6 с, уся мелодія = 16 тактів = 25,6 с.

#include "melody.h"

#define T8    4u    // восьма           200 мс
#define T4    8u    // чверть           400 мс
#define T4D  12u    // чверть з крапкою 600 мс
#define T2   16u    // половинна        800 мс
#define T1   32u    // ціла            1600 мс

const Note JINGLE_BELLS[] = {
    // E E E | E E E | E G C D | E
    // Jin-gle bells, jin-gle bells, jin-gle all the way!
    {NOTE_E5, T4}, {NOTE_E5, T4}, {NOTE_E5, T2},
    {NOTE_E5, T4}, {NOTE_E5, T4}, {NOTE_E5, T2},
    {NOTE_E5, T4}, {NOTE_G5, T4}, {NOTE_C5, T4D}, {NOTE_D5, T8},
    {NOTE_E5, T1},

    // F F F F | F E E E E | E D D E | D G
    // Oh, what fun it is to ride in a one-horse o-pen sleigh, hey!
    {NOTE_F5, T4}, {NOTE_F5, T4}, {NOTE_F5, T4D}, {NOTE_F5, T8},
    {NOTE_F5, T4}, {NOTE_E5, T4}, {NOTE_E5, T4}, {NOTE_E5, T8}, {NOTE_E5, T8},
    {NOTE_E5, T4}, {NOTE_D5, T4}, {NOTE_D5, T4}, {NOTE_E5, T4},
    {NOTE_D5, T2}, {NOTE_G5, T2},

    // E E E | E E E | E G C D | E
    {NOTE_E5, T4}, {NOTE_E5, T4}, {NOTE_E5, T2},
    {NOTE_E5, T4}, {NOTE_E5, T4}, {NOTE_E5, T2},
    {NOTE_E5, T4}, {NOTE_G5, T4}, {NOTE_C5, T4D}, {NOTE_D5, T8},
    {NOTE_E5, T1},

    // F F F F | F E E E E | G G F D | C
    {NOTE_F5, T4}, {NOTE_F5, T4}, {NOTE_F5, T4D}, {NOTE_F5, T8},
    {NOTE_F5, T4}, {NOTE_E5, T4}, {NOTE_E5, T4}, {NOTE_E5, T8}, {NOTE_E5, T8},
    {NOTE_G5, T4}, {NOTE_G5, T4}, {NOTE_F5, T4}, {NOTE_D5, T4},
    {NOTE_C5, T1},
};

const uint16_t JINGLE_BELLS_LENGTH = sizeof(JINGLE_BELLS) / sizeof(JINGLE_BELLS[0]);
