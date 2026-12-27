// SPDX-License-Identifier: GPL-2.0-or-later
//
// The gnome: his world, his walk and his drawing. See gnome.h. No QMK in here.

#include "gnome.h"

// ---- plotting -----------------------------------------------------------------------------------------

static gnome_plot_fn G_plot;
static bool          G_mask; // drawing the gnome's outline: every lit pixel clears the ones around it, so he stands out of the trees

static void put(int x, int y, bool on) {
    if ((unsigned)x < GNOME_SCREEN_W && (unsigned)y < GNOME_SCREEN_H) G_plot((uint8_t)x, (uint8_t)y, on);
}

static void hline(int x0, int x1, int y, bool on) {
    for (int x = x0; x <= x1; x++) put(x, y, on);
}

static void rect(int x0, int y0, int x1, int y1, bool on) { // filled, inclusive
    for (int y = y0; y <= y1; y++) hline(x0, x1, y, on);
}

// ---- tiny font, 3 x 5 ---------------------------------------------------------------------------------

static const uint8_t font3x5[][5] = {
    {7, 5, 5, 5, 7}, // 0
    {2, 6, 2, 2, 7}, // 1
    {7, 1, 7, 4, 7}, // 2
    {7, 1, 7, 1, 7}, // 3
    {5, 5, 7, 1, 1}, // 4
    {7, 4, 7, 1, 7}, // 5
    {7, 4, 7, 5, 7}, // 6
    {7, 1, 1, 2, 2}, // 7
    {7, 4, 4, 4, 7}, // 8: C
    {2, 5, 7, 5, 5}, // 9: A
    {7, 4, 5, 5, 7}, // 10: G
    {7, 4, 7, 1, 7}, // 11: S (as a 5)
    {7, 1, 2, 4, 7}, // 12: Z
};

static void glyph(int g, int x, int y, bool on) { // on: the lit pixels are drawn lit; otherwise they are carved (cleared)
    for (int r = 0; r < 5; r++)
        for (int c = 0; c < 3; c++)
            if (font3x5[g][r] & (4 >> c)) put(x + c, y + r, on);
}

// ---- the forest -----------------------------------------------------------------------------------------

static bool dith(int x, int y) { return ((x + y) & 1) == 0; }

static void tree(int cx, int base, int h, int w) { // a fir drawn as a dotted outline: three tiers and a trunk
    int tiers = 3;
    int th    = h / tiers;
    for (int t = 0; t < tiers; t++) {
        int top = base - 2 - h + t * (th - 1);
        for (int i = 0; i <= th + 1; i++) {
            int y  = top + i;
            int hw = (w * (t + 1) * (i + 1)) / (tiers * (th + 2)) + 1; // half width grows downwards
            if (dith(cx - hw, y)) put(cx - hw, y, true);
            if (dith(cx + hw, y)) put(cx + hw, y, true);
            if (i == th + 1)
                for (int x = cx - hw; x <= cx + hw; x++)
                    if (dith(x, y)) put(x, y, true);
        }
    }
    for (int y = base - 2; y <= base; y++) put(cx, y, true); // trunk
}

static uint8_t hash8(uint8_t n) {
    n = (uint8_t)(n * 73u + 41u);
    n ^= (uint8_t)(n >> 3);
    n = (uint8_t)(n * 29u + 7u);
    return n;
}

