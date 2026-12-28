// SPDX-License-Identifier: GPL-2.0-or-later
//
// Runs the gnome's simulation without a keyboard and prints when what he does changes:
//   cc -std=c99 -I.. -o sim_test sim_test.c ../gnome.c && ./sim_test
#include <stdbool.h>
#include <stdio.h>
#include "gnome.h"

static const char *names[] = {"WALK", "RUN", "WAVE", "SLEEP", "STARTLE", "JUMP", "TIP", "BOW", "DANCE", "CHEER", "YAWN", "LOOK", "JUGGLE", "ANGRY"};

int main(void) {
    gnome_sim_t g;
    gnome_sim_init(&g);
    int       last = -1, lastdir = -1;
    uint32_t  t    = 0;
    uint8_t   layer = 0;
    for (; t < 200000; t += 66) {
        // what the "user" does
        if (t >= 30000 && t < 33000 && (t / 66) % 3 == 0) gnome_sim_key(&g, false); // typing hard for three seconds
        static bool enc = false, lay = false, wake = false;
        if (t >= 45000 && !enc) { enc = true; gnome_sim_key(&g, true); }            // an encoder turn
        if (t >= 50000 && !lay) { lay = true; layer = 2; }                          // a layer change
        if (t >= 140000 && !wake) { wake = true; gnome_sim_key(&g, false); }        // a key after he has fallen asleep
        gnome_sim_step(&g, 66, layer, 0);
        if (g.s.anim != last || g.s.dir != lastdir) {
            printf("%6.1fs  %-8s x=%4d dir=%s heat=%u\n", t / 1000.0, names[g.s.anim], g.s.x, g.s.dir ? "left " : "right", g.heat);
            last    = g.s.anim;
            lastdir = g.s.dir;
        }
    }
    return 0;
}
