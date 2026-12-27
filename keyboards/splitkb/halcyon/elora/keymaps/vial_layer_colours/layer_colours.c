// SPDX-License-Identifier: GPL-2.0-or-later
//
// Layer colours: a colour for every LED on every layer, chosen with Nazg and kept in EEPROM.
// Wire format and reasoning: docs/research_material/layer-colours.md in the Nazg repository.
//
// Both halves keep the whole table. The half with USB takes the host's commands, stores them and
// sends the same piece on to the other half; when the halves meet again it sends everything.

#include QMK_KEYBOARD_H
#include "layer_colours.h"
#include "eeprom.h"
#include "split_util.h"
#include "transactions.h"
#include "via.h"

// EEPROM, after the end of the macro buffer (config.h gave LC_EEPROM_SIZE back):
//   +0  'L' 'C' format enabled     +4  palette, 16 x (H S V)     +52  table, two LEDs to a byte
#define LC_EEPROM_ADDR (DYNAMIC_KEYMAP_EEPROM_MAX_ADDR + 1)
#define LC_ADDR_MAGIC LC_EEPROM_ADDR
#define LC_ADDR_ENABLED (LC_EEPROM_ADDR + 3)
#define LC_ADDR_PALETTE (LC_EEPROM_ADDR + 4)
#define LC_ADDR_TABLE (LC_ADDR_PALETTE + LC_PALETTE_SIZE * 3)
#define LC_ROW_BYTES ((LC_LED_COUNT + 1) / 2)
#define LC_EEPROM_USED (4 + LC_PALETTE_SIZE * 3 + LC_LAYER_COUNT * LC_ROW_BYTES)

_Static_assert(LC_EEPROM_USED <= LC_EEPROM_SIZE, "layer colours need more EEPROM than config.h set aside");

// What the host may ask for in one report: a report is 32 bytes.
#define LC_MAX_PALETTE_ENTRIES 8
#define LC_MAX_TABLE_LEDS 24

static uint8_t lc_palette[LC_PALETTE_SIZE][3];
static uint8_t lc_table[LC_LAYER_COUNT][LC_LED_COUNT]; // palette index per LED, one to a byte in RAM
static bool    lc_enabled = false;

// The default palette: sixteen colours, slot 14 dark (LC_OFF_SLOT); Nazg changes them.
// clang-format off
static const uint8_t lc_default_palette[LC_PALETTE_SIZE][3] = {
    {21, 255, 255},  {85, 255, 255}, {0, 0, 255},     {38, 255, 255}, {128, 200, 255}, {170, 255, 255}, {213, 255, 255}, {150, 150, 255},
    {190, 255, 255}, {200, 60, 255}, {205, 150, 255}, {0, 255, 255},  {28, 255, 230},  {160, 120, 255}, {0, 0, 0},       {0, 0, 0},
};
// clang-format on

// ---- storing ------------------------------------------------------------------------------

static void lc_store_enabled(void) {
    eeprom_update_byte((uint8_t *)LC_ADDR_ENABLED, lc_enabled ? 1 : 0);
}

static void lc_store_palette(uint8_t start, uint8_t count) {
    eeprom_update_block(&lc_palette[start][0], (void *)(LC_ADDR_PALETTE + start * 3), count * 3);
}

static void lc_store_table(uint8_t layer, uint8_t first, uint8_t count) {
    for (uint8_t b = first / 2; b <= (first + count - 1) / 2; b++) {
        uint8_t lo = lc_table[layer][b * 2] & 0x0F;
        uint8_t hi = (b * 2 + 1 < LC_LED_COUNT) ? (lc_table[layer][b * 2 + 1] & 0x0F) : 0;
        eeprom_update_byte((uint8_t *)(LC_ADDR_TABLE + layer * LC_ROW_BYTES + b), lo | (hi << 4));
    }
}

