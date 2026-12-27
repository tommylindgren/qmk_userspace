// SPDX-License-Identifier: GPL-2.0-or-later
//
// Which half this is, fixed in the firmware (build with -e SIDE=left or -e SIDE=right, one file for each half), instead of read from the
// handedness pin at start. The serial pins follow it (config.h).

#include QMK_KEYBOARD_H

bool is_keyboard_left_impl(void) {
#ifdef SOFLE_SIDE_LEFT
    return true;
#else
    return false;
#endif
}
