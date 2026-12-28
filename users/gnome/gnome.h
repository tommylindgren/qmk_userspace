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
    // the gestures he makes when he stops in the middle of a screen (and WAVE, which is also what a change of layer gets)
    GNOME_TIP,     // tips his hat
    GNOME_BOW,
    GNOME_DANCE,
    GNOME_CHEER,   // both arms up, hopping
    GNOME_YAWN,    // yawns and stretches
    GNOME_LOOK,    // turns to look the other way and back
    GNOME_JUGGLE,  // three snowballs
    GNOME_ANGRY,   // a present has landed on his head: stars, then a shaken fist
};

enum gnome_flag {
    GNOME_F_CAPS  = 1 << 0,
    GNOME_F_SHIFT = 1 << 1,
    GNOME_F_CTRL  = 1 << 2,
    GNOME_F_ALT   = 1 << 3,
    GNOME_F_GUI   = 1 << 4,
    GNOME_F_NUM   = 1 << 5,  // Num Lock and Scroll Lock: only a colour screen shows them
    GNOME_F_SCROLL = 1 << 6,
};

// The 3 x 5 pixel font the screens use for digits and a few letters: five rows of three bits, the leftmost the highest. Glyphs 0-7 are the
// digits; GNOME_G_C, _A, _G, _S and _Z are the letters.
enum { GNOME_G_C = 8, GNOME_G_A = 9, GNOME_G_G = 10, GNOME_G_S = 11, GNOME_G_Z = 12, GNOME_GLYPHS = 13 };
extern const uint8_t gnome_font3x5[GNOME_GLYPHS][5];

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
    uint8_t       gesture_idx;  // which gesture comes next
    uint16_t      gesture_ms;   // how long the one he is making lasts
    uint8_t       look_flips;   // how often a look has turned him round
    int16_t       gift_x;       // where a present lands, in his pixels (-1: none ever does); one that lands on him makes him angry
    uint16_t      hit_ms;       // a present is on its way down on to him: this long until it lands
    // the world he walks in, in his own pixels: one or two screens with forest between them
    int16_t       screen_w;  // the width of a screen
    int16_t       world_w;   // the whole width: screen_w for a single screen
    int16_t       turn_margin; // how far past an end he walks before he turns, out of sight
    int16_t       sleep_margin; // he lies down to sleep only this far inside a screen's edges, where he can be seen
    uint8_t       screens;   // 1 or 2
} gnome_sim_t;

void gnome_sim_init(gnome_sim_t *g); // the two OLEDs of GNOME_SCREEN_W pixels with GNOME_GAP between them
void gnome_sim_init_single(gnome_sim_t *g, int screen_w, int turn_margin, int sleep_margin); // one screen, a screen_w pixels wide
void gnome_sim_set_gift(gnome_sim_t *g, int art_x); // presents land at this x: if he stands there when one drops, it lands on his head
void gnome_sim_key(gnome_sim_t *g, bool encoder); // a key (or an encoder turn) was pressed
void gnome_sim_step(gnome_sim_t *g, uint16_t dt_ms, uint8_t layer, uint8_t flags);
