/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio) and contributors */
/* CHRD KEYS (SCL > CHORD): the seven lowest keys, F3..B3, choose the chord; the keys from C4 up play its root.
 * Included by chord.c; the keyboard (seq.c keyboard_block) holds the selection, which runs in the audio ISR.
 *
 *   key   F3   F#3  G3   G#3  A3   A#3  B3
 *   is    6    DIM  m7   MIN  M7   MAJ  9
 *
 * Types (black keys): DIM, MIN, MAJ; MIN + MAJ together = SUS4; DIM + MAJ = AUG; DIM + MIN + MAJ = POWER (5).
 * No type held: the scale's own triad on the root (as DIA3), so in C major D plays Dm and B plays Bdim.
 * Extensions (white keys) stack on any type: 6 (+9 st), m7 (+10), M7 (+11), 9 (+14). DIM + 6 = dim7, DIM + m7 =
 * m7b5. A chord keeps at most CHORD_MAX (4) notes: with more, the fifth goes first, then the 6.
 * The chord is chosen when the root goes down (hold the chord keys first, as on a Telepathic Orchid); a MIDI
 * note into the track uses the keys held too. VOIC (CLOSE, OPEN, INV1, INV2, +OCT) voices the result. */
#define CSEL_N 7u
enum { CSEL_6, CSEL_DIM, CSEL_M7, CSEL_MIN, CSEL_MAJ7, CSEL_MAJ, CSEL_9 };
static uint8_t chord_sel;                 /* the chord keys held (bit: CSEL_*) */
static uint32_t kb_csel;                  /* the keys pressed as chord keys: their release is the selection's */

static int chord_keys_on(const track_t *t)
{
    return t->p[P_CHRD] == CH_KEYS && !chord_kit(t) && !micro_active(t);
}

static void chord_keys_down(uint32_t k) { kb_csel |= 1u << k; chord_sel |= (uint8_t)(1u << k); }
static void chord_keys_up(uint32_t k) { kb_csel &= ~(1u << k); chord_sel &= (uint8_t)~(1u << k); }

static uint32_t chord_tones(const track_t *t, uint32_t mode, int32_t *root, int32_t *iv);

/* the tones of the chord the held keys choose on *root (semitones above it, ascending, iv[0] = 0) -> their
 * number (1..CHORD_MAX); with no type held *root may move down onto the scale (DIA3) */
static uint32_t chord_keys_tones(const track_t *t, int32_t *root, int32_t *iv)
{
    uint32_t s = chord_sel, n = 0, i, j;
    uint32_t dim = (s >> CSEL_DIM) & 1u, mi = (s >> CSEL_MIN) & 1u, ma = (s >> CSEL_MAJ) & 1u;
    int32_t tone[8], third = -1, fifth = -1;
    if (dim && mi && ma) { fifth = 7; }                          /* POWER: root and fifth */
    else if (dim && ma) { third = 4; fifth = 8; }                /* AUG */
    else if (dim) { third = 3; fifth = 6; }                      /* DIM (DIM + MIN: DIM) */
    else if (mi && ma) { third = 5; fifth = 7; }                 /* SUS4 */
    else if (mi) { third = 3; fifth = 7; }
    else if (ma) { third = 4; fifth = 7; }
    else {                                                       /* no type: the scale's triad (DIA3) */
        int32_t d[CHORD_MAX + 1u];
        uint32_t m = chord_tones(t, CH_DIA3, root, d);
        third = m > 1u ? d[1] : -1;
        fifth = m > 2u ? d[2] : -1;
    }
    tone[n++] = 0;
    if (third >= 0) tone[n++] = third;
    if (fifth >= 0) tone[n++] = fifth;
    /* extensions, most wanted first: the sevenths, the 9, the 6 */
    if ((s >> CSEL_M7) & 1u) tone[n++] = 10;
    if ((s >> CSEL_MAJ7) & 1u) tone[n++] = 11;
    if ((s >> CSEL_9) & 1u) tone[n++] = 14;
    if ((s >> CSEL_6) & 1u) tone[n++] = 9;
    if (n > CHORD_MAX && fifth >= 0 && third >= 0) {             /* too many: drop the fifth */
        for (i = 0, j = 0; i < n; i++)
            if (tone[i] != fifth || i == 0) tone[j++] = tone[i];
        n = j;
    }
    if (n > CHORD_MAX) n = CHORD_MAX;                            /* then the last extensions (the 6) */
    for (i = 1; i < n; i++)                                      /* ascending, each tone once */
        for (j = i; j > 0 && tone[j - 1u] > tone[j]; j--) {
            int32_t x = tone[j]; tone[j] = tone[j - 1u]; tone[j - 1u] = x;
        }
    for (i = 0, j = 0; i < n; i++)
        if (!j || tone[i] != iv[j - 1u]) iv[j++] = tone[i];
    return j;
}
