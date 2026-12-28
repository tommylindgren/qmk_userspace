// SPDX-License-Identifier: GPL-2.0-or-later
//
// The gnome on a colour screen. See gnome_tft.h. No QMK in here.

#include "gnome_tft.h"

#include "gnome_figure.h"

// ---- colours ----------------------------------------------------------------------------------------------

// RGB565 with the two bytes swapped: what the Quantum Painter surface and the ST7789 take.
#define RAW565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
#define SWAP16(v) ((uint16_t)((((v) >> 8) & 0xFF) | (((v)&0xFF) << 8)))
#define C(r, g, b) SWAP16(RAW565(r, g, b))

static void unpack(uint16_t c, int *r, int *g, int *b) {
    uint16_t v = (uint16_t)((c >> 8) | (c << 8));
    *r         = ((v >> 11) & 31) << 3 | 4;
    *g         = ((v >> 5) & 63) << 2 | 2;
    *b         = (v & 31) << 3 | 4;
}

static uint16_t pack(int r, int g, int b) {
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return SWAP16(RAW565(r, g, b));
}

static uint16_t mix(uint16_t a, uint16_t b, int t, int den) { // a at 0, b at den
    int ar, ag, ab, br, bg, bb;
    unpack(a, &ar, &ag, &ab);
    unpack(b, &br, &bg, &bb);
    return pack(ar + (br - ar) * t / den, ag + (bg - ag) * t / den, ab + (bb - ab) * t / den);
}

static const uint16_t COL_OUTLINE = C(10, 12, 32);
static const uint16_t COL_SNOW    = C(232, 238, 250);
static const uint16_t COL_WHITE   = C(255, 255, 255);

// The layers' colours: the badge and the present.
static const uint16_t layer_col[8] = {C(104, 116, 142), C(240, 140, 40), C(226, 196, 36), C(226, 58, 70), C(56, 176, 88), C(148, 88, 218), C(48, 186, 208), C(70, 118, 236)};

// What each part of the gnome is, in colour (indexed by enum gnome_ink).
static const uint16_t ink_col[INK_COUNT] = {
    [INK_BOOT] = C(92, 58, 34),       [INK_TROUSERS] = C(58, 64, 112),   [INK_COAT] = C(52, 100, 198),  [INK_COATLINE] = C(100, 146, 236), [INK_BELT] = C(122, 78, 38),
    [INK_BUCKLE] = C(255, 212, 66),   [INK_BEARD] = C(250, 250, 254),    [INK_FACE] = C(250, 208, 178), [INK_NOSE] = C(238, 150, 130),     [INK_EYE] = C(24, 24, 34),
    [INK_MOUTH] = C(186, 194, 212),   [INK_HAT] = C(212, 34, 46),        [INK_BAND] = C(255, 204, 64),  [INK_SLEEVE] = C(52, 100, 198),     [INK_ARMEDGE] = C(28, 58, 132),
    [INK_MITTEN] = C(250, 250, 255),  [INK_LANTERN] = C(206, 144, 44),   [INK_LANTERN_GLASS] = C(70, 48, 26), [INK_FLAME] = C(255, 232, 120), [INK_EXCLAIM] = C(255, 232, 80),
    [INK_Z] = C(190, 212, 255),       [INK_BALL] = C(214, 232, 255), [INK_STAR] = C(255, 226, 80), [INK_ANGER] = C(255, 66, 56),
};

// ---- drawing into a rectangle ---------------------------------------------------------------------------

static uint16_t *RB;
static int       RX, RY, RW, RH; // the rectangle being drawn: top left and size

static void px(int x, int y, uint16_t c) {
    x -= RX;
    y -= RY;
    if ((unsigned)x < (unsigned)RW && (unsigned)y < (unsigned)RH) RB[y * RW + x] = c;
}

static uint16_t getpx(int x, int y) {
    x -= RX;
    y -= RY;
    return RB[y * RW + x];
}

static void frect(int x0, int y0, int x1, int y1, uint16_t c) { // filled, inclusive, clipped to the rectangle
    if (x0 < RX) x0 = RX;
    if (y0 < RY) y0 = RY;
    if (x1 > RX + RW - 1) x1 = RX + RW - 1;
    if (y1 > RY + RH - 1) y1 = RY + RH - 1;
    for (int y = y0; y <= y1; y++) {
        uint16_t *row = RB + (y - RY) * RW - RX;
        for (int x = x0; x <= x1; x++) row[x] = c;
    }
}