static void draw_forest(bool right, uint8_t frame) {
    const int ground = 122;
    // the moon, a crescent
    int mx = right ? 9 : 22, my = 40;
    for (int y = -5; y <= 5; y++)
        for (int x = -5; x <= 5; x++)
            if (x * x + y * y <= 25) put(mx + x, my + y, true);
    for (int y = -5; y <= 5; y++)
        for (int x = -5; x <= 5; x++)
            if ((x - 3) * (x - 3) + (y + 1) * (y + 1) <= 22) put(mx + x, my + y, false);
    // stars, twinkling
    for (uint8_t i = 0; i < 12; i++) {
        uint8_t h  = hash8((uint8_t)(i + (right ? 100 : 0)));
        int     sx = h % GNOME_SCREEN_W;
        int     sy = 22 + (hash8(h) % 50);
        if (((frame / 6 + i) & 3) != 0) put(sx, sy, true);
    }
    // the forest: small dotted firs along the horizon, a bigger one at each edge; the middle is left to the gnome
    static const uint8_t far_l[] = {9, 17, 24};
    static const uint8_t far_r[] = {7, 15, 25};
    const uint8_t       *far     = right ? far_r : far_l;
    for (int i = 0; i < 3; i++) tree(far[i], ground - 3, 16 + (i * 5) % 7, 4);
    tree(right ? 2 : 3, ground - 1, 34, 6);
    tree(right ? 29 : 30, ground - 1, 28, 5);
    // the ground: snow
    hline(0, 31, ground + 1, true);
    for (int x = 0; x < 32; x++) {
        if (dith(x, 1)) put(x, ground + 2, true);
        if ((x % 5) == (right ? 1 : 3)) put(x, ground + 3, true);
    }
    // snow falling
    for (uint8_t i = 0; i < 10; i++) {
        uint8_t h  = hash8((uint8_t)(i * 7 + (right ? 31 : 0)));
        int     fx = (h % 32 + ((frame / 16 + i) & 1)) % 32;
        int     fy = 12 + (int)(((uint16_t)frame * (1 + (h & 1)) / 2 + h * 3u) % 108u);
        put(fx, fy, true);
    }
}

// ---- the sign and the modifiers ---------------------------------------------------------------------------

static void draw_hud(const gnome_state_t *s) {
    static const uint8_t mod_glyph[4] = {11, 8, 9, 10}; // S C A G
    static const uint8_t mod_flag[4]  = {GNOME_F_SHIFT, GNOME_F_CTRL, GNOME_F_ALT, GNOME_F_GUI};
    for (int i = 0; i < 4; i++) {
        int x = 2 + i * 7;
        if (s->flags & mod_flag[i]) {
            rect(x - 1, 1, x + 3, 7, true);
            glyph(mod_glyph[i], x, 2, false);
        } else {
            put(x + 1, 4, true); // a dot: the place of a modifier that is not held
        }
    }
    // the layer, on a sign: a board on a post
    int d = s->layer > 7 ? 7 : s->layer;
    rect(9, 11, 21, 21, true);
    rect(10, 12, 20, 20, false);
    glyph(d, 14, 14, true);
    rect(14, 22, 16, 25, true); // the post
}

// ---- the gnome --------------------------------------------------------------------------------------------

typedef struct {
    int gx, gy, d; // feet x, ground row, facing: +1 right, -1 left
} pose_t;

static void gp(const pose_t *p, int dx, int dy, bool on) {
    int x = p->gx + p->d * dx, y = p->gy - dy;
    if (G_mask) {
        if (on)
            for (int oy = -1; oy <= 1; oy++)
                for (int ox = -1; ox <= 1; ox++) put(x + ox, y + oy, false);
    } else {
        put(x, y, on);
    }
}

static void gr(const pose_t *p, int dx0, int dy0, int dx1, int dy1, bool on) { // in the gnome's own axes: dx forwards, dy up
    for (int dy = dy0; dy <= dy1; dy++)
        for (int dx = dx0; dx <= dx1; dx++) gp(p, dx, dy, on);
}

static void gr_dither(const pose_t *p, int dx0, int dy0, int dx1, int dy1) {
    for (int dy = dy0; dy <= dy1; dy++)
        for (int dx = dx0; dx <= dx1; dx++) {
            int x = p->gx + p->d * dx, y = p->gy - dy;
            gp(p, dx, dy, dith(x, y));
        }
}

