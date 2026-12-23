/**
 ******************************************************************************
 * @file           : onewire.c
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
 */

#include "onewire.h"

/*
 * Standard speed timing in microseconds, from Maxim application note 126.
 *
 * Every bit is a "time slot" started by the master pulling the line low:
 *
 *   write 1: low for A, release, wait B
 *   write 0: low for C, release, wait D
 *   read:    low for A, release, wait E, sample, wait F
 *   reset:   low for H, release, wait I, sample presence, wait J
 */
#define ONEWIRE_TIME_A 6
#define ONEWIRE_TIME_B 64
#define ONEWIRE_TIME_C 60
#define ONEWIRE_TIME_D 10
#define ONEWIRE_TIME_E 9
#define ONEWIRE_TIME_F 55
#define ONEWIRE_TIME_H 480
#define ONEWIRE_TIME_I 70
#define ONEWIRE_TIME_J 410

// Short hands for calling the platform callbacks

static inline void bus_low(onewire_t *ow) {
    ow->hal->bus_low(ow->hal->ctx);
}

static inline void bus_release(onewire_t *ow) {
    ow->hal->bus_release(ow->hal->ctx);
}

static inline bool bus_read(onewire_t *ow) {
    return ow->hal->bus_read(ow->hal->ctx);
}

static inline void delay_us(onewire_t *ow, uint32_t us) {
    ow->hal->delay_us(ow->hal->ctx, us);
}

// The short parts of a time slot must not be stretched by an interrupt
static inline void critical_enter(onewire_t *ow) {
    if (ow->hal->critical_enter) ow->hal->critical_enter(ow->hal->ctx);
}

static inline void critical_exit(onewire_t *ow) {
    if (ow->hal->critical_exit) ow->hal->critical_exit(ow->hal->ctx);
}

onewire_result_t onewire_init(onewire_t *ow, const onewire_hal_t *hal) {
    if (!ow || !hal || !hal->bus_low || !hal->bus_release || !hal->bus_read || !hal->delay_us) {
        return ONEWIRE_ERR_PARAM;
    }

    ow->hal = hal;
    ow->last_discrepancy = 0;
    ow->last_device = false;

    bus_release(ow);

    return ONEWIRE_OK;
}

onewire_result_t onewire_reset(onewire_t *ow) {
    bus_release(ow);

    // The line must be high before we start, allow it ~250 us to get there
    for (int i = 0; !bus_read(ow); ++i) {
        if (i >= 125) return ONEWIRE_ERR_BUS_SHORT;
        delay_us(ow, 2);
    }

    // Reset pulse
    bus_low(ow);
    delay_us(ow, ONEWIRE_TIME_H);

    // Devices answer by pulling the line low (presence pulse)
    critical_enter(ow);
    bus_release(ow);
    delay_us(ow, ONEWIRE_TIME_I);
    bool presence = !bus_read(ow);
    critical_exit(ow);

    delay_us(ow, ONEWIRE_TIME_J);

    return presence ? ONEWIRE_OK : ONEWIRE_ERR_NO_DEVICE;
}

void onewire_write_bit(onewire_t *ow, bool bit) {
    critical_enter(ow);
    bus_low(ow);
    delay_us(ow, bit ? ONEWIRE_TIME_A : ONEWIRE_TIME_C);
    bus_release(ow);
    critical_exit(ow);
    delay_us(ow, bit ? ONEWIRE_TIME_B : ONEWIRE_TIME_D);
}

bool onewire_read_bit(onewire_t *ow) {
    critical_enter(ow);
    bus_low(ow);
    delay_us(ow, ONEWIRE_TIME_A);
    bus_release(ow);
    delay_us(ow, ONEWIRE_TIME_E);
    bool bit = bus_read(ow); // A device sending 0 holds the line low now
    critical_exit(ow);
    delay_us(ow, ONEWIRE_TIME_F);
    return bit;
}

void onewire_write_byte(onewire_t *ow, uint8_t byte) {
    for (int i = 0; i < 8; ++i) {
        onewire_write_bit(ow, byte & 0x01);
        byte >>= 1;
    }
}

uint8_t onewire_read_byte(onewire_t *ow) {
    uint8_t byte = 0;
    for (int i = 0; i < 8; ++i) {
        byte >>= 1;
        if (onewire_read_bit(ow)) byte |= 0x80;
    }
    return byte;
}

void onewire_write(onewire_t *ow, const uint8_t *buf, size_t len) {
    while (len--) onewire_write_byte(ow, *buf++);
}

void onewire_read(onewire_t *ow, uint8_t *buf, size_t len) {
    while (len--) *buf++ = onewire_read_byte(ow);
}

onewire_result_t onewire_select(onewire_t *ow, const uint8_t *rom) {
    onewire_result_t res = onewire_reset(ow);
    if (res != ONEWIRE_OK) return res;

    if (rom) {
        onewire_write_byte(ow, ONEWIRE_CMD_MATCH_ROM);
        onewire_write(ow, rom, ONEWIRE_ROM_SIZE);
    } else {
        onewire_write_byte(ow, ONEWIRE_CMD_SKIP_ROM);
    }

    return ONEWIRE_OK;
}

