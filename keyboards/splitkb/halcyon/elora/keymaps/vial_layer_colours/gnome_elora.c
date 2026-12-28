// SPDX-License-Identifier: GPL-2.0-or-later
//
// The gnome (users/gnome) on the Halcyon display module's colour screen. The master runs the simulation (it sees every key of both halves,
// the layer, the modifiers and the locks) and sends the gnome's state to the other half about fifteen times a second; the half with the display
// draws its screen from it, only the rectangles that changed. A build without a display module (the Cirque half) runs and sends, and draws nothing.
//
// The module's own screen (the layer number, Caps, Num, Scroll) is replaced: this draws the layer, the modifiers and the locks itself.

#include QMK_KEYBOARD_H
#include "halcyon.h"
#include "gnome.h"
#include "gnome_tft.h"
#include "split_util.h"
#include "timer.h"
#include "transactions.h"
#include <string.h>

#ifdef HLC_TFT_DISPLAY
#    include "qp.h"
#    include "qp_surface.h"
extern painter_device_t lcd;         // hlc_tft_display.c
extern painter_device_t lcd_surface;
static uint16_t         tft_buf[GNOME_TFT_MAX_PIXELS];
static gnome_tft_t      tft;
#endif

#define GNOME_FRAME_MS 66

// What display_module_housekeeping_task_user returns when it has nothing to draw this time. The module draws its own screen (the layer number, Caps, Num,
// Scroll) whenever it gets true back, on top of ours, so on the display half it must always be false; elsewhere nobody draws and it does not matter.
#ifdef HLC_TFT_DISPLAY
#    define GNOME_LEAVE_TO_MODULE false
#else
#    define GNOME_LEAVE_TO_MODULE true
#endif

static gnome_sim_t   sim;   // the master's
static gnome_state_t shown; // what the display half draws
static bool          started    = false;
static uint32_t      last_frame = 0;

static void sync_handler(uint8_t in_len, const void *in_data, uint8_t out_len, void *out_data) {
    if (in_len == sizeof(shown)) memcpy(&shown, in_data, sizeof(shown));
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (started && is_keyboard_master() && record->event.pressed) gnome_sim_key(&sim, IS_ENCODEREVENT(record->event));
    return true;
}

bool display_module_housekeeping_task_user(bool second_display) {
#ifdef HLC_TFT_DISPLAY
    if (second_display) return true; // two displays: the other half's screen keeps the module's own picture
#endif
    if (!started) {
        started = true;
        gnome_sim_init_single(&sim, GNOME_TFT_ART_W, 22, 14); // one screen: he walks out of it and back, over to nothing
        gnome_sim_set_gift(&sim, GNOME_TFT_GIFT_X / GNOME_TFT_SCALE); // a present that drops where he stands lands on his head
        memset(&shown, 0, sizeof(shown));
        transaction_register_rpc(GNOME_SYNC, sync_handler);
#ifdef HLC_TFT_DISPLAY
        gnome_tft_init(&tft);
#endif
        last_frame = timer_read32();
        return GNOME_LEAVE_TO_MODULE;
    }
    const uint32_t now = timer_read32();
    if (now - last_frame < GNOME_FRAME_MS) return GNOME_LEAVE_TO_MODULE;
    uint16_t dt = (uint16_t)(now - last_frame > 250 ? 250 : now - last_frame);
    last_frame  = now;

    if (is_keyboard_master()) {
        uint8_t flags = 0, mods = get_mods() | get_oneshot_mods();
        led_t   leds = host_keyboard_led_state();
        if (leds.caps_lock) flags |= GNOME_F_CAPS;
        if (leds.num_lock) flags |= GNOME_F_NUM;
        if (leds.scroll_lock) flags |= GNOME_F_SCROLL;
        if (mods & MOD_MASK_SHIFT) flags |= GNOME_F_SHIFT;
        if (mods & MOD_MASK_CTRL) flags |= GNOME_F_CTRL;
        if (mods & MOD_MASK_ALT) flags |= GNOME_F_ALT;
        if (mods & MOD_MASK_GUI) flags |= GNOME_F_GUI;
        gnome_sim_step(&sim, dt, get_highest_layer(layer_state | default_layer_state), flags);
        shown = sim.s;
        if (is_transport_connected()) transaction_rpc_send(GNOME_SYNC, sizeof(shown), &shown);
    }

#ifdef HLC_TFT_DISPLAY
    gnome_tft_step(&tft, &shown, dt);
    gnome_rect_t rects[12];
    int          n = gnome_tft_dirty(&tft, &shown, rects, 12);
    for (int i = 0; i < n; i++) {
        gnome_tft_render(tft_buf, rects[i], &tft, &shown);
        qp_viewport(lcd_surface, rects[i].x0, rects[i].y0, rects[i].x1, rects[i].y1);
        qp_pixdata(lcd_surface, tft_buf, (uint32_t)(rects[i].x1 - rects[i].x0 + 1) * (uint32_t)(rects[i].y1 - rects[i].y0 + 1));
    }
    qp_surface_draw(lcd_surface, lcd, 0, 0, false);
    qp_flush(lcd);
    return false; // the module's own drawing is skipped
#else
    return true;
#endif
}
