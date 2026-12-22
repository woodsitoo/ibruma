/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* TEMPO's TIME (meter.c): the knob, the metronome's accents, the count-in, the patterns' lengths there and back, a
 * project; the chord keys in every mode of CHORD; CHORD and STRUM one at a time.
 * Run: cc -O1 -w -Ibuild/gen -Ifirmware/src tests/hertzzz_meter_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static void blocks(uint32_t n) { while (n--) events_block(CTL); }
static void draws(uint32_t n) { while (n--) { fm1_ms += 33u; ui_draw(); } }
/* the clicks from now: how many up to and with the third accent, the clicks between the last two accents */
static uint32_t clicks_a_bar(uint32_t *samples)
{
    uint32_t g, acc = 0, n = 0, at = 0;
    for (g = 0; g < 400000u; g++) {
        if (click_req) {
            if (click_req == 2u && ++acc == 3u) { *samples = (g - at) * CTL; return n; }
            if (acc == 2u) { if (click_req == 2u) at = g; n++; }
            click_req = 0;
        }
        events_block(CTL);
    }
    return 0;
}
static int gated(track_t *t, uint32_t a, uint32_t b, uint32_t c, uint32_t n)
{
    uint32_t i, got = 0, hit = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate) { got++; hit += t->v[i].note == a || t->v[i].note == b || t->v[i].note == c; }
    return got == n && hit >= (n < 3u ? n : 3u);
}
static int chrd_any(void) { uint32_t k, n = 0; for (k = 0; k < NTRK; k++) n += trk[k].p[P_CHRD] != 0; return (int)n; }

