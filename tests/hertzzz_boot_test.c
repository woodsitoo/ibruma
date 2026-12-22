/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* Power-on is a plain MIDI keyboard: a key a note on every track, though STRUM was left on and the template has CHORD
 * and HOLD on; either turned on plays chords again. Run: cc -O1 -w -Ibuild/gen -Ifirmware/src tests/hertzzz_boot_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static void blocks(uint32_t n) { while (n--) events_block(CTL); }
static uint32_t sounding_n(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].gate;
    return n;
}
static uint32_t tap_n(uint32_t k, uint32_t key, uint32_t *left)      /* notes while down; left once let go */
{
    uint32_t n;
    song.sel = (uint8_t)k;
    key_down(key); blocks(60); n = sounding_n(&trk[k]);
    key_up(key); blocks(60); *left = sounding_n(&trk[k]);
    return n;
}

int main(void)
{
    int bad = 0, one = 1, off = 1;
    uint32_t k, key, left;
    ui_power_on(); blocks(1);
    for (k = 0; k < 3u; k++) { trk[k].p[P_CHRD] = CH_SCALE; trk[k].p[P_SCALE] = 1; trk[k].p[P_CHOLD] = 1; }
    gtr_set[GS_ON] = 1;
    bad += check("before: a key plays a chord", tap_n(0, 7, &left) >= 3u);
    template_save();
    ui_power_on(); gtr_set[GS_ON] = 1;               /* power-on, as main.c: the settings' STRUM, the template */
    project_boot();
    bad += check("the template with CHORD on is the one loaded", trk[0].p[P_CHRD] == CH_SCALE);
    keys_plain(); blocks(4);
    for (k = 0; k < 3u; k++)
        for (key = 0; key < 27u; key++) { one &= tap_n(k, key, &left) == 1u; off &= !left; }
    bad += check("power-on: every key one note, tracks 1..3", one);
    bad += check("  and it ends when let go", off);
    trk[0].p[P_CHRD] = CH_SCALE;
    bad += check("CHORD turned on: a chord", tap_n(0, 7, &left) == 3u);
    trk[0].p[P_CHRD] = 0; gtr_set[GS_ON] = 1;
    bad += check("STRUM turned on: a chord", tap_n(0, 7, &left) >= 3u);
    gtr_set[GS_ON] = 0; blocks(4);
    bad += check("turned off: one note again", tap_n(0, 7, &left) == 1u);
    puts(bad ? "HERTZZZ BOOT TEST FAILED" : "hertzzz boot test passed");
    return bad != 0;
}
