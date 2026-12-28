# vial_layer_colours: a colour for every LED on every layer

A Vial keymap for the **Halcyon Elora rev2** (wired, RP2040) that lights each key, and the underglow, with a
colour chosen **per layer**: hold a layer key and the board shows what that layer changes. The colours are set
with the Nazg configurator over one extra command; Vial's own UI knows nothing of them.

It is `vial_hlc_legacy` with one addition, `layer_colours.c`. The keys, the matrix and the Vial UID are the
legacy keymap's.

**Save your layout first** (Vial's or Nazg's *Save to file*). By design nothing already stored should move, but the
Elora it was first tried on came up with the default keymap after the first flash, and the saved layout had to be
loaded again.

## Build

One firmware for each half, as the module on each is a compile-time choice. For a display on the left half and a
Cirque trackpad on the right:

```
qmk compile -kb splitkb/halcyon/elora/rev2 -km vial_layer_colours -e HLC_TFT_DISPLAY=1      -e TARGET=elora_left
qmk compile -kb splitkb/halcyon/elora/rev2 -km vial_layer_colours -e HLC_CIRQUE_TRACKPAD=1  -e TARGET=elora_right
```

The other module variables (`HLC_NONE`, `HLC_ENCODER`, `HLC_ENCODER_REV2`) work the same way. Flash each half on
its own, by double-tapping reset and dropping the `.uf2` on the disk that appears.

It needs a toolchain with a C library for `arm-none-eabi` (newlib): `qmk doctor` says if yours lacks it.

## What it does

- A table of **palette entries**, one for each LED on each layer, and a **palette of 16 colours** (HSV).
  Entry 14 is dark, and every LED starts at it, so a layer nobody has painted lights nothing.
- The LED lit is the one under the layer's key: `get_highest_layer(layer_state | default_layer_state)`. The
  underglow is in the table too.
- It starts **switched off**: the board behaves as before until it is switched on from Nazg.
- Both halves keep the whole table. The half with USB takes the host's commands and sends each change to the
  other; when the halves meet again it sends everything.

Colours are drawn by the RGB matrix, so **the RGB matrix must be on** (any effect) for them to show -- QMK runs no
indicators while it is off -- and the matrix's brightness scales them.

## Where it is stored

At the end of the EEPROM. Vial lays its areas out one after the other and gives the macro buffer whatever is left,
so `config.h` takes `LC_EEPROM_SIZE` (512 bytes) off the end of that buffer and the table lives in them. No other
area's address changes; the macro buffer is 512 bytes shorter.

## The command

Top-level id `0xB0`, in VIA's 32-byte report, answered through `raw_hid_receive_kb()`. A firmware without it
answers `0xFF`. Sub-commands: information, palette (read, write), a layer's table (read, write), the switch, the
LED map and the LEDs' flags (read). The wire format is written in the Nazg repository, in
`docs/research_material/layer-colours.md`.

## The gnome on the display

With the display module on a half, a little gnome walks through a snowy forest on its colour screen (`users/gnome`, its own README says what he does): he walks, waves,
runs when you type, jumps at an encoder turn, sleeps when you stop and carries a lantern while Caps Lock is on. The screen also shows the layer on a big badge, a
wrapped present with the layer's number that drops from the sky when you go to a layer above the first (and goes in a puff when you leave it), the held
modifiers as lit tags and Caps, Num and Scroll Lock in a strip at the bottom. It takes the place of the module's own screen (the layer number and the locks).
Layer colours are untouched: the command, the table and the lighting are as before.

`users/gnome` is its own folder, taken in by its path (the keymap's `USER_NAME` is `halcyon_modules` already), so the build needs `QMK_USERSPACE` set to this
repository, as `qmk compile` does. `-e GNOME=no` leaves the gnome out and the module's own screen stays. The half without the display (the Cirque half) runs the
gnome's simulation when it has USB and sends his state over, but draws nothing. With a display on both halves the second keeps the module's own picture.

## Status

Seen working on an Elora with a display on the left half and a Cirque trackpad on the right: the colours set from
Nazg, stored, read back and lit. Other module combinations, a board with an encoder module, and swapping which
half has the USB cable are not tried.

It is cut from splitkb's `qmk_userspace` at commit `2649a65`. A later commit there removes `vial_hlc_legacy`, so
this keymap carries its own copy of the legacy matrix and LED map (`config.h`, `halcyon_overrides.c`) and does
not follow that change.

GPL-2.0-or-later, as QMK.
