/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* SETTINGS > UI SOUNDS (firmware/src/click.c uis_*) through the real UI: a button knocks, a knob ticks, a key is silent,
 * MASTER down silences them, the setting turns them off and stays with the preferences. With an argument writes
 * them as a WAV. Run: cc -w -Ibuild/gen -Ifirmware/src tests/hertzzz_uisound_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
static FILE *wav;
static int32_t heard(uint32_t ms)
{
    int32_t o[2 * CTL], pk = 0;
    for (uint32_t t = 0; t < ms * 44u; t += CTL) {
        memset(o, 0, sizeof o);
        uis_render(o, CTL);
        for (uint32_t i = 0; i < CTL; i++) { int32_t a = o[2 * i] < 0 ? -o[2 * i] : o[2 * i]; if (a > pk) pk = a; if (wav) wav_put(wav, o[2 * i], o[2 * i + 1]); }
    }
    return pk;
}
int main(int argc, char **argv)
{
    int bad = 0;
    int32_t a, b;
    ui_power_on(); frame(); song.master_q12 = midi_master_physical_q12 = 2048; heard(200);
    if (argc > 1 && (wav = fopen(argv[1], "wb"))) wav_hdr(wav, 0);
    press(B_ENV); a = heard(300);
    turn(EN_K1, 1); b = heard(300);
    printf("  knock %d, tick %d\n", (int)a, (int)b);
    bad += check("UI SOUNDS: a button knocks, a knob ticks softer", a > 2000 && b > 1000 && b < a && a < 8000);
    bad += check("  both have ended", heard(20) == 0);
    for (int i = 0; i < 12; i++) { turn(EN_K1, 1); heard(4); }
    bad += check("  a fast spin: ticks, no build-up", heard(100) < 3000);
    key_down(7); frame(); a = heard(50); key_up(7); frame();
    bad += check("  a note key: silent", a == 0);
    song.master_q12 = 0; press(B_ENV); a = heard(50); song.master_q12 = 2048;
    bad += check("  MASTER at zero: silent", a == 0);
    PREF_BITS |= PREF_UIS_OFF; press(B_ENV); heard(50); press(B_LFO); turn(EN_K1, 1);
    bad += check("  OFF: silent", heard(50) == 0);
    ui.home = 1; ui.menu = 1; ui.menu_sel = MI_UISND; frame(); turn(EN_K1, 1); frame();
    bad += check("  the menu's row turns them on again", !(PREF_BITS & PREF_UIS_OFF));
    if (wav) { uint32_t n = (uint32_t)ftell(wav) - 44u; fseek(wav, 0, SEEK_SET); wav_hdr(wav, n / 4u); fclose(wav); }
    printf("%s\n", bad ? "UI SOUNDS TEST FAILED" : "ui sounds test passed");
    return bad != 0;
}
