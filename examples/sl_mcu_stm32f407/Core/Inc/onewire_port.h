/**
 ******************************************************************************
 * @file           : onewire_port.h
 * @brief          : 1-Wire port for STM32 HAL
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STM32World <lth@stm32world.com>
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 *
 * Connects the portable 1-Wire library to one GPIO pin.
 *
 * The pin must be configured (in CubeMX) as GPIO_Output, open drain, level
 * high, speed very high. Writing 0 pulls the line low, writing 1 releases
 * it and the pull-up takes it high. In open drain mode the input register
 * still reads the real line level.
 *
 * Microsecond delays use the DWT cycle counter (Cortex-M3/M4/M7/M33).
 *
 */

#ifndef ONEWIRE_PORT_H_
#define ONEWIRE_PORT_H_

#include "main.h" // Pulls in the HAL for whatever STM32 family this is
#include "onewire.h"

typedef struct {
    GPIO_TypeDef *gpio;
    uint16_t pin;
    uint32_t primask;  // Saved interrupt state while in a critical section
    onewire_hal_t hal; // Callbacks handed to the 1-Wire library
} onewire_port_t;

// Fill in port->hal, then call onewire_init(&ow, &port->hal)
void onewire_port_init(onewire_port_t *port, GPIO_TypeDef *gpio, uint16_t pin);

#endif /* ONEWIRE_PORT_H_ */
