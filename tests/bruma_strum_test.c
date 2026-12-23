/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* SCL > STRUM (guitar.c): the keys as a guitar. The chords fretted as a hand would (C x32010, G 320003, Am x02210,
 * Dm xx0231, F 133211, Cmaj7 x32000 ..), every string one voice, the strike swept low to high (an upstroke high to
 * low, the top strings), the strings alone, the pattern at the tempo, LIFT / RING, the type changed under a held root,
 * the tunings and the capo, the shapes, MIDI out, the settings kept. Run:
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src tests/bruma_strum_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static void blocks(uint32_t n) { while (n--) events_block(CTL); }
static uint32_t ngated(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].gate;
    return n;
}
static int shape_is(const char *want)                 /* "x32010": low E first */
{
    for (uint32_t s = 0; s < 6u; s++) {
        int32_t f = want[s] == 'x' ? -1 : want[s] - '0';
        if (gt.fret[s] != f) return 0;
    }
    return 1;
}
static void shape_str(char *b)
{
    for (uint32_t s = 0; s < 6u; s++) b[s] = gt.fret[s] < 0 ? 'x' : (char)('0' + gt.fret[s] % 10);
    b[6] = 0;
}
static int chord(uint32_t k, const char *want)        /* root key k pressed: that shape */
{
    char b[8];
    int ok;
    key_down(k); blocks(2);
    ok = shape_is(want);
    shape_str(b);
    if (!ok) printf("    key %u: %s, want %s\n", k, b, want);
    key_up(k); blocks(2);
    return ok;
}

