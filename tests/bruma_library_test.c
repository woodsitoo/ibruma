/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's library (browse.c bruma_lib, BRUMA_LIB 1): the sound browser lists the drum kits and GRAIN's sounds;
 * power-on: tracks 1..3 hertzzz's own, track 4 a kit; a project's sound of a synth that is gone (HZ_SYNTHS 0) turns
 * into its track's own. Run: cc -w -Ibuild/gen -Ifirmware/src tests/bruma_library_test.c -lm && ./a.out */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

int main(void)
{
    int bad = 0;
    uint32_t total, n, k, src, kits = 0, piano = 0, grain = 0, other = 0;
    ui_power_on();
    list_scan(LM_ALL, 0xFFFFFFFFu, 0, 0xFFFFFFFFu, &src, &k, &total);
    for (n = 0; n < total; n++) {
        src = preset_all_at(n, &k);
        if (src == ENGI_DRUM) kits++;
        else if (src == 8u) grain++;
        else if (src == ENGI_FM6) piano++;
        else other++, printf("  unexpected: %s %s\n", ENGINES[src]->name, ENGINES[src]->presets[k].name);
    }
    bad += check("library: the browser lists the drum kits and GRAIN's sounds, nothing else",
                 kits == ENGINES[ENGI_DRUM]->npresets && !piano && grain == ENGINES[8]->npresets && !other);
    bad += check("  power-on: tracks 1..3 hertzzz's own sounds, track 4 a drum kit",
                 trk[0].engine == 8u && trk[1].engine == 8u && trk[2].engine == 8u && trk[3].engine == ENGI_DRUM &&
                 trk[0].preset == GRAIN_TINE && str_eq(ENGINES[8]->presets[GRAIN_TINE].name, "TINE ROOM"));
    trk[1].eng_req = ENGI_FM6;
    hz_sound();
    bad += check("  a project's FM6 track (gone) plays its track's own sound", trk[1].eng_req == 8u && trk[1].preset == TRK_DEF[1][1]);
    bad += check("  the drums keep the engine's number", trk[3].eng_req == ENGI_DRUM);
    printf("%s\n", bad ? "BRUMA LIBRARY TEST FAILED" : "bruma library test passed");
    return bad != 0;
}
