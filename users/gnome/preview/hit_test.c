// SPDX-License-Identifier: GPL-2.0-or-later
//
// A present dropped on his head: he walks to where presents land, a layer is entered, and the frames are followed until he has calmed down. Writes
// pictures of some of the moments (as tft_check does) and checks the rectangles against a full picture on the way:
//   cc -std=c99 -I.. -o hit_test hit_test.c ../gnome.c ../gnome_figure.c ../gnome_tft.c && ./hit_test hit.rgb
#include <stdio.h>
#include <string.h>

#include "gnome_tft.h"

#define W GNOME_TFT_W
#define H GNOME_TFT_H
static uint16_t kept[W * H], full[W * H], buf[GNOME_TFT_MAX_PIXELS];

static void blit(uint16_t *screen, gnome_rect_t r, const uint16_t *src) {
    int w = r.x1 - r.x0 + 1;
    for (int y = r.y0; y <= r.y1; y++) memcpy(screen + y * W + r.x0, src + (y - r.y0) * w, (size_t)w * 2);
}

int main(int argc, char **argv) {
    FILE *pics = argc > 1 ? fopen(argv[1], "wb") : NULL;
    gnome_sim_t g;
    gnome_sim_init_single(&g, GNOME_TFT_ART_W, 22, 14);
    gnome_sim_set_gift(&g, GNOME_TFT_GIFT_X / GNOME_TFT_SCALE);
    gnome_tft_t t;
    gnome_tft_init(&t);
    // put him just left of the landing place, walking right, so he is under it when it lands
    g.s.x = 33 - 3; g.x16 = g.s.x * 16; g.s.dir = 0; g.waved = 3;
    int layer = 0, last_anim = -1, bad = 0, drop_at = -1, hit_at = -1;
    for (int ms = 0, frame = 0; ms < 9000; ms += 66, frame++) {
        if (ms == 330) { layer = 2; drop_at = ms; }
        gnome_sim_step(&g, 66, (uint8_t)layer, 0);
        gnome_tft_step(&t, &g.s, 66);
        gnome_rect_t rects[16];
        int          n = gnome_tft_dirty(&t, &g.s, rects, 16);
        for (int i = 0; i < n; i++) { gnome_tft_render(buf, rects[i], &t, &g.s); blit(kept, rects[i], buf); }
        for (int y = 0; y < H; y += 40) { gnome_rect_t r = {0, (int16_t)y, W - 1, (int16_t)(y + 39 < H ? y + 39 : H - 1)}; gnome_tft_render(buf, r, &t, &g.s); blit(full, r, buf); }
        if (memcmp(kept, full, sizeof kept)) bad++;
        if (g.s.anim != last_anim) {
            printf("%5.2fs  anim %d  x %2d  gift %s h=%3d\n", ms / 1000.0, g.s.anim, g.s.x, t.gift_state == GIFT_FALL ? "falling" : t.gift_state == GIFT_REST ? "resting" : t.gift_state == GIFT_POP ? "popping" : "none   ", (int)(t.gift_h >> 4));
            if (g.s.anim == GNOME_ANGRY && hit_at < 0) hit_at = ms;
            last_anim = g.s.anim;
        }
        // the moments: just before it lands, as it hits, dizzy, the fist, the fist again
        static const int at[] = {-1, 0, 130, 400, 1500, 1700};
        if (pics && hit_at >= 0) for (unsigned k = 1; k < sizeof(at) / sizeof(at[0]); k++) if (ms - hit_at >= at[k] && ms - hit_at < at[k] + 66) fwrite(full, 2, sizeof full / 2, pics);
        if (pics && ms == 264) fwrite(full, 2, sizeof full / 2, pics);
    }
    printf("drop at %.2fs, hit at %.2fs; %d frames with leftovers\n", drop_at / 1000.0, hit_at / 1000.0, bad);
    if (pics) fclose(pics);
    return bad ? 1 : 0;
}
