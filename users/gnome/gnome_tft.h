// SPDX-License-Identifier: GPL-2.0-or-later
//
// The gnome on a colour screen: the 135 x 240 TFT of the Halcyon display module (portrait), drawn three times the size of the OLED gnome, in colour,
// in a snowy forest at night. A big badge shows the layer; when you are on a layer above the first, a wrapped present with its number drops from the
// sky and lands beside him, and goes in a puff when you leave it. The held modifiers and the locks are lit tags above and below.
//
// Plain C, no QMK. The scene is drawn into a rectangle at a time, into a buffer of 16-bit pixels in the format the Quantum Painter surface uses
// (RGB565, the two bytes swapped), so that only what moves is drawn and sent to the screen.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gnome.h"

#define GNOME_TFT_W 135
#define GNOME_TFT_H 240
#define GNOME_TFT_SCALE 3                              // one pixel of the gnome is 3 x 3 pixels of the screen
#define GNOME_TFT_ART_W (GNOME_TFT_W / GNOME_TFT_SCALE) // the screen is 45 gnome pixels wide: his world when it is the only screen
#define GNOME_TFT_GROUND 204                           // the snow's top edge, where his feet are
#define GNOME_TFT_GIFT_X 104                           // where a present lands (its middle, in screen pixels)
#define GNOME_TFT_MAX_PIXELS 8192                      // the largest rectangle gnome_tft_dirty hands out

typedef struct {
    int16_t x0, y0, x1, y1; // inclusive
} gnome_rect_t;

enum { GIFT_NONE = 0, GIFT_FALL, GIFT_REST, GIFT_POP };

typedef struct {
    // the present
    uint8_t  gift_state;
    uint8_t  gift_layer;
    int32_t  gift_h;  // pixels above its place, in sixteenths
    int32_t  gift_v;  // pixels a second downwards, in sixteenths
    uint16_t gift_ms; // time in the state
    // what changed since the last frame, so what has to be drawn again
    uint8_t      last_layer;
    uint8_t      last_anim;
    uint8_t      last_flags;
    bool         first;
    bool         gift_dirty, badge_dirty, mods_dirty, locks_dirty;
    gnome_rect_t prev_gnome, prev_gift;
} gnome_tft_t;

void gnome_tft_init(gnome_tft_t *t);

// Moves the present and notes what changed. Call once a frame, with the state the gnome is in.
void gnome_tft_step(gnome_tft_t *t, const gnome_state_t *s, uint16_t dt_ms);

// The rectangles to draw again for this frame (none bigger than GNOME_TFT_MAX_PIXELS), at most `max`; the first frame, the whole screen.
int gnome_tft_dirty(gnome_tft_t *t, const gnome_state_t *s, gnome_rect_t *out, int max);

// Draws what is in the rectangle r into buf, (r.x1 - r.x0 + 1) * (r.y1 - r.y0 + 1) pixels, row by row.
void gnome_tft_render(uint16_t *buf, gnome_rect_t r, const gnome_tft_t *t, const gnome_state_t *s);
