// SPDX-License-Identifier: GPL-2.0-or-later
//
// The gnome on the two OLEDs (gnome.c): the QMK side. The master runs the simulation (it sees every key of both halves, the layer,
// the modifiers and Caps Lock) and sends the gnome's state to the other half about fifteen times a second; each half draws its own
// screen from it. Built unless -e GNOME=no; then the keyboard's own OLED screens are used.

#include QMK_KEYBOARD_H
#include "gnome.h"
#include "split_util.h"
#include "timer.h"
#include "transactions.h"
#include <string.h>

#define GNOME_FRAME_MS 66

// How many OLEDs the keyboard has: 2 (the default: one on each half, he walks from one to the other) or 1 (only one half has a screen: he walks
// out of it and back in, and never wanders over to a half that is not there). Set GNOME_SCREENS in the keymap's config.h.
#ifndef GNOME_SCREENS
#    define GNOME_SCREENS 2
#endif

static gnome_state_t shown; // what this half draws
static gnome_sim_t   sim;   // the master's
static bool          started    = false;
static uint32_t      last_frame = 0;

static void plot(uint8_t x, uint8_t y, bool on) {
    oled_write_pixel(x, y, on);
}

static void sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(shown)) memcpy(&shown, in_data, sizeof(shown));
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (started && is_keyboard_master() && record->event.pressed) gnome_sim_key(&sim, IS_ENCODEREVENT(record->event));
    return true;
}

bool oled_task_user(void) {
    if (!started) {
        started = true;
#if GNOME_SCREENS == 1
        gnome_sim_init_single(&sim, GNOME_SCREEN_W, 14, 6);
#else
        gnome_sim_init(&sim);
#endif
        memset(&shown, 0, sizeof(shown));
        transaction_register_rpc(GNOME_SYNC, sync_handler);
        last_frame = timer_read32();
        return false;
    }
    const uint32_t now = timer_read32();
    if (now - last_frame < GNOME_FRAME_MS) return false;
    uint16_t dt = (uint16_t)(now - last_frame > 250 ? 250 : now - last_frame);
    last_frame  = now;

    if (is_keyboard_master()) {
        uint8_t flags = 0, mods = get_mods() | get_oneshot_mods();
        if (host_keyboard_led_state().caps_lock) flags |= GNOME_F_CAPS;
        if (mods & MOD_MASK_SHIFT) flags |= GNOME_F_SHIFT;
        if (mods & MOD_MASK_CTRL) flags |= GNOME_F_CTRL;
        if (mods & MOD_MASK_ALT) flags |= GNOME_F_ALT;
        if (mods & MOD_MASK_GUI) flags |= GNOME_F_GUI;
        uint8_t layer = get_highest_layer(layer_state | default_layer_state);
        gnome_sim_step(&sim, dt, layer, flags);
        shown = sim.s;
        if (is_transport_connected()) transaction_rpc_send(GNOME_SYNC, sizeof(shown), &shown);
    }
    oled_clear();
    gnome_render(&shown, GNOME_SCREENS == 2 && !is_keyboard_left(), plot);
    return false;
}