int main(void)
{
    int bad = 0;
    track_t *t;
    uint32_t i, j, first[6], seen = 0, order_ok = 1, hits;
    ui_power_on(); gtr_set[GS_COLOR] = GQ_TRIAD; events_block(CTL);
    song.sel = 0; t = &trk[0];
    t->p[P_CHRD] = CH_OFF; t->p[P_SCALE] = 1; t->p[P_ROOT] = 0; t->p[P_AMODE] = 0; t->p[P_CHOLD] = 0;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "STRUM"); i++) {}
    bad += check("SCL > STRUM: its own page, STRUM ON/OFF first, OFF by default",
                 i < NPAGES && PAGES[i].fam == FAM_SCL && PAGES[i].id[0] == G_GTR && gtr_set[GS_ON] == 0);
    {
        int16_t *vp; const param_desc_t *d = page_desc(&PAGES[i], 0, &vp);
        bad += check("  its knob: STRUM OFF/ON, the device's", d && str_eq(d->label, "STRUM") && vp == &gtr_set[GS_ON]);
        d = page_desc(&PAGES[i + 1u], 0, &vp);
        bad += check("  STRUM 2: PATRN SPEED STROKE DAMP", d && str_eq(d->label, "PATRN") && str_eq(PAGES[i + 1u].title, "STRUM 2"));
    }
    key_down(7); blocks(4);
    bad += check("STRUM off: C4 plays as before (one note)", ngated(t) == 1u);
    key_up(7); blocks(4);

    gtr_set[GS_ON] = 1;
    bad += check("C (the scale's I): x32010", chord(7, "x32010"));
    bad += check("D: the scale's ii, Dm xx0231", chord(9, "xx0231"));
    bad += check("E: Em 022000", chord(11, "022000"));
    bad += check("F: the barre 133211", chord(12, "133211"));
    bad += check("G: 320003", chord(14, "320003"));
    bad += check("A: Am x02210", chord(16, "x02210"));
    key_down(3); key_down(5); bad += check("MIN + MAJ held on D: Ddim xx0131", chord(9, "xx0131")); key_up(3); key_up(5);
    key_down(1); bad += check("BAR held on C: the barre x35553", chord(7, "x35553")); key_up(1);
    {   /* the keys -> the chord's tones, on C, G, D in C major */
        static const struct { uint8_t sel, root; uint16_t m; const char *n; } G[] = {
            {1u << GTK_ADD, 60, 0x095, "Cadd9"}, {1u << GTK_7, 60, 0x891, "Cmaj7"}, {1u << GTK_MAJ | 1u << GTK_7, 60, 0x491, "C7"}, {1u << GTK_9, 60, 0x815, "Cmaj9"},
            {1u << GTK_SUS, 60, 0x0A1, "Csus4"}, {1u << GTK_SUS | 1u << GTK_ADD, 60, 0x085, "Csus2"}, {1u << GTK_7, 67, 0x491, "G7"}, {1u << GTK_9, 67, 0x415, "G9"},
            {1u << GTK_7 | 1u << GTK_SUS, 67, 0x4A1, "G7sus4"}, {1u << GTK_7, 62, 0x489, "Dm7"}, {1u << GTK_ADD, 62, 0x08D, "Dmadd9"}, {1u << GTK_MIN, 60, 0x089, "Cm"},
            {1u << GTK_MIN | 1u << GTK_9, 60, 0x40D, "Cm9"}, {1u << GTK_MIN | 1u << GTK_MAJ | 1u << GTK_7, 60, 0x449, "Cm7b5"}, {1u << GTK_MAJ, 61, 0x091, "C#"}};
        uint32_t gi, gj, gn, gm, good = 1; int32_t gr, gv[CHORD_MAX + 1u]; char nm[16];
        for (gi = 0; gi < NELEM(G); gi++) {
            gr = G[gi].root; gn = gt_tones(t, G[gi].sel, &gr, gv);
            for (gm = 0, gj = 0; gj < gn; gj++) gm |= 1u << ((uint32_t)gv[gj] % 12u);
            chord_name(nm, (uint32_t)gr, gm);
            if (gm != G[gi].m || !str_eq(nm, G[gi].n)) { printf("  %s: got %03x %s\n", G[gi].n, gm, nm); good = 0; }
        }
        bad += check("ADD 7 9 SUS, BAR MIN MAJ: the chords they make, named", good);
    }
    key_down(3); bad += check("MIN held on E: Em 022000", chord(11, "022000")); key_up(3);
    key_down(2); bad += check("7 held on C: Cmaj7 x32000", chord(7, "x32000")); key_up(2);
    key_down(2); bad += check("7 held on A: Am7 x02010", chord(16, "x02010")); key_up(2);
    key_down(5); key_down(2); bad += check("MAJ + 7 on G: G7 320001", chord(14, "320001")); key_up(5); key_up(2);
    key_down(5); bad += check("MAJ on D: D xx0232", chord(9, "xx0232")); key_up(5);
    key_down(5); bad += check("MAJ on E: E 022100", chord(11, "022100")); key_up(5);

    /* the strike: every string once, low to high, swept over milliseconds */
    blocks(200);
    for (j = 0; j < 6u; j++) first[j] = 0;
    key_down(7);
    for (i = 1; i <= 200u; i++) {
        events_block(CTL);
        for (j = 0; j < 6u; j++) if (gt.snd[j] && !first[j]) { first[j] = i; seen |= 1u << j; }
    }
    for (j = 2; j < 6u; j++) order_ok &= first[j] >= first[j - 1u];
    bad += check("the C struck: its five strings sound (A..high E), low to high", seen == 0x3Eu && order_ok && ngated(t) == 5u);
    bad += check("  swept: the high E after the A, by a few ms (not all at once)", first[5] > first[1]);
    printf("    sweep: %u blocks (%u ms)\n", first[5] - first[1], (first[5] - first[1]) * CTL * 1000u / FS);
    key_up(7); blocks(4);
    bad += check("DAMP LIFT: the root let go, the strings stop", ngated(t) == 0u);

    gtr_set[GS_DAMP] = 1;
    key_down(7); blocks(100); key_up(7); blocks(10);
    bad += check("DAMP RING: the root let go, they ring", ngated(t) == 5u);
    key_down(14); blocks(100);
    bad += check("  G: the strings that moved changed, six sound (no stacking)", ngated(t) == 6u);
    key_up(14); gtr_set[GS_DAMP] = 0; key_down(7); blocks(100); key_up(7); blocks(4);

    /* the strings alone */
    key_down(7); blocks(100);
    key_down(24); blocks(4);
    bad += check("C held, the high-E key: the string again (one voice: still five notes)", ngated(t) == 5u && gt.snd[5] == 64u);
    key_up(24); key_up(7); blocks(4);
    key_down(19); blocks(4);
    bad += check("no chord: the low-E key plays the open E2", gt.snd[0] == 40u && ngated(t) == 1u);
    key_up(19); blocks(4);
    bad += check("  let go: it stops (LIFT)", ngated(t) == 0u);

    /* the upstroke: the top strings, high to low */
    gtr_set[GS_STROKE] = 1;
    for (j = 0; j < 6u; j++) first[j] = 0;
    key_down(14);
    for (i = 1; i <= 200u; i++) {
        events_block(CTL);
        for (j = 0; j < 6u; j++) if (gt.snd[j] && !first[j]) first[j] = i;
    }
    bad += check("STROKE UP on G: the top four, high E first; the bass not struck",
                 first[5] && first[2] && first[5] <= first[2] && !first[0] && !first[1]);
    key_up(14); blocks(4); gtr_set[GS_STROKE] = 0;

    /* the pattern at the tempo */
    song.g[G_BPM] = 120;
    gtr_set[GS_PAT] = 2;                               /* 8THS: D.U.D.U. */
    hits = 0;
    key_down(16);
    {
        uint32_t prev = gt.npick[5];
        for (i = 0; i < FS / CTL * 2u; i++) {          /* two seconds at 120: 4 beats, 8 strokes */
            uint32_t g = gt.gen;
            events_block(CTL);
            if (gt.npick[5] != prev) { hits++; prev = gt.npick[5]; }
            (void)g;
        }
    }
    bad += check("PATRN 8THS at 120 BPM: the high E struck about 8 times in two seconds", hits >= 7u && hits <= 9u);
    printf("    8THS: %u strokes in 2 s\n", hits);
    key_down(14); blocks(20);
    bad += check("  another root while A is held: the pattern goes on, now G (320003)", gt.run && shape_is("320003"));
    key_up(14); key_up(16); blocks(4);
    bad += check("  all let go: the pattern stops, silent", !gt.run && ngated(t) == 0u);
    gtr_set[GS_PAT] = 0;

    /* LOTO: two bars of 6/8, struck on eighths 1 3 4 6, down down up up */
    {
        uint32_t on = 0, prev = 0xFFu, n0 = 0, b0;
        song.g[G_BPM] = 130; gtr_set[GS_PAT] = 11; gtr_set[GS_SPEED] = 1;
        for (j = 0; j < 6u; j++) n0 += gt.npick[j];
        key_down(14); prev = n0; b0 = FS * 60u / 130u / 2u / CTL;      /* an eighth, in blocks */
        for (i = 0; i < b0 * 12u - 8u; i++) {
            uint32_t n = 0;
            for (j = 0; j < 6u; j++) n += gt.npick[j];
            if (n != prev) {
                uint32_t e = (i + b0 / 4u) / b0;
                on |= 1u << e;
            }
            prev = n;
            events_block(CTL);
        }
        bad += check("PATRN LOTO at 130: eighths 1 3 4 6 of each 6/8 bar, nothing between", on == (0x2Du | 0x2Du << 6));
        if (on != (0x2Du | 0x2Du << 6)) printf("    eighths %03x\n", on);
        key_up(14); blocks(4);
        gtr_set[GS_SPEED] = 0; song.g[G_BPM] = 120;
    }
    /* the transport running: a 4/4 pattern keeps the bar's place */
    gtr_set[GS_PAT] = 3; seq_start();
    for (i = 0; i < 40000u && !(beat_n == 2u && beat_pos < 2000u); i++) events_block(CTL);
    key_down(7); blocks(2);
    bad += check("playing, C pressed on beat 3: POP from its third beat (step 8), and heard at once", gt.step == 8u && gt.snd[1]);
    midi_forget_track(0);
    bad += check("  a panic: the strings own nothing", !(gt.snd[0] | gt.snd[1] | gt.snd[2] | gt.snd[3] | gt.snd[4] | gt.snd[5]));
    key_up(7); seq_stop(); blocks(4); gtr_set[GS_PAT] = 0;

    /* the type under a held root: a hammer-on */
    key_down(7); blocks(100);
    key_down(2); blocks(20);
    bad += check("C held, 7 pressed: Cmaj7 at once (x32000), the B string sounding B3",
                 shape_is("x32000") && gt.snd[4] == 59u && ngated(t) == 5u);
    key_up(2); key_up(7); blocks(4);

    /* the shapes, the tunings, the capo */
    gtr_set[GS_SHAPE] = 1; bad += check("SHAPE BARRE: C at the 3rd fret, x35553", chord(7, "x35553"));
    gtr_set[GS_SHAPE] = 2; bad += check("SHAPE POWER: G 355xxx", chord(14, "355xxx"));
    gtr_set[GS_SHAPE] = 0;
    gtr_set[GS_TUNE] = 1; bad += check("TUNE DROP D: Dm with the low D open (003231)", chord(9, "003231"));
    key_down(5); key_down(9); blocks(2);
    bad += check("  the low string is D2 (38)", gt_open(0) == 38);
    key_up(9); key_up(5); blocks(2);
    gtr_set[GS_TUNE] = 0;
    gtr_set[GS_CAPO] = 2;
    key_down(7); blocks(100);
    bad += check("CAPO 2: C fretted over the capo, its notes still C (the bass C3)", gt.snd[1] == 48u);
    key_up(7); blocks(4);
    gtr_set[GS_CAPO] = 0;

    /* the settings: kept in the device's word, back as they were */
    gtr_set[GS_TUNE] = 3; gtr_set[GS_CAPO] = 7; gtr_set[GS_PAT] = 19; gtr_set[GS_SPEED] = 4; gtr_set[GS_DAMP] = 2; gtr_set[GS_COLOR] = GQ_SUS2;
    {
        uint32_t w = gtr_pack(), more = gtr_more(); int16_t keep[GS_N]; memcpy(keep, gtr_set, sizeof keep);
        memset(gtr_set, 0, sizeof gtr_set); gtr_unpack(w); gtr_more_take(more);
        bad += check("the settings packed in 22 bits and five, and back", !memcmp(keep, gtr_set, sizeof keep) && w < (1u << 22) && more < 32u);
        gtr_unpack(9u << 11 | 1u); gtr_more_take(0);
        bad += check("  a word from before: its pattern, COLOR 7TH", gtr_set[GS_PAT] == 9 && gtr_set[GS_COLOR] == GQ_7);
        memset(gtr_set, 0, sizeof gtr_set); gtr_set[GS_ON] = 1;
    }
    {   /* COLOR: the root alone, and with keys; the R&B patterns: signs known, whole bars */
        static const uint16_t W[GQ_N] = {0x891, 0x815, 0x095, 0x085, 0x091};
        uint32_t c, i, n, m, good = 1; int32_t r, v[CHORD_MAX + 1u];
        for (c = 0; c < GQ_N; c++) {
            gtr_set[GS_COLOR] = (int16_t)c; r = 60; n = gt_tones(t, 0, &r, v);
            for (m = 0, i = 0; i < n; i++) m |= 1u << ((uint32_t)v[i] % 12u);
            good &= m == W[c];
        }
        bad += check("COLOR on C: Cmaj7, Cmaj9, Cadd9, Csus2, C", good);
        gtr_set[GS_COLOR] = GQ_7; r = 60; n = gt_tones(t, 1u << GTK_7, &r, v);
        bad += check("  7TH and the 7 key: C7", n == 4u && v[3] == 10);
        for (good = 1, c = GT_SOUL; c <= (uint32_t)GS_MAX[GS_PAT]; c++) {
            uint32_t l = str_len(GT_PAT[c]);
            good &= l == 16u || l == 32u || l == 12u;
            for (i = 0; i < l; i++) good &= str_len(".DdAUuXxPkBb+&*Cc345") > 0u && strchr(".DdAUuXxPkBb+&*Cc345", GT_PAT[c][i]) != 0;
        }
        bad += check("the R&B patterns: one or two bars, strokes the hand knows", good && NELEM(GT_PAT) == NELEM(N_GPAT) && NELEM(GT_PAT) == (uint32_t)GS_MAX[GS_PAT] + 1u && NELEM(GT_HAND) == NELEM(GT_PAT) - GT_SOUL);
    }
    gtr_set[GS_ON] = 0; blocks(4);
    bad += check("STRUM off: nothing left sounding", ngated(t) == 0u);
    printf("%s\n", bad ? "STRUM FAILED" : "strum: all checks ok");
    return bad != 0;
}
