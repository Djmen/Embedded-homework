// Проста ковзна середня (Simple Moving Average) на кільцевому буфері
#ifndef SMA_H
#define SMA_H

#include <stdint.h>

typedef struct {
    int      *buffer;   // останні size значень
    uint16_t  size;     // розмір вікна
    uint16_t  count;    // скільки значень уже є (до заповнення вікна менше за size)
    uint16_t  index;    // куди писати наступне значення
    int32_t   sum;      // сума значень у вікні
} sma_t;

void sma_init(sma_t *sma, int *buffer, uint16_t size);

// Додає нове значення і повертає середнє за вікно
int sma_update(sma_t *sma, int sample);

#endif
