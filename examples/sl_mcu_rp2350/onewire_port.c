/**
 * @file onewire_port.c
 * @brief 1-Wire port for the Raspberry Pi Pico SDK (RP2040 / RP2350)
 * @author STM32World <lth@stm32world.com>
 * @date 2026
 *
 * Copyright (c) 2026 STM32World <lth@stm32world.com>
 *
 */

#include "onewire_port.h"

#include "hardware/gpio.h"
#include "hardware/sync.h"

static void port_bus_low(void *ctx) {
    onewire_port_t *port = ctx;
    gpio_set_dir(port->pin, GPIO_OUT); // Output level is always 0
}

static void port_bus_release(void *ctx) {
    onewire_port_t *port = ctx;
    gpio_set_dir(port->pin, GPIO_IN); // High-Z, pull-up takes the line high
}

static bool port_bus_read(void *ctx) {
    onewire_port_t *port = ctx;
    return gpio_get(port->pin);
}

static void port_delay_us(void *ctx, uint32_t us) {
    (void)ctx;
    busy_wait_us_32(us);
}

static void port_critical_enter(void *ctx) {
    onewire_port_t *port = ctx;
    port->irq_state = save_and_disable_interrupts();
}

static void port_critical_exit(void *ctx) {
    onewire_port_t *port = ctx;
    restore_interrupts(port->irq_state);
}

void onewire_port_init(onewire_port_t *port, uint pin) {
    port->pin = pin;

    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN); // Released
    gpio_put(pin, 0);           // Level used whenever we switch to output
    gpio_pull_up(pin);          // Weak (~50k), fit an external 4.7k as well

    port->hal.bus_low = port_bus_low;
    port->hal.bus_release = port_bus_release;
    port->hal.bus_read = port_bus_read;
    port->hal.delay_us = port_delay_us;
    port->hal.critical_enter = port_critical_enter;
    port->hal.critical_exit = port_critical_exit;
    port->hal.ctx = port;
}

// vim: ts=4 et nowrap
