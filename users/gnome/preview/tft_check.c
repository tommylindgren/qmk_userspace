// SPDX-License-Identifier: GPL-2.0-or-later
//
// Checks the colour screen's drawing without a keyboard. Runs the simulation for minutes of made-up typing, encoder turns, layer changes, Caps Lock
// and modifiers, and every frame draws it twice: the way the keyboard does (only the rectangles that changed, into a screen that is kept) and in full.
// If the two differ, a rectangle was too small and left something behind. Also writes some pictures:
//   cc -std=c99 -I.. -o tft_check tft_check.c ../gnome.c ../gnome_figure.c ../gnome_tft.c && ./tft_check pictures.rgb
//   python3 -I sheet_rgb.py pictures.rgb out.png
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gnome_tft.h"

#define W GNOME_TFT_W
#define H GNOME_TFT_H

static uint16_t kept[W * H], full[W * H], buf[GNOME_TFT_MAX_PIXELS];

static void blit(uint16_t *screen, gnome_rect_t r, const uint16_t *src) {
    int w = r.x1 - r.x0 + 1;
    for (int y = r.y0; y <= r.y1; y++) memcpy(screen + y * W + r.x0, src + (y - r.y0) * w, (size_t)w * 2);
}

static void render_full(const gnome_tft_t *t, const gnome_state_t *s) {
    for (int y = 0; y < H; y += 40) {
        gnome_rect_t r = {0, (int16_t)y, W - 1, (int16_t)(y + 39 < H ? y + 39 : H - 1)};
        gnome_tft_render(buf, r, t, s);
        blit(full, r, buf);
    }
}

static FILE *pics;

static void snapshot(const gnome_tft_t *t, const gnome_state_t *s) { // one full picture to the file: pixels as 16-bit big-endian RGB565 (already in screen byte order)
    if (!pics) return;
    render_full(t, s);
    fwrite(full, 2, (size_t)W * H, pics);
}

int main(int argc, char **argv) {
    pics = argc > 1 ? fopen(argv[1], "wb") : NULL;
    gnome_sim_t g;
    gnome_sim_init_single(&g, GNOME_TFT_ART_W, 22, 14);
    gnome_sim_set_gift(&g, GNOME_TFT_GIFT_X / GNOME_TFT_SCALE); // presents land where he may stand: some land on his head
    unsigned long hits = 0;
    uint8_t       prev_anim = 0;
    gnome_tft_t t;
    gnome_tft_init(&t);
    srand(7);
    unsigned long frames = 0, bad = 0, pixels_sent = 0;
    uint8_t layer = 0, flags = 0;
    int shown = 0;
    for (uint32_t ms = 0; ms < 400000; ms += 66) {
        // what the "user" does
        if (ms > 20000 && ms < 24000 && rand() % 3 == 0) gnome_sim_key(&g, false);       // typing hard
        if (ms > 60000 && ms < 90000 && rand() % 40 == 0) gnome_sim_key(&g, false);      // now and then
        if (rand() % 400 == 0) gnome_sim_key(&g, true);                                  // an encoder turn
        if (rand() % 300 == 0) layer = (uint8_t)(layer == 0 ? 1 + rand() % 7 : (rand() % 3 == 0 ? 0 : 1 + rand() % 7));
        if (rand() % 250 == 0) flags ^= GNOME_F_CAPS;
        if (rand() % 200 == 0) flags ^= (uint8_t)(1 << (1 + rand() % 4));              // a modifier
        if (rand() % 500 == 0) flags ^= GNOME_F_NUM;
        if (rand() % 700 == 0) flags ^= GNOME_F_SCROLL;
        if (ms > 150000 && ms < 200000) { /* let him fall asleep */ }
        else if (ms >= 200000 && ms < 200100) gnome_sim_key(&g, false);

        gnome_sim_step(&g, 66, layer, flags);
        if (g.s.anim == GNOME_ANGRY && prev_anim != GNOME_ANGRY) hits++;
        prev_anim = g.s.anim;
        gnome_tft_step(&t, &g.s, 66);
        gnome_rect_t rects[16];
        int          n = gnome_tft_dirty(&t, &g.s, rects, 16);
        for (int i = 0; i < n; i++) {
            int w = rects[i].x1 - rects[i].x0 + 1, h = rects[i].y1 - rects[i].y0 + 1;
            if (w * h > GNOME_TFT_MAX_PIXELS) { printf("rectangle too big: %d x %d\n", w, h); return 1; }
            gnome_tft_render(buf, rects[i], &t, &g.s);
            blit(kept, rects[i], buf);
            pixels_sent += (unsigned long)w * h;
        }
        render_full(&t, &g.s);
        frames++;
        if (memcmp(kept, full, sizeof kept) != 0) {
            bad++;
            if (bad <= 3) {
                int first = -1, count = 0;
                for (int i = 0; i < W * H; i++) if (kept[i] != full[i]) { if (first < 0) first = i; count++; }
                printf("frame %lu (t=%.1fs): %d pixels differ, the first at (%d,%d); anim %d, x %d, layer %d, gift state %d\n", frames, ms / 1000.0, count,
                       first % W, first / W, g.s.anim, g.s.x, g.s.layer, t.gift_state);
            }
        }
        // pictures at moments worth seeing
        static const struct { uint32_t at; } moments[] = {{500}, {3000}, {20800}, {40000}, {100000}, {170000}, {220000}, {300000}};
        for (unsigned m = 0; m < sizeof(moments) / sizeof(moments[0]); m++)
            if (ms <= moments[m].at && moments[m].at < ms + 66) { snapshot(&t, &g.s); shown++; }
    }
    printf("%lu frames, %lu with leftovers; on average %lu pixels sent a frame (a whole screen is %d); %d pictures written; a present landed on him %lu times\n", frames, bad, pixels_sent / frames, W * H, shown, hits);
    if (pics) fclose(pics);
    return bad ? 1 : 0;
}
