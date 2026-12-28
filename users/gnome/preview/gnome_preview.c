// SPDX-License-Identifier: GPL-2.0-or-later
//
// Draws the gnome's scene on a computer, no keyboard needed. Prints one 32 x 128 screen per line group:
//   cc -std=c99 -I.. -o gnome_preview gnome_preview.c ../gnome.c && ./gnome_preview > frames.txt && python3 -I sheet.py frames.txt out.png
// Each scene is "name x dir anim frame layer flags height"; it draws the left screen, then the right one.

#include <stdio.h>
#include <string.h>
#include "gnome.h"

static uint8_t screen[GNOME_SCREEN_H][GNOME_SCREEN_W];

static void plot(uint8_t x, uint8_t y, bool on) { screen[y][x] = on ? 1 : 0; }

static void dump(const char *name, bool right) {
    printf("@%s %s\n", name, right ? "R" : "L");
    for (int y = 0; y < GNOME_SCREEN_H; y++) {
        for (int x = 0; x < GNOME_SCREEN_W; x++) putchar(screen[y][x] ? '#' : '.');
        putchar('\n');
    }
}

int main(void) {
    struct { const char *name; int x, dir, anim, frame, layer, flags, height; } scenes[] = {
        {"walk0", 16, 0, GNOME_WALK, 0, 0, 0, 0},
        {"walk1", 16, 0, GNOME_WALK, 2, 0, 0, 0},
        {"walk2", 16, 0, GNOME_WALK, 4, 0, 0, 0},
        {"walkback", 16, 1, GNOME_WALK, 2, 1, 0, 0},
        {"run", 16, 0, GNOME_RUN, 1, 0, 0, 0},
        {"wave0", 16, 0, GNOME_WAVE, 0, 2, 0, 0},
        {"wave1", 16, 0, GNOME_WAVE, 3, 2, 0, 0},
        {"sleep", 14, 0, GNOME_SLEEP, 5, 0, 0, 0},
        {"startle", 16, 0, GNOME_STARTLE, 0, 0, 0, 0},
        {"jump", 16, 0, GNOME_JUMP, 0, 0, 0, 7},
        {"caps_mods", 16, 0, GNOME_WALK, 2, 3, GNOME_F_CAPS | GNOME_F_SHIFT | GNOME_F_GUI, 0},
        {"tip", 16, 0, GNOME_TIP, 3, 0, 0, 0},
        {"bow", 16, 0, GNOME_BOW, 3, 0, 0, 0},
        {"dance", 16, 0, GNOME_DANCE, 1, 0, 0, 0},
        {"cheer", 16, 0, GNOME_CHEER, 2, 0, 0, 9},
        {"yawn", 16, 0, GNOME_YAWN, 5, 0, 0, 0},
        {"look", 16, 1, GNOME_LOOK, 1, 0, 0, 0},
        {"juggle", 16, 0, GNOME_JUGGLE, 2, 0, 0, 0},
    };
    for (unsigned i = 0; i < sizeof(scenes) / sizeof(scenes[0]); i++) {
        gnome_state_t s = {(int16_t)scenes[i].x, (uint8_t)scenes[i].dir, (uint8_t)scenes[i].anim, (uint8_t)scenes[i].frame,
                           (uint8_t)scenes[i].layer, (uint8_t)scenes[i].flags, (int8_t)scenes[i].height};
        memset(screen, 0, sizeof screen);
        gnome_render(&s, false, plot);
        dump(scenes[i].name, false);
    }
    // the same gnome on the right screen
    gnome_state_t r = {GNOME_WORLD_W - 16, 0, GNOME_WAVE, 3, 1, 0, 0};
    memset(screen, 0, sizeof screen);
    gnome_render(&r, true, plot);
    dump("right_wave", true);
    return 0;
}