onewire_result_t onewire_read_rom(onewire_t *ow, uint8_t *rom) {
    onewire_result_t res = onewire_reset(ow);
    if (res != ONEWIRE_OK) return res;

    onewire_write_byte(ow, ONEWIRE_CMD_READ_ROM);
    onewire_read(ow, rom, ONEWIRE_ROM_SIZE);

    return onewire_rom_valid(rom) ? ONEWIRE_OK : ONEWIRE_ERR_CRC;
}

/*
 * ROM search, Maxim application note 187.
 *
 * All devices send their ROM one bit at a time, each bit followed by its
 * complement. As the line is wired-AND we learn whether all remaining
 * devices agree on the bit (01 or 10), disagree (00) or none are left (11).
 * The master then writes the bit value it wants to follow and devices with
 * the other value drop out. last_discrepancy remembers the highest bit where
 * we chose 0, so the next search takes the 1 branch there instead.
 */
static onewire_result_t search(onewire_t *ow, uint8_t *rom) {
    if (ow->last_device) {
        ow->last_device = false;
        ow->last_discrepancy = 0;
        return ONEWIRE_SEARCH_DONE;
    }

    onewire_result_t res = onewire_reset(ow);
    if (res != ONEWIRE_OK) {
        ow->last_discrepancy = 0;
        return res == ONEWIRE_ERR_NO_DEVICE ? ONEWIRE_SEARCH_DONE : res;
    }

    onewire_write_byte(ow, ONEWIRE_CMD_SEARCH_ROM);

    int last_zero = 0;

    for (int bit_number = 1; bit_number <= 64; ++bit_number) {
        int byte_index = (bit_number - 1) / 8;
        uint8_t mask = 1 << ((bit_number - 1) % 8);

        bool id_bit = onewire_read_bit(ow);
        bool cmp_bit = onewire_read_bit(ow);
        bool direction;

        if (id_bit && cmp_bit) {
            // Nobody answered, give up and start over next time
            ow->last_discrepancy = 0;
            return ONEWIRE_SEARCH_DONE;
        } else if (id_bit != cmp_bit) {
            // All remaining devices have the same bit here
            direction = id_bit;
        } else {
            // Conflict: devices with both 0 and 1 here
            if (bit_number < ow->last_discrepancy) {
                // Seen before, take the same path as last time
                direction = (ow->search_rom[byte_index] & mask) != 0;
            } else {
                // New conflict (take 0) or last time's conflict (take 1 now)
                direction = (bit_number == ow->last_discrepancy);
            }
            if (!direction) last_zero = bit_number;
        }

        if (direction) {
            ow->search_rom[byte_index] |= mask;
        } else {
            ow->search_rom[byte_index] &= (uint8_t)~mask;
        }

        onewire_write_bit(ow, direction);
    }

    if (!onewire_rom_valid(ow->search_rom)) {
        ow->last_discrepancy = 0;
        return ONEWIRE_ERR_CRC;
    }

    ow->last_discrepancy = last_zero;
    ow->last_device = (last_zero == 0); // No branches left to try

    for (int i = 0; i < ONEWIRE_ROM_SIZE; ++i) rom[i] = ow->search_rom[i];

    return ONEWIRE_OK;
}

onewire_result_t onewire_search_first(onewire_t *ow, uint8_t *rom) {
    ow->last_discrepancy = 0;
    ow->last_device = false;
    return search(ow, rom);
}

onewire_result_t onewire_search_next(onewire_t *ow, uint8_t *rom) {
    return search(ow, rom);
}

uint8_t onewire_crc8(const uint8_t *buf, size_t len) {
    // Dallas/Maxim crc8: polynomial x^8 + x^5 + x^4 + 1, bit reversed = 0x8c
    uint8_t crc = 0;
    while (len--) {
        uint8_t byte = *buf++;
        for (int i = 0; i < 8; ++i) {
            bool mix = (crc ^ byte) & 0x01;
            crc >>= 1;
            if (mix) crc ^= 0x8c;
            byte >>= 1;
        }
    }
    return crc;
}

bool onewire_rom_valid(const uint8_t *rom) {
    // Family code 0 never exists, an all zero rom would otherwise pass the crc
    return rom[0] != 0x00 && onewire_crc8(rom, 7) == rom[7];
}

char *onewire_rom_to_str(const uint8_t *rom, char *buf) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < ONEWIRE_ROM_SIZE; ++i) {
        buf[i * 2] = hex[rom[i] >> 4];
        buf[i * 2 + 1] = hex[rom[i] & 0x0f];
    }
    buf[ONEWIRE_ROM_SIZE * 2] = '\0';
    return buf;
}

const char *onewire_result_str(onewire_result_t result) {
    switch (result) {
    case ONEWIRE_OK:
        return "ok";
    case ONEWIRE_ERR_NO_DEVICE:
        return "no device";
    case ONEWIRE_ERR_BUS_SHORT:
        return "bus short";
    case ONEWIRE_ERR_CRC:
        return "crc error";
    case ONEWIRE_ERR_PARAM:
        return "invalid parameter";
    case ONEWIRE_SEARCH_DONE:
        return "search done";
    }
    return "unknown";
}
