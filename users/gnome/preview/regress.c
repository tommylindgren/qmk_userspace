// SPDX-License-Identifier: GPL-2.0-or-later
//
// A regression check for the 1-bit renderer: draws a grid of states on both screens and prints a hash of each picture. Run before and after a
// change to the drawing; if the lines differ, a picture changed:
//   cc -std=c99 -I.. -o regress regress.c ../gnome.c ../gnome_figure.c && ./regress > hashes.txt
#include <stdio.h>
#include <string.h>
#include "gnome.h"

static uint8_t screen[GNOME_SCREEN_H][GNOME_SCREEN_W];
static void    plot(uint8_t x, uint8_t y, bool on) { screen[y][x] = on ? 1 : 0; }

static uint32_t hash(void) {
    uint32_t h = 2166136261u;
    for (int y = 0; y < GNOME_SCREEN_H; y++)
        for (int x = 0; x < GNOME_SCREEN_W; x++) h = (h ^ screen[y][x]) * 16777619u;
    return h;
}

int main(void) {
    static const uint8_t flagsets[] = {0, GNOME_F_CAPS, GNOME_F_SHIFT | GNOME_F_GUI, GNOME_F_CAPS | GNOME_F_CTRL | GNOME_F_ALT};
    unsigned count = 0;
    for (int right = 0; right < 2; right++)
        for (int anim = 0; anim <= GNOME_JUMP; anim++)
            for (int dir = 0; dir < 2; dir++)
                for (int frame = 0; frame < 12; frame++)
                    for (int fl = 0; fl < 4; fl++)
                        for (int height = 0; height <= 8; height += 4)
                            for (int layer = 0; layer < 8; layer += 3) {
                                int x = right ? GNOME_WORLD_W - 16 + (frame - 6) : 16 + (frame - 6);
                                gnome_state_t s = {(int16_t)x, (uint8_t)dir, (uint8_t)anim, (uint8_t)frame, (uint8_t)layer, flagsets[fl], (int8_t)height};
                                memset(screen, 0, sizeof screen);
                                gnome_render(&s, right != 0, plot);
                                printf("%d %d %d %d %d %d %d: %08x\n", right, anim, dir, frame, fl, height, layer, hash());
                                count++;
                            }
    fprintf(stderr, "%u pictures\n", count);
    return 0;
}
