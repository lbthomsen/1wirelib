/**
 ******************************************************************************
 * @file           : ds18b20.c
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
 * Scratchpad layout:
 *
 *   0  temperature lsb
 *   1  temperature msb
 *   2  th (alarm high) / user byte 1
 *   3  tl (alarm low)  / user byte 2
 *   4  configuration: 0 r1 r0 1 1 1 1 1 (r1 r0 = resolution - 9)
 *   5  reserved
 *   6  reserved
 *   7  reserved
 *   8  crc8 of bytes 0 - 7
 *
 */

#include "ds18b20.h"

// Address this sensor (or every device when no rom is known)
static onewire_result_t ds18b20_select(ds18b20_t *dev) {
    return onewire_select(dev->ow, dev->use_rom ? dev->rom : NULL);
}

bool ds18b20_is_supported(const uint8_t *rom) {
    return rom[0] == DS18B20_FAMILY || rom[0] == DS1822_FAMILY || rom[0] == DS1825_FAMILY;
}

onewire_result_t ds18b20_read_scratchpad(ds18b20_t *dev, uint8_t *scratchpad) {
    onewire_result_t res = ds18b20_select(dev);
    if (res != ONEWIRE_OK) return res;

    onewire_write_byte(dev->ow, DS18B20_CMD_READ_SCRATCHPAD);
    onewire_read(dev->ow, scratchpad, DS18B20_SCRATCHPAD_SIZE);

    // A missing sensor reads as all 1, which would happen to fail the crc
    // anyway, but a bus glitch could too: always check
    if (onewire_crc8(scratchpad, 8) != scratchpad[8]) return ONEWIRE_ERR_CRC;

    return ONEWIRE_OK;
}

onewire_result_t ds18b20_init(ds18b20_t *dev, onewire_t *ow, const uint8_t *rom) {
    if (!dev || !ow) return ONEWIRE_ERR_PARAM;

    dev->ow = ow;
    dev->use_rom = (rom != NULL);
    if (rom) {
        for (int i = 0; i < ONEWIRE_ROM_SIZE; ++i) dev->rom[i] = rom[i];
    }
    dev->resolution = 12; // Factory default

    // Read the current configuration to learn the resolution
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE];
    onewire_result_t res = ds18b20_read_scratchpad(dev, scratchpad);
    if (res != ONEWIRE_OK) return res;

    dev->resolution = 9 + ((scratchpad[4] >> 5) & 0x03);

    return ONEWIRE_OK;
}

onewire_result_t ds18b20_set_resolution(ds18b20_t *dev, uint8_t bits) {
    if (bits < 9 || bits > 12) return ONEWIRE_ERR_PARAM;

    // Keep th and tl as they are, only change the configuration byte
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE];
    onewire_result_t res = ds18b20_read_scratchpad(dev, scratchpad);
    if (res != ONEWIRE_OK) return res;

    res = ds18b20_select(dev);
    if (res != ONEWIRE_OK) return res;

    onewire_write_byte(dev->ow, DS18B20_CMD_WRITE_SCRATCHPAD);
    onewire_write_byte(dev->ow, scratchpad[2]);                     // th
    onewire_write_byte(dev->ow, scratchpad[3]);                     // tl
    onewire_write_byte(dev->ow, (uint8_t)(((bits - 9) << 5) | 0x1f)); // config

    dev->resolution = bits;

    return ONEWIRE_OK;
}

onewire_result_t ds18b20_start_conversion(ds18b20_t *dev) {
    onewire_result_t res = ds18b20_select(dev);
    if (res != ONEWIRE_OK) return res;

    onewire_write_byte(dev->ow, DS18B20_CMD_CONVERT_T);

    return ONEWIRE_OK;
}

onewire_result_t ds18b20_start_conversion_all(onewire_t *ow) {
    onewire_result_t res = onewire_select(ow, NULL); // Skip rom: everybody
    if (res != ONEWIRE_OK) return res;

    onewire_write_byte(ow, DS18B20_CMD_CONVERT_T);

    return ONEWIRE_OK;
}

uint32_t ds18b20_conversion_time_ms(const ds18b20_t *dev) {
    // 750 ms at 12 bit, halved for every bit less (rounded up)
    switch (dev->resolution) {
    case 9:
        return 94;
    case 10:
        return 188;
    case 11:
        return 375;
    default:
        return 750;
    }
}

bool ds18b20_conversion_done(ds18b20_t *dev) {
    // While converting the sensor answers read slots with 0
    return onewire_read_bit(dev->ow);
}

onewire_result_t ds18b20_read_temperature(ds18b20_t *dev, int32_t *millicelsius) {
    uint8_t scratchpad[DS18B20_SCRATCHPAD_SIZE];
    onewire_result_t res = ds18b20_read_scratchpad(dev, scratchpad);
    if (res != ONEWIRE_OK) return res;

    // Signed 16 bit, 1/16 C per lsb
    int16_t raw = (int16_t)((scratchpad[1] << 8) | scratchpad[0]);

    // At lower resolution the lowest bits are undefined, clear them
    uint8_t resolution = 9 + ((scratchpad[4] >> 5) & 0x03);
    raw &= (int16_t)~((1 << (12 - resolution)) - 1);

    // 1/16 C = 62.5 millidegrees
    *millicelsius = ((int32_t)raw * 625) / 10;

    return ONEWIRE_OK;
}
