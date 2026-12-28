// SPDX-License-Identifier: GPL-2.0-or-later
//
// The gnome himself: his shape in every pose, drawn through a callback that says what each pixel is (hat, beard, coat...), so that one
// drawing serves a 1-bit OLED (gnome.c) and a colour screen (gnome_tft.c). Plain C, no QMK.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gnome.h"

// What a pixel of the gnome is. A 1-bit screen lights most of them, carves some (a darker pixel in a lit area) and dithers the coat;
// a colour screen gives each its colour.
enum gnome_ink {
    INK_BOOT = 0,
    INK_TROUSERS,
    INK_COAT,       // dithered on a 1-bit screen
    INK_COATLINE,   // the shoulders: a line along the coat's top
    INK_BELT,
    INK_BUCKLE,     // carved on a 1-bit screen
    INK_BEARD,
    INK_FACE,
    INK_NOSE,
    INK_EYE,        // carved
    INK_MOUTH,      // carved: the line between face and beard
    INK_HAT,
    INK_BAND,       // carved: the band of cloth round the hat
    INK_SLEEVE,
    INK_ARMEDGE,    // carved: the dark edge that sets an arm off the coat
    INK_MITTEN,
    INK_LANTERN,
    INK_LANTERN_GLASS, // carved
    INK_FLAME,
    INK_EXCLAIM,    // the "!" of a gnome woken up
    INK_Z,          // a z of his sleep
    INK_BALL,       // a snowball he juggles
    INK_STAR,       // a star that circles his head when he has been hit
    INK_ANGER,      // the mark of anger above him
    INK_COUNT
};

// Called for each pixel: (x, y) in the gnome's own pixels with his feet at (gx, gy) as given to gnome_figure_draw. `pass` is 0 for the first
// pass (the outline round the figure, for a screen that wants one) and 1 for the second (the pixels themselves); the figure is drawn in both
// passes, in the same order.
typedef void (*gnome_fig_put_fn)(int x, int y, uint8_t ink, int pass);

// Whether he carries his lantern now: Caps Lock is on and he has a hand free (not while he dances, cheers, yawns or juggles, nor asleep).
bool gnome_figure_lantern(const gnome_state_t *s);

// Draws the gnome as the state describes him (his pose, direction, height above the ground, lantern while Caps Lock is on).
void gnome_figure_draw(const gnome_state_t *s, int gx, int gy, gnome_fig_put_fn put);