static bool touches(int x0, int y0, int x1, int y1) { // does the box meet the rectangle being drawn?
    return !(x1 < RX || x0 > RX + RW - 1 || y1 < RY || y0 > RY + RH - 1);
}

static int isqrt(int n) {
    int r = 0;
    while ((r + 1) * (r + 1) <= n) r++;
    return r;
}

static void fellipse(int cx, int cy, int rx, int ry, uint16_t c) {
    if (!touches(cx - rx, cy - ry, cx + rx, cy + ry)) return;
    for (int dy = -ry; dy <= ry; dy++) {
        int y = cy + dy;
        if (y < RY || y > RY + RH - 1) continue;
        int hw = rx * isqrt(ry * ry * 64 - dy * dy * 64) / (ry * 8);
        frect(cx - hw, y, cx + hw, y, c);
    }
}

static void rrect(int x0, int y0, int x1, int y1, int r, uint16_t c) { // filled rounded rectangle
    if (!touches(x0, y0, x1, y1)) return;
    for (int y = y0; y <= y1; y++) {
        if (y < RY || y > RY + RH - 1) continue;
        int d = y - y0 < y1 - y ? y - y0 : y1 - y;
        int inset = 0;
        if (d < r) inset = r - isqrt(r * r - (r - d) * (r - d));
        frect(x0 + inset, y, x1 - inset, y, c);
    }
}

static void glyph(int g, int x, int y, int sc, uint16_t c) { // a glyph of the 3 x 5 font, scaled
    for (int r = 0; r < 5; r++)
        for (int k = 0; k < 3; k++)
            if (gnome_font3x5[g][r] & (4 >> k)) frect(x + k * sc, y + r * sc, x + k * sc + sc - 1, y + r * sc + sc - 1, c);
}

