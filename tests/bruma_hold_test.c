/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* CHORD 2 > HOLD (seq.c kb_held), as MiniLab 3's: the notes last played together keep sounding once let go; new
 * notes replace them; HOLD off ends them. A held chord keeps its chord keys' colour whichever is let go first; with
 * the arp the arp goes on. Run: cc -O1 -w -Ibuild/gen -Ifirmware/src tests/bruma_hold_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static void blocks(uint32_t n) { while (n--) events_block(CTL); }
static int sounding(const track_t *t, const uint8_t *want)   /* exactly these notes gated (0-terminated) */
{
    uint32_t i, j, n = 0, found = 0;
    for (j = 0; want[j]; j++) n++;
    for (i = 0; i < NVOICE; i++) {
        if (!t->v[i].active || !t->v[i].gate) continue;
        for (j = 0; want[j] && want[j] != t->v[i].note; j++) {}
        if (!want[j]) return 0;
        found++;
    }
    return found == n;
}
static int silent(const track_t *t)
{
    for (uint32_t i = 0; i < NVOICE; i++) if (t->v[i].active && t->v[i].gate) return 0;
    return 1;
}

int main(void)
{
    int bad = 0;
    track_t *t;
    uint32_t i, notes = 0;
    ui_power_on(); events_block(CTL);
    song.sel = 0; t = &trk[0];
    t->p[P_CHRD] = CH_SCALE; t->p[P_SCALE] = 1; t->p[P_ROOT] = 0; t->p[P_STRUM] = 0; t->p[P_AMODE] = 0;
    bad += check("HOLD is CHORD 2's first knob, OFF by default", str_eq(TP[P_CHOLD].label, "HOLD") &&
                 t->p[P_CHOLD] == 0 && !param_reserved(P_CHOLD));
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "CHORD 2"); i++) {}
    bad += check("  the page CHORD 2 (SCL again after CHORD)", i < NPAGES && PAGES[i].id[0] == P_CHOLD);
    key_down(7); blocks(4); key_up(7); blocks(4);
    bad += check("HOLD off: let go, the chord ends", silent(t));
    t->p[P_CHOLD] = 1;
    key_down(7); blocks(4); key_up(7); blocks(40);
    bad += check("HOLD on: C let go, C E G keeps sounding", sounding(t, (const uint8_t[]){60, 64, 67, 0}));
    key_down(9); blocks(4);
    bad += check("  a new key: Dm replaces it (no stacking)", sounding(t, (const uint8_t[]){62, 65, 69, 0}));
    key_down(11); blocks(4);
    bad += check("  played together with Em: both sound (one group)", sounding(t, (const uint8_t[]){62, 65, 69, 64, 67, 71, 0}));
    key_up(9); key_up(11); blocks(10);
    bad += check("  both let go: both held", sounding(t, (const uint8_t[]){62, 65, 69, 64, 67, 71, 0}));
    /* the chord keys: 7 + 9 on G, let go in any order: G9 held */
    key_down(0); key_down(2); key_down(14); blocks(4);
    bad += check("SCALE's 7 + 9 on G: G9 (G B F A), replacing the two held", sounding(t, (const uint8_t[]){67, 71, 77, 81, 0}));
    key_up(2); key_up(0); blocks(4);
    bad += check("  the chord keys let go first: G9 stays whole", sounding(t, (const uint8_t[]){67, 71, 77, 81, 0}));
    key_up(14); blocks(10);
    bad += check("  then G let go: G9 held", sounding(t, (const uint8_t[]){67, 71, 77, 81, 0}));
    key_down(2); blocks(4); key_up(2); blocks(4);
    bad += check("  a chord key alone while held: the held chord untouched", sounding(t, (const uint8_t[]){67, 71, 77, 81, 0}));
    t->p[P_CHOLD] = 0; blocks(2);
    bad += check("HOLD turned off: the held chord ends", silent(t));
    /* the same key again while held */
    t->p[P_CHOLD] = 1;
    key_down(7); blocks(4); key_up(7); blocks(4);
    key_down(7); blocks(4);
    bad += check("  the held key pressed again: one C chord, not two", sounding(t, (const uint8_t[]){60, 64, 67, 0}));
    key_up(7); blocks(4);
    bad += check("  ..and held again", sounding(t, (const uint8_t[]){60, 64, 67, 0}));
    /* with the arp: it keeps going over the held chord */
    t->p[P_AMODE] = 1; t->p[P_ARATE] = 2;
    key_down(9); blocks(4); key_up(9);
    for (i = 0; i < FS / CTL; i++) {
        events_block(CTL);
        if (t->arp_note) notes |= 1u << (t->arp_note % 12u);
    }
    bad += check("ARP + HOLD: the arp goes on over the held Dm (D F A)", notes == (1u << 2 | 1u << 5 | 1u << 9));
    t->p[P_CHOLD] = 0; blocks(FS / CTL / 2u);
    bad += check("  HOLD off: the arp stops", t->arp_note == 0u && silent(t));
    t->p[P_AMODE] = 0;
    /* a drum track ignores HOLD */
    song.sel = 3; t = &trk[3];
    t->p[P_CHOLD] = 1;
    key_down(7); blocks(4); key_up(7); blocks(FS / CTL);
    bad += check("a drum track: HOLD does not latch its keys", !kb_held);
    printf("%s\n", bad ? "BRUMA HOLD TEST FAILED" : "bruma hold test passed");
    return bad != 0;
}