static void lc_load(void) {
    eeprom_read_block(lc_palette, (void *)LC_ADDR_PALETTE, sizeof(lc_palette));
    for (uint8_t layer = 0; layer < LC_LAYER_COUNT; layer++) {
        for (uint8_t b = 0; b < LC_ROW_BYTES; b++) {
            uint8_t v              = eeprom_read_byte((uint8_t *)(LC_ADDR_TABLE + layer * LC_ROW_BYTES + b));
            lc_table[layer][b * 2] = v & 0x0F;
            if (b * 2 + 1 < LC_LED_COUNT) lc_table[layer][b * 2 + 1] = v >> 4;
        }
    }
    lc_enabled = eeprom_read_byte((uint8_t *)LC_ADDR_ENABLED) == 1;
}

static void lc_init(void) {
    bool valid = eeprom_read_byte((uint8_t *)LC_ADDR_MAGIC) == 'L' && eeprom_read_byte((uint8_t *)(LC_ADDR_MAGIC + 1)) == 'C' && eeprom_read_byte((uint8_t *)(LC_ADDR_MAGIC + 2)) == LC_FORMAT;
    if (valid) {
        lc_load();
        return;
    }
    // First start with this firmware: the default palette, every LED dark, switched off, so the board behaves
    // as it did until Nazg turns it on, and then lights only what has been painted.
    memcpy(lc_palette, lc_default_palette, sizeof(lc_palette));
    memset(lc_table, LC_OFF_SLOT, sizeof(lc_table));
    lc_enabled = false;
    lc_store_palette(0, LC_PALETTE_SIZE);
    for (uint8_t layer = 0; layer < LC_LAYER_COUNT; layer++)
        lc_store_table(layer, 0, LC_LED_COUNT);
    lc_store_enabled();
    eeprom_update_byte((uint8_t *)LC_ADDR_MAGIC, 'L');
    eeprom_update_byte((uint8_t *)(LC_ADDR_MAGIC + 1), 'C');
    eeprom_update_byte((uint8_t *)(LC_ADDR_MAGIC + 2), LC_FORMAT);
}

// ---- changing: what the host asks for, and what the other half is told -------------------------

static bool lc_apply_palette(uint8_t start, uint8_t count, const uint8_t *hsv) {
    if (count == 0 || count > LC_MAX_PALETTE_ENTRIES || start + count > LC_PALETTE_SIZE) return false;
    memcpy(&lc_palette[start][0], hsv, count * 3);
    lc_store_palette(start, count);
    return true;
}

static bool lc_apply_table(uint8_t layer, uint8_t first, uint8_t count, const uint8_t *indexes) {
    if (layer >= LC_LAYER_COUNT || count == 0 || count > LC_MAX_TABLE_LEDS || first + count > LC_LED_COUNT) return false;
    for (uint8_t i = 0; i < count; i++)
        if (indexes[i] >= LC_PALETTE_SIZE) return false;
    memcpy(&lc_table[layer][first], indexes, count);
    lc_store_table(layer, first, count);
    return true;
}

static void lc_apply_enabled(bool on) {
    lc_enabled = on;
    lc_store_enabled();
}

static bool lc_send(const uint8_t *message, uint8_t length) {
    return transaction_rpc_send(LAYER_COLOURS_SYNC, length, message);
}

// The other half: the same pieces, applied as they arrive.
static void lc_slave_handler(uint8_t in_size, const void *in, uint8_t out_size, void *out) {
    const uint8_t *m = (const uint8_t *)in;
    if (in_size < 2) return;
    switch (m[0]) {
        case LC_SYNC_PALETTE:
            if (in_size >= 3 && in_size >= 3 + m[2] * 3) lc_apply_palette(m[1], m[2], m + 3);
            break;
        case LC_SYNC_TABLE:
            if (in_size >= 4 && in_size >= 4 + m[3]) lc_apply_table(m[1], m[2], m[3], m + 4);
            break;
        case LC_SYNC_ENABLE:
            lc_apply_enabled(m[1] != 0);
            break;
    }
}

static void lc_forward_palette(uint8_t start, uint8_t count) {
    uint8_t m[3 + LC_MAX_PALETTE_ENTRIES * 3] = {LC_SYNC_PALETTE, start, count};
    memcpy(m + 3, &lc_palette[start][0], count * 3);
    lc_send(m, 3 + count * 3);
}

