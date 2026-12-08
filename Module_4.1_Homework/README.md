# ДЗ 4.1: UART комунікація між мікроконтролерами (ESP32-S3 ↔ STM32 Black Pill)

Модуль 4, урок 1. UART: найпростіший спосіб обміну даними та налагодження пристрою.

## Задача

1. При натисканні кнопки на стороні ESP32 змінюється стан світлодіода на стороні STM32.
2. При натисканні кнопки на стороні STM32 змінюється стан світлодіода на стороні ESP32.

## Результат

Обидва напрямки перевірено на платах: кнопка кожної плати перемикає світлодіод на іншій, а друга плата відповідає новим станом.

### Зібрана схема

![ESP32-S3 і STM32 Black Pill на макетці: UART навхрест, спільна GND, по кнопці й світлодіоду з резистором на кожну плату](Photo/IMG_7259.jpg)

### Відео з плат

[![Натискання кнопок на макетці перемикають світлодіод на іншій платі](Video/IMG_7261-preview.gif)](Video/IMG_7261.MOV)

Повне відео: [Video/IMG_7261.MOV](Video/IMG_7261.MOV). Оригінал у форматі HEVC відкривається в Safari або QuickTime; GIF-прев'ю вище показується просто на GitHub.

### Консоль ESP32

![Monitor ESP32 під час натискань кнопки STM32](Photo/IMG_7260.jpg)

Той самий вивід текстом (кнопку STM32 натиснуто кілька разів поспіль):

```
ESP32 -> STM32: LED ON
STM32 -> ESP32: TOGGLE
  світлодіод ESP32 вимкнено
ESP32 -> STM32: LED OFF
STM32 -> ESP32: TOGGLE
  світлодіод ESP32 увімкнено
ESP32 -> STM32: LED ON
STM32 -> ESP32: TOGGLE
  світлодіод ESP32 вимкнено
ESP32 -> STM32: LED OFF
STM32 -> ESP32: TOGGLE
  світлодіод ESP32 увімкнено
ESP32 -> STM32: LED ON
STM32 -> ESP32: TOGGLE
  світлодіод ESP32 вимкнено
ESP32 -> STM32: LED OFF
STM32 -> ESP32: TOGGLE
  світлодіод ESP32 увімкнено
ESP32 -> STM32: LED ON
STM32 -> ESP32: TOGGLE
  світлодіод ESP32 вимкнено
ESP32 -> STM32: LED OFF
```

Кожне натискання дало рівно один `TOGGLE`, світлодіод ESP32 щоразу змінював стан, а відповідь `LED ON` / `LED OFF` поверталась на STM32.

## Структура

| Папка | Плата | Як зроблено |
|---|---|---|
| `ESP32/` | ESP32-S3 DevKitC | PlatformIO, Arduino, `Serial1` |
| `STM32/` | STM32F411CE Black Pill | STM32CubeMX + HAL, USART2 з перериванням |
| `schematics/` | | схема з'єднання |

## Схема

