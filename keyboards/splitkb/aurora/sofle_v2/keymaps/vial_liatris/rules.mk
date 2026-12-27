VIA_ENABLE = yes
VIAL_ENABLE = yes
VIALRGB_ENABLE = yes

ENCODER_MAP_ENABLE = yes

CONVERT_TO = liatris

# One firmware file for each half: build with -e SIDE=left and -e SIDE=right, and flash each on its own half. The side is fixed in the firmware
# (side.c), not read from the handedness pin, and the serial pins follow it (config.h).
ifeq ($(filter left right,$(SIDE)),)
    $(error SIDE must be left or right: build once for each half, e.g. -e SIDE=left)
endif
SRC += side.c
ifeq ($(SIDE),left)
    OPT_DEFS += -DSOFLE_SIDE_LEFT
endif

# Layer colours (layer_colours.c): on unless built with -e LAYER_COLOURS=no
ifneq ($(LAYER_COLOURS),no)
    SRC += layer_colours.c
    OPT_DEFS += -DLAYER_COLOURS_ON
endif

# The gnome on the OLEDs: users/gnome (gnome.c, gnome_oled.c), used by naming it as the user folder; -e GNOME=no keeps the keyboard's own screens.
# Its README says what a keymap needs: this line and GNOME_SYNC in SPLIT_TRANSACTION_IDS_USER (config.h).
ifneq ($(GNOME),no)
    USER_NAME := gnome
endif

# The Liatris's power LED (powerled.c): blinks what this half is at start (one blink left, two right, then a long light for the master), then goes out.
# -e POWER_LED=off: only goes out; -e POWER_LED=on: left alone. GP24 is the Liatris's LED: not for another controller.
ifneq ($(POWER_LED),on)
    SRC += powerled.c
    ifeq ($(POWER_LED),off)
        OPT_DEFS += -DSOFLE_LED_QUIET
    endif
endif
