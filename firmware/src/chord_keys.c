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
 * SCALE: every chord stays in the track's scale (ROOT, SCALE). The keys from C4 keep their own notes; only those in
 * the scale play (and light: Key Mode's look), the others are silent and dark. The chord keys there are its own
 * (7 SUS2 9 SUS4 11 4THS 13: chord_scale2_tones, below). Before BRÜMA 2 they did only what the scale allowed: a type whose third and fifth are both in the scale
 * replaces the degree's triad (SUS: sus4 when the fourth is a perfect one in the scale, else sus2), an extension
 * is added only when its note is in the scale; anything else changes nothing, and its key's light is dark
 * (chord_scale_avail). So in C major on D: MIN, m7, 9, SUS (sus4 and sus2) and 6 sound, MAJ, DIM and M7 do not.
 *
 * SCALE+ (CH_BORROW): the scale by default, borrowing on request. The keys in the scale play its chords, the
 * chord keys work freely there (as KEYS: MIN on F in C major is F minor, the iv borrowed from C minor); the keys
 * outside the scale stay dark but play the chords borrowed from the parallel key (chord_borrow): in C major
 * Db (bII, Neapolitan), Eb (bIII), F#dim (#iv, passing), Ab (bVI), Bb (bVII); in A minor Bb (bII), C#m (iii of
 * A major), F#m (vi), G#dim (vii).
 * The fixed modes (DIA3 .. POW): the chord keys choose there too (chord_mode_sel). None held, the mode's own chord; a
 * type held takes the place of the mode's, a seventh that of its seventh, 6 and 9 add to it.
 * A chord key pressed or let go while a root is held changes that chord at once: only the tones that differ
 * start or end (seq.c key_revoice), so C held, then 9: D joins the ringing C E G. A MIDI note into the track uses
 * the keys held when it starts. VOIC (CLOSE, OPEN, INV1, INV2, +OCT) voices the result. */
#define CSEL_N 7u
enum { CSEL_6, CSEL_DIM, CSEL_M7, CSEL_MIN, CSEL_MAJ7, CSEL_MAJ, CSEL_9 };
static uint8_t chord_sel;                 /* the chord keys held (bit: CSEL_*) */
static uint8_t chord_sev;                 /* 1: add the scale's seventh to the next chord built (none sets it now) */
static uint32_t kb_csel;                  /* the keys pressed as chord keys: their release is the selection's */

static int chord_keys_on(const track_t *t)
{
    uint32_t c = (uint32_t)t->p[P_CHRD];
    return c && c <= CH_BORROW && c != CH_AUTO && c != CH_MELODY && !chord_kit(t) && !micro_active(t);
}
/* the chord keys a fixed mode stands for, with those held (s) on top */
static uint32_t chord_mode_sel(uint32_t mode, uint32_t s)
{
#define B(k) (1u << (k))
    static const uint8_t OWN[CH_POW + 1u] = {0, 0, 0, B(CSEL_MAJ), B(CSEL_MIN), B(CSEL_MAJ) | B(CSEL_M7), B(CSEL_MAJ) | B(CSEL_MAJ7),
                                             B(CSEL_MIN) | B(CSEL_M7), B(CSEL_MIN) | B(CSEL_MAJ), B(CSEL_DIM) | B(CSEL_MIN) | B(CSEL_MAJ)};
    const uint32_t type = B(CSEL_DIM) | B(CSEL_MIN) | B(CSEL_MAJ), sev = B(CSEL_M7) | B(CSEL_MAJ7);
#undef B
    uint32_t own = mode <= CH_POW ? OWN[mode] : 0u;
    if (s & type) own &= ~type;
    if (s & sev) own &= ~sev;
    return own | s;
}
static int chord_scale_on(const track_t *t)
{
    return (t->p[P_CHRD] == CH_SCALE || t->p[P_CHRD] == CH_BORROW) && chord_keys_on(t);
}

static void chord_keys_down(uint32_t k) { kb_csel |= 1u << k; chord_sel |= (uint8_t)(1u << k); }
static void chord_keys_up(uint32_t k) { kb_csel &= ~(1u << k); chord_sel &= (uint8_t)~(1u << k); }

/* SCALE: root key k's note (its own, with the octave buttons and TRN) when it is in the scale, KB_SILENT when it
 * is not (it neither sounds nor lights); ~0u when the track is not in SCALE (kb_map then maps the key as usual) */
static uint32_t chord_scale_key(const track_t *t, uint32_t k)
{
    int32_t n = 53 + (int32_t)k + 12 * input_octave(t) + t->p[P_TRANS];
    if (k < CSEL_N || !chord_scale_on(t)) return ~0u;
    if (n < 0 || n > 127) return KB_SILENT;
    if (!((scale_mask(t) >> (uint32_t)((n - t->p[P_ROOT] + 1200) % 12)) & 1u) && t->p[P_CHRD] != CH_BORROW)
        return KB_SILENT;                               /* (SCALE+: outside, a borrowed chord) */
    return (uint32_t)n;
}

