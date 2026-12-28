VIA_ENABLE = yes
VIAL_ENABLE = yes
VIALRGB_ENABLE = yes

ENCODER_MAP_ENABLE = yes

# This adds module functionality to your keyboard (files found in users/halcyon_modules)
USER_NAME := halcyon_modules

SRC += halcyon_overrides.c
SRC += layer_colours.c

# The gnome (users/gnome) on the Halcyon display module's screen. It is a module of its own, taken in by its path because USER_NAME is
# halcyon_modules already. -e GNOME=no leaves it out and the module's own screen stays.
ifneq ($(GNOME),no)
    ifeq ($(QMK_USERSPACE),)
        $(error QMK_USERSPACE is not set: build with `qmk compile`, or set it to this repository, to find users/gnome)
    endif
    GNOME_PATH := $(QMK_USERSPACE)/users/gnome
    VPATH      += $(GNOME_PATH)
    EXTRAINCDIRS += $(GNOME_PATH)
    SRC += gnome.c gnome_figure.c gnome_tft.c gnome_elora.c
endif
