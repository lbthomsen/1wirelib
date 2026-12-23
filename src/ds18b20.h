/**
 ******************************************************************************
 * @file           : ds18b20.h
 * @brief          : DS18B20 temperature sensor, on top of the 1-Wire library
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
 * Also works with the DS1822 and DS1825 which use the same scratchpad
 * layout. Sensors must be externally powered (VDD connected), parasite
 * power is not supported.
 *
 * Temperatures are in millidegrees Celsius (int32_t) so no floating point
 * is needed: 23062 means 23.062 C.
 *
 * Typical use, non blocking:
 *
 *   ds18b20_start_conversion(&sensor);
 *   ... come back ds18b20_conversion_time_ms(&sensor) later ...
 *   ds18b20_read_temperature(&sensor, &temperature);
 *
 */

#ifndef DS18B20_H_
#define DS18B20_H_

#include "onewire.h"

#ifdef __cplusplus
extern "C" {
#endif

// Family codes (first byte of the ROM)
#define DS18B20_FAMILY 0x28
#define DS1822_FAMILY 0x22
#define DS1825_FAMILY 0x3b

// Function commands
#define DS18B20_CMD_CONVERT_T 0x44
#define DS18B20_CMD_WRITE_SCRATCHPAD 0x4e
#define DS18B20_CMD_READ_SCRATCHPAD 0xbe
#define DS18B20_CMD_COPY_SCRATCHPAD 0x48

#define DS18B20_SCRATCHPAD_SIZE 9

// Value the sensor reports at power up before any conversion (85 C)
#define DS18B20_POWER_ON_VALUE 85000

typedef struct {
    onewire_t *ow;
    uint8_t rom[ONEWIRE_ROM_SIZE];
    bool use_rom;       // false: only sensor on the bus, use skip rom
    uint8_t resolution; // 9 - 12 bits
} ds18b20_t;

// Set up a sensor. rom = NULL if it is the only device on the bus.
// Reads the scratchpad, so it also tells you if the sensor is there.
onewire_result_t ds18b20_init(ds18b20_t *dev, onewire_t *ow, const uint8_t *rom);

// True if the rom belongs to a supported sensor
bool ds18b20_is_supported(const uint8_t *rom);

// 9, 10, 11 or 12 bit (0.5, 0.25, 0.125 or 0.0625 C). Not saved to EEPROM.
onewire_result_t ds18b20_set_resolution(ds18b20_t *dev, uint8_t bits);

// Start a conversion on this sensor
onewire_result_t ds18b20_start_conversion(ds18b20_t *dev);

// Start a conversion on all sensors on the bus at the same time
onewire_result_t ds18b20_start_conversion_all(onewire_t *ow);

// How long a conversion takes at the current resolution (94 - 750 ms)
uint32_t ds18b20_conversion_time_ms(const ds18b20_t *dev);

// Poll for the end of a conversion, call it straight after starting one
// (no other bus traffic in between). True when the sensor is done.
bool ds18b20_conversion_done(ds18b20_t *dev);

// Read the result of the last conversion in millidegrees Celsius
onewire_result_t ds18b20_read_temperature(ds18b20_t *dev, int32_t *millicelsius);

// Raw scratchpad access (checks the crc)
onewire_result_t ds18b20_read_scratchpad(ds18b20_t *dev, uint8_t *scratchpad);

#ifdef __cplusplus
}
#endif

#endif /* DS18B20_H_ */
