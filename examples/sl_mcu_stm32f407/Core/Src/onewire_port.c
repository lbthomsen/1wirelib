/**
 ******************************************************************************
 * @file           : onewire_port.c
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
 */

#include "onewire_port.h"

// Direct register access, HAL_GPIO_WritePin would work too but is slower

static void port_bus_low(void *ctx) {
    onewire_port_t *port = ctx;
    port->gpio->BSRR = (uint32_t)port->pin << 16; // Reset bit: pull low
}

static void port_bus_release(void *ctx) {
    onewire_port_t *port = ctx;
    port->gpio->BSRR = port->pin; // Set bit: open drain lets go
}

static bool port_bus_read(void *ctx) {
    onewire_port_t *port = ctx;
    return (port->gpio->IDR & port->pin) != 0;
}

static void port_delay_us(void *ctx, uint32_t us) {
    (void)ctx;
    uint32_t start = DWT->CYCCNT;
    uint32_t cycles = us * (SystemCoreClock / 1000000);
    while (DWT->CYCCNT - start < cycles) {
        // Unsigned subtraction handles the counter wrapping around
    }
}

static void port_critical_enter(void *ctx) {
    onewire_port_t *port = ctx;
    port->primask = __get_PRIMASK();
    __disable_irq();
}

static void port_critical_exit(void *ctx) {
    onewire_port_t *port = ctx;
    __set_PRIMASK(port->primask);
}

void onewire_port_init(onewire_port_t *port, GPIO_TypeDef *gpio, uint16_t pin) {
    port->gpio = gpio;
    port->pin = pin;

    // Start the DWT cycle counter used for the delays
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    port->hal.bus_low = port_bus_low;
    port->hal.bus_release = port_bus_release;
    port->hal.bus_read = port_bus_read;
    port->hal.delay_us = port_delay_us;
    port->hal.critical_enter = port_critical_enter;
    port->hal.critical_exit = port_critical_exit;
    port->hal.ctx = port;
}
