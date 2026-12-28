// SPDX-License-Identifier: GPL-2.0-or-later
//
// The gnome himself. See gnome_figure.h. No QMK in here.

#include "gnome_figure.h"

typedef struct {
    int gx, gy, d; // feet x, ground row, facing: +1 right, -1 left
} pose_t;

static gnome_fig_put_fn F_put;
static int              F_pass;

static void gp(const pose_t *p, int dx, int dy, uint8_t ink) { // in the gnome's own axes: dx forwards, dy up
    F_put(p->gx + p->d * dx, p->gy - dy, ink, F_pass);
}

static void gr(const pose_t *p, int dx0, int dy0, int dx1, int dy1, uint8_t ink) { // filled, inclusive
    for (int dy = dy0; dy <= dy1; dy++)
        for (int dx = dx0; dx <= dx1; dx++) gp(p, dx, dy, ink);
}

static void gline(const pose_t *p, int x0, int y0, int x1, int y1, uint8_t ink) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1; // negative
    int err = dx + dy;
    for (;;) {
        gp(p, x0, y0, ink);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void garm(const pose_t *p, int x0, int y0, int x1, int y1) { // an arm: a sleeve with a dark edge each side
    gline(p, x0 - 1, y0, x1 - 1, y1, INK_ARMEDGE);
    gline(p, x0 + 1, y0, x1 + 1, y1, INK_ARMEDGE);
    gline(p, x0, y0, x1, y1, INK_SLEEVE);
}

static void draw_standing(const pose_t *p, const gnome_state_t *s, int phase, bool run, bool lantern, bool wave, bool startle) {
    static const int8_t swing[4] = {0, 3, 0, -3};
    static const int8_t sway[4]  = {0, 1, 0, -1};
    int                  amp     = run ? 1 : 0;
    int                  sa      = swing[phase & 3] + (swing[phase & 3] > 0 ? amp : (swing[phase & 3] < 0 ? -amp : 0));
    int                  bob     = (phase & 1) == 0 ? 1 : 0;
    if (s->height > 0) bob = 0;
    int lean = run ? 1 : 0; // the upper body leans forwards when running (drawn shifted by one)

    // legs and boots
    int ca = -1 + sa, cb = 1 - sa;
    if (s->height > 0) { ca = -1; cb = 2; } // tucked while jumping
    int lift = s->height > 0 ? 2 : 0;
    gr(p, ca - 1, 2 + lift, ca, 5, INK_TROUSERS);
    gr(p, cb - 1, 2 + lift, cb, 5, INK_TROUSERS);
    gr(p, ca - 1, lift, ca + 1, 1 + lift, INK_BOOT);
    gr(p, cb - 1, lift, cb + 1, 1 + lift, INK_BOOT);

    // the body: a coat, a solid shoulder line and belt
    int b0 = 6 + bob, b1 = 13 + bob;
    gr(p, -3 + lean, b0, 3 + lean, b1, INK_COAT);
    gr(p, -3 + lean, b1, 3 + lean, b1, INK_COATLINE);
    gr(p, -3 + lean, 8 + bob, 3 + lean, 8 + bob, INK_BELT);
    gp(p, 1 + lean, 8 + bob, INK_BUCKLE);

    // the beard: hanging from the face
    gr(p, 0 + lean, 13 + bob, 4 + lean, 13 + bob, INK_BEARD);
    gr(p, 0 + lean, 12 + bob, 4 + lean, 12 + bob, INK_BEARD);
    gr(p, 1 + lean, 11 + bob, 4 + lean, 11 + bob, INK_BEARD);
    gr(p, 1 + lean, 10 + bob, 3 + lean, 10 + bob, INK_BEARD);
    gr(p, 2 + lean, 9 + bob, 3 + lean, 9 + bob, INK_BEARD);

    // the head: a face, a nose, an eye
    gr(p, -2 + lean, 15 + bob, 3 + lean, 18 + bob, INK_FACE);
    gr(p, 4 + lean, 16 + bob, 5 + lean, 17 + bob, INK_NOSE);
    gr(p, 0 + lean, 14 + bob, 4 + lean, 14 + bob, INK_MOUTH); // between face and beard
    gp(p, 2 + lean, 17 + bob, INK_EYE);
    if (startle) { gp(p, 2 + lean, 18 + bob, INK_EYE); gp(p, 2 + lean, 17 + bob, INK_EYE); }

    // the hat: a cone, drooping at the tip; a band of cloth under the brim
    int hb = 19 + bob, sw = sway[(s->frame / 2) & 3];
    static const int8_t hat[12][2] = {{-4, 5}, {-4, 4}, {-3, 4}, {-3, 3}, {-3, 2}, {-3, 2}, {-3, 1}, {-4, 0}, {-4, -1}, {-5, -2}, {-6, -3}, {-7, -5}};
    for (int k = 0; k < 12; k++) gr(p, hat[k][0] + lean + (k >= 8 ? sw : 0), hb + k, hat[k][1] + lean + (k >= 8 ? sw : 0), hb + k, INK_HAT);
    gr(p, -2 + lean, hb + 2, 2 + lean, hb + 2, INK_BAND);
    gr(p, -2 + lean, hb + 1, 3 + lean, hb + 1, INK_HAT);

    // arms
    int armswing = -sa;
    if (wave) {
        int wv = (s->frame / 3) & 1;
        garm(p, 3 + lean, 12 + bob, 6 + lean, 21 + bob + wv);
        gr(p, 5 + lean, 22 + bob + wv, 7 + lean, 23 + bob + wv, INK_MITTEN);
    } else {
        garm(p, 3 + lean, 12 + bob, 3 + lean + armswing, 7 + bob);
    }
    // the lantern, in the other hand
    if (lantern) {
        garm(p, -3 + lean, 12 + bob, -5 + lean - armswing / 2, 8 + bob);
        int lx = -7 + lean - armswing / 2, ly = 2 + bob;
        gr(p, lx, ly, lx + 3, ly + 5, INK_LANTERN);
        gr(p, lx + 1, ly + 1, lx + 2, ly + 4, INK_LANTERN_GLASS);
        if ((s->frame / 2) & 1) gr(p, lx + 1, ly + 2, lx + 2, ly + 3, INK_FLAME); // the flame flickers
        else gp(p, lx + 1, ly + 3, INK_FLAME);
        gr(p, lx + 1, ly + 6, lx + 2, ly + 6, INK_LANTERN); // the handle
    }
    if (startle) { // "!"
        gr(p, 0, hb + 11, 0, hb + 14, INK_EXCLAIM);
        gp(p, 0, hb + 9, INK_EXCLAIM);
    }
}

static void draw_sleeping(const pose_t *p, const gnome_state_t *s) { // lying on the ground
    gr(p, -11, 0, -9, 3, INK_BOOT);          // boots up in the air
    gr(p, -9, 0, -5, 2, INK_TROUSERS);       // legs
    gr(p, -5, 0, 1, 4, INK_COAT);            // body
    gr(p, -5, 4, 1, 4, INK_COATLINE);
    gr(p, 0, 0, 3, 2, INK_BEARD);            // beard
    gr(p, 2, 1, 6, 5, INK_FACE);             // head
    gr(p, 7, 2, 8, 3, INK_NOSE);             // nose
    gr(p, 4, 4, 5, 4, INK_EYE);              // closed eye
    gr(p, 1, 6, 6, 6, INK_HAT);              // the hat, lying back
    gr(p, 1, 7, 5, 7, INK_HAT);
    gr(p, 2, 8, 5, 8, INK_HAT);
    gr(p, 3, 9, 5, 9, INK_HAT);
    gr(p, 5, 10, 7, 10, INK_HAT);
    gr(p, 8, 9, 9, 9, INK_HAT);              // the tip falls forward
    // z z z, rising: a z is 3 wide and 5 tall, anchored on the screen, not mirrored
    static const uint8_t z_rows[5] = {7, 1, 2, 4, 7};
    for (int i = 0; i < 3; i++) {
        int t  = (s->frame / 4 + i * 5) % 15;
        int zx = 4 + i * 2 + t / 5, zy = 12 + t;
        if (t < 13) {
            int x0 = p->gx + p->d * zx - 1, y0 = p->gy - zy - 4;
            for (int r = 0; r < 5; r++)
                for (int c = 0; c < 3; c++)
                    if (z_rows[r] & (4 >> c)) F_put(x0 + c, y0 + r, INK_Z, F_pass);
        }
    }
}

void gnome_figure_draw(const gnome_state_t *s, int gx, int gy, gnome_fig_put_fn put) {
    pose_t p;
    p.gx  = gx;
    p.gy  = gy;
    p.d   = s->dir ? -1 : 1;
    F_put = put;
    for (int pass = 0; pass < 2; pass++) {
        F_pass   = pass;
        bool run = s->anim == GNOME_RUN;
        int  ph  = run ? s->frame : s->frame / 2;
        if (s->anim == GNOME_SLEEP) draw_sleeping(&p, s);
        else
            draw_standing(&p, s, (s->anim == GNOME_WAVE || s->anim == GNOME_STARTLE || s->anim == GNOME_JUMP) ? 0 : ph, run, (s->flags & GNOME_F_CAPS) != 0,
                          s->anim == GNOME_WAVE, s->anim == GNOME_STARTLE);
    }
}
