// SPDX-License-Identifier: GPL-2.0-or-later
//
// The gnome himself. See gnome_figure.h. No QMK in here.

#include "gnome_figure.h"

typedef struct {
    int gx, gy, d; // feet x, ground row, facing: +1 right, -1 left
    int shear, drop; // a bow: what is above the hips leans forwards (shear) and sinks (drop), the more the higher it is; at the head, so many pixels
} pose_t;

static gnome_fig_put_fn F_put;
static int              F_pass;

#define HIPS 6    // the row of his hips: above it a bow bends him
#define TORSO 22  // from the hips to the tip of the hat, about

static void gp(const pose_t *p, int dx, int dy, uint8_t ink) { // in the gnome's own axes: dx forwards, dy up
    int h = dy - HIPS;
    if (h > 0 && (p->shear || p->drop)) {
        dx += p->shear * h / TORSO;
        dy -= p->drop * h / TORSO;
    }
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

// Which gestures leave him a hand free, so no lantern: those that use both arms.
bool gnome_figure_lantern(const gnome_state_t *s) {
    if (!(s->flags & GNOME_F_CAPS)) return false;
    return s->anim != GNOME_SLEEP && s->anim != GNOME_DANCE && s->anim != GNOME_CHEER && s->anim != GNOME_YAWN && s->anim != GNOME_JUGGLE;
}

static int pick(const int8_t *table, int n, int i) { return table[i < 0 ? 0 : (i >= n ? n - 1 : i)]; }

static void draw_standing(const pose_t *p0, const gnome_state_t *s, int phase, bool run, bool lantern, bool wave, bool startle) {
    pose_t pb = *p0; // a copy, so that a bow can bend it
    const pose_t *p = &pb;
    static const int8_t swing[4] = {0, 3, 0, -3};
    static const int8_t sway[4]  = {0, 1, 0, -1};
    const int            gest    = s->anim;
    const int            t       = s->frame; // for a gesture: the ticks since it began (the simulation restarts the count)
    int                  amp     = run ? 1 : 0;
    int                  sa      = swing[phase & 3] + (swing[phase & 3] > 0 ? amp : (swing[phase & 3] < 0 ? -amp : 0));
    int                  bob     = (phase & 1) == 0 ? 1 : 0;
    if (s->height > 0) bob = 0;
    int lean = run ? 1 : 0; // the upper body leans forwards when running (drawn shifted by one)

    // the arms, as they hang when he walks; a gesture changes them, the hat, the face and the posture
    int  armswing = -sa;
    int  fhx = 3 + armswing, fhy = 7; // the front hand
    int  bhx = -5 - armswing / 2, bhy = 8; // the back hand, the one that carries the lantern
    bool mitten_f = false, mitten_b = false, back_free = false;
    int  hatlift = 0;
    bool squint = false, mouth_open = false, brow = false, stars = false, anger = false;
    int  squint_y = 17; // the row of the shut eyes
    if (wave) {
        fhx = 6;
        fhy = 21 + ((s->frame / 3) & 1);
        mitten_f = true;
    }
    switch (gest) {
        case GNOME_TIP: { // a hand to the hat brim, the hat lifted
            static const int8_t hx[7] = {4, 5, 6, 6, 6, 5, 4}, hy[7] = {16, 19, 21, 21, 21, 19, 16}, hl[7] = {0, 1, 2, 2, 2, 1, 0};
            fhx = pick(hx, 7, t);
            fhy = pick(hy, 7, t);
            hatlift = pick(hl, 7, t);
            mitten_f = t >= 1 && t <= 5;
            break;
        }
        case GNOME_BOW: { // the upper body tips forward from the hips and comes up again; the legs stay
            static const int8_t sh[7] = {0, 2, 6, 8, 6, 2, 0}, dr[7] = {0, 1, 3, 5, 3, 1, 0};
            pb.shear = pick(sh, 7, t);
            pb.drop  = pick(dr, 7, t);
            break;
        }
        case GNOME_DANCE: // a hop on every tick, the arms up in turn
            bob     = (t & 1) ? 2 : 0;
            back_free = true;
            fhx = (t & 1) ? 4 : 6;
            fhy = (t & 1) ? 13 : 21;
            bhx = (t & 1) ? -6 : -4;
            bhy = (t & 1) ? 21 : 13;
            mitten_f = !(t & 1);
            mitten_b = (t & 1);
            break;
        case GNOME_CHEER: // both arms up, eyes shut for joy
            back_free = true;
            fhx = 6; fhy = 25; bhx = -6; bhy = 25;
            mitten_f = mitten_b = true;
            squint = true;
            break;
        case GNOME_YAWN: { // the arms go up and out, the mouth opens, the eyes close
            int i = t < 10 ? t : 9;
            back_free = true;
            if (i >= 2 && i <= 7) { fhx = 7; fhy = 22; bhx = -7; bhy = 22; mitten_f = mitten_b = true; mouth_open = true; squint = i >= 3; squint_y = 18; }
            else { fhx = 5; fhy = 16; bhx = -5; bhy = 16; }
            break;
        }
        case GNOME_ANGRY:
            if (t < 4) { // hit: the hat knocked down over his eyes, stars circling it, swaying on his feet
                hatlift = -3;
                lean += (t & 1) ? 1 : -1;
                stars = true;
            } else {     // furious: a fist shaken, a foot stamped, a shout
                fhx = 6;
                fhy = 24 + ((t & 1) ? 1 : -1);
                mitten_f   = true;
                mouth_open = true;
                brow       = true;
                anger      = true;
                bob        = (t & 1) ? 0 : 1;
            }
            break;
        case GNOME_JUGGLE: // both hands in front of him, throwing in turn
            back_free = true;
            fhx = 9; fhy = 15 + (t & 1);
            bhx = 5; bhy = 15 + ((t + 1) & 1);
            mitten_f = mitten_b = true;
            break;
        default: break;
    }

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
    if (!squint) gp(p, 2 + lean, 17 + bob, INK_EYE);
    if (startle) { gp(p, 2 + lean, 18 + bob, INK_EYE); gp(p, 2 + lean, 17 + bob, INK_EYE); }
    if (squint) gr(p, 1 + lean, squint_y + bob, 3 + lean, squint_y + bob, INK_EYE);
    if (mouth_open) gr(p, 1 + lean, 15 + bob, 2 + lean, 16 + bob, INK_EYE);
    if (brow) gr(p, 1 + lean, 18 + bob, 3 + lean, 18 + bob, INK_EYE); // angry brows

    // the hat: a cone, drooping at the tip; a band of cloth under the brim; lifted when he tips it, with his forehead showing
    int hb = 19 + bob, sw = sway[(s->frame / 2) & 3];
    if (hatlift > 0) gr(p, -2 + lean, hb, 3 + lean, hb + hatlift - 1, INK_FACE);
    static const int8_t hat[12][2] = {{-4, 5}, {-4, 4}, {-3, 4}, {-3, 3}, {-3, 2}, {-3, 2}, {-3, 1}, {-4, 0}, {-4, -1}, {-5, -2}, {-6, -3}, {-7, -5}};
    for (int k = 0; k < 12; k++) gr(p, hat[k][0] + lean + (k >= 8 ? sw : 0), hb + hatlift + k, hat[k][1] + lean + (k >= 8 ? sw : 0), hb + hatlift + k, INK_HAT);
    gr(p, -2 + lean, hb + hatlift + 2, 2 + lean, hb + hatlift + 2, INK_BAND);
    gr(p, -2 + lean, hb + hatlift + 1, 3 + lean, hb + hatlift + 1, INK_HAT);

    // the front arm
    garm(p, 3 + lean, 12 + bob, fhx + lean, fhy + bob);
    if (mitten_f) gr(p, fhx - 1 + lean, fhy + 1 + bob, fhx + 1 + lean, fhy + 2 + bob, INK_MITTEN);
    // the lantern, in the other hand; or the other arm, when a gesture uses it
    if (lantern) {
        garm(p, -3 + lean, 12 + bob, bhx + lean, bhy + bob);
        int lx = -7 + lean - armswing / 2, ly = 2 + bob;
        gr(p, lx, ly, lx + 3, ly + 5, INK_LANTERN);
        gr(p, lx + 1, ly + 1, lx + 2, ly + 4, INK_LANTERN_GLASS);
        if ((s->frame / 2) & 1) gr(p, lx + 1, ly + 2, lx + 2, ly + 3, INK_FLAME); // the flame flickers
        else gp(p, lx + 1, ly + 3, INK_FLAME);
        gr(p, lx + 1, ly + 6, lx + 2, ly + 6, INK_LANTERN); // the handle
    } else if (back_free) {
        garm(p, -3 + lean, 12 + bob, bhx + lean, bhy + bob);
        if (mitten_b) gr(p, bhx - 1 + lean, bhy + 1 + bob, bhx + 1 + lean, bhy + 2 + bob, INK_MITTEN);
    }
    // the snowballs: three, one point further round a loop in front of him at every tick
    if (gest == GNOME_JUGGLE) {
        static const int8_t bx[6] = {5, 7, 10, 12, 10, 7}, by[6] = {19, 24, 25, 21, 16, 15};
        for (int i = 0; i < 3; i++) {
            int k = (t + 2 * i) % 6;
            gr(p, bx[k] + lean, by[k] + bob, bx[k] + 1 + lean, by[k] + 1 + bob, INK_BALL);
        }
    }
    if (stars) { // two stars on opposite sides of a ring round his head, one step further round at every tick
        static const int8_t sx[4] = {6, 0, -6, 0}, sy[4] = {0, 3, 0, -3};
        for (int i = 0; i < 2; i++) {
            int k = (t + 2 * i) & 3;
            gr(p, sx[k] + lean, 21 + sy[k] + bob, sx[k] + 1 + lean, 22 + sy[k] + bob, INK_STAR);
        }
    }
    if (anger) { // a small burst above and behind him that swells and shrinks
        int cx = -8 + lean, cy = 30 + bob;
        gp(p, cx, cy, INK_ANGER);
        if (t & 1) { gp(p, cx - 1, cy, INK_ANGER); gp(p, cx + 1, cy, INK_ANGER); gp(p, cx, cy - 1, INK_ANGER); gp(p, cx, cy + 1, INK_ANGER); }
        else { gp(p, cx - 1, cy - 1, INK_ANGER); gp(p, cx + 1, cy - 1, INK_ANGER); gp(p, cx - 1, cy + 1, INK_ANGER); gp(p, cx + 1, cy + 1, INK_ANGER); }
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
    p.gx    = gx;
    p.gy    = gy;
    p.d     = s->dir ? -1 : 1;
    p.shear = 0;
    p.drop  = 0;
    F_put = put;
    for (int pass = 0; pass < 2; pass++) {
        F_pass   = pass;
        bool run = s->anim == GNOME_RUN;
        int  ph  = run ? s->frame : s->frame / 2;
        // the legs: a dance keeps time with its ticks, the other gestures stand still
        bool still = s->anim == GNOME_WAVE || s->anim == GNOME_STARTLE || s->anim == GNOME_JUMP || s->anim == GNOME_TIP || s->anim == GNOME_BOW ||
                     s->anim == GNOME_CHEER || s->anim == GNOME_YAWN || s->anim == GNOME_LOOK || s->anim == GNOME_JUGGLE || s->anim == GNOME_ANGRY;
        if (s->anim == GNOME_DANCE) ph = s->frame;
        if (s->anim == GNOME_SLEEP) draw_sleeping(&p, s);
        else draw_standing(&p, s, still ? 0 : ph, run, gnome_figure_lantern(s), s->anim == GNOME_WAVE, s->anim == GNOME_STARTLE);
    }
}
