/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's library (browse.c bruma_lib, BRUMA_LIB 1): the sound browser lists the drum kits and SOFT PIANO only;
 * power-on: tracks 1..3 the soft piano, track 4 a kit; the hidden sounds still load by number (projects, the
 * editor). Run: cc -w -Ibuild/gen -Ifirmware/src tests/bruma_library_test.c -lm && ./a.out */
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
        else if (src == ENGI_FM6 && str_eq(ENGINES[src]->presets[k].name, "SOFT PIANO")) piano++;
        else other++, printf("  unexpected: %s %s\n", ENGINES[src]->name, ENGINES[src]->presets[k].name);
    }
    bad += check("library: the browser lists the drum kits, SOFT PIANO and GRAIN's sounds, nothing else",
                 kits == ENGINES[ENGI_DRUM]->npresets && piano == 1u && grain == ENGINES[8]->npresets && !other);
    bad += check("  power-on: tracks 1..3 FM6 SOFT PIANO, track 4 a drum kit",
                 trk[0].engine == ENGI_FM6 && trk[1].engine == ENGI_FM6 && trk[2].engine == ENGI_FM6 &&
                 trk[3].engine == ENGI_DRUM && trk[0].preset == TRK_SOFT_PIANO &&
                 str_eq(ENGINES[ENGI_FM6]->presets[TRK_SOFT_PIANO].name, "SOFT PIANO"));
    bad += check("  a hidden sound still loads by number (FM6 F1 TINE EP)",
                 (apply_preset_to(&trk[1], 0), str_eq(ENGINES[ENGI_FM6]->presets[trk[1].preset].name, "TINE EP")));
    printf("%s\n", bad ? "BRUMA LIBRARY TEST FAILED" : "bruma library test passed");
    return bad != 0;
}
