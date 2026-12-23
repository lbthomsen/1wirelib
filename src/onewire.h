/**
 ******************************************************************************
 * @file           : onewire.h
 * @brief          : Portable 1-Wire bus library
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026
 * Lars Boegild Thomsen <lbthomsen@gmail.com>
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 *
 * A small bit-banged 1-Wire master (standard speed).
 *
 * The library has no hardware dependencies at all. The application hands
 * it a onewire_hal_t with a few callbacks (pull the line low, release it,
 * read it, wait some microseconds) and the library does the rest.
 *
 * Electrical: the data line needs a pull-up resistor (typically 4.7k to
 * 3.3V). The pin is only ever pulled low or released (open drain), the
 * pull-up does the high level.
 *
 */

#ifndef ONEWIRE_H_
#define ONEWIRE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ROM commands understood by every 1-Wire device
#define ONEWIRE_CMD_SEARCH_ROM 0xf0
#define ONEWIRE_CMD_READ_ROM 0x33
#define ONEWIRE_CMD_MATCH_ROM 0x55
#define ONEWIRE_CMD_SKIP_ROM 0xcc

// Every device has a unique 64 bit ROM: family code, 48 bit serial, crc8
#define ONEWIRE_ROM_SIZE 8

// Size of buffer needed by onewire_rom_to_str (16 hex digits + '\0')
#define ONEWIRE_ROM_STR_SIZE 17

typedef enum {
    ONEWIRE_OK = 0,
    ONEWIRE_ERR_NO_DEVICE, // Nobody answered the reset pulse
    ONEWIRE_ERR_BUS_SHORT, // Line stuck low (short or missing pull-up)
    ONEWIRE_ERR_CRC,       // Data received with bad crc
    ONEWIRE_ERR_PARAM,     // Invalid argument
    ONEWIRE_SEARCH_DONE,   // Search has found all devices
} onewire_result_t;

/**
 * Platform callbacks, this is the only thing a port has to provide.
 * Every callback gets the ctx pointer, use it for pin numbers etc.
 */
typedef struct {
    void (*bus_low)(void *ctx);               // Pull the line low
    void (*bus_release)(void *ctx);           // Release the line (goes high via pull-up)
    bool (*bus_read)(void *ctx);              // Read the line, true = high
    void (*delay_us)(void *ctx, uint32_t us); // Busy wait microseconds
    void (*critical_enter)(void *ctx);        // Optional: disable interrupts (or NULL)
    void (*critical_exit)(void *ctx);         // Optional: restore interrupts (or NULL)
    void *ctx;                                // Passed to all of the above
} onewire_hal_t;

// One instance per bus (pin)
typedef struct {
    const onewire_hal_t *hal;

    // Search state, used by onewire_search_first/next
    uint8_t search_rom[ONEWIRE_ROM_SIZE];
    int last_discrepancy;
    bool last_device;
} onewire_t;

// Set up a bus. The hal struct must stay valid (static or global).
onewire_result_t onewire_init(onewire_t *ow, const onewire_hal_t *hal);

// Reset pulse. Returns ONEWIRE_OK if at least one device is present.
onewire_result_t onewire_reset(onewire_t *ow);

// Bit and byte transfers (LSB first, as 1-Wire wants it)
void onewire_write_bit(onewire_t *ow, bool bit);
bool onewire_read_bit(onewire_t *ow);
void onewire_write_byte(onewire_t *ow, uint8_t byte);
uint8_t onewire_read_byte(onewire_t *ow);
void onewire_write(onewire_t *ow, const uint8_t *buf, size_t len);
void onewire_read(onewire_t *ow, uint8_t *buf, size_t len);

// Reset and address a device. rom = NULL means skip rom, i.e. talk to
// all devices at once (or the only one, if there is just one).
onewire_result_t onewire_select(onewire_t *ow, const uint8_t *rom);

// Read the ROM of the only device on the bus (does not work with several)
onewire_result_t onewire_read_rom(onewire_t *ow, uint8_t *rom);

// Find all devices on the bus:
//
//   uint8_t rom[ONEWIRE_ROM_SIZE];
//   onewire_result_t res = onewire_search_first(&ow, rom);
//   while (res == ONEWIRE_OK) {
//       ... use rom ...
//       res = onewire_search_next(&ow, rom);
//   }
onewire_result_t onewire_search_first(onewire_t *ow, uint8_t *rom);
onewire_result_t onewire_search_next(onewire_t *ow, uint8_t *rom);

// Helpers
uint8_t onewire_crc8(const uint8_t *buf, size_t len);
bool onewire_rom_valid(const uint8_t *rom);
char *onewire_rom_to_str(const uint8_t *rom, char *buf);
const char *onewire_result_str(onewire_result_t result);

#ifdef __cplusplus
}
#endif

#endif /* ONEWIRE_H_ */
