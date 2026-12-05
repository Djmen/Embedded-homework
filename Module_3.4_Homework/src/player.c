// Неблокуючий плеєр: жодних затримок і циклів очікування.
//
// player_tick() викликається раз на PLAYER_TICK_MS (50 мс). За один виклик плеєр
// лише зменшує лічильник тіків і, коли треба, змінює два регістри таймера
// (buzzer_tone або buzzer_off). Виклик триває мікросекунди, після чого
// головний цикл вільний для інших задач.
//
// Нота тривалістю 8 тіків (чверть, 400 мс):
//   тік:   0  1  2  3  4  5  6  7 | 0 …
//   звук:  ■  ■  ■  ■  ■  ■  ■  · | наступна нота
// Останній тік без звуку (PLAYER_GAP_TICKS), щоб три E підряд звучали як три удари.

#include <stddef.h>
#include "player.h"
#include "buzzer.h"

static const Note *s_melody;
static uint16_t    s_length;
static uint16_t    s_index;         // наступна нота
static uint8_t     s_ticks_left;    // скільки тіків лишилось поточній ноті
static uint8_t     s_octave_shift;
static bool        s_playing;

void player_start(const Note *melody, uint16_t length, uint8_t octave_shift)
{
    s_melody       = melody;
    s_length       = length;
    s_index        = 0;
    s_ticks_left   = 0;             // перша нота почнеться на найближчому тіку
    s_octave_shift = octave_shift;
    s_playing      = (melody != NULL && length > 0u);
}

void player_stop(void)
{
    s_playing    = false;
    s_ticks_left = 0;
    buzzer_off();
}

bool player_is_playing(void)
{
    return s_playing;
}

void player_tick(void)
{
    if (!s_playing) {
        return;
    }

    if (s_ticks_left == 0u) {
        if (s_index >= s_length) {   // мелодія закінчилась
            player_stop();
            return;
        }
        const Note *note = &s_melody[s_index++];
        s_ticks_left = note->ticks;
        if (note->freq_hz != 0u) {
            buzzer_tone((uint32_t)note->freq_hz << s_octave_shift);
        } else {
            buzzer_off();
        }
    }

    if (s_ticks_left == PLAYER_GAP_TICKS) {
        buzzer_off();                // коротка тиша в кінці ноти
    }
    s_ticks_left--;
}
