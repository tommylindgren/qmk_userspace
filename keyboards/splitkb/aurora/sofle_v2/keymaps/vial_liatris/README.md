# vial_liatris: Vial on an Aurora Sofle V2 with a Liatris in each half

Vial (vial-qmk) for a splitkb Aurora Sofle V2 whose controllers are **Liatris (RP2040)**, one OLED and one rotary encoder per half, with per-layer LED
colours (`layer_colours.c`, edited in Nazg) and a gnome walking across the two OLEDs (`users/gnome`, its own README). Started from splitkb's `vial_hlc`
with the Halcyon modules taken out.

## What it needs of the hardware

The two halves are wired for full duplex: the PCB's own data wire (GP1 to GP1) **and a second wire soldered on, GP16 to GP16**, both straight; the LED chain stays on GP0.
A pair without the second wire needs another link setup, not this one (splitkb's half-duplex default is what `vial_hlc` uses).

## Building

One firmware file for each half, the side fixed in the firmware, and each file flashed on its own half:

```
qmk compile -kb splitkb/aurora/sofle_v2/rev1 -km vial_liatris -e TARGET=sofle_L -e SIDE=left     # the left half
qmk compile -kb splitkb/aurora/sofle_v2/rev1 -km vial_liatris -e TARGET=sofle_R -e SIDE=right    # the right half
```

Flash a half by holding BOOT while plugging it in and dropping the `.uf2` on the `RPI-RP2` drive. A file on the wrong half and the link between the halves
does not work. Pass the `-e` flags as separate arguments.

| Option | Effect |
|---|---|
| `SIDE=left` or `right` | **required**: which half the file is for |
| `LAYER_COLOURS=no` | leave out layer colours (on by default) |
| `GNOME=no` | keep the keyboard's own OLED screens instead of the gnome |
| `POWER_LED=off` or `on` | the Liatris's orange LED only goes out / is left alone; by default it blinks what the half is at start (one blink left, two right, then a long light for the master, the half with USB) and goes out. GP24 is the Liatris's LED, not another controller's. |

## Why the serial pins follow the side

The pins are fixed by side, not by who is master: the left half always sends on GP16 and listens on GP1, the right half the other way, so each wire always carries
data the same way whichever half has USB. With the usual arrangement (the master sending on GP1) this pair worked only with USB on the right half: with USB on the
left, the right half ran but never heard the master. Why the GP1 wire carried data from the right half to the left and not the other way is not known; power was
ruled out. With the pins fixed by side USB works on either half.

The side is also fixed in the firmware (`side.c`) and not read from the handedness pin.

## Layer colours

A colour for every LED on every layer, painted from Nazg (its Layer colours section) and kept in EEPROM, shown on both halves; a layer change follows to the other half
(`SPLIT_LAYER_STATE_ENABLE`: without it the slave never learns the active layer and keeps showing layer 0). The protocol is a Nazg-specific raw HID command
(`0xB0`), described in `docs/research_material/layer-colours.md` in the Nazg repository, which also has the editing side.

**The command is not protected by Vial's unlock:** a program that can open the keyboard's HID interface can read and write the colours (not the keymap or macros),
and the writes are stored in EEPROM. The values it accepts are range-checked. Layer colours take 512 bytes of the macro space (the table lives after the macro
buffer; `config.h`).

## Seen working, and not

Seen working on one pair (all keys, both OLEDs and LED chains, layer colours painted from Nazg and followed to the other half, the gnome, USB on either half).
Not tried on another pair or another RP2040 controller. Vial keeps keymap, macros and the other settings in the EEPROM of the half that is master and does
not sync them: a change made with USB on one half is not seen with USB on the other (the layer colours are synced). Load the same `.vil` with each half as master.
