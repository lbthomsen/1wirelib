# 1wirelib
Portable 1-Wire library, with a DS18B20 temperature sensor driver on top.
Tested on STM32 and RP2350.

## Layout

| Path | What |
|------|------|
| [src](src) | The library: `onewire.c/h` (bus) and `ds18b20.c/h` (sensor). Plain C, no platform headers. |
| [examples/sl_mcu_rp2350](examples/sl_mcu_rp2350) | Raspberry Pi Pico SDK example (VS Code / CMake) |
| [examples/sl_mcu_stm32f407](examples/sl_mcu_stm32f407) | STM32CubeIDE example (STM32F407, HAL) |

Both examples have `onewire -> ../../src` as a symlink, so editing the library
from either project edits the one copy in `src`.

## Porting

The library talks to the hardware only through `onewire_hal_t`:

```c
typedef struct {
    void (*bus_low)(void *ctx);               // Pull the line low
    void (*bus_release)(void *ctx);           // Release the line (goes high via pull-up)
    bool (*bus_read)(void *ctx);              // Read the line, true = high
    void (*delay_us)(void *ctx, uint32_t us); // Busy wait microseconds
    void (*critical_enter)(void *ctx);        // Optional: disable interrupts (or NULL)
    void (*critical_exit)(void *ctx);         // Optional: restore interrupts (or NULL)
    void *ctx;                                // Passed to all of the above
} onewire_hal_t;
```

Each example has an `onewire_port.c` that fills this in, about 60 lines each:

* RP2350: switch the GPIO between input (released) and output low, `busy_wait_us_32()` for delays.
* STM32: GPIO in open drain mode (set up in CubeMX), `BSRR`/`IDR` registers, DWT cycle counter for delays.

## Usage

```c
onewire_port_init(&onewire_port, ONEWIRE_GPIO_Port, ONEWIRE_Pin);
onewire_init(&onewire, &onewire_port.hal);

// Find all sensors
uint8_t rom[ONEWIRE_ROM_SIZE];
onewire_result_t res = onewire_search_first(&onewire, rom);
while (res == ONEWIRE_OK) {
    if (ds18b20_is_supported(rom)) ds18b20_init(&sensors[count++], &onewire, rom);
    res = onewire_search_next(&onewire, rom);
}

// Measure, without blocking
ds18b20_start_conversion_all(&onewire);
// ... ds18b20_conversion_time_ms() later (750 ms at 12 bit) ...
int32_t millicelsius;
ds18b20_read_temperature(&sensors[0], &millicelsius); // 23062 = 23.062 C
```

With only one sensor on the bus, pass `NULL` as rom to `ds18b20_init`.

## Wiring

DS18B20 data to the GPIO with a 4.7k pull-up to 3.3V, VDD to 3.3V, GND to GND.
Parasite power is not supported.

| Example | 1-Wire pin |
|---------|------------|
| sl_mcu_rp2350 | GPIO 22 (`ONEWIRE_PIN` in main.c) = backplane header B, pin B28 |
| sl_mcu_stm32f407 | PB13 (label `ONEWIRE` in the .ioc) = backplane header B, pin B28 |
