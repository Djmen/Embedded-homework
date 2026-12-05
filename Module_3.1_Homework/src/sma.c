// Проста ковзна середня: середнє арифметичне останніх N значень.
//
//   SMA = (x[n] + x[n-1] + … + x[n-N+1]) / N
//
// Сума не перераховується щоразу заново: нове значення додається,
// а найстаріше, яке випадає з вікна, віднімається. Тому кожен крок
// займає однаковий час незалежно від розміру вікна.

#include "sma.h"

void sma_init(sma_t *sma, int *buffer, uint16_t size)
{
    sma->buffer = buffer;
    sma->size   = size;
    sma->count  = 0;
    sma->index  = 0;
    sma->sum    = 0;
}

int sma_update(sma_t *sma, int sample)
{
    if (sma->count == sma->size) {
        sma->sum -= sma->buffer[sma->index];   // найстаріше значення випадає з вікна
    } else {
        sma->count++;                          // вікно ще заповнюється
    }

    sma->buffer[sma->index] = sample;
    sma->sum += sample;
    sma->index = (uint16_t)((sma->index + 1u) % sma->size);

    return (int)((sma->sum + sma->count / 2) / sma->count);   // з округленням
}
