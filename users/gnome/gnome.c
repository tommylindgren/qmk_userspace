// SPDX-License-Identifier: GPL-2.0-or-later
//
// The gnome: his world, his walk and his drawing. See gnome.h. No QMK in here.

#include "gnome.h"
#include "gnome_figure.h"

// ---- plotting -----------------------------------------------------------------------------------------

static gnome_plot_fn G_plot;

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

const uint8_t gnome_font3x5[GNOME_GLYPHS][5] = {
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
            if (gnome_font3x5[g][r] & (4 >> c)) put(x + c, y + r, on);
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

// The gnome on a 1-bit screen: gnome_figure.c says what each pixel is; here most are lit, some carved, the coat dithered. In the first pass every
// pixel that will be lit clears the ones around it, so he stands out of the trees.
enum { K_LIT, K_CARVE, K_DITHER, K_Z };

static const uint8_t ink_kind[INK_COUNT] = {
    [INK_BOOT] = K_LIT,    [INK_TROUSERS] = K_LIT, [INK_COAT] = K_DITHER,        [INK_COATLINE] = K_LIT, [INK_BELT] = K_LIT,
    [INK_BUCKLE] = K_CARVE, [INK_BEARD] = K_LIT,   [INK_FACE] = K_LIT,           [INK_NOSE] = K_LIT,     [INK_EYE] = K_CARVE,
    [INK_MOUTH] = K_CARVE, [INK_HAT] = K_LIT,      [INK_BAND] = K_CARVE,         [INK_SLEEVE] = K_LIT,   [INK_ARMEDGE] = K_CARVE,
    [INK_MITTEN] = K_LIT,  [INK_LANTERN] = K_LIT,  [INK_LANTERN_GLASS] = K_CARVE, [INK_FLAME] = K_LIT,   [INK_EXCLAIM] = K_LIT,
    [INK_Z] = K_Z,         [INK_BALL] = K_LIT, [INK_STAR] = K_LIT, [INK_ANGER] = K_LIT,
};

static void fig_put_bit(int x, int y, uint8_t ink, int pass) {
    uint8_t k = ink_kind[ink];
    if (pass == 0) {
        if (k == K_LIT || (k == K_DITHER && dith(x, y))) {
            for (int oy = -1; oy <= 1; oy++)
                for (int ox = -1; ox <= 1; ox++) put(x + ox, y + oy, false);
        } else if (k == K_Z) {
            put(x, y, false);
        }
    } else {
        switch (k) {
            case K_LIT:
            case K_Z: put(x, y, true); break;
            case K_CARVE: put(x, y, false); break;
            default: put(x, y, dith(x, y)); break;
        }
    }
}

static void draw_gnome(const gnome_state_t *s, int sx) { // sx: his x on this screen
    hline(sx - 4, sx + 4, 124, true); // his shadow on the snow
    gnome_figure_draw(s, sx, 122 - s->height, fig_put_bit);
}

void gnome_render(const gnome_state_t *s, bool right_screen, gnome_plot_fn plot) {
    G_plot = plot;
    draw_forest(right_screen, s->frame);
    draw_hud(s);
    int off = right_screen ? GNOME_WORLD_W - GNOME_SCREEN_W : 0;
    int sx  = s->x - off;
    if (sx > -16 && sx < GNOME_SCREEN_W + 16) draw_gnome(s, sx);
}

// ---- the simulation ---------------------------------------------------------------------------------------

#define WALK_PX_PER_S 11
#define SLEEP_AFTER_MS 30000UL

static void sim_reset(gnome_sim_t *g, int start_x) {
    g->s.x      = (int16_t)start_x;
    g->x16      = start_x * 16;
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
    g->gesture_idx = 0;
    g->gesture_ms  = 0;
    g->look_flips  = 0;
    g->gift_x      = -1;
    g->hit_ms      = 0;
}

void gnome_sim_init(gnome_sim_t *g) {
    sim_reset(g, -12);
    g->screen_w     = GNOME_SCREEN_W;
    g->world_w      = GNOME_WORLD_W;
    g->turn_margin  = 14;
    g->sleep_margin = 6;
    g->screens      = 2;
}

void gnome_sim_init_single(gnome_sim_t *g, int screen_w, int turn_margin, int sleep_margin) {
    sim_reset(g, -turn_margin + 2);
    g->screen_w     = (int16_t)screen_w;
    g->world_w      = (int16_t)screen_w;
    g->turn_margin  = (int16_t)turn_margin;
    g->sleep_margin = (int16_t)sleep_margin;
    g->screens      = 1;
}

void gnome_sim_set_gift(gnome_sim_t *g, int art_x) {
    g->gift_x = (int16_t)art_x;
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

// What he does when he stops in the middle of a screen: one of eight, in an order that jumps about and never repeats one until all have been made.
static void start_gesture(gnome_sim_t *g) {
    static const uint8_t  order[8] = {GNOME_WAVE, GNOME_TIP, GNOME_BOW, GNOME_DANCE, GNOME_CHEER, GNOME_YAWN, GNOME_LOOK, GNOME_JUGGLE};
    static const uint16_t length[8] = {1400, 1300, 1300, 2200, 1300, 1900, 1800, 3000};
    uint8_t               i         = g->gesture_idx & 7;
    g->gesture_idx                  = (uint8_t)((i + 3) & 7); // 3 is prime to 8: every gesture comes round, in an order that is not the list's
    g->s.anim                       = order[i];
    g->timer_ms                     = length[i];
    g->gesture_ms                   = length[i];
    g->s.frame                      = 0; // the pose counts ticks from the start of the gesture
    g->frame_ms                     = 0;
    g->look_flips                   = 0;
}

static bool is_gesture(uint8_t anim) {
    return anim == GNOME_TIP || anim == GNOME_BOW || anim == GNOME_DANCE || anim == GNOME_CHEER || anim == GNOME_YAWN || anim == GNOME_LOOK || anim == GNOME_JUGGLE;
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
        // a present drops for every layer above the first, and lands 320 ms later: on his head if he is about there by then
        bool hit = false;
        if (layer > 0 && g->gift_x >= 0) {
            int fx = g->s.x;
            if (g->s.anim == GNOME_WALK || g->s.anim == GNOME_RUN) fx += (g->s.dir ? -1 : 1) * (WALK_PX_PER_S + (int)(g->heat / 7)) * 320 / 1000;
            int d = fx - g->gift_x;
            hit   = (d < 0 ? -d : d) <= 7;
        }
        g->hit_ms = hit ? 320 : 0;
        if (hit) { /* he goes on with what he does until it lands */ }
        else if (g->s.anim == GNOME_SLEEP) { g->s.anim = GNOME_STARTLE; g->timer_ms = 700; }
        else if (g->s.anim != GNOME_JUMP) { g->s.anim = GNOME_WAVE; g->timer_ms = 1300; }
    }
    if (g->hit_ms) { // the present lands on him: stars, then a shaken fist
        if (g->hit_ms <= dt) {
            g->hit_ms     = 0;
            g->s.anim     = GNOME_ANGRY;
            g->timer_ms   = 3000;
            g->gesture_ms = 3000;
            g->s.frame    = 0;
            g->frame_ms   = 0;
            g->s.height   = 0;
            g->look_flips = 0;
        } else {
            g->hit_ms = (uint16_t)(g->hit_ms - dt);
        }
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
        case GNOME_TIP:
        case GNOME_BOW:
        case GNOME_DANCE:
        case GNOME_CHEER:
        case GNOME_YAWN:
        case GNOME_LOOK:
        case GNOME_JUGGLE:
        case GNOME_ANGRY: {
            bool     stop    = false;
            uint16_t elapsed = (uint16_t)(g->gesture_ms - g->timer_ms);
            if (g->s.anim == GNOME_JUMP) {
                // an arc, 9 pixels high
                int t       = 520 - g->timer_ms;
                int u       = t * 2 - 520; // -520..520
                g->s.height = (int8_t)(9 - (9 * (int32_t)u * u) / (520L * 520L));
                if (g->s.height < 0) g->s.height = 0;
            }
            if (is_gesture(g->s.anim)) {
                if (run) stop = true; // you type hard: he stops what he is doing and runs
                if (g->s.anim == GNOME_CHEER) { // hops of 650 ms, 9 pixels high
                    int u       = (elapsed % 650) * 2 - 650;
                    g->s.height = (int8_t)(9 - (9 * (int32_t)u * u) / (650L * 650L));
                    if (g->s.height < 0) g->s.height = 0;
                }
                if (g->s.anim == GNOME_LOOK) { // turns round at half a second and back at a second and a bit
                    if (g->look_flips == 0 && elapsed >= 500) { g->s.dir ^= 1; g->look_flips = 1; }
                    if (g->look_flips == 1 && elapsed >= 1200) { g->s.dir ^= 1; g->look_flips = 2; }
                }
            }
            if (stop || g->timer_ms <= dt) {
                if (g->s.anim == GNOME_LOOK && g->look_flips == 1) g->s.dir ^= 1; // never left facing the wrong way
                g->look_flips = 0;
                g->timer_ms   = 0;
                g->s.height   = 0;
                g->s.anim     = GNOME_WALK;
            } else {
                g->timer_ms = (uint16_t)(g->timer_ms - dt);
            }
            if (g->s.anim != GNOME_WALK) return;
            break;
        }
        default:
            break;
    }

    // he lies down to sleep when you have been away a while, but where somebody can see him: on one of the screens
    {
        int x = g->s.x;
        int  m       = g->sleep_margin;
        bool visible = (x >= m && x <= g->screen_w - m) || (g->screens == 2 && x >= g->world_w - g->screen_w + m && x <= g->world_w - m);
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

    if (g->s.x > g->world_w + g->turn_margin) { g->s.dir = 1; g->waved = 0; }
    if (g->s.x < -g->turn_margin) { g->s.dir = 0; g->waved = 0; }

    // he waves where he passes the middle of a screen, if he is not busy running
    if (!run) {
        int mid_l = g->screen_w / 2, mid_r = g->world_w - g->screen_w / 2;
        int x     = g->s.x;
        if (!(g->waved & 1) && x >= mid_l - 1 && x <= mid_l + 1) { g->waved |= 1; start_gesture(g); }
        if (g->screens == 2 && !(g->waved & 2) && x >= mid_r - 1 && x <= mid_r + 1) { g->waved |= 2; start_gesture(g); }
    }
}