/* the chords degree d (of a 7-note scale) leads to: bit i = degree i; CK_FIRST the strongest (I -> IV V vi,
 * ii -> V vii, iii -> vi IV, IV -> V I ii, V -> I vi, vi -> ii IV, vii -> I iii; the view's threads, its strip) */
static const uint8_t CK_NEXT[7] = {0x38, 0x50, 0x28, 0x13, 0x21, 0x0A, 0x05};
static const uint8_t CK_FIRST[7] = {4, 4, 5, 4, 0, 3, 0};

/* the pitch class (0..11) of the strongest next chord's root after the track's last chord (the tonic before any),
 * -1 when that chord is outside the scale: its keys shine brightest (ui_input.c play_key_led) */
static int32_t chord_next_pc(const track_t *t)
{
    uint32_t k = trk_index(t), mask = scale_mask(t), pc, i, d = 0, count = 0, nx;
    pc = ((chord_last[k].n ? chord_last[k].root : 60u) + 1200u - (uint32_t)t->p[P_ROOT]) % 12u;
    if (!chord_last[k].n) pc = 0;
    if (!((mask >> pc) & 1u)) return -1;
    for (i = 0; i < 12u; i++) if ((mask >> i) & 1u) { if (i < pc) d++; count++; }
    nx = count == 7u ? CK_FIRST[d] : (d + 1u) % (count ? count : 1u);
    for (i = 0, d = 0; i < 12u; i++)
        if ((mask >> i) & 1u && d++ == nx) return (int32_t)((i + (uint32_t)t->p[P_ROOT]) % 12u);
    return -1;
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

/* SCALE+: the triad borrowed for root r, outside the scale: the parallel key's (major <-> natural minor) triad on
 * it when it is in that key, bII a major triad (Neapolitan), anything else diminished (a passing chord) */
static void chord_borrow(const track_t *t, int32_t r, int32_t *third, int32_t *fifth)
{
    static const uint16_t AEOLIAN = 0x5ADu, IONIAN = 0xAB5u;     /* 0 2 3 5 7 8 10, 0 2 4 5 7 9 11 */
    uint32_t pc = (uint32_t)(r - t->p[P_ROOT] + 1200) % 12u, other = (scale_mask(t) >> 4) & 1u ? AEOLIAN : IONIAN;
    uint32_t deg[7], c = 0, i, at = 0;
    if (pc == 1u) { *third = 4; *fifth = 7; return; }
    if (!((other >> pc) & 1u)) { *third = 3; *fifth = 6; return; }
    for (i = 0; i < 12u; i++)
        if ((other >> i) & 1u) { if (i == pc) at = c; deg[c++] = i; }
    *third = (int32_t)deg[(at + 2u) % 7u] + 12 * (int32_t)((at + 2u) / 7u) - (int32_t)pc;
    *fifth = (int32_t)deg[(at + 4u) % 7u] + 12 * (int32_t)((at + 4u) / 7u) - (int32_t)pc;
}

/* SCALE (BRÜMA 2): the scale already says major or minor, so there the seven keys colour the chord instead, every
 * tone taken from the scale (nothing ever leaves it):
 *
 *   key   F3   F#3   G3   G#3   A3   A#3   B3
 *   is    7    SUS2  9    SUS4  11   4THS  13
 *
 * The white keys stack the scale's thirds left to right: 7, 9, 11, 13 (any together: 7 + 9 a ninth chord, 7 + 9 + 11
 * an eleventh, 7 + 13 a thirteenth; alone: add9, add11, and the 13 a 6). The black ones change the shape: SUS2 and
 * SUS4 put the scale's 2nd or 4th for the third (both: sus2+4; with 7: 7sus4 ..), 4THS stacks the scale's fourths
 * (root, 4th, 7th, 10th: the So What / neo-soul voicing; it takes the chord alone). The rules a player keeps: a 9 a
 * half step above the root (b9) and a 13 a half step above the fifth (b13) are left out (their keys dark); a
 * natural 11 over a major third and a 7th drops the third (C11 = C Bb D F; without the 7th: Cadd11). Four notes at most: the root, then the highest
 * extension held, the 7th, the third (or sus), the other extensions, the fifth last. */
enum { CSS_7, CSS_SUS2, CSS_9, CSS_SUS4, CSS_11, CSS_4THS, CSS_13 };
static int32_t chord_scale_step(const track_t *t, int32_t r, uint32_t k)   /* the scale tone k steps above r (on it) */
{
    uint32_t mask = scale_mask(t), deg[12], c = 0, at = 0, i;
    if (mask == 0xFFFu || !mask) mask = SCALE_MASK[1];
    for (i = 0; i < 12u; i++)
        if ((mask >> i) & 1u) {
            if (i == (uint32_t)((r - t->p[P_ROOT] + 1200) % 12)) at = c;
            deg[c++] = i;
        }
    return (int32_t)deg[(at + k) % c] + 12 * (int32_t)((at + k) / c) - (int32_t)deg[at];
}
/* SCALE: the keys that do something on root (bit: CSS_*): the b9 and the b13 (and a sus not in the scale) dark */
static uint32_t chord_scale2_avail(const track_t *t, int32_t root)
{
    uint32_t a = 1u << CSS_7 | 1u << CSS_11 | 1u << CSS_4THS;
    int32_t q = root, d[CHORD_MAX + 1u];
    chord_dia_tones(t, CH_DIA3, &q, d);
    if (chord_scale_step(t, q, 1) == 2) a |= 1u << CSS_SUS2;
    if (chord_scale_step(t, q, 3) == 5) a |= 1u << CSS_SUS4;
    if (chord_scale_step(t, q, 8) != 13) a |= 1u << CSS_9;
    if (chord_scale_step(t, q, 12) != 20) a |= 1u << CSS_13;
    return a;
}
static uint32_t chord_scale2_tones(const track_t *t, int32_t *root, int32_t *iv)
{
    uint32_t s = chord_sel, n = 0, i, j;
    int32_t q = *root, d[CHORD_MAX + 1u], tone[8], third, sev, nine, ele, thr, fifth;
    chord_dia_tones(t, CH_DIA3, &q, d);                 /* (the root onto the scale) */
    *root = q;
#define ST(k) chord_scale_step(t, q, k)
    tone[n++] = 0;
    if ((s >> CSS_4THS) & 1u) {                         /* stacked fourths */
        tone[n++] = ST(3); tone[n++] = ST(6); tone[n++] = ST(9);
    } else {
        third = ST(2); sev = ST(6); nine = ST(8); ele = ST(10); thr = ST(12); fifth = ST(4);
        int32_t ext[3], ne = 0, sus[2], ns = 0;
        if ((s >> CSS_13) & 1u && thr != 20) ext[ne++] = (s >> CSS_7) & 1u ? thr : thr - 12;   /* (no 7: the 6) */
        if ((s >> CSS_11) & 1u) ext[ne++] = ele;
        if ((s >> CSS_9) & 1u && nine != 13) ext[ne++] = nine;
        if ((s >> CSS_SUS2) & 1u && ST(1) == 2) sus[ns++] = 2;
        if ((s >> CSS_SUS4) & 1u && ST(3) == 5) sus[ns++] = 5;
        if (ne && ext[0] == 9 && ne > 1) {                /* (a 6 is not the top: the next one is) */
            int32_t x = ext[0]; ext[0] = ext[1]; ext[1] = x;
        }
        if (ne) tone[n++] = ext[0];                      /* the highest extension held */
        if ((s >> CSS_7) & 1u) tone[n++] = sev;
        if (ns) for (i = 0; i < (uint32_t)ns; i++) tone[n++] = sus[i];
        else {
            int drop = 0;                                /* a natural 11 over a major third: no third */
            for (i = 0; i < (uint32_t)ne; i++) drop |= ext[i] == 17 && third == 4 && (s >> CSS_7) & 1u;
            if (!drop) tone[n++] = third;
        }
        for (i = 1; i < (uint32_t)ne; i++) tone[n++] = ext[i];
        tone[n++] = fifth;
    }
#undef ST
    if (n > CHORD_MAX) n = CHORD_MAX;                    /* (in that order: the fifth goes first) */
    for (i = 1; i < n; i++)
        for (j = i; j > 0 && tone[j - 1u] > tone[j]; j--) {
            int32_t x = tone[j]; tone[j] = tone[j - 1u]; tone[j - 1u] = x;
        }
    for (i = 0, j = 0; i < n; i++)
        if (!j || tone[i] != iv[j - 1u]) iv[j++] = tone[i];
    return j;
}

/* the tones of the chord the held keys choose on *root (semitones above it, ascending, iv[0] = 0) -> their
 * number (1..CHORD_MAX); with no type held *root may move down onto the scale (DIA3) */
static uint32_t chord_keys_tones_m(const track_t *t, uint32_t mode, int32_t *root, int32_t *iv)
{
    uint32_t s = chord_mode_sel(mode, chord_sel), n = 0, i, j, sc = mode == CH_SCALE;
    uint32_t dim = (s >> CSEL_DIM) & 1u, mi = (s >> CSEL_MIN) & 1u, ma = (s >> CSEL_MAJ) & 1u;
    int32_t tone[8], third = -1, fifth = -1, d[CHORD_MAX + 1u];
    int32_t q = *root, r;
    uint32_t m;
    if (sc) return chord_scale2_tones(t, root, iv);              /* SCALE: the keys colour (above) */
    m = chord_dia_tones(t, CH_DIA3, &q, d);                      /* the scale's triad on q (moved onto the scale) */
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
        if (mode == CH_BORROW && !chord_in_scale(t, *root, 0))
            chord_borrow(t, *root, &third, &fifth);              /* SCALE+ outside the scale: borrowed, in place */
        else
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
/* (mode: KEYS, SCALE or SCALE+; the guitar's (guitar.c) is the track's, KEYS otherwise) */
static uint32_t chord_keys_tones(const track_t *t, int32_t *root, int32_t *iv)
{
    return chord_keys_tones_m(t, (uint32_t)t->p[P_CHRD], root, iv);
}
