// SPDX-License-Identifier: GPL-2.0-or-later
//
// Layer colours: a colour for every LED on every layer, chosen with Nazg and kept in EEPROM.
// The wire format is docs/research_material/layer-colours.md in the Nazg repository.

#pragma once

#include <stdint.h>

#define LC_COMMAND_ID 0xB0 // top-level id: VIA uses 0x01-0x15, Vial 0xFE, Keychron 0xA0-0xAB

#define LC_FORMAT 1
#define LC_LAYER_COUNT DYNAMIC_KEYMAP_LAYER_COUNT
#define LC_LED_COUNT RGB_MATRIX_LED_COUNT
#define LC_PALETTE_SIZE 16

// The palette entry that means dark: a layer nobody has painted lights nothing, so what Nazg paints on a layer
// is all that lights while it is active. The default palette's black; Nazg's categories use it too.
#define LC_OFF_SLOT 14

enum lc_sub_id {
    LC_INFO          = 0x00,
    LC_READ_PALETTE  = 0x01,
    LC_WRITE_PALETTE = 0x02,
    LC_READ_TABLE    = 0x03,
    LC_WRITE_TABLE   = 0x04,
    LC_ENABLE        = 0x05,
    LC_READ_MAP      = 0x06, // the LED of each matrix position in one row
    LC_READ_FLAGS    = 0x07, // each LED's flags: which are underglow
};

enum lc_status {
    LC_OK       = 0,
    LC_BAD_ARGS = 1,
};

// Messages sent to the other half, one per change; the same pieces the host writes.
enum lc_sync_kind {
    LC_SYNC_PALETTE = 0, // [kind][start][count][H S V ...]
    LC_SYNC_TABLE   = 1, // [kind][layer][first][count][index ...]
    LC_SYNC_ENABLE  = 2, // [kind][0 or 1]
};
