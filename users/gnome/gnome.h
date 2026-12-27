// SPDX-License-Identifier: GPL-2.0-or-later
//
// A little gnome who walks through a snowy forest that runs across both OLEDs: out of the left screen, over the gap between the
// halves, into the right screen, and back. He waves where he passes the middle of a screen, runs when you type, jumps at an
// encoder turn, sleeps when you stop, and carries a lantern while Caps Lock is on. The layer is on a sign, the held modifiers
// are lit letters (S C A G) at the top.
//
// Plain C, no QMK: the scene is drawn through a plot callback, so it can be run on a computer and looked at (preview/).
// The screens are 32 pixels wide and 128 tall: a 128 x 32 OLED rotated 270 degrees, as on the splitkb Aurora Sofle V2.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define GNOME_SCREEN_W 32
#define GNOME_SCREEN_H 128
#define GNOME_GAP 44 // pixels of forest between the two screens that nobody sees
#define GNOME_WORLD_W (GNOME_SCREEN_W + GNOME_GAP + GNOME_SCREEN_W)

enum gnome_anim {
    GNOME_WALK = 0,
    GNOME_RUN,
    GNOME_WAVE,
    GNOME_SLEEP,
    GNOME_STARTLE, // woken up
    GNOME_JUMP,
};

enum gnome_flag {
    GNOME_F_CAPS  = 1 << 0,
    GNOME_F_SHIFT = 1 << 1,
    GNOME_F_CTRL  = 1 << 2,
    GNOME_F_ALT   = 1 << 3,
    GNOME_F_GUI   = 1 << 4,
};

// What the master sends the other half, and what each half draws from. Eight bytes.
typedef struct {
    int16_t x;      // world x of the gnome's feet, GNOME_WORLD_W wide; the left screen is 0..31, the right one the last 32
    uint8_t dir;    // 0 = walking right, 1 = left
    uint8_t anim;   // enum gnome_anim
    uint8_t frame;  // advances with time, the animation phase
    uint8_t layer;  // 0..7
    uint8_t flags;  // enum gnome_flag
    int8_t  height; // pixels above the ground, while jumping
} gnome_state_t;

typedef void (*gnome_plot_fn)(uint8_t x, uint8_t y, bool on);

// Draws the scene of one screen (right_screen: the right half's) through plot. Clears nothing: the caller clears first.
void gnome_render(const gnome_state_t *s, bool right_screen, gnome_plot_fn plot);

// The master's simulation: where the gnome is and what he does.
typedef struct {
    gnome_state_t s;
    int32_t       x16;       // x in sixteenths of a pixel
    uint16_t      timer_ms;  // what is left of a timed action (wave, startle, jump)
    uint32_t      idle_ms;   // since the last key
    uint16_t      heat;      // typing, 0..255, falls by itself
    uint16_t      frame_ms;
    uint8_t       waved;     // bit 0: waved on the left screen this pass, bit 1: on the right
    uint8_t       last_layer;
} gnome_sim_t;

void gnome_sim_init(gnome_sim_t *g);
void gnome_sim_key(gnome_sim_t *g, bool encoder); // a key (or an encoder turn) was pressed
void gnome_sim_step(gnome_sim_t *g, uint16_t dt_ms, uint8_t layer, uint8_t flags);
