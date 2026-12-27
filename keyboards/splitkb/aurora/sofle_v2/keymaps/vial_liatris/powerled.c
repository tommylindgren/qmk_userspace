// SPDX-License-Identifier: GPL-2.0-or-later
//
// The Liatris's orange power LED (GP24, inverted: driving the pin high puts it out; see
// https://docs.splitkb.com/product-guides/liatris/power-led). It is lit by the hardware until the firmware runs;
// then it goes out at once, and, once the half knows what it is (split_pre_init has run, which is not the
// case in keyboard_pre_init_user), it says so:
//   one short blink = the left half, two = the right half
//   then one long light = this half is the master (the one with USB); nothing = the slave
// Built with -e POWER_LED=off the LED only goes out, with -e POWER_LED=on it is left alone.
// GP24 is the Liatris's LED; on another controller it is something else.

#include QMK_KEYBOARD_H
#include "gpio.h"
#include "split_util.h"
#include "wait.h"

#define SOFLE_LED_PIN 24

static void led_on(void) { gpio_write_pin_low(SOFLE_LED_PIN); }
static void led_off(void) { gpio_write_pin_high(SOFLE_LED_PIN); }

void keyboard_pre_init_user(void) {
    gpio_set_pin_output(SOFLE_LED_PIN);
    led_off();
}

void keyboard_post_init_kb(void) {
#ifndef SOFLE_LED_QUIET
    wait_ms(150);
    for (uint8_t i = 0; i < (is_keyboard_left() ? 1 : 2); i++) {
        led_on();
        wait_ms(120);
        led_off();
        wait_ms(180);
    }
    if (is_keyboard_master()) {
        wait_ms(200);
        led_on();
        wait_ms(500);
        led_off();
    }
#endif
    keyboard_post_init_user();
}
