// ДЗ 6.1: RTOS introduction. Три світлодіоди блимають незалежно, кожен у своїй задачі FreeRTOS (ESP32-S3)
//
// Те саме завдання, що в ДЗ 2.3 (LED1 200 мс, LED2 500 мс, LED3 1000 мс), але без суперлупа:
// кожен світлодіод має власну задачу, а за час відповідає планувальник FreeRTOS.
//   - xTaskCreatePinnedToCore() створює задачу на конкретному ядрі ESP32-S3:
//     LED1 і LED2 на ядрі 1, LED3 на ядрі 0
//   - xTaskCreate() створює задачу статистики, ядро для неї обирає планувальник
//   - vTaskDelayUntil() присипляє задачу рівно до наступного моменту перемикання.
//     Поки задача спить, вона не займає процесор і нічого не перевіряє в циклі
// delay(), while для очікування і millis() не використовуються.

#include <Arduino.h>

const uint32_t STATS_PERIOD_MS = 1000;   // статистика в консоль раз на секунду

struct Led {
  const char *name;
  uint8_t     pin;
  uint32_t    periodMs;
  BaseType_t  core;
  // Заповнює задача світлодіода, читає задача статистики
  TaskHandle_t      task;
  volatile uint32_t toggles;          // скільки разів перемкнувся від старту
  volatile uint32_t lastIntervalUs;   // реальний інтервал між двома останніми перемиканнями
  volatile uint32_t maxErrorUs;       // найбільше відхилення інтервалу від periodMs
  volatile int      runningCore;      // на якому ядрі справді виконується задача
};

//        ім'я    пін  період, мс  ядро  (решта полів заповнюється під час роботи)
Led leds[] = {
  {"LED1", 15,  200, 1, nullptr, 0, 0, 0, -1},
  {"LED2", 16,  500, 1, nullptr, 0, 0, 0, -1},
  {"LED3", 17, 1000, 0, nullptr, 0, 0, 0, -1},
};
const size_t LED_COUNT = sizeof(leds) / sizeof(leds[0]);

// Одна функція на всі три задачі: параметр каже, яким світлодіодом керувати
static void blinkTask(void *param)
{
  Led *led = static_cast<Led *>(param);
  pinMode(led->pin, OUTPUT);
  led->runningCore = xPortGetCoreID();

  bool       on          = false;
  int64_t    lastToggle  = esp_timer_get_time();   // мкс від старту, лише для статистики
  TickType_t lastWake    = xTaskGetTickCount();

  for (;;) {
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(led->periodMs));   // спати до наступного перемикання

    on = !on;
    digitalWrite(led->pin, on);

    int64_t  now      = esp_timer_get_time();
    uint32_t interval = (uint32_t)(now - lastToggle);
    lastToggle = now;
    uint32_t expected = led->periodMs * 1000u;
    uint32_t error    = interval > expected ? interval - expected : expected - interval;
    if (led->toggles > 0 && error > led->maxErrorUs) {   // перший інтервал включає час старту, його не рахуємо
      led->maxErrorUs = error;
    }
    led->lastIntervalUs = interval;
    led->toggles++;
  }
}

// Раз на секунду: скільки разів перемкнувся кожен світлодіод і наскільки точно
static void statsTask(void *)
{
  uint32_t   prevToggles[LED_COUNT] = {0};
  uint32_t   seconds  = 0;
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(STATS_PERIOD_MS));
    seconds++;

    Serial.printf("--- %lu с, статистика виконується на ядрі %d ---\n", (unsigned long)seconds, xPortGetCoreID());
    for (size_t i = 0; i < LED_COUNT; i++) {
      Led &led = leds[i];
      uint32_t toggles = led.toggles;
      Serial.printf("%s  GPIO%-2u  ядро %d  період %4lu мс: перемикань за 1 с %lu, останній інтервал %8.3f мс, "
                    "макс. відхилення %6.3f мс, вільний стек %u Б\n",
                    led.name, led.pin, led.runningCore, (unsigned long)led.periodMs,
                    (unsigned long)(toggles - prevToggles[i]),
                    led.lastIntervalUs / 1000.0, led.maxErrorUs / 1000.0,
                    (unsigned)uxTaskGetStackHighWaterMark(led.task));
      prevToggles[i] = toggles;
    }
  }
}

void setup()
{
  Serial.begin(115200);

  for (size_t i = 0; i < LED_COUNT; i++) {
    xTaskCreatePinnedToCore(blinkTask,     // функція задачі
                            leds[i].name,  // ім'я (видно в налагоджувачі)
                            2048,          // стек, байт
                            &leds[i],      // параметр: який світлодіод
                            2,             // пріоритет
                            &leds[i].task, // дескриптор задачі
                            leds[i].core); // ядро 0 або 1
  }

  xTaskCreate(statsTask, "stats", 4096, nullptr, 1, nullptr);
}

void loop()
{
  vTaskDelete(nullptr);   // суперлуп більше не потрібен: задача loop() видаляє сама себе
}
