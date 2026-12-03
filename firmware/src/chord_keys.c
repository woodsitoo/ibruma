/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* CHRD KEYS and CHRD SCALE (SCL > CHORD): the seven lowest keys, F3..B3, choose the chord; the keys from C4 up play
 * its root. Included by chord.c; the keyboard (seq.c keyboard_block) holds the selection, in the audio ISR.
 *
 *   key   F3   F#3  G3   G#3  A3   A#3  B3
 *   is    6    DIM  m7   MIN  M7   MAJ  9
 *
 * KEYS: any chord on any root. Types (black keys): DIM, MIN, MAJ; MIN + MAJ together = SUS4; DIM + MAJ = AUG;
 * DIM + MIN + MAJ = POWER (5). No type held: the scale's own triad on the root (as DIA3), so in C major D plays Dm
 * and B plays Bdim. Extensions (white keys) stack on any type: 6 (+9 st), m7 (+10), M7 (+11), 9 (+14). DIM + 6 =
 * dim7, DIM + m7 = m7b5. A chord keeps at most CHORD_MAX (4) notes: with more, the fifth goes first, then the 6.
 *
 * SCALE: every chord stays in the track's scale (ROOT, SCALE). The white keys from C4 walk its degrees (C4 the
 * tonic: I, D4 ii, ... as QNT WHITE), a black key plays the degree below it with its seventh from the scale. The
 * chord keys only do what the scale allows on that degree: a type whose third and fifth are both in the scale
 * replaces the degree's triad (SUS: sus4 when the fourth is a perfect one in the scale, else sus2), an extension
 * is added only when its note is in the scale; anything else changes nothing, and its key's light is dark
 * (chord_scale_avail). So in C major on D: MIN, m7, 9, SUS (sus4 and sus2) and 6 sound, MAJ, DIM and M7 do not.
 *
 * A chord key pressed or let go while a root is held changes that chord at once: only the tones that differ
 * start or end (seq.c key_revoice), so C held, then 9: D joins the ringing C E G. A MIDI note into the track uses
 * the keys held when it starts. VOIC (CLOSE, OPEN, INV1, INV2, +OCT) voices the result. */
#define CSEL_N 7u
enum { CSEL_6, CSEL_DIM, CSEL_M7, CSEL_MIN, CSEL_MAJ7, CSEL_MAJ, CSEL_9 };
static uint8_t chord_sel;                 /* the chord keys held (bit: CSEL_*) */
static uint8_t chord_sev;                 /* SCALE: the root key now going down is black (its scale seventh added) */
static uint32_t kb_csel;                  /* the keys pressed as chord keys: their release is the selection's */

static int chord_keys_on(const track_t *t)
{
    return (t->p[P_CHRD] == CH_KEYS || t->p[P_CHRD] == CH_SCALE) && !chord_kit(t) && !micro_active(t);
}
static int chord_scale_on(const track_t *t) { return t->p[P_CHRD] == CH_SCALE && chord_keys_on(t); }

static void chord_keys_down(uint32_t k) { kb_csel |= 1u << k; chord_sel |= (uint8_t)(1u << k); }
static void chord_keys_up(uint32_t k) { kb_csel &= ~(1u << k); chord_sel &= (uint8_t)~(1u << k); }

/* SCALE: root key k's note (the white keys the degrees from C4 = ROOT, a black key the white below it), or ~0u when
 * the track is not in SCALE (kb_map then maps the key as usual); KB_SILENT outside 0..127 */
static uint32_t chord_scale_key(const track_t *t, uint32_t k)
{
    static const int8_t WHITE_DEG[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};   /* a black key: the white below */
    int32_t n = 53 + (int32_t)k;
    if (k < CSEL_N || !chord_scale_on(t)) return ~0u;
    return scale_degree_map(t, WHITE_DEG[n % 12] + (n / 12 - 5) * 7, 12 * input_octave(t), 1);
}

/* x semitones above root are in the track's scale */
static int chord_in_scale(const track_t *t, int32_t root, int32_t x)
{
    return (int)((scale_mask(t) >> (uint32_t)((root + x - t->p[P_ROOT] + 1200) % 12)) & 1u);
}

