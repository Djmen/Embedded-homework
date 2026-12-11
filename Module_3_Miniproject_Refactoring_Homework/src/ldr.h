// Фоторезистор на АЦП: напруга подільника в мілівольтах
#ifndef LDR_H
#define LDR_H

#include <esp_err.h>

esp_err_t ldr_init(void);

// Одне вимірювання, мВ. Якщо калібрування АЦП недоступне, напруга рахується наближено.
esp_err_t ldr_read_mv(int *out_mv);

#endif