static void lc_forward_table(uint8_t layer, uint8_t first, uint8_t count) {
    uint8_t m[4 + LC_MAX_TABLE_LEDS] = {LC_SYNC_TABLE, layer, first, count};
    memcpy(m + 4, &lc_table[layer][first], count);
    lc_send(m, 4 + count);
}

// ---- the host's command ------------------------------------------------------------------------

// Request  [0xB0][sub-id][data ...]       Reply  [0xB0][sub-id][status][data ...]
void raw_hid_receive_kb(uint8_t *data, uint8_t length) {
    if (data[0] != LC_COMMAND_ID || length < 32) {
        data[0] = id_unhandled; // not ours: VIA's own "unhandled", the probe's answer
        return;
    }
    uint8_t req[32];
    memcpy(req, data, 32);
    memset(data + 2, 0, 30);
    data[0] = LC_COMMAND_ID;
    data[1] = req[1];
    data[2] = LC_OK;

    switch (req[1]) {
        case LC_INFO:
            data[3] = LC_FORMAT;
            data[4] = LC_LAYER_COUNT;
            data[5] = LC_LED_COUNT;
            data[6] = LC_PALETTE_SIZE;
            data[7] = lc_enabled ? 1 : 0;
            data[8] = MATRIX_ROWS;
            data[9] = MATRIX_COLS;
            break;
        case LC_READ_PALETTE: { // [start][count] -> [start][count][H S V ...]
            uint8_t start = req[2], count = req[3];
            if (count == 0 || count > LC_MAX_PALETTE_ENTRIES || start + count > LC_PALETTE_SIZE) {
                data[2] = LC_BAD_ARGS;
                break;
            }
            data[3] = start;
            data[4] = count;
            memcpy(data + 5, &lc_palette[start][0], count * 3);
            break;
        }
        case LC_WRITE_PALETTE: { // [start][count][H S V ...] -> [start][count]
            uint8_t start = req[2], count = req[3];
            if (!lc_apply_palette(start, count, req + 4)) {
                data[2] = LC_BAD_ARGS;
                break;
            }
            data[3] = start;
            data[4] = count;
            if (is_keyboard_master() && is_transport_connected()) lc_forward_palette(start, count);
            break;
        }
        case LC_READ_TABLE: { // [layer][first][count] -> [layer][first][count][index ...]
            uint8_t layer = req[2], first = req[3], count = req[4];
            if (layer >= LC_LAYER_COUNT || count == 0 || count > LC_MAX_TABLE_LEDS || first + count > LC_LED_COUNT) {
                data[2] = LC_BAD_ARGS;
                break;
            }
            data[3] = layer;
            data[4] = first;
            data[5] = count;
            memcpy(data + 6, &lc_table[layer][first], count);
            break;
        }
        case LC_WRITE_TABLE: { // [layer][first][count][index ...] -> [layer][first][count]
            uint8_t layer = req[2], first = req[3], count = req[4];
            if (!lc_apply_table(layer, first, count, req + 5)) {
                data[2] = LC_BAD_ARGS;
                break;
            }
            data[3] = layer;
            data[4] = first;
            data[5] = count;
            if (is_keyboard_master() && is_transport_connected()) lc_forward_table(layer, first, count);
            break;
        }
        case LC_ENABLE: { // [0 or 1] -> [enabled]
            if (req[2] > 1) {
                data[2] = LC_BAD_ARGS;
                break;
            }
            lc_apply_enabled(req[2] == 1);
            data[3]      = lc_enabled ? 1 : 0;
            uint8_t m[2] = {LC_SYNC_ENABLE, lc_enabled ? 1 : 0};
            if (is_keyboard_master() && is_transport_connected()) lc_send(m, 2);
            break;
        }
        case LC_READ_MAP: { // [row] -> [row][columns][LED index per column, 0xFF for none]
            uint8_t row = req[2];
            if (row >= MATRIX_ROWS) {
                data[2] = LC_BAD_ARGS;
                break;
            }
            data[3] = row;
            data[4] = MATRIX_COLS;
            for (uint8_t col = 0; col < MATRIX_COLS; col++)
                data[5 + col] = g_led_config.matrix_co[row][col];
            break;
        }
        case LC_READ_FLAGS: { // [first][count] -> [first][count][flags ...]
            uint8_t first = req[2], count = req[3];
            if (count == 0 || count > LC_MAX_TABLE_LEDS || first + count > LC_LED_COUNT) {
                data[2] = LC_BAD_ARGS;
                break;
            }
            data[3] = first;
            data[4] = count;
            for (uint8_t i = 0; i < count; i++)
                data[5 + i] = g_led_config.flags[first + i];
            break;
        }
        default:
            data[0] = id_unhandled;
            break;
    }
}