int main(void)
{
    static const uint8_t WANT[] = {2, 3, 4, 5, 6, 7, 5, 6, 7, 9, 12}, LEN[] = {8, 12, 16, 20, 24, 28, 10, 12, 14, 18, 24};
    int bad = 0, ok = 1, okl = 1, okt = 1;
    uint32_t i, n, s;
    int16_t *vp;
    const param_desc_t *d;
    track_t *t;
    ui_power_on(); blocks(4);
    t = &trk[0]; song.sel = 0;
    for (i = 0; !str_eq(PAGES[i].title, "TEMPO"); i++) {}
    d = page_desc(&PAGES[i], 3, &vp);
    bad += check("TEMPO KNOB 4: TIME, 4/4 at power-on", d && str_eq(d->label, "TIME") && str_eq(d->names[*vp], "4/4"));
    ui.home = 0; ui.page = (uint8_t)i; page_entered(); draws(2);
    turn(EN_K4, -1); draws(1);
    bad += check("  a detent down: 3/4, the patterns twelve steps", str_eq(N_SIG[song_sig], "3/4") && t->p[P_SLEN] == 12 &&
                 pattern_timing(0, 5, 0) == 12 && trk[3].p[P_SLEN] == 12);
    turn(EN_K4, 1); draws(1);
    bad += check("  and back: sixteen", song_sig == SIG_44 && t->p[P_SLEN] == 16 && pattern_timing(0, 5, 0) == 16);
    settings_click = CLICK_ON; song.g[G_BPM] = 120;
    for (i = 0; i < NELEM(SIG); i++) {
        sig_set(i); okl &= t->p[P_SLEN] == LEN[i];
        seq_start(); n = clicks_a_bar(&s); seq_stop(); blocks(4); click_req = 0;
        ok &= n == WANT[i];
        n = (uint32_t)FS / 2u * 4u / SIG[i].d * SIG[i].n;      /* (120: a quarter half a second) */
        okt &= s + 2u * CTL > n && s < n + 2u * CTL;
    }
    bad += check("every signature: a bar's clicks, one accent", ok);
    bad += check("  a bar's time", okt);
    bad += check("  a pattern of one bar, its length", okl);
    /* four bars that do not fit in 5/4 come back whole in 4/4; a length of the user's own is left alone */
    sig_set(SIG_44); t->p[P_SLEN] = 64; trk[1].p[P_SLEN] = 13;
    sig_set(3); ok = t->p[P_SLEN] == 60 && trk[1].p[P_SLEN] == 13;
    sig_set(SIG_44);
    bad += check("four bars through 5/4 (three fit) and back: four; 13 steps stay 13", ok && t->p[P_SLEN] == 64 && trk[1].p[P_SLEN] == 13);
    t->p[P_SLEN] = trk[1].p[P_SLEN] = 16;
    /* turned while it plays: the bar goes on with track 1's pattern */
    seq_start(); blocks(700); sig_set(1); ok = 1;
    for (i = 0; i < 6000u; i++) { blocks(1); if (click_req == 2u) ok &= t->seq_idx == 0; click_req = 0; }
    seq_stop(); blocks(2);
    bad += check("3/4 set while playing: the accent on the pattern's first step", ok);
    /* the count-in */
    settings_countin = 1; song.rec = 1; settings_click = CLICK_REC; transport_req = 1; click_req = 0; blocks(1); n = 0;
    for (i = 0; i < 20000u && cin_left; i++) { if (click_req) n++; click_req = 0; blocks(1); }
    bad += check("COUNT-IN: a bar of 3/4, three clicks", n == 3u && song.playing);
    seq_stop(); song.rec = 0; settings_countin = 0; blocks(2);
    /* a project */
    {
        static project_t p;
        project_capture(&p); sig_set(SIG_44); project_restore_runtime(&p);
        bad += check("a project keeps it, its lengths too", song_sig == 1 && trk[0].p[P_SLEN] == 12);
        p.g[G_LOAD] = 0; p.sum = proj_sum(&p); project_restore_runtime(&p);
        bad += check("  one from before: 4/4", song_sig == SIG_44);
    }
    template_save(); sig_set(1); template_save(); project_new_blank();
    bad += check("a new song: 4/4, sixteen steps", song_sig == SIG_44 && trk[0].p[P_SLEN] == 16);
    template_load();
    bad += check("  from a template in 3/4: 3/4, twelve", song_sig == 1 && trk[0].p[P_SLEN] == 12 && pattern_timing(2, 3, 0) == 12);
    sig_set(SIG_44);

    /* the chord keys choose in every mode (F3..B3: 6 DIM m7 MIN M7 MAJ 9), held before the root or pressed after it */
    keys_plain(); song.sel = 0; t = &trk[0]; t->p[P_SCALE] = 1; t->p[P_ROOT] = 0; ok = okl = 1;
    for (i = CH_DIA3; i <= CH_BORROW; i++) {
        if (i == CH_AUTO || i == CH_MELODY || i == CH_SCALE) continue;   /* (AUTO: its own; SCALE: its own seven) */
        t->p[P_CHRD] = (int16_t)i; blocks(20);
        n = i == CH_DOM7 || i == CH_MAJ7 || i == CH_MIN7 ? 4u : 3u;      /* (a seventh stays) */
        key_down(1); blocks(9); key_down(7); blocks(9);
        ok &= gated(t, 60, 63, 66, n);
        key_up(7); key_up(1); blocks(9);
        key_down(7); blocks(9); key_down(3); blocks(9);
        okl &= gated(t, 60, 63, 67, n);
        key_up(3); key_up(7); blocks(9);
    }
    bad += check("CHORD: DIM held chooses in every mode", ok);
    bad += check("  MIN pressed over a held root changes it", okl);
    t->p[P_CHRD] = CH_MAJ; key_down(7); blocks(9);
    bad += check("  none held: the mode's own", gated(t, 60, 64, 67, 3)); key_up(7); blocks(9);

    /* one at a time */
    trk[1].p[P_CHRD] = CH_SCALE; key_down(7); blocks(4);
    gtr_set[GS_ON] = 1; blocks(4); key_up(7); blocks(9);
    bad += check("STRUM on: CHORD off on every track, nothing left sounding", gtr_set[GS_ON] && !chrd_any() && gated(t, 0, 0, 0, 0));
    song.sel = 1; t = &trk[1];
    bad += check("  its chords as SCALE had them", gt_mode[1] == CH_SCALE);
    t->p[P_CHRD] = CH_DIA3; blocks(4);
    bad += check("CHORD on: STRUM off", !gtr_set[GS_ON] && t->p[P_CHRD] == CH_DIA3);
    t->p[P_CHRD] = 0; blocks(4);
    bad += check("  both off: neither comes back", !gtr_set[GS_ON] && !chrd_any());
    /* STRUM's pattern in 3/4: from its top every bar */
    gtr_set[GS_PAT] = 5; gtr_set[GS_ON] = 1; blocks(4); sig_set(1); song.sel = 0; seq_start(); blocks(200); key_down(14); ok = 1; n = 0;
    for (i = 0; i < 9000u; i++) {
        blocks(1);
        if (bar_pos > GT_STEP / 4u && bar_pos < GT_STEP / 2u) { ok &= gt.step == 0; n++; }
        ok &= gt.step < 12u;
    }
    key_up(14); seq_stop();
    bad += check("STRUM's pattern in 3/4: from its top every bar", ok && n > 10u);
    puts(bad ? "HERTZZZ METER TEST FAILED" : "hertzzz meter test passed");
    return bad != 0;
}