/* SCALE: the chord keys that change the chord on root within the scale (bit: CSEL_*; SUS shows on MIN and MAJ) */
static uint32_t chord_scale_avail(const track_t *t, int32_t root)
{
    uint32_t a = 0;
#define IN(x) chord_in_scale(t, root, x)
    if (IN(3) && IN(6)) a |= 1u << CSEL_DIM;
    if (IN(3) && IN(7)) a |= 1u << CSEL_MIN;
    if (IN(4) && IN(7)) a |= 1u << CSEL_MAJ;
    if (IN(5) || IN(2)) a |= 1u << CSEL_MIN | 1u << CSEL_MAJ;   /* (held together: a sus chord) */
    if (IN(9)) a |= 1u << CSEL_6;
    if (IN(10)) a |= 1u << CSEL_M7;
    if (IN(11)) a |= 1u << CSEL_MAJ7;
    if (IN(2)) a |= 1u << CSEL_9;
#undef IN
    return a;
}

/* the tones of the chord the held keys choose on *root (semitones above it, ascending, iv[0] = 0) -> their
 * number (1..CHORD_MAX); with no type held *root may move down onto the scale (DIA3) */
static uint32_t chord_keys_tones(const track_t *t, int32_t *root, int32_t *iv)
{
    uint32_t s = chord_sel, n = 0, i, j, sc = t->p[P_CHRD] == CH_SCALE;
    uint32_t dim = (s >> CSEL_DIM) & 1u, mi = (s >> CSEL_MIN) & 1u, ma = (s >> CSEL_MAJ) & 1u;
    int32_t tone[8], third = -1, fifth = -1, d[CHORD_MAX + 1u];
    int32_t q = *root, r;
    uint32_t m = chord_dia_tones(t, CH_DIA3, &q, d);            /* the scale's triad on q (moved onto the scale) */
    if (sc) *root = q;                                           /* (SCALE: always in the scale; KEYS: any root) */
    r = *root;
    if (dim && mi && ma) { fifth = 7; }                          /* POWER: root and fifth */
    else if (dim && ma) { third = 4; fifth = 8; }                /* AUG */
    else if (dim) { third = 3; fifth = 6; }                      /* DIM (DIM + MIN: DIM) */
    else if (mi && ma) { third = sc && !chord_in_scale(t, r, 5) ? 2 : 5; fifth = 7; }   /* SUS4 (SCALE: else sus2) */
    else if (mi) { third = 3; fifth = 7; }
    else if (ma) { third = 4; fifth = 7; }
    if (!(dim | mi | ma) ||
        (sc && ((third >= 0 && !chord_in_scale(t, r, third)) || (fifth >= 0 && !chord_in_scale(t, r, fifth))))) {
        third = m > 1u ? d[1] : -1;                              /* no type, or not in the scale: the triad */
        fifth = m > 2u ? d[2] : -1;
        *root = r = q;
    }
    tone[n++] = 0;
    if (third >= 0) tone[n++] = third;
    if (fifth >= 0) tone[n++] = fifth;
    /* extensions, most wanted first: the sevenths, the 9, the 6 (SCALE: only those in the scale) */
#define EXT(bit, x) if (((s >> (bit)) & 1u) && (!sc || chord_in_scale(t, r, x))) tone[n++] = (x)
    EXT(CSEL_M7, 10);
    EXT(CSEL_MAJ7, 11);
#undef EXT
    if (sc && chord_sev) {                                       /* a black root key: the scale's seventh */
        int32_t q = r, d7[CHORD_MAX + 1u];
        if (chord_dia_tones(t, CH_DIA7, &q, d7) == 4u && !((s >> CSEL_M7) & 1u && d7[3] == 10) &&
            !((s >> CSEL_MAJ7) & 1u && d7[3] == 11))
            tone[n++] = d7[3];
    }
    if (((s >> CSEL_9) & 1u) && (!sc || chord_in_scale(t, r, 14))) tone[n++] = 14;
    if (((s >> CSEL_6) & 1u) && (!sc || chord_in_scale(t, r, 9))) tone[n++] = 9;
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
