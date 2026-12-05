// Неблокуючий плеєр мелодій на фіксованому тіку
#ifndef PLAYER_H
#define PLAYER_H

#include <stdbool.h>
#include <stdint.h>

#define PLAYER_TICK_MS    50u   // player_tick() викликається раз на 50 мс
#define PLAYER_GAP_TICKS  1u    // останній тік кожної ноти без звуку, щоб однакові ноти не зливалися

typedef struct {
    uint16_t freq_hz;   // частота ноти в Гц, 0 = пауза
    uint8_t  ticks;     // тривалість у тіках по PLAYER_TICK_MS, не менше 2
} Note;

// Почати мелодію спочатку. octave_shift: 0 як записано, 1 на октаву вище (частота × 2) …
void player_start(const Note *melody, uint16_t length, uint8_t octave_shift);
void player_stop(void);
void player_tick(void);
bool player_is_playing(void);

#endif
