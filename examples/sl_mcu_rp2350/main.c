/**
 * @file main.c
 * @brief 1-Wire DS18B20 temperature sensor example
 * @author STM32World <lth@stm32world.com>
 * @date 2026
 *
 * Copyright (c) 2026 STM32World <lth@stm32world.com>
 *
 * Reads one or more DS18B20 temperature sensors on a single 1-Wire bus:
 * - Searches the bus at boot and lists every device found
 * - Once a second starts a conversion on all sensors at the same time
 * - Reads and prints the temperatures when the conversion is done
 *
 * The superloop never waits for a conversion, so the 1 ms tick, the blink
 * and the tick print keep running as in the serial example.
 *
 * Wiring on the Streamline backplane: DS18B20 data to header B pin B28
 * (GPIO 22, the same position as PB13 on the STM32 blades) with a 4.7k
 * pull-up to 3.3V, VDD to 3.3V and GND to GND. Header B is the backplane
 * pin header marked B, with pins labelled B1 - B49 on the silkscreen.
 *
 */

// Include necessary headers from the Pico SDK

#include "hardware/clocks.h" // For clock frequency information
#include "hardware/gpio.h"   // For GPIO control
#include "hardware/timer.h"  // Required for hardware timer access
#include "pico/stdlib.h"     // For sleep and stdio initialization

// Include standard I/O for printf
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

// 1-Wire library
#include "ds18b20.h"
#include "onewire.h"
#include "onewire_port.h"

#ifndef LED_DELAY
#define LED_DELAY 500 // 500ms
#endif

#ifndef TICK_DELAY
#define TICK_DELAY 1000
#endif

#ifndef ONEWIRE_PIN
#define ONEWIRE_PIN 22 // GPIO 22 = Streamline backplane header B, pin B28
#endif

#ifndef MAX_SENSORS
#define MAX_SENSORS 8
#endif

// Volatile variable to mimic STM32's uwTick
static volatile uint32_t systick = 0;

// 1-Wire bus and the sensors found on it
static onewire_port_t onewire_port;
static onewire_t onewire;
static ds18b20_t sensors[MAX_SENSORS];
static int sensor_count = 0;

/**
 * @brief Callback for the repeating timer.
 * Works on both ARM and RISC-V.
 */
bool on_timer_tick(struct repeating_timer *t) {
    systick++;
    return true; // Keep the timer running
}

/**
 * @brief Universal tick initialization using the SDK timer pool.
 */
void universal_tick_init() {
    static struct repeating_timer timer;
    // Negative delay means "measure from the start of the last callback"
    // to avoid jitter. -1ms = 1000us frequency.
    add_repeating_timer_ms(-1, on_timer_tick, NULL, &timer);
}

// Perform initialisation
int pico_led_init(void) {
    gpio_init(PICO_DEFAULT_LED_PIN);              // The LED pin is defined in the board header as PICO_DEFAULT_LED_PIN
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT); // Set the LED pin as an output
    return PICO_OK;
}

/**
 * @brief Toggles the state of the default LED.
 */
void pico_toggle_led() {
    gpio_xor_mask64(((uint64_t)1 << PICO_DEFAULT_LED_PIN));
}

/**
 * @brief Print millidegrees as degrees with 3 decimals (no float needed).
 */
void print_temperature(int32_t millicelsius) {
    printf("%s%ld.%03ld C", millicelsius < 0 ? "-" : "", labs(millicelsius) / 1000, labs(millicelsius) % 1000);
}

/**
 * @brief Search the 1-Wire bus and set up every DS18B20 found.
 */
void find_sensors() {
    uint8_t rom[ONEWIRE_ROM_SIZE];
    char rom_str[ONEWIRE_ROM_STR_SIZE];

    printf("Searching 1-Wire bus on GPIO %d\n", ONEWIRE_PIN);

    onewire_result_t res = onewire_search_first(&onewire, rom);

    while (res == ONEWIRE_OK) {
        printf("  found %s", onewire_rom_to_str(rom, rom_str));

        if (ds18b20_is_supported(rom) && sensor_count < MAX_SENSORS) {
            ds18b20_t *sensor = &sensors[sensor_count];
            if (ds18b20_init(sensor, &onewire, rom) == ONEWIRE_OK && ds18b20_set_resolution(sensor, 12) == ONEWIRE_OK) {
                printf(" - DS18B20 #%d\n", sensor_count);
                ++sensor_count;
            } else {
                printf(" - DS18B20 not responding\n");
            }
        } else {
            printf(" - not a temperature sensor\n");
        }

        res = onewire_search_next(&onewire, rom);
    }

    if (res != ONEWIRE_SEARCH_DONE) {
        printf("Search failed: %s\n", onewire_result_str(res));
    }

    printf("%d sensor(s) found\n", sensor_count);
}

/**
 * @brief Main entry point for Core 0.
 */
int main() {

    int rc = pico_led_init(); // Initialize the LED GPIO

    hard_assert(rc == PICO_OK); // Ensure LED initialization was successful

    stdio_init_all(); // Initialize all standard I/O (UART, USB, etc.)

    // Explicitly override the baud rate for UART0 to 921600 for better performance with the SDK's printf implementation
    uart_set_baudrate(uart0, 921600);

    // Give UART a moment to stabilize
    sleep_ms(50);

    printf("\n\n\nCore 0: Booting...\n");
    printf("Running on %s at %d MHz\n",
#ifdef __riscv
           "RISC-V",
#else
           "Arm Cortex-M33",
#endif
           frequency_count_khz(CLOCKS_FC0_SRC_VALUE_CLK_SYS) / 1000);

    // Set up the 1-Wire bus and look for sensors
    onewire_port_init(&onewire_port, ONEWIRE_PIN);
    onewire_init(&onewire, &onewire_port.hal);
    find_sensors();

    // Start the heartbeat (Cross-Platform)
    universal_tick_init();

    uint32_t now, loop_cnt = 0, next_blink = LED_DELAY, next_tick = TICK_DELAY;

    bool converting = false;  // A conversion is running
    uint32_t conversion_done; // Tick when it will be finished

    while (true) {

        now = systick;

        if (now >= next_blink) {
            pico_toggle_led();
            next_blink = now + LED_DELAY;
        }

        if (now >= next_tick) {
            printf("Core 0 tick %lu (loop = %lu)\n", now, loop_cnt);

            // Kick off a conversion on all sensors at once
            if (sensor_count > 0 && !converting) {
                onewire_result_t res = ds18b20_start_conversion_all(&onewire);
                if (res == ONEWIRE_OK) {
                    converting = true;
                    conversion_done = now + ds18b20_conversion_time_ms(&sensors[0]);
                } else {
                    printf("Start conversion failed: %s\n", onewire_result_str(res));
                }
            }

            loop_cnt = 0;
            next_tick = now + TICK_DELAY;
        }

        // Conversion finished, read the results
        if (converting && now >= conversion_done) {
            for (int i = 0; i < sensor_count; ++i) {
                int32_t temperature;
                onewire_result_t res = ds18b20_read_temperature(&sensors[i], &temperature);
                printf("  sensor %d: ", i);
                if (res == ONEWIRE_OK) {
                    print_temperature(temperature);
                    printf("\n");
                } else {
                    printf("%s\n", onewire_result_str(res));
                }
            }
            converting = false;
        }

        ++loop_cnt;
    }
}

// vim: ts=4 et nowrap