// ---- the other half meeting again: send it everything, one piece to a call ---------------------

#define LC_CHUNKS_PER_LAYER ((LC_LED_COUNT + LC_MAX_TABLE_LEDS - 1) / LC_MAX_TABLE_LEDS)
#define LC_RESYNC_STEPS (2 + 1 + LC_LAYER_COUNT * LC_CHUNKS_PER_LAYER)

static uint8_t lc_resync_step   = LC_RESYNC_STEPS; // nothing to send until the halves meet
static bool    lc_was_connected = false;

void housekeeping_task_user(void) {
    if (!is_keyboard_master()) return;
    bool connected = is_transport_connected();
    if (connected && !lc_was_connected) lc_resync_step = 0;
    lc_was_connected = connected;
    if (!connected || lc_resync_step >= LC_RESYNC_STEPS) return;

    bool ok;
    if (lc_resync_step < 2) {
        uint8_t start                             = lc_resync_step * LC_MAX_PALETTE_ENTRIES;
        uint8_t m[3 + LC_MAX_PALETTE_ENTRIES * 3] = {LC_SYNC_PALETTE, start, LC_MAX_PALETTE_ENTRIES};
        memcpy(m + 3, &lc_palette[start][0], LC_MAX_PALETTE_ENTRIES * 3);
        ok = lc_send(m, sizeof(m));
    } else if (lc_resync_step == 2) {
        uint8_t m[2] = {LC_SYNC_ENABLE, lc_enabled ? 1 : 0};
        ok           = lc_send(m, 2);
    } else {
        uint8_t n                        = lc_resync_step - 3;
        uint8_t layer                    = n / LC_CHUNKS_PER_LAYER;
        uint8_t first                    = (n % LC_CHUNKS_PER_LAYER) * LC_MAX_TABLE_LEDS;
        uint8_t count                    = LC_LED_COUNT - first < LC_MAX_TABLE_LEDS ? LC_LED_COUNT - first : LC_MAX_TABLE_LEDS;
        uint8_t m[4 + LC_MAX_TABLE_LEDS] = {LC_SYNC_TABLE, layer, first, count};
        memcpy(m + 4, &lc_table[layer][first], count);
        ok = lc_send(m, 4 + count);
    }
    if (ok) lc_resync_step++; // a piece that did not go is tried again on the next call
}

void keyboard_post_init_user(void) {
    lc_init();
    transaction_register_rpc(LAYER_COLOURS_SYNC, lc_slave_handler);
}

// ---- lighting ------------------------------------------------------------------------------------

// Each half runs this for its own LEDs, with the layer state the halves share. The palette's value
// is scaled by the board's brightness, so the brightness keys still dim it.
bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    if (!lc_enabled) return true;
    uint8_t layer = get_highest_layer(layer_state | default_layer_state);
    if (layer >= LC_LAYER_COUNT) return true;
    uint16_t brightness = rgb_matrix_get_val();
    for (uint8_t i = led_min; i < led_max && i < LC_LED_COUNT; i++) {
        const uint8_t *c   = lc_palette[lc_table[layer][i] & 0x0F];
        HSV            hsv = {c[0], c[1], (uint8_t)((uint16_t)c[2] * brightness / 255)};
        RGB            rgb = hsv_to_rgb(hsv);
        rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
    }
    return false;
}
