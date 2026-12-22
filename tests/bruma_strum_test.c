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
    ui_power_on(); events_block(CTL);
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
    key_down(1); bad += check("DIM held on D: Ddim xx0131", chord(9, "xx0131")); key_up(1);
    key_down(3); bad += check("MIN held on E: Em 022000", chord(11, "022000")); key_up(3);
    key_down(4); bad += check("M7 held on C: Cmaj7 x32000", chord(7, "x32000")); key_up(4);
    key_down(2); bad += check("m7 held on A: Am7 x02010", chord(16, "x02010")); key_up(2);
    key_down(5); key_down(2); bad += check("MAJ + m7 on G: G7 320001", chord(14, "320001")); key_up(5); key_up(2);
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

    /* the type under a held root: a hammer-on */
    key_down(7); blocks(100);
    key_down(4); blocks(20);
    bad += check("C held, M7 pressed: Cmaj7 at once (x32000), the B string sounding B3",
                 shape_is("x32000") && gt.snd[4] == 59u && ngated(t) == 5u);
    key_up(4); key_up(7); blocks(4);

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
    gtr_set[GS_TUNE] = 3; gtr_set[GS_CAPO] = 7; gtr_set[GS_PAT] = 9; gtr_set[GS_SPEED] = 4; gtr_set[GS_DAMP] = 2;
    {
        uint32_t w = gtr_pack(); int16_t keep[GS_N]; memcpy(keep, gtr_set, sizeof keep);
        memset(gtr_set, 0, sizeof gtr_set); gtr_unpack(w);
        bad += check("the settings packed in 22 bits and back", !memcmp(keep, gtr_set, sizeof keep) && w < (1u << 22));
    }
    gtr_set[GS_ON] = 0; blocks(4);
    bad += check("STRUM off: nothing left sounding", ngated(t) == 0u);
    printf("%s\n", bad ? "STRUM FAILED" : "strum: all checks ok");
    return bad != 0;
}
