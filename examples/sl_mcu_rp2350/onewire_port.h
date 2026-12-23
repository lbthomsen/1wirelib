/**
 * @file onewire_port.h
 * @brief 1-Wire port for the Raspberry Pi Pico SDK (RP2040 / RP2350)
 * @author STM32World <lth@stm32world.com>
 * @date 2026
 *
 * Copyright (c) 2026 STM32World <lth@stm32world.com>
 *
 * Connects the portable 1-Wire library to one GPIO pin. The pin is never
 * driven high: "high" is done by switching it to input and letting the
 * pull-up do the work, "low" by switching it to output with the level 0.
 *
 */

#ifndef ONEWIRE_PORT_H_
#define ONEWIRE_PORT_H_

#include "onewire.h"
#include "pico/stdlib.h"

typedef struct {
    uint pin;
    uint32_t irq_state; // Saved interrupt state while in a critical section
    onewire_hal_t hal;  // Callbacks handed to the 1-Wire library
} onewire_port_t;

// Set up pin and fill in port->hal, then call onewire_init(&ow, &port->hal)
void onewire_port_init(onewire_port_t *port, uint pin);

#endif /* ONEWIRE_PORT_H_ */

// vim: ts=4 et nowrap
