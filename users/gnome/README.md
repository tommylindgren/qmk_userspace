# gnome -- a little gnome walking across a split keyboard's two OLEDs

A gnome walks through a snowy forest that runs across both OLEDs: out of the left screen, over a gap of forest nobody sees, into the right
screen, and back. He reacts to what you do:

| What you do | What he does |
|---|---|
| nothing | walks, waves where he passes the middle of a screen |
| type | runs, the harder the faster |
| turn an encoder | jumps |
| change layer | stops and waves; the layer (0 to 7) is on a sign at the top |
| hold Shift / Ctrl / Alt / GUI | the letters S C A G at the top light up |
| Caps Lock | he carries a lit lantern |
| stop for 30 seconds | lies down and sleeps (where somebody can see him); a key wakes him with a "!" |

Written for the splitkb Aurora Sofle V2 (one 128 x 32 OLED per half, rotated 270 degrees so that each is 32 wide and 128 tall). Seen working on a
pair with Liatris controllers, QMK as of vial-qmk (December 2026).

## Using it in a keymap

1. In the keymap's `rules.mk`:

   ```
   USER_NAME := gnome
   ```

2. In the keymap's `config.h`, one split transaction for the state the master sends to the other half (add it to the list if the keymap has others):

   ```
   #define SPLIT_TRANSACTION_IDS_USER GNOME_SYNC
   ```

Needs `OLED_ENABLE` and a split keyboard whose OLEDs are 32 x 128 after rotation. The keymap must not define `process_record_user` or `oled_task_user` itself
(the gnome does, to see keys and to draw; the keyboard's own `oled_task_kb` stops drawing its status screen when `oled_task_user` returns false).

## How it works

`gnome.c` is the scene and the simulation, plain C with no QMK in it: it draws through a callback and is stepped with a time and the layer and modifiers.
`gnome_oled.c` is the QMK side: the master runs the simulation (it sees every key of both halves) and sends the eight-byte state to the other half about
fifteen times a second; each half draws its own screen from it.

`preview/` runs the same code on a computer, to look at him before flashing:

```
cd preview
cc -std=c99 -I.. -o gnome_preview gnome_preview.c ../gnome.c && ./gnome_preview > frames.txt
python3 -I sheet.py frames.txt out.png 0 12 62 128 5        # first scene, how many, from row, to row, scale
cc -std=c99 -I.. -o sim_test sim_test.c ../gnome.c && ./sim_test   # what he does over a few minutes of typing, turning and standing still
```