![Схема з'єднання](schematics/uart-esp32-stm32.png)

| ESP32-S3 | | STM32 Black Pill |
|---|---|---|
| GPIO10 (UART1 TX) | → | A3 (PA3, USART2 RX) |
| GPIO9 (UART1 RX) | ← | A2 (PA2, USART2 TX) |
| GND | ↔ | G |

- TX однієї плати завжди йде на RX іншої, навхрест.
- Спільна земля обов'язкова: без неї рівні 0 і 1 у двох плат не мають спільної точки відліку.
- Обидві плати працюють від 3,3 В, тож перетворювач рівнів не потрібен.
- Кожна плата живиться від свого USB. STM32 прошивається через ST-LINK (SWCLK → SCK, SWDIO → DIO, GND → GND).

Кнопки і світлодіоди зовнішні, на макетці:

| Сторона | Кнопка | Світлодіод |
|---|---|---|
| ESP32 | GPIO4 → кнопка → GND | GPIO15 → 220 Ом → світлодіод → GND |
| STM32 | B1 (PB1) → кнопка → GND | B0 (PB0) → 220 Ом → світлодіод → GND |

- Світлодіод: довга ніжка (анод) до резистора, коротка (катод) до GND. Світиться при HIGH на піні.
- Кнопка без зовнішнього резистора: пін підтягнутий до 3,3 В внутрішнім резистором (`INPUT_PULLUP` на ESP32, Pull-up у CubeMX на STM32). Відпущена кнопка = HIGH, натиснута = LOW.
- У кнопки з чотирма ніжками дві пари ніжок з'єднані всередині. Ніжки по діагоналі завжди належать різним парам, тож найпростіше поставити кнопку поперек канавки макетки і брати дві ніжки по діагоналі: вони замикаються тільки при натисканні.

## Протокол

Текстові рядки, кожен закінчується `\n`. Протокол однаковий в обидва боки:

| Рядок | Значення |
|---|---|
| `TOGGLE` | перемкни свій світлодіод; надсилає та плата, на якій натиснули кнопку |
| `LED ON` / `LED OFF` | відповідь: новий стан світлодіода |
| `STM32 READY` | STM32 запустився |

Параметри UART на обох платах: 115200 бод, 8 біт даних, без парності, 1 стоп-біт (8N1).

Текстовий протокол легко налагоджувати: усе, що ходить по лінії, видно в консолі ESP32 так само, як надіслано.

## ESP32 (`ESP32/src/main.cpp`)

- `Serial1.begin(115200, SERIAL_8N1, 9, 10)`: UART1 на GPIO9 (RX) і GPIO10 (TX). `Serial` лишається консоллю USB.
- Кнопка на GPIO4 (`INPUT_PULLUP`) з відсіканням брязкоту (30 мс): натискання надсилає `TOGGLE`.
- `pollUart()` без блокування збирає байти з `Serial1` у рядок до `\n`. На `TOGGLE` перемикає GPIO15 і відповідає `LED ON` / `LED OFF`.
- Усе надіслане й отримане видно в консолі.

Запуск: відкрити папку `ESP32` у PlatformIO, Upload, Monitor (115200).

## STM32: проєкт у STM32CubeMX покроково

### 1. Новий проєкт

1. STM32CubeMX → **File → New Project**.
2. Вкладка **MCU/MPU Selector**, у пошуку `STM32F411CEU6`, вибрати його і **Start Project**. Black Pill немає серед готових плат, тому обираємо сам мікроконтролер.

### 2. Системні налаштування

1. **Pinout & Configuration → System Core → SYS → Debug: Serial Wire**. Так піни SWD лишаються за ST-LINK.
2. Тактування можна не чіпати: внутрішній генератор 16 МГц достатній для UART 115200. За бажання: **RCC → HSE: Crystal/Ceramic Resonator**, потім у **Clock Configuration** Input frequency 25 МГц, PLL Source HSE, у полі HCLK ввести 96 і натиснути Enter.

### 3. Світлодіод і кнопка

1. На зображенні мікросхеми клацнути пін **PB0 → GPIO_Output**.
2. Клацнути пін **PB1 → GPIO_Input**.
3. **System Core → GPIO**:
   - **PB0**: GPIO output level **Low** (світлодіод світиться при HIGH, тож на старті вимкнений), Mode Output Push Pull, No pull-up and no pull-down, **User Label `LED`**.
   - **PB1**: GPIO Pull-up/Pull-down **Pull-up**, **User Label `KEY`**.

Пін PC13 (синій світлодіод на платі) і PA0 (кнопка KEY на платі) у цьому ДЗ не використовуються.

Мітки `LED` і `KEY` потрібні: CubeMX створить у `main.h` імена `LED_Pin`, `LED_GPIO_Port`, `KEY_Pin`, `KEY_GPIO_Port`, які використовує код нижче.

### 4. USART2

1. **Connectivity → USART2 → Mode: Asynchronous**. Піни мають стати **PA2 (USART2_TX)** і **PA3 (USART2_RX)**.
2. **Parameter Settings**: Baud Rate **115200**, Word Length **8 Bits**, Parity **None**, Stop Bits **1**.
3. **NVIC Settings**: поставити галочку **USART2 global interrupt**. Без неї `HAL_UART_Receive_IT` не працюватиме.

### 5. Project Manager

1. **Project Name**: `STM32`.
2. **Project Location**: папка `Module_4.1_Homework` цього репозиторію. CubeMX створить у ній `STM32/`.
3. **Toolchain / IDE**: та сама, що на уроці (STM32CubeIDE або CMake для VS Code).
4. **GENERATE CODE**.

### 6. Код у `Core/Src/main.c`

Вставити кожен фрагмент між відповідними коментарями `USER CODE BEGIN … / USER CODE END …`. Код у цих секціях CubeMX не стирає при повторній генерації.

**`/* USER CODE BEGIN Includes */`**

```c
#include <string.h>
```

**`/* USER CODE BEGIN PV */`**

```c
static uint8_t          rxByte;                    // один прийнятий байт: HAL кладе його сюди
static char             rxBuf[32];                 // рядок, що збирається в перериванні
static uint8_t          rxLen;
static char             rxLine[32];                // готовий рядок для головного циклу
static volatile uint8_t rxLineReady;               // 1: у rxLine новий рядок
static uint8_t          ledOn;                     // стан світлодіода LED (PB0)
static GPIO_PinState    keyStable = GPIO_PIN_SET;  // кнопка KEY (PB1): відпущена = HIGH
static GPIO_PinState    keyLast   = GPIO_PIN_SET;
static uint32_t         keyChangedMs;
```

**`/* USER CODE BEGIN 0 */`**

```c
static void ledSet(uint8_t on)
{
  ledOn = on;
  HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);   // PB0: HIGH = світиться
}

static void uartSend(const char *text)
{
  HAL_UART_Transmit(&huart2, (uint8_t *)text, (uint16_t)strlen(text), 100);
}

// Один рядок від ESP32
static void handleLine(const char *text)
{
  if (strcmp(text, "TOGGLE") == 0) {   // натиснули кнопку на ESP32
    ledSet(!ledOn);
    uartSend(ledOn ? "LED ON\n" : "LED OFF\n");
  }
  // "LED ON" / "LED OFF": відповідь ESP32 на наш TOGGLE, нічого робити не треба
}

// Кнопка KEY (PB1) з відсіканням брязкоту: 1 рівно один раз на кожне натискання
static uint8_t keyPressed(void)
{
  GPIO_PinState now = HAL_GPIO_ReadPin(KEY_GPIO_Port, KEY_Pin);
  if (now != keyLast) {
    keyLast = now;
    keyChangedMs = HAL_GetTick();
  }
  if (now != keyStable && HAL_GetTick() - keyChangedMs >= 30) {
    keyStable = now;
    return keyStable == GPIO_PIN_RESET;
  }
  return 0;
}
```

**`/* USER CODE BEGIN 2 */`** (перед `while (1)`)

```c
  ledSet(0);
  HAL_UART_Receive_IT(&huart2, &rxByte, 1);   // чекати перший байт у перериванні
  uartSend("STM32 READY\n");
```

**`/* USER CODE BEGIN 3 */`** (усередині `while (1)`)

```c
    if (keyPressed()) {
      uartSend("TOGGLE\n");   // натиснули KEY: попросити ESP32 перемкнути світлодіод
    }
    if (rxLineReady) {
      handleLine(rxLine);
      rxLineReady = 0;
    }
```

**`/* USER CODE BEGIN 4 */`**

```c
// Переривання: прийнято один байт. Збираємо рядок до '\n' і знову чекаємо наступний байт
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance != USART2) {
    return;
  }
  if (rxByte == '\n') {
    rxBuf[rxLen] = '\0';
    if (!rxLineReady && rxLen > 0) {
      memcpy(rxLine, rxBuf, rxLen + 1u);
      rxLineReady = 1;
    }
    rxLen = 0;
  } else if (rxByte != '\r' && rxLen < sizeof(rxBuf) - 1u) {
    rxBuf[rxLen++] = (char)rxByte;
  }
  HAL_UART_Receive_IT(&huart2, &rxByte, 1);
}

// Помилка UART (наприклад, ESP32 перезавантажився посеред байта): почати прийом заново
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART2) {
    HAL_UART_Receive_IT(&huart2, &rxByte, 1);
  }
}
```

Як це працює:

- `HAL_UART_Receive_IT(&huart2, &rxByte, 1)` запускає прийом одного байта в перериванні. Коли байт прийшов, HAL викликає `HAL_UART_RxCpltCallback`: байт додається до рядка, і прийом запускається знову.
- На `\n` готовий рядок передається в головний цикл через прапорець `rxLineReady`. Обробка і відповідь (`HAL_UART_Transmit`) відбуваються в головному циклі, а не в перериванні.
- Кнопка KEY (PB1) опитується в головному циклі з відсіканням брязкоту через `HAL_GetTick()` (30 мс). Натискання надсилає `TOGGLE`.
- Якщо UART зафіксував помилку (наприклад, ESP32 перезавантажився посеред байта), `HAL_UART_ErrorCallback` запускає прийом заново.

### 7. Збірка і прошивка

1. Workspace STM32CubeIDE має бути окремою папкою поза проєктом (наприклад `~/STM32CubeIDE/workspace`). Проєкт додається через **File → Import… → General → Existing Projects into Workspace**, root directory `Module_4.1_Homework/STM32`, без галочки **Copy projects into workspace**.
2. Збірка: **Project → Build Project** (Cmd+B). У Console має бути `Build Finished. 0 errors, 0 warnings.`
3. Прошивка: зелена кнопка **Run**.

На macOS CubeIDE може відповісти «ST-Link Server is required to launch the debug session». Тоді найпростіше прошивати через OpenOCD, який уже є в CubeIDE: **Run → Run Configurations… → STM32 C/C++ Application → STM32 Debug → Debugger → Debug probe: ST-LINK (OpenOCD) → Apply → Run**. Пропозицію оновити прошивку ST-LINK для клона краще відхилити: OpenOCD працює і без неї.

## Як перевірити

1. Прошити обидві плати, з'єднати їх за схемою, відкрити Monitor ESP32.
2. Після старту STM32 у консолі ESP32 з'являється `STM32 -> ESP32: STM32 READY`.
3. Натиснути кнопку ESP32 (GPIO4): світлодіод STM32 на PB0 перемикається, у консолі `ESP32 -> STM32: TOGGLE` і відповідь `LED ON` / `LED OFF`.
4. Натиснути кнопку STM32 (PB1): світлодіод ESP32 на GPIO15 перемикається, у консолі `STM32 -> ESP32: TOGGLE`.

## Перевірка

- Код STM32 вставлено в каркас `main.c`, як його генерує CubeMX, і скомпільовано для Cortex-M4 з офіційними заголовками STM32F4 HAL від ST: без попереджень.
- Обидві сторони запущено разом на комп'ютері: скетч ESP32 і код STM32 з'єднані віртуальним UART, кнопки натискаються з брязкотом контактів. Вивід імітації, не знятий з плат:

```
[    0 мс] ESP32 консоль | ДЗ 4.1: ESP32 готовий. Кнопка GPIO4 -> світлодіод STM32, кнопка PB1 на STM32 -> світлодіод GPIO15
[    0 мс] ESP32 консоль | STM32 -> ESP32: STM32 READY
[    0 мс] ESP32 консоль |   STM32 запустився
[  336 мс] ESP32 консоль | Натиснуто кнопку на ESP32
[  336 мс] ESP32 консоль | ESP32 -> STM32: TOGGLE
[  336 мс] ESP32 консоль | STM32 -> ESP32: LED ON
[  336 мс] ESP32 консоль |   світлодіод STM32 увімкнено
[  336 мс] STM32 PB0 = HIGH -> світлодіод STM32 СВІТИТЬ
[ 1036 мс] ESP32 консоль | STM32 -> ESP32: TOGGLE
[ 1036 мс] ESP32 консоль |   світлодіод ESP32 увімкнено
[ 1036 мс] ESP32 консоль | ESP32 -> STM32: LED ON
[ 1036 мс] ESP32 GPIO15 = HIGH -> світлодіод ESP32 СВІТИТЬ
[ 1736 мс] ESP32 консоль | Натиснуто кнопку на ESP32
[ 1736 мс] ESP32 консоль | ESP32 -> STM32: TOGGLE
[ 1736 мс] ESP32 консоль | STM32 -> ESP32: LED OFF
[ 1736 мс] ESP32 консоль |   світлодіод STM32 вимкнено
[ 1736 мс] STM32 PB0 = LOW -> світлодіод STM32 вимкнено
[ 2436 мс] ESP32 консоль | STM32 -> ESP32: TOGGLE
[ 2436 мс] ESP32 консоль |   світлодіод ESP32 вимкнено
[ 2436 мс] ESP32 консоль | ESP32 -> STM32: LED OFF
[ 2436 мс] ESP32 GPIO15 = LOW -> світлодіод ESP32 вимкнено
[ 3136 мс] ESP32 консоль | STM32 -> ESP32: TOGGLE
[ 3136 мс] ESP32 консоль |   світлодіод ESP32 увімкнено
[ 3136 мс] ESP32 консоль | ESP32 -> STM32: LED ON
[ 3136 мс] ESP32 GPIO15 = HIGH -> світлодіод ESP32 СВІТИТЬ
```

Кожне натискання з брязкотом спрацювало рівно один раз, а обидві сторони отримали відповідь про новий стан світлодіода.
