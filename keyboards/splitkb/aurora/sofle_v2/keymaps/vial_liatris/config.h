/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright 2023 splitkb.com <support@splitkb.com> */

#pragma once

#define ENCODER_RESOLUTION 2

#define VIAL_KEYBOARD_UID {0x7D, 0x14, 0xDC, 0x89, 0xAC, 0x23, 0x79, 0xF8}

#define VIAL_UNLOCK_COMBO_ROWS { 0, 5 }
#define VIAL_UNLOCK_COMBO_COLS { 0, 0 }

#define RGB_MATRIX_FRAMEBUFFER_EFFECTS
#define RGB_MATRIX_KEYPRESSES

#define DYNAMIC_KEYMAP_LAYER_COUNT 8

// The serial link between the halves: full duplex on two wires, GP1 to GP1 and GP16 to GP16 (the PCB's own data wire and a second one,
// soldered on), the LED chain on GP0 as on the PCB. The pins are fixed by side, not by who is master: the left half always sends on GP16 and
// listens on GP1, the right half the other way round, so each wire always carries data the same way whichever half has USB (rules.mk: SIDE).
// With the usual arrangement, the master sending on GP1, the pair worked with USB on the right half only.
#undef SOFT_SERIAL_PIN
#define SERIAL_USART_FULL_DUPLEX
#ifdef SOFLE_SIDE_LEFT
#    define SERIAL_USART_TX_PIN 16U
#    define SERIAL_USART_RX_PIN 1U
#else
#    define SERIAL_USART_TX_PIN 1U
#    define SERIAL_USART_RX_PIN 16U
#endif

// The active layer goes to the other half, so each half can light its own LEDs for it (layer_colours.c) and the slave's OLED follows too.
#define SPLIT_LAYER_STATE_ENABLE

#ifdef LAYER_COLOURS_ON
// Layer colours (layer_colours.c): a colour for every LED on every layer, kept in EEPROM.
// The table lives after everything else: the macro buffer is the last area Vial lays out and
// takes whatever is left, so shrinking its end by LC_EEPROM_SIZE moves nothing that exists.
#define LC_EEPROM_SIZE 512
#define DYNAMIC_KEYMAP_EEPROM_MAX_ADDR (TOTAL_EEPROM_BYTE_COUNT - 1 - LC_EEPROM_SIZE)
#endif

// The split transactions this keymap may use (one slot each, used or not): layer colours (the half with USB sends each change on to the
// other half) and the gnome's state for the other OLED (users/gnome).
#define SPLIT_TRANSACTION_IDS_USER LAYER_COLOURS_SYNC, GNOME_SYNC
