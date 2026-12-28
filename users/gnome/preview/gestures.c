// SPDX-License-Identifier: GPL-2.0-or-later
//
// Pictures of every gesture, five ticks of each, on the colour screen: a picture is a whole 135 x 240 screen, written in the same way tft_check writes them.
//   cc -std=c99 -I.. -o gestures gestures.c ../gnome.c ../gnome_figure.c ../gnome_tft.c && ./gestures gestures.rgb
//   python3 -I sheet_rgb.py gestures.rgb out.png 0 10 70 214 3 24 112 5       # first, how many, rows y0..y1, scale, columns x0..x1, pictures a row
#include <stdio.h>
#include <string.h>

#include "gnome_tft.h"

static uint16_t full[GNOME_TFT_W * GNOME_TFT_H], buf[GNOME_TFT_MAX_PIXELS];

int main(int argc, char **argv) {
    FILE *out = argc > 1 ? fopen(argv[1], "wb") : NULL;
    if (!out) return 1;
    static const struct { const char *name; int anim; int ticks[5]; int heights[5]; int dir[5]; } g[] = {
        {"wave", GNOME_WAVE, {0, 3, 6, 9, 12}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
        {"tip", GNOME_TIP, {0, 1, 2, 4, 5}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
        {"bow", GNOME_BOW, {0, 1, 2, 3, 5}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
        {"dance", GNOME_DANCE, {0, 1, 2, 3, 4}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
        {"cheer", GNOME_CHEER, {0, 1, 2, 3, 4}, {0, 5, 9, 5, 0}, {0, 0, 0, 0, 0}},
        {"yawn", GNOME_YAWN, {0, 2, 4, 6, 8}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
        {"look", GNOME_LOOK, {0, 1, 2, 3, 4}, {0, 0, 0, 0, 0}, {0, 1, 1, 0, 0}},
        {"juggle", GNOME_JUGGLE, {0, 1, 2, 3, 4}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
        {"angry", GNOME_ANGRY, {0, 1, 4, 5, 8}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
    };
    gnome_tft_t t;
    for (unsigned i = 0; i < sizeof(g) / sizeof(g[0]); i++)
        for (int k = 0; k < 5; k++) {
            gnome_state_t s = {GNOME_TFT_ART_W / 2, (uint8_t)g[i].dir[k], (uint8_t)g[i].anim, (uint8_t)g[i].ticks[k], 0, 0, (int8_t)g[i].heights[k]};
            gnome_tft_init(&t);
            for (int y = 0; y < GNOME_TFT_H; y += 40) {
                gnome_rect_t r = {0, (int16_t)y, GNOME_TFT_W - 1, (int16_t)(y + 39 < GNOME_TFT_H ? y + 39 : GNOME_TFT_H - 1)};
                gnome_tft_render(buf, r, &t, &s);
                for (int yy = r.y0; yy <= r.y1; yy++) memcpy(full + yy * GNOME_TFT_W, buf + (yy - r.y0) * GNOME_TFT_W, GNOME_TFT_W * 2);
            }
            fwrite(full, 2, sizeof full / 2, out);
        }
    // and the tags: every modifier and lock on, then none
    static const uint8_t flagsets[2] = {GNOME_F_CAPS | GNOME_F_NUM | GNOME_F_SCROLL | GNOME_F_SHIFT | GNOME_F_CTRL | GNOME_F_ALT | GNOME_F_GUI, 0};
    for (int k = 0; k < 2; k++) {
        gnome_state_t s = {GNOME_TFT_ART_W / 2, 0, GNOME_WALK, 0, 3, flagsets[k], 0};
        gnome_tft_init(&t);
        t.gift_state = GIFT_REST;
        t.gift_layer = 3;
        for (int y = 0; y < GNOME_TFT_H; y += 40) {
            gnome_rect_t r = {0, (int16_t)y, GNOME_TFT_W - 1, (int16_t)(y + 39 < GNOME_TFT_H ? y + 39 : GNOME_TFT_H - 1)};
            gnome_tft_render(buf, r, &t, &s);
            for (int yy = r.y0; yy <= r.y1; yy++) memcpy(full + yy * GNOME_TFT_W, buf + (yy - r.y0) * GNOME_TFT_W, GNOME_TFT_W * 2);
        }
        fwrite(full, 2, sizeof full / 2, out);
    }
    fclose(out);
    return 0;
}