// A 5 x 7 font for the letters of the tags: seven rows of five bits, the leftmost the highest.
static const uint8_t *letter5x7(char ch) {
    static const uint8_t A[7] = {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, Cc[7] = {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},
                         G[7] = {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, M[7] = {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},
                         N[7] = {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}, P[7] = {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
                         R[7] = {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, S[7] = {0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E},
                         U[7] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};
    switch (ch) {
        case 'A': return A;
        case 'C': return Cc;
        case 'G': return G;
        case 'M': return M;
        case 'N': return N;
        case 'P': return P;
        case 'R': return R;
        case 'S': return S;
        case 'U': return U;
        default: return 0;
    }
}

// The modifiers' tags: on a Mac Shift, Control, Option and Command (⇧ ⌃ ⌥ ⌘), drawn as five-by-seven glyphs; with GNOME_PC_LABELS the letters S, C, A, G.
static const uint8_t mod_symbol[4][7] = {
    {0x04, 0x0A, 0x11, 0x1B, 0x0A, 0x0A, 0x0E}, // ⇧ a hollow arrow up
    {0x00, 0x00, 0x04, 0x0A, 0x11, 0x00, 0x00}, // ⌃ a caret
    {0x1B, 0x08, 0x04, 0x04, 0x02, 0x03, 0x00}, // ⌥ a stroke between two bars
    {0x0A, 0x1F, 0x0A, 0x0A, 0x1F, 0x0A, 0x00}, // ⌘ a square with loops at its corners
};

static void rows5x7(const uint8_t *g, int x, int y, int sc, uint16_t c) {
    for (int r = 0; r < 7; r++)
        for (int k = 0; k < 5; k++)
            if (g[r] & (16 >> k)) frect(x + k * sc, y + r * sc, x + k * sc + sc - 1, y + r * sc + sc - 1, c);
}

static void text5x7(const char *str, int x, int y, int sc, uint16_t c) {
    for (; *str; str++, x += 6 * sc) {
        const uint8_t *g = letter5x7(*str);
        if (!g) continue;
        for (int r = 0; r < 7; r++)
            for (int k = 0; k < 5; k++)
                if (g[r] & (16 >> k)) frect(x + k * sc, y + r * sc, x + k * sc + sc - 1, y + r * sc + sc - 1, c);
    }
}

// ---- the world ------------------------------------------------------------------------------------------

static uint16_t sky(int y) {
    return mix(C(6, 8, 30), C(38, 52, 108), y, GNOME_TFT_GROUND);
}

static void fir(int cx, int base, int h, int w, uint16_t body, uint16_t snow, bool trunk) { // foliage height h above the trunk, widest tier w wide
    int top = base - 8 - h;
    if (!touches(cx - w, top, cx + w, base)) return;
    if (trunk) frect(cx - 2, base - 9, cx + 2, base, C(74, 46, 30));
    const int tiers = 4;
    for (int t = 0; t < tiers; t++) {
        int y0 = top + t * h * 22 / 100;
        int y1 = y0 + h * 38 / 100;
        if (y1 > base - 8) y1 = base - 8;
        int hw1 = w * (45 + 55 * t / (tiers - 1)) / 100;
        for (int y = y0; y <= y1; y++) {
            if (y < RY || y > RY + RH - 1) continue;
            int hw = hw1 * (y - y0) / (y1 - y0 > 0 ? y1 - y0 : 1);
            frect(cx - hw, y, cx + hw, y, body);
            if (y - y0 < (y1 - y0) * 40 / 100) frect(cx - hw + 1, y, cx + hw - 1, y, snow);
        }
    }
}

static const uint8_t star_pos[][3] = {{8, 70, 1}, {24, 92, 2}, {42, 74, 1}, {58, 104, 1}, {70, 80, 2}, {84, 120, 1}, {96, 70, 1}, {118, 100, 2}, {126, 78, 1}, {14, 128, 1},
                                      {36, 140, 1}, {66, 134, 2}, {112, 138, 1}, {50, 156, 1}, {88, 150, 1}, {128, 150, 1}};

static void draw_world(void) {
    // the sky, the snow and the strip at the bottom, row by row
    for (int y = RY; y < RY + RH; y++) {
        uint16_t c;
        if (y < GNOME_TFT_GROUND) c = sky(y);
        else if (y == GNOME_TFT_GROUND) c = COL_WHITE;
        else if (y < GNOME_TFT_GROUND + 10) c = mix(COL_SNOW, C(176, 192, 224), y - GNOME_TFT_GROUND, 10);
        else if (y == GNOME_TFT_GROUND + 10) c = C(54, 64, 104);
        else c = C(14, 16, 32);
        frect(RX, y, RX + RW - 1, y, c);
    }
    // the moon
    if (touches(84, 74, 120, 110)) {
        for (int dy = -13; dy <= 13; dy++)
            for (int dx = -13; dx <= 13; dx++) {
                if (dx * dx + dy * dy <= 169) px(102 + dx, 92 + dy, C(250, 240, 196));
                if ((dx - 6) * (dx - 6) + (dy + 3) * (dy + 3) <= 130) px(102 + dx, 92 + dy, sky(92 + dy));
            }
    }
    // the stars
    for (unsigned i = 0; i < sizeof(star_pos) / sizeof(star_pos[0]); i++) {
        int x = star_pos[i][0], y = star_pos[i][1], z = star_pos[i][2];
        if (touches(x - 1, y - 1, x + z, y + z)) frect(x, y, x + z - 1, y + z - 1, i % 3 == 0 ? C(255, 240, 190) : C(230, 236, 255));
        if (z == 2 && touches(x - 2, y, x + 3, y + 1)) { px(x - 1, y, C(120, 130, 190)); px(x + 2, y, C(120, 130, 190)); }
    }
    // the far forest: small dark firs along the horizon
    static const uint8_t far_x[] = {6, 24, 44, 62, 80, 98, 116, 132};
    static const uint8_t far_h[] = {40, 54, 36, 50, 42, 56, 38, 48};
    for (int i = 0; i < 8; i++) fir(far_x[i], GNOME_TFT_GROUND - 3, far_h[i], 12, C(16, 44, 66), C(70, 96, 130), false);
    // the near forest: two big firs at the edges, so the middle is left to him
    fir(10, GNOME_TFT_GROUND + 6, 112, 30, C(26, 90, 64), C(222, 232, 246), true);
    fir(129, GNOME_TFT_GROUND + 6, 92, 26, C(30, 100, 70), C(222, 232, 246), true);
    // sparkle in the snow
    for (int y = GNOME_TFT_GROUND + 2; y < GNOME_TFT_GROUND + 10; y++) {
        if (y < RY || y > RY + RH - 1) continue;
        for (int x = RX; x < RX + RW; x++)
            if (((x * 7 + y * 13) % 19) == 0) px(x, y, COL_WHITE);
    }
}

// ---- the present -----------------------------------------------------------------------------------------

#define GIFT_X GNOME_TFT_GIFT_X

static int gift_bottom(const gnome_tft_t *t) { // the box's last row
    return GNOME_TFT_GROUND - (int)(t->gift_h >> 4);
}

static gnome_rect_t gift_rect(const gnome_tft_t *t) {
    gnome_rect_t r;
    if (t->gift_state == GIFT_POP) {
        r.x0 = GIFT_X - 48;
        r.x1 = GIFT_X + 48;
        r.y0 = GNOME_TFT_GROUND - 20 - 48;
        r.y1 = GNOME_TFT_GROUND + 10;
    } else {
        int b = gift_bottom(t);
        r.x0  = GIFT_X - 23;
        r.x1  = GIFT_X + 23;
        r.y0  = b - 50;
        r.y1  = b + 3;
    }
    if (r.x0 < 0) r.x0 = 0;
    if (r.x1 > GNOME_TFT_W - 1) r.x1 = GNOME_TFT_W - 1;
    if (r.y0 < 0) r.y0 = 0;
    if (r.y1 > GNOME_TFT_H - 1) r.y1 = GNOME_TFT_H - 1;
    return r;
}

static void draw_gift(const gnome_tft_t *t) {
    if (t->gift_state == GIFT_NONE) return;
    int cx = GIFT_X;
    if (t->gift_state == GIFT_POP) { // a ring of sparkles that grows and fades
        int      ms = t->gift_ms;
        int      r  = 8 + ms / 12;
        uint16_t c  = mix(C(255, 240, 160), C(120, 130, 200), ms, 400);
        int      cy = GNOME_TFT_GROUND - 20;
        static const int8_t dx[8] = {10, 7, 0, -7, -10, -7, 0, 7};
        static const int8_t dy[8] = {0, 7, 10, 7, 0, -7, -10, -7};
        for (int i = 0; i < 8; i++) {
            int x = cx + dx[i] * r / 10, y = cy + dy[i] * r / 10;
            if (y > GNOME_TFT_GROUND + 9) continue; // not into the snow's shadow or the strip below
            frect(x - 1, y - 1, x + 1, y + 1, c);
            if (i % 2 == 0 && y + 3 <= GNOME_TFT_GROUND + 9) { px(x - 3, y, c); px(x + 3, y, c); px(x, y - 3, c); px(x, y + 3, c); }
        }
        return;
    }
    int      b      = gift_bottom(t);
    int      l      = t->gift_layer > 7 ? 7 : t->gift_layer;
    uint16_t body   = layer_col[l];
    uint16_t shade  = mix(body, C(0, 0, 20), 1, 3);
    uint16_t lid    = mix(body, COL_WHITE, 1, 6);
    uint16_t ribbon = l == 2 ? C(214, 40, 50) : C(252, 250, 244);
    uint16_t rshade = mix(ribbon, C(0, 0, 20), 1, 4);
    if (!touches(cx - 24, b - 50, cx + 24, b + 3)) return;
    // the box, shaded on its right side, with a lid, a band under the lid, ribbon over it and a bow
    frect(cx - 17, b - 25, cx + 16, b, body);
    frect(cx + 8, b - 25, cx + 16, b, shade);
    frect(cx - 19, b - 34, cx + 18, b - 26, lid);
    frect(cx + 10, b - 34, cx + 18, b - 26, mix(lid, C(0, 0, 20), 1, 5));
    frect(cx - 17, b - 25, cx + 16, b - 22, ribbon);
    frect(cx - 4, b - 34, cx + 3, b - 26, ribbon);
    frect(cx + 1, b - 34, cx + 3, b - 26, rshade);
    fellipse(cx - 8, b - 39, 8, 5, ribbon);
    fellipse(cx + 8, b - 39, 8, 5, ribbon);
    fellipse(cx - 8, b - 39, 4, 2, rshade);
    fellipse(cx + 8, b - 39, 4, 2, rshade);
    fellipse(cx, b - 36, 4, 3, ribbon);
    frect(cx - 1, b - 38, cx + 1, b - 35, rshade);
    // the number, on the front of the box
    glyph(l, cx - 5, b - 20, 4, C(0, 0, 20));
    glyph(l, cx - 6, b - 21, 4, COL_WHITE);
}

// ---- the gnome --------------------------------------------------------------------------------------------

static void fig_put_tft(int x, int y, uint8_t ink, int pass) {
    int bx = x * GNOME_TFT_SCALE, by = y * GNOME_TFT_SCALE;
    if (pass == 0) {
        if (ink != INK_Z) frect(bx - 1, by - 1, bx + GNOME_TFT_SCALE, by + GNOME_TFT_SCALE, COL_OUTLINE);
    } else {
        frect(bx, by, bx + GNOME_TFT_SCALE - 1, by + GNOME_TFT_SCALE - 1, ink_col[ink]);
    }
}

static void glow(int cx, int cy, int radius, uint16_t col) { // a warm glow, strongest at the middle
    if (!touches(cx - radius, cy - radius, cx + radius, cy + radius)) return;
    for (int y = cy - radius; y <= cy + radius; y++) {
        if (y < RY || y > RY + RH - 1) continue;
        for (int x = cx - radius; x <= cx + radius; x++) {
            if (x < RX || x > RX + RW - 1) continue;
            int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d2 >= radius * radius) continue;
            int a = 100 - d2 * 100 / (radius * radius); // 0..100
            a     = a * a / 100 * 55 / 100;               // stronger in the middle
            px(x, y, mix(getpx(x, y), col, a, 100));
        }
    }
}

static void draw_gnome(const gnome_state_t *s) {
    int dsign = s->dir ? -1 : 1;
    int gy    = GNOME_TFT_GROUND / GNOME_TFT_SCALE - s->height;
    int fx    = s->x * GNOME_TFT_SCALE + 1; // his feet, in screen pixels
    if (!touches(fx - 44, (gy - 40) * GNOME_TFT_SCALE, fx + 44, GNOME_TFT_GROUND + 10)) return;
    // his shadow on the snow, smaller the higher he jumps
    int sh = 14 - s->height / 2;
    fellipse(fx, GNOME_TFT_GROUND + 3, sh, 3, C(170, 186, 218));
    if (gnome_figure_lantern(s)) glow(fx - dsign * 5 * GNOME_TFT_SCALE, (gy - 5) * GNOME_TFT_SCALE, 26, C(255, 196, 80));
    gnome_figure_draw(s, s->x, gy, fig_put_tft);
}

// ---- the badge, the tags and the bar -------------------------------------------------------------------------

static void draw_badge(const gnome_state_t *s) {
    if (!touches(0, 0, GNOME_TFT_W - 1, 66)) return;
    int      l    = s->layer > 7 ? 7 : s->layer;
    uint16_t col  = layer_col[l];
    uint16_t edge = mix(col, C(0, 0, 20), 1, 2);
    rrect(6, 6, 60, 60, 10, edge);
    rrect(8, 8, 58, 58, 8, col);
    rrect(8, 8, 58, 28, 8, mix(col, COL_WHITE, 1, 7)); // a lighter top
    frect(8, 22, 58, 28, mix(col, COL_WHITE, 1, 7));
    glyph(l, 27, 20, 7, C(0, 0, 24));
    glyph(l, 25, 18, 7, COL_WHITE);
}

static void draw_tags(const gnome_state_t *s) {
#ifdef GNOME_PC_LABELS
    static const char *const mod_text[4] = {"S", "C", "A", "G"};
#endif
    static const uint8_t     mod_flag[4] = {GNOME_F_SHIFT, GNOME_F_CTRL, GNOME_F_ALT, GNOME_F_GUI};
    static const uint16_t    mod_col[4]  = {C(255, 156, 44), C(64, 204, 255), C(236, 96, 206), C(116, 224, 104)};
    if (touches(66, 6, 126, 62)) {
        for (int i = 0; i < 4; i++) {
            int x0 = 68 + (i & 1) * 29, y0 = 6 + (i >> 1) * 30;
            bool     on  = (s->flags & mod_flag[i]) != 0;
            uint16_t ink = on ? C(10, 12, 30) : C(60, 68, 104);
            rrect(x0, y0, x0 + 26, y0 + 25, 6, on ? mod_col[i] : C(26, 30, 52));
#ifdef GNOME_PC_LABELS
            text5x7(mod_text[i], x0 + 6, y0 + 2, 3, ink);
#else
            rows5x7(mod_symbol[i], x0 + 6, y0 + 2, 3, ink);
#endif
        }
    }
    // the locks, in the strip at the bottom: Caps Lock, Num Lock, Scroll Lock
    static const char *const lock_text[3] = {"CAP", "NUM", "SCR"};
    static const uint8_t     lock_flag[3] = {GNOME_F_CAPS, GNOME_F_NUM, GNOME_F_SCROLL};
    static const uint16_t    lock_col[3]  = {C(255, 168, 56), C(88, 160, 255), C(206, 100, 236)};
    if (touches(0, GNOME_TFT_GROUND + 11, GNOME_TFT_W - 1, GNOME_TFT_H - 1)) {
        for (int i = 0; i < 3; i++) {
            int x0 = 7 + i * 42, y0 = GNOME_TFT_GROUND + 16;
            if (s->flags & lock_flag[i]) {
                rrect(x0, y0, x0 + 37, y0 + 19, 6, lock_col[i]);
                text5x7(lock_text[i], x0 + 3, y0 + 3, 2, C(10, 12, 30));
            } else {
                rrect(x0, y0, x0 + 37, y0 + 19, 6, C(26, 30, 52));
                text5x7(lock_text[i], x0 + 3, y0 + 3, 2, C(60, 68, 104));
            }
        }
    }
}

// ---- the whole picture ----------------------------------------------------------------------------------

void gnome_tft_render(uint16_t *buf, gnome_rect_t r, const gnome_tft_t *t, const gnome_state_t *s) {
    RB = buf;
    RX = r.x0;
    RY = r.y0;
    RW = r.x1 - r.x0 + 1;
    RH = r.y1 - r.y0 + 1;
    draw_world();
    draw_gift(t);
    draw_gnome(s);
    draw_badge(s);
    draw_tags(s);
}

// ---- what to draw again --------------------------------------------------------------------------------

void gnome_tft_init(gnome_tft_t *t) {
    t->gift_state  = GIFT_NONE;
    t->gift_layer  = 0;
    t->gift_h      = 0;
    t->gift_v      = 0;
    t->gift_ms     = 0;
    t->last_layer  = 0;
    t->last_anim   = 0;
    t->last_flags  = 0;
    t->first       = true;
    t->gift_dirty  = false;
    t->badge_dirty = false;
    t->mods_dirty  = false;
    t->locks_dirty = false;
    t->prev_gnome  = (gnome_rect_t){0, 0, 0, 0};
    t->prev_gift   = (gnome_rect_t){0, 0, 0, 0};
}

#define GIFT_START_H (150 * 16) // it drops from this high above its place, in sixteenths of a pixel
#define GIFT_GRAVITY (1100 * 16) // pixels a second, a second, in sixteenths

void gnome_tft_step(gnome_tft_t *t, const gnome_state_t *s, uint16_t dt) {
    int l = s->layer > 7 ? 7 : s->layer;
    if (s->anim == GNOME_ANGRY && t->last_anim != GNOME_ANGRY && t->gift_state == GIFT_FALL) {
        t->gift_v = -(t->gift_v * 6 / 10); // the present lands on his head and bounces off it
        t->gift_dirty = true;
    }
    t->last_anim = s->anim;
    if (t->first) {
        t->last_layer = (uint8_t)l;
        t->last_flags = s->flags;
        if (l > 0) { t->gift_state = GIFT_REST; t->gift_layer = (uint8_t)l; t->gift_h = 0; }
    }
    if (l != t->last_layer) { // a new layer: a present drops for it, or goes in a puff when you are back on the first
        t->last_layer  = (uint8_t)l;
        t->badge_dirty = true;
        if (l == 0) {
            if (t->gift_state != GIFT_NONE) { t->gift_state = GIFT_POP; t->gift_ms = 0; }
        } else {
            t->gift_state = GIFT_FALL;
            t->gift_layer = (uint8_t)l;
            t->gift_h     = GIFT_START_H;
            t->gift_v     = 0;
            t->gift_ms    = 0;
        }
        t->gift_dirty = true;
    }
    if (s->flags != t->last_flags) {
        uint8_t ch = (uint8_t)(s->flags ^ t->last_flags);
        if (ch & (GNOME_F_SHIFT | GNOME_F_CTRL | GNOME_F_ALT | GNOME_F_GUI)) t->mods_dirty = true;
        if (ch & (GNOME_F_CAPS | GNOME_F_NUM | GNOME_F_SCROLL)) t->locks_dirty = true;
        t->last_flags = s->flags;
    }
    if (t->gift_state == GIFT_FALL) {
        t->gift_v += GIFT_GRAVITY * dt / 1000;
        t->gift_h -= t->gift_v * dt / 1000;
        if (t->gift_h <= 0) {
            t->gift_h = 0;
            if (t->gift_v > 600 * 16 / 10) t->gift_v = -(t->gift_v * 4 / 10); // a bounce, then another, smaller
            else { t->gift_v = 0; t->gift_state = GIFT_REST; }
        }
        t->gift_dirty = true;
    } else if (t->gift_state == GIFT_POP) {
        t->gift_ms = (uint16_t)(t->gift_ms + dt);
        if (t->gift_ms >= 400) { t->gift_state = GIFT_NONE; t->gift_ms = 0; }
        t->gift_dirty = true;
    }
}

static gnome_rect_t clamp(gnome_rect_t r) {
    if (r.x0 < 0) r.x0 = 0;
    if (r.y0 < 0) r.y0 = 0;
    if (r.x1 > GNOME_TFT_W - 1) r.x1 = GNOME_TFT_W - 1;
    if (r.y1 > GNOME_TFT_H - 1) r.y1 = GNOME_TFT_H - 1;
    return r;
}

static gnome_rect_t join(gnome_rect_t a, gnome_rect_t b) {
    gnome_rect_t r = {a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0, a.x1 > b.x1 ? a.x1 : b.x1, a.y1 > b.y1 ? a.y1 : b.y1};
    return r;
}

static gnome_rect_t gnome_rect(const gnome_state_t *s) {
    int fx = s->x * GNOME_TFT_SCALE + 1;
    int gy = GNOME_TFT_GROUND / GNOME_TFT_SCALE - s->height;
    return clamp((gnome_rect_t){(int16_t)(fx - 42), (int16_t)((gy - 36) * GNOME_TFT_SCALE), (int16_t)(fx + 42), (int16_t)(GNOME_TFT_GROUND + 9)});
}

static int push(gnome_rect_t r, gnome_rect_t *out, int n, int max) { // the rectangle, cut into slabs that fit
    r         = clamp(r);
    int width = r.x1 - r.x0 + 1;
    if (width <= 0 || r.y1 < r.y0) return n;
    int rows = GNOME_TFT_MAX_PIXELS / width;
    for (int y = r.y0; y <= r.y1 && n < max; y += rows) {
        out[n++] = (gnome_rect_t){r.x0, (int16_t)y, r.x1, (int16_t)(y + rows - 1 < r.y1 ? y + rows - 1 : r.y1)};
    }
    return n;
}

int gnome_tft_dirty(gnome_tft_t *t, const gnome_state_t *s, gnome_rect_t *out, int max) {
    int n = 0;
    if (t->first) { // the first frame: the whole screen
        t->first       = false;
        t->prev_gnome  = gnome_rect(s);
        t->prev_gift   = gift_rect(t);
        t->gift_dirty  = false;
        t->badge_dirty = t->mods_dirty = t->locks_dirty = false;
        return push((gnome_rect_t){0, 0, GNOME_TFT_W - 1, GNOME_TFT_H - 1}, out, 0, max);
    }
    gnome_rect_t g = gnome_rect(s);
    n              = push(join(t->prev_gnome, g), out, n, max);
    t->prev_gnome  = g;
    if (t->gift_dirty) {
        gnome_rect_t q = gift_rect(t);
        n              = push(join(t->prev_gift, q), out, n, max);
        t->prev_gift   = q;
        t->gift_dirty  = false;
    }
    if (t->badge_dirty) { n = push((gnome_rect_t){0, 0, 64, 64}, out, n, max); t->badge_dirty = false; }
    if (t->mods_dirty) { n = push((gnome_rect_t){66, 0, GNOME_TFT_W - 1, 64}, out, n, max); t->mods_dirty = false; }
    if (t->locks_dirty) { n = push((gnome_rect_t){0, GNOME_TFT_GROUND + 11, GNOME_TFT_W - 1, GNOME_TFT_H - 1}, out, n, max); t->locks_dirty = false; }
    return n;
}