static void gline(const pose_t *p, int x0, int y0, int x1, int y1, bool on) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1; // negative
    int err = dx + dy;
    for (;;) {
        gp(p, x0, y0, on);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void garm(const pose_t *p, int x0, int y0, int x1, int y1) { // an arm: a lit line with a black edge each side
    gline(p, x0 - 1, y0, x1 - 1, y1, false);
    gline(p, x0 + 1, y0, x1 + 1, y1, false);
    gline(p, x0, y0, x1, y1, true);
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
    gr(p, ca - 1, 2 + lift, ca, 5, true);
    gr(p, cb - 1, 2 + lift, cb, 5, true);
    gr(p, ca - 1, lift, ca + 1, 1 + lift, true);
    gr(p, cb - 1, lift, cb + 1, 1 + lift, true);

    // the body: dithered, a solid shoulder line and belt
    int b0 = 6 + bob, b1 = 13 + bob;
    gr_dither(p, -3 + lean, b0, 3 + lean, b1);
    gr(p, -3 + lean, b1, 3 + lean, b1, true);
    gr(p, -3 + lean, 8 + bob, 3 + lean, 8 + bob, true);
    gp(p, 1 + lean, 8 + bob, false);

    // the beard: solid, hanging from the face
    gr(p, 0 + lean, 13 + bob, 4 + lean, 13 + bob, true);
    gr(p, 0 + lean, 12 + bob, 4 + lean, 12 + bob, true);
    gr(p, 1 + lean, 11 + bob, 4 + lean, 11 + bob, true);
    gr(p, 1 + lean, 10 + bob, 3 + lean, 10 + bob, true);
    gr(p, 2 + lean, 9 + bob, 3 + lean, 9 + bob, true);

    // the head: a face, a nose, an eye
    gr(p, -2 + lean, 15 + bob, 3 + lean, 18 + bob, true);
    gr(p, 4 + lean, 16 + bob, 5 + lean, 17 + bob, true);
    gr(p, 0 + lean, 14 + bob, 4 + lean, 14 + bob, false); // between face and beard
    gp(p, 2 + lean, 17 + bob, false);
    if (startle) { gp(p, 2 + lean, 18 + bob, false); gp(p, 2 + lean, 17 + bob, false); }

    // the hat: a cone, drooping at the tip; a band of cloth under the brim
    int hb = 19 + bob, sw = sway[(s->frame / 2) & 3];
    static const int8_t hat[12][2] = {{-4, 5}, {-4, 4}, {-3, 4}, {-3, 3}, {-3, 2}, {-3, 2}, {-3, 1}, {-4, 0}, {-4, -1}, {-5, -2}, {-6, -3}, {-7, -5}};
    for (int k = 0; k < 12; k++) gr(p, hat[k][0] + lean + (k >= 8 ? sw : 0), hb + k, hat[k][1] + lean + (k >= 8 ? sw : 0), hb + k, true);
    gr(p, -2 + lean, hb + 2, 2 + lean, hb + 2, false); // the band
    gr(p, -2 + lean, hb + 1, 3 + lean, hb + 1, true);

    // arms
    int armswing = -sa;
    if (wave) {
        int wv = (s->frame / 3) & 1;
        garm(p, 3 + lean, 12 + bob, 6 + lean, 21 + bob + wv);
        gr(p, 5 + lean, 22 + bob + wv, 7 + lean, 23 + bob + wv, true); // the mitten
    } else {
        garm(p, 3 + lean, 12 + bob, 3 + lean + armswing, 7 + bob);
    }
    // the lantern, in the other hand
    if (lantern) {
        garm(p, -3 + lean, 12 + bob, -5 + lean - armswing / 2, 8 + bob);
        int lx = -7 + lean - armswing / 2, ly = 2 + bob;
        gr(p, lx, ly, lx + 3, ly + 5, true);
        gr(p, lx + 1, ly + 1, lx + 2, ly + 4, false);
        if ((s->frame / 2) & 1) gr(p, lx + 1, ly + 2, lx + 2, ly + 3, true); // the flame flickers
        else gp(p, lx + 1, ly + 3, true);
        gr(p, lx + 1, ly + 6, lx + 2, ly + 6, true); // the handle
    }
    if (startle) { // "!"
        gr(p, 0, hb + 11, 0, hb + 14, true);
        gp(p, 0, hb + 9, true);
    }
}

static void draw_sleeping(const pose_t *p, const gnome_state_t *s) { // lying on the ground
    gr(p, -11, 0, -9, 3, true);              // boots up in the air
    gr(p, -9, 0, -5, 2, true);               // legs
    gr_dither(p, -5, 0, 1, 4);               // body
    gr(p, -5, 4, 1, 4, true);
    gr(p, 0, 0, 3, 2, true);                 // beard
    gr(p, 2, 1, 6, 5, true);                 // head
    gr(p, 7, 2, 8, 3, true);                 // nose
    gr(p, 4, 4, 5, 4, false);                // closed eye
    gr(p, 1, 6, 6, 6, true);                 // the hat, lying back
    gr(p, 1, 7, 5, 7, true);
    gr(p, 2, 8, 5, 8, true);
    gr(p, 3, 9, 5, 9, true);
    gr(p, 5, 10, 7, 10, true);
    gr(p, 8, 9, 9, 9, true);                 // the tip falls forward
    // z z z, rising
    for (int i = 0; i < 3; i++) {
        int t  = (s->frame / 4 + i * 5) % 15;
        int zx = 4 + i * 2 + t / 5, zy = 12 + t;
        if (t < 13) {
            // a small z: 3 wide, rising and fading out
            glyph(12, p->gx + p->d * zx - 1, p->gy - zy - 4, !G_mask);
        }
    }
}

static void draw_gnome(const gnome_state_t *s, int sx) { // sx: his x on this screen
    pose_t p;
    p.gx = sx;
    p.gy = 122 - s->height;
    p.d  = s->dir ? -1 : 1;
    // his shadow on the snow
    if (!G_mask) hline(sx - 4, sx + 4, 124, true);
    for (int pass = 0; pass < 2; pass++) {
        G_mask = pass == 0;
        bool run = s->anim == GNOME_RUN;
        int  ph  = run ? s->frame : s->frame / 2;
        if (s->anim == GNOME_SLEEP) draw_sleeping(&p, s);
        else
            draw_standing(&p, s, (s->anim == GNOME_WAVE || s->anim == GNOME_STARTLE || s->anim == GNOME_JUMP) ? 0 : ph, run, (s->flags & GNOME_F_CAPS) != 0,
                          s->anim == GNOME_WAVE, s->anim == GNOME_STARTLE);
    }
    G_mask = false;
}

void gnome_render(const gnome_state_t *s, bool right_screen, gnome_plot_fn plot) {
    G_plot = plot;
    G_mask = false;
    draw_forest(right_screen, s->frame);
    draw_hud(s);
    int off = right_screen ? GNOME_WORLD_W - GNOME_SCREEN_W : 0;
    int sx  = s->x - off;
    if (sx > -16 && sx < GNOME_SCREEN_W + 16) draw_gnome(s, sx);
}

// ---- the simulation ---------------------------------------------------------------------------------------

#define WALK_PX_PER_S 11
#define SLEEP_AFTER_MS 30000UL

void gnome_sim_init(gnome_sim_t *g) {
    g->s.x      = -12;
    g->x16      = -12 * 16;
    g->s.dir    = 0;
    g->s.anim   = GNOME_WALK;
    g->s.frame  = 0;
    g->s.layer  = 0;
    g->s.flags  = 0;
    g->s.height = 0;
    g->timer_ms = 0;
    g->idle_ms  = 0;
    g->heat     = 0;
    g->frame_ms = 0;
    g->waved    = 0;
    g->last_layer = 0;
}

void gnome_sim_key(gnome_sim_t *g, bool encoder) {
    g->idle_ms = 0;
    if (g->s.anim == GNOME_SLEEP) {
        g->s.anim  = GNOME_STARTLE;
        g->timer_ms = 700;
        return;
    }
    if (encoder && g->s.anim != GNOME_JUMP) {
        g->s.anim   = GNOME_JUMP;
        g->timer_ms = 520;
        return;
    }
    g->heat = (uint16_t)(g->heat + 22 > 255 ? 255 : g->heat + 22);
}

void gnome_sim_step(gnome_sim_t *g, uint16_t dt, uint8_t layer, uint8_t flags) {
    g->s.flags = flags;
    g->s.layer = layer;
    g->idle_ms += dt;
    // typing heat falls by itself, about 70 a second
    uint16_t fall = (uint16_t)((uint32_t)dt * 70u / 1000u);
    g->heat       = g->heat > fall ? (uint16_t)(g->heat - fall) : 0;

    // a change of layer: he waves (unless he sleeps)
    if (layer != g->last_layer) {
        g->last_layer = layer;
        g->idle_ms    = 0;
        if (g->s.anim == GNOME_SLEEP) { g->s.anim = GNOME_STARTLE; g->timer_ms = 700; }
        else if (g->s.anim != GNOME_JUMP) { g->s.anim = GNOME_WAVE; g->timer_ms = 1300; }
    }

    // the animation clock: fast when running
    bool    run = g->heat > 90;
    uint16_t per = run ? 70 : 180;
    g->frame_ms = (uint16_t)(g->frame_ms + dt);
    while (g->frame_ms >= per) { g->frame_ms = (uint16_t)(g->frame_ms - per); g->s.frame++; }

    switch (g->s.anim) {
        case GNOME_SLEEP:
            g->s.height = 0;
            return;
        case GNOME_STARTLE:
        case GNOME_WAVE:
        case GNOME_JUMP:
            if (g->s.anim == GNOME_JUMP) {
                // an arc, 9 pixels high
                int t       = 520 - g->timer_ms;
                int u       = t * 2 - 520; // -520..520
                g->s.height = (int8_t)(9 - (9 * (int32_t)u * u) / (520L * 520L));
                if (g->s.height < 0) g->s.height = 0;
            }
            if (g->timer_ms <= dt) {
                g->timer_ms = 0;
                g->s.height = 0;
                g->s.anim   = GNOME_WALK;
            } else {
                g->timer_ms = (uint16_t)(g->timer_ms - dt);
            }
            if (g->s.anim != GNOME_WALK) return;
            break;
        default:
            break;
    }

    // he lies down to sleep when you have been away a while, but where somebody can see him: on one of the screens
    {
        int x = g->s.x;
        bool visible = (x >= 6 && x <= GNOME_SCREEN_W - 6) || (x >= GNOME_WORLD_W - GNOME_SCREEN_W + 6 && x <= GNOME_WORLD_W - 6);
        if (g->idle_ms > SLEEP_AFTER_MS && visible) {
            g->s.anim = GNOME_SLEEP;
            return;
        }
    }

    // walking, or running when you type
    g->s.anim = run ? GNOME_RUN : GNOME_WALK;
    int speed = WALK_PX_PER_S + (int)(g->heat / 7); // px/s: 11 .. 47
    int step  = (int)((int32_t)speed * 16 * dt / 1000);
    g->x16 += g->s.dir ? -step : step;
    g->s.x = (int16_t)(g->x16 / 16);

    if (g->s.x > GNOME_WORLD_W + 14) { g->s.dir = 1; g->waved = 0; }
    if (g->s.x < -14) { g->s.dir = 0; g->waved = 0; }

    // he waves where he passes the middle of a screen, if he is not busy running
    if (!run) {
        int mid_l = GNOME_SCREEN_W / 2, mid_r = GNOME_WORLD_W - GNOME_SCREEN_W / 2;
        int x     = g->s.x;
        if (!(g->waved & 1) && x >= mid_l - 1 && x <= mid_l + 1) { g->waved |= 1; g->s.anim = GNOME_WAVE; g->timer_ms = 1400; }
        if (!(g->waved & 2) && x >= mid_r - 1 && x <= mid_r + 1) { g->waved |= 2; g->s.anim = GNOME_WAVE; g->timer_ms = 1400; }
    }
}
