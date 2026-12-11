// Обрізання і лінійне перенесення значень з одного діапазону в інший
#ifndef MAPPING_H
#define MAPPING_H

#include <stdint.h>

static inline int clamp_int(int value, int min, int max)
{
    if (value < min) {
        return min;
    }
    if (value > max) {
        return max;
    }
    return value;
}

// Ділення з округленням до найближчого цілого (divisor > 0)
static inline int32_t div_round(int32_t dividend, int32_t divisor)
{
    return dividend >= 0 ? (dividend + divisor / 2) / divisor
                         : (dividend - divisor / 2) / divisor;
}

// Переносить value з [in_min, in_max] у [out_min, out_max], значення поза входом обрізаються.
// Потрібно in_min < in_max; вихідний діапазон може бути і спадним (out_min > out_max).
static inline int map_range(int value, int in_min, int in_max, int out_min, int out_max)
{
    if (in_max <= in_min) {
        return out_min;
    }
    value = clamp_int(value, in_min, in_max);
    int32_t scaled = (int32_t)(value - in_min) * (out_max - out_min);
    return out_min + (int)div_round(scaled, in_max - in_min);
}

#endif
