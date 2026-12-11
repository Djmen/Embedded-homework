// Усі налаштування мініпроєкту в одному місці
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

// ---- Фоторезистор: подільник 3V3 — LDR — GPIO9 — 10 кОм — GND ----
#define LDR_ADC_UNIT            ADC_UNIT_1
#define LDR_ADC_CHANNEL         ADC_CHANNEL_8       // GPIO9 на ESP32-S3
#define LDR_ADC_ATTEN           ADC_ATTEN_DB_12     // вхід до ~3,1 В
#define LDR_ADC_BITWIDTH        ADC_BITWIDTH_12
#define LDR_FULL_SCALE_MV       3100                // для наближеного перерахунку, якщо калібрування недоступне

// Робочий діапазон освітлення (калібрування під конкретний фоторезистор)
#define LIGHT_MIN_MV            50                  // темно
#define LIGHT_MAX_MV            3000                // яскраво

// ---- Сервопривод SG90 ----
#define SERVO_GPIO              14
#define SERVO_LEDC_TIMER        LEDC_TIMER_0
#define SERVO_LEDC_CHANNEL      LEDC_CHANNEL_0
#define SERVO_FREQ_HZ           50                  // період 20 мс
#define SERVO_RESOLUTION        LEDC_TIMER_14_BIT   // 16384 кроки на період, ~1,2 мкс на крок

// Імпульс для крайніх положень валу (калібрування під конкретний сервопривод)
#define SERVO_PULSE_MIN_US      500                 // 0°
#define SERVO_PULSE_MAX_US      2500                // 180°
#define SERVO_TRAVEL_DEG        180

// Робочий діапазон кута: вал не впирається в упори
#define SERVO_MIN_DEG           10
#define SERVO_MAX_DEG           170

// Менші зміни кута ігноруються, щоб шум АЦП не смикав вал
#define SERVO_DEADBAND_DEG      2

// ---- Цикл ----
#define SAMPLE_PERIOD_MS        20                  // збігається з періодом ШІМ сервоприводу
#define SMA_WINDOW              10                  // ковзна середня за 10 × 20 мс = 200 мс
#define LOG_PERIOD_MS           500

#endif
