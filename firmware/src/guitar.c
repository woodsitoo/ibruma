/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* SCL > STRUM (BRÜMA): the keyboard as a guitar. Included by seq.c after the chord keys; runs in the audio ISR with
 * the rest of the note input. A device setting (params.c gtr_set), on any track that is not a kit.
 *
 *   keys  F3..B3   the chord (gt_tones), its own, not CHORD's: the black ones what it is, F#3 BAR (a barre, held; an open
 *                  shape when SHAPE is BARRE), G#3 MIN, A#3 MAJ, the two DIM; the white ones what it has, F3 ADD (9),
 *                  G3 7, A3 9, B3 SUS (sus4, with ADD sus2). None held: the
 *                  scale's own chord on the root, as COLOR has it (7TH, 9TH, ADD9, SUS2, TRIAD). 7 and 9 take
 *                  the scale's seventh, with MIN or MAJ held the minor one (so MAJ + 7 is a dominant)
 *         C4..B4   the chord's root: pressed, the hand frets the chord and strikes it (or the pattern starts)
 *         C5..F5   the six strings, low E to high E: each one plucked alone (fingerpicking, a melody on the chord)
 *
 * The chord is fretted as a hand would on a real neck (gt_shape): the tuning (TUNE) and the capo (CAPO), the bass on
 * the root, every tone of the chord found on the strings within four frets, at most four fingers (or a barre), open
 * strings where the shape allows (SHAPE OPEN: C = x32010, G = 320003, Am = x02210; BARRE: no open strings; POWER: root,
 * fifth, octave on the low strings; TOP 4: the top four strings only; JAZZ: the root, the third and seventh, no
 * fifth). Every string is one voice: plucked again, its last note stops; a new chord stops only the strings whose
 * fret moved (the open ones keep ringing).
 * The strike: a downstroke from the bass up, an upstroke from the top down over the top strings only; the hand's
 * sweep SPEED (HUMAN: every stroke its own, 12..34 ms, the gaps uneven, each string its own loudness). STROKE DOWN /
 * UP / ALT for a root press with no pattern. PATRN: a right hand at the tempo (16ths, on the clock's grid), going on
 * while a chord is held (or HOLD keeps it): the chords change under it. DAMP LIFT: letting the root go lifts the
 * hand (the fretted strings stop); RING: everything rings until struck again; PALM: every note palm-muted, short.
 * Each string's note goes out over MIDI on the track's channel (ARP off), as the CHORD keys' do. */
#define GT_NS 6u
#define GT_Q 12u
#define GT_STEP (MIDI_BEAT_UNITS / 4u)                /* a 16th */
static const int8_t GT_TUNING[7][GT_NS] = {
    {40, 45, 50, 55, 59, 64},                         /* E A D G B E */
    {38, 45, 50, 55, 59, 64},                         /* DROP D */
    {38, 45, 50, 55, 57, 62},                         /* DADGAD */
    {38, 43, 50, 55, 59, 62},                         /* OPEN G: D G D G B D */
    {38, 45, 50, 54, 57, 62},                         /* OPEN D: D A D F# A D */
    {40, 47, 52, 56, 59, 64},                         /* OPEN E: E B E G# B E */
    {39, 44, 49, 54, 58, 63},                         /* a half step down */
};
/* the patterns, in 16ths (16 a bar of 4/4; 12 or 24 one or two of 6/8): D down, A an accented up (top four), d a light down, U up (top four), u a light up (top three), X a muted scratch,
 * P palm-muted low strings, k a short chop up (reggae), B the bass, b the other bass, + the bass and the top string, & the other bass and the B string,
 * 0..5 a string (0 the low E; muted: the next one sounding), . nothing */
static const char *const GT_PAT[] = {
    0,
    "D...D...D...D...",                               /* 1/4 */
    "D.U.D.U.D.U.D.U.",                               /* 8THS */
    "D...D.U...U.D.U.",                               /* POP: down, down-up, up-down-up */
    "B...D.U.b...D.U.",                               /* FOLK: boom-chick */
    "P.P.P.P.P.P.P.P.",                               /* ROCK: palm-muted eighths */
    "DuXuDXUuDuXuDXUu",                               /* FUNK: sixteenths, scratches between */
    "....k.......k...",                               /* REGGAE: the skank on two and four */
    "B.3.4.5.4.3.4.3.",                               /* BALLAD: an arpeggio */
    "+.4.b.3.B.4.b.5.",                               /* TRAVIS: the thumb alternating, the fingers between */
    "B.2.3.4.5.4.3.2.",                               /* ARPEG: up and down */
    /* two bars of 6/8, the feel of a 130 BPM bedroom-pop take: the hand swings an eighth each way and strikes on
     * eighths 1 3 4 6 (down, down, up, up), 1 and 4 the accents, the pickup into the first bar a little stronger */
    "D...d.A...u.D...d.A...U.",                       /* LOTO: strummed */
    "+...3.&...3.+...3.&.2.3.",                       /* LOTO 2: the same, picked */
    /* hertzzz's own, for slow, soft R&B: the thumb and the fingers together, the hand slapped back on the strings on two
     * and four, room between. Two bars where there are thirty-two */
    "*.....C.x..b..c.",                               /* SILK: the chord, its answer late, the slap */
    "B..3.5..b.4..3.c",                               /* DUSK: the thumb and rolling fingers */
    "D..uX.u..dU.X..u",                               /* VELVET: a lazy strum, ghosts between */
    "*.........c.....b.....C.x...u...",               /* HAZE: hardly there */
    "B.4.3.5.b.5.3.4.",                               /* GLASS: eighths, high and even */
    "*..c..C.x..c..b.*..c.C..x.c...u.",               /* LOWLITE: chords off the beat */
    "*...C.x...c.",                                   /* AMBER: a slow 6/8 (or 3/4) */
    "B.C.b.C.x.c.b.3.",                               /* TIDE: thumb, chord, thumb, chord */
};
/* the hand each of those wants, set with it when it is picked (ui_input.c): SHAPE SPEED STROKE DAMP COLOR */
static const uint8_t GT_HAND[8][5] = {
    {4, 5, 0, 0, GQ_7}, {0, 0, 0, 1, GQ_9}, {3, 5, 2, 0, GQ_9}, {0, 6, 0, 1, GQ_ADD9},
    {0, 1, 0, 1, GQ_ADD9}, {4, 4, 0, 0, GQ_9}, {0, 5, 0, 1, GQ_7}, {3, 0, 0, 0, GQ_7},
};
enum { GK_ALL, GK_TOP4, GK_TOP3, GK_LOW3 };
enum { GG_RING, GG_MUTE, GG_SHORT, GG_PALM };
enum { GH_OPEN, GH_BARRE, GH_POWER, GH_TOP4, GH_JAZZ };
typedef struct { uint32_t at; uint8_t s, v, gate; } gt_pick_t;
static struct {
    int8_t fret[GT_NS];                               /* the shape: frets over the capo, -1 muted (0: open) */
    uint8_t snd[GT_NS];                               /* the note each string sounds, 0 none */
    uint32_t off[GT_NS];                              /* units until it is damped, 0: it rings */
    uint32_t pick_ms[GT_NS];                          /* when each was last plucked (the view's vibration) */
    uint8_t npick[GT_NS];                             /* plucks counted (the view, the tests) */
    uint8_t sent, trk, has, rkey, run, step, alt, busy, gen, root;   /* rkey: the root key + 1 (0: none) */
    uint16_t mask;                                    /* the chord's tones above its root (the view's name) */
    uint32_t roots, seed;                             /* the root keys down */
    int32_t pos;                                      /* the pattern: units into its 16th */
    gt_pick_t q[GT_Q];                                /* strings still to be plucked (a sweep) */
    uint8_t qn;
} gt;
static uint32_t kb_gtr;                               /* the keys the guitar took (their release is its) */

/* CHORD or STRUM, one at a time (gt_one): the last one turned on turns the other off */
static uint8_t gt_was;
static void gt_one(void)
{
    uint32_t k, any = 0;
    if (gtr_set[GS_ON] && !gt_was)
        for (k = 0; k < NTRK; k++) trk[k].p[P_CHRD] = CH_OFF;
    else if (gtr_set[GS_ON]) {
        for (k = 0; k < NTRK; k++) any |= trk[k].p[P_CHRD] != CH_OFF;
        if (any) gtr_set[GS_ON] = 0;
    }
    gt_was = gtr_set[GS_ON] != 0;
}
static int gt_on(const track_t *t) { return gtr_set[GS_ON] && !drum_track(t) && !chord_kit(t) && !micro_active(t); }
static int32_t gt_open(uint32_t s) { return GT_TUNING[(uint32_t)gtr_set[GS_TUNE] % 7u][s] + gtr_set[GS_CAPO]; }
static uint32_t gt_note(uint32_t s)
{
    return (uint32_t)clamp(gt_open(s) + gt.fret[s] + 12 * input_octave(&trk[gt.trk]), 1, 127);
}
static uint32_t gt_gate(uint32_t g)                   /* a gate kind -> units (0: rings) */
{
    if (g == GG_RING && gtr_set[GS_DAMP] == 2) g = GG_PALM;
    return g == GG_MUTE ? human_units(30u) : g == GG_SHORT ? GT_STEP * 45u / 100u : g == GG_PALM ? GT_STEP * 55u / 100u : 0u;
}

static void gt_stop(uint32_t s)                       /* string s damped */
{
    track_t *t = &trk[gt.trk];
    uint32_t x = gt.snd[s];
    if (!x) return;
    gt.snd[s] = 0;
    gt.off[s] = 0;
    if (!midi_local_held(t, x)) {
        input_off(t, x);
        if ((gt.sent >> s) & 1u) midi_out_event(0x08u | (0x80u | trk_midi_ch(gt.trk)) << 8 | x << 16);
    }
    gt.sent &= (uint8_t)~(1u << s);
}
static void gt_pluck(uint32_t s, uint32_t vel, uint32_t gate)
{
    track_t *t = &trk[gt.trk];
    uint32_t x, j;
    if (gt.fret[s] < 0) return;
    x = gt_note(s);
    vel = (uint32_t)clamp((int32_t)vel, 1, 127);
    gt_stop(s);
    for (j = 0; j < GT_NS; j++)                       /* (one string owns a note) */
        if (gt.snd[j] == x) gt_stop(j);
    gt.pick_ms[s] = fm1_ms;
    gt.npick[s]++;
    gt.gen++;
    if (midi_local_held(t, x)) return;
    gt.snd[s] = (uint8_t)x;
    gt.off[s] = gt_gate(gate);
    input_on(t, x, vel);
    if (!midi_track_only(t) && !t->p[P_AMODE]) {
        midi_out_event(0x09u | (0x90u | trk_midi_ch(gt.trk)) << 8 | x << 16 | vel << 24);
        gt.sent |= (uint8_t)(1u << s);
    }
}
static void gt_fire(void)                             /* the queued strings due now */
{
    uint32_t i = 0, j;
    while (i < gt.qn) {
        if (gt.q[i].at) { i++; continue; }
        gt_pick_t p = gt.q[i];
        for (j = i + 1u; j < gt.qn; j++) gt.q[j - 1u] = gt.q[j];
        gt.qn--;
        gt_pluck(p.s, p.v, p.gate);
    }
}
static void gt_push(uint32_t at, uint32_t s, uint32_t v, uint32_t gate)
{
    if (gt.qn >= GT_Q) return;
    gt.q[gt.qn].at = at; gt.q[gt.qn].s = (uint8_t)s; gt.q[gt.qn].v = (uint8_t)clamp((int32_t)v, 1, 127);
    gt.q[gt.qn].gate = (uint8_t)gate;
    gt.qn++;
}
static void gt_stop_all(void)
{
    gt.qn = 0;
    for (uint32_t s = 0; s < GT_NS; s++) gt_stop(s);
}
static void gt_open_strings(void)                     /* no chord: the strings open */
{
    gt.has = 0;
    for (uint32_t s = 0; s < GT_NS; s++) gt.fret[s] = 0;
    gt.gen++;
}

enum { GTK_ADD, GTK_BAR, GTK_7, GTK_MIN, GTK_9, GTK_MAJ, GTK_SUS };             /* F3..B3 */
/* the tones over *root (ascending, iv[0] = 0) of the chord the keys sel choose -> their number, 4 at most (the fifth goes
 * first); no MIN, MAJ held: *root moved onto the scale (chord_dia_tones) */
static uint32_t gt_tones(const track_t *t, uint32_t sel, int32_t *root, int32_t *iv)
{
#define ON(k) ((sel >> (k)) & 1u)
    static const uint8_t BASE[GQ_N] = {1u << GTK_7, 1u << GTK_9, 1u << GTK_ADD, 1u << GTK_ADD | 1u << GTK_SUS, 0};
    uint32_t color = (uint32_t)gtr_set[GS_COLOR] % GQ_N, whites = sel & (1u << GTK_ADD | 1u << GTK_7 | 1u << GTK_9 | 1u << GTK_SUS);
    if (!whites) sel |= BASE[color];                    /* COLOR: what the root alone has */
    uint32_t mi = ON(GTK_MIN), ma = ON(GTK_MAJ), add = ON(GTK_ADD), nine = ON(GTK_9), sus = ON(GTK_SUS), n = 0, i, j;
    int32_t d[CHORD_MAX + 1u], q = *root, third, fifth, sev = 10, tone[6];
    if (chord_dia_tones(t, CH_DIA7, &q, d) == 4u && !mi && !ma) sev = d[3];
    if (mi || ma) { third = mi ? 3 : 4; fifth = mi && ma ? 6 : 7; }
    else {
        q = *root;
        j = chord_dia_tones(t, CH_DIA3, &q, d);
        *root = q;
        third = j > 1u ? d[1] : 4;
        fifth = j > 2u ? d[2] : 7;
    }
    if (ON(GTK_7) && whites && color <= GQ_9) sev = 10;    /* (it is there already: the minor one, a dominant) */
    if (sus) { third = add ? 2 : 5; fifth = 7; add = 0; }
    tone[n++] = 0;
    tone[n++] = third;
    if (ON(GTK_7) || nine) tone[n++] = sev;
    if (nine || add) tone[n++] = 14;
    if (n < CHORD_MAX) tone[n++] = fifth;
#undef ON
    for (i = 1; i < n; i++)
        for (j = i; j > 0 && tone[j - 1u] > tone[j]; j--) { int32_t x = tone[j]; tone[j] = tone[j - 1u]; tone[j - 1u] = x; }
    for (i = 0, j = 0; i < n; i++) if (!j || tone[i] != iv[j - 1u]) iv[j++] = tone[i];
    return j;
}
/* the chord on root (a MIDI note) fretted as a hand would, for the shape (SHAPE): gt.fret, gt.root, gt.mask */
static __attribute__((noinline)) void gt_shape(const track_t *t, int32_t root)
{
    int32_t iv[CHORD_MAX + 1u], r = root, best = -100000, open[GT_NS];
    uint32_t n = gt_tones(t, chord_sel, &r, iv), shape = (uint32_t)gtr_set[GS_SHAPE] % 5u, i, s, b, p;
    uint32_t pcs = 0, need, rpc;
    if ((chord_sel >> GTK_BAR) & 1u) shape = shape == GH_BARRE ? GH_OPEN : GH_BARRE;
    int8_t f[GT_NS], bf[GT_NS];
    for (i = 0; i < n; i++) pcs |= 1u << (uint32_t)(((iv[i] % 12) + 12) % 12);
    pcs |= 1u;
    need = pcs & ~1u;
    if (need & ~(1u << 7)) need &= ~(1u << 7);        /* (the fifth may go, unless it is all there is) */
    rpc = (uint32_t)((r % 12) + 12) % 12u;
    for (s = 0; s < GT_NS; s++) { open[s] = gt_open(s); bf[s] = -1; }
#define REL(s, fr) ((uint32_t)((open[s] + (fr) - (int32_t)rpc) % 12 + 12) % 12u)
    if (shape == GH_POWER) {                          /* root, fifth, octave on the low strings */
        uint32_t bb = 0, bfr = 99;
        for (b = 0; b < 2u; b++) {
            uint32_t fr = (uint32_t)(((int32_t)rpc - open[b]) % 12 + 12) % 12u;
            if (fr < bfr) { bfr = fr; bb = b; }
        }
        bf[bb] = (int8_t)bfr;
        for (i = 1; i < 3u; i++) {
            int32_t x = open[bb] + (int32_t)bfr + (i == 1u ? 7 : 12) - open[bb + i];
            bf[bb + i] = (int8_t)(x >= 0 && x <= 15 ? x : -1);
        }
        best = 0;
    } else {
        uint32_t plo = shape == GH_OPEN ? 0u : 1u, phi = shape == GH_OPEN ? 7u : 10u;
        uint32_t blo = shape == GH_TOP4 ? 2u : 0u, bhi = shape == GH_TOP4 ? 3u : shape == GH_OPEN ? 2u : 1u;
        for (p = plo; p <= phi; p++) {
            int32_t lo = p ? (int32_t)p : 1, hi = p ? (int32_t)p + 3 : 3;
            uint32_t opens = shape == GH_OPEN && !p;      /* (open strings: the first position's) */
            for (b = blo; b <= bhi; b++) for (uint32_t lam = 0; lam < 4u; lam++) {   /* (lam: a finger's cost; 3: no open string) */
                int32_t bfret = -1, fr, score = 0, first = -1, last = -1, minf = 99, lb = -1, hb = -1;
                uint32_t covered, cnt = 1, fretted = 0, atmin = 0, nopen = 0, nf;
                for (fr = opens && lam < 3u ? 0 : lo; fr <= hi; fr = fr ? fr + 1 : lo)   /* the bass: the root (TOP 4: any tone) */
                    if (REL(b, fr) == 0u || (shape == GH_TOP4 && bfret < 0 && ((pcs >> REL(b, fr)) & 1u))) {
                        bfret = fr;
                        if (REL(b, fr) == 0u) break;
                    }
                if (bfret < 0) continue;
                for (s = 0; s < GT_NS; s++) f[s] = -1;
                f[b] = (int8_t)bfret;
                covered = 1u << REL(b, bfret);
                nf = bfret > 0;
                for (s = b + 1u; s < GT_NS; s++) {
                    int32_t bs = -1000, bfr2 = -1;
                    uint32_t brel = 0;
                    if (shape == GH_JAZZ && cnt >= 4u) break;
                    for (fr = opens && lam < 3u ? 0 : lo; fr <= hi; fr = fr ? fr + 1 : lo) {
                        uint32_t rel = REL(s, fr);
                        int32_t sc;
                        if (!((pcs >> rel) & 1u)) continue;
                        if ((need >> rel) & 1u && !((covered >> rel) & 1u)) sc = rel == 3u || rel == 4u ? 50 : 40;
                        else if (shape == GH_JAZZ && !(rel == 7u && !((covered >> 7) & 1u) && !(need & 0xE00u)))
                            continue;                             /* (a shell: new tones only; a triad's fifth) */
                        else if (rel == 7u && !((covered >> 7) & 1u)) sc = 15;
                        else if (rel == 0u) sc = 6;
                        else if (rel == 3u || rel == 4u) sc = -4;  /* (a doubled third) */
                        else sc = 1;
                        if (fr == 0) sc += 3;
                        else sc -= fr - lo + (int32_t)(lam == 1u ? 10u : lam == 2u ? 24u : 0u);   /* (the lower fret:
                                                                                                  * a barre's) */
                        if (fr > 0 && lam < 3u && nf >= 4u) sc -= 60;   /* (a fifth finger: none) */
                        if (sc > bs) { bs = sc; bfr2 = fr; brel = rel; }
                    }
                    if (bfr2 < 0) continue;
                    f[s] = (int8_t)bfr2;
                    covered |= 1u << brel;
                    nf += bfr2 > 0;
                    cnt++;
                }
                for (i = 0; i < 12u; i++)
                    if ((need & ~covered) >> i & 1u) score -= i == 3u || i == 4u ? 90 : 60;
                if ((pcs >> 7) & 1u && (covered >> 7) & 1u) score += 8;
                for (s = 0; s < GT_NS; s++) {
                    if (f[s] < 0) continue;
                    if (first < 0) first = (int32_t)s;
                    last = (int32_t)s;
                    if (f[s] == 0) nopen++;
                    else { fretted++; if (f[s] < minf) { minf = f[s]; atmin = 0; } if (f[s] == minf) atmin++; }
                }
                if (shape != GH_JAZZ) {
                    score += (int32_t)cnt * 6;
                    for (s = (uint32_t)first; (int32_t)s <= last; s++) if (f[s] < 0) score -= 30;   /* (a dead string inside) */
                }
                for (s = 0; s < GT_NS; s++) if (f[s] > 0 && f[s] == minf) { if (lb < 0) lb = (int32_t)s; hb = (int32_t)s; }
                if (fretted - (atmin > 1u ? atmin - 1u : 0u) > 4u) score -= 100;   /* (more fingers than a hand) */
                else if (fretted > 4u)                    /* (a barre: no open string under it) */
                    for (s = (uint32_t)lb; (int32_t)s <= hb; s++) if (f[s] == 0) score -= 100;
                score += shape == GH_OPEN ? (int32_t)nopen * 5 - (int32_t)p * 3 : -(int32_t)p * 2;
                if (b == 0u && shape != GH_TOP4) score += 3;
                if (shape == GH_TOP4 && REL(b, bfret) != 0u) score -= 10;
                if (score > best) { best = score; for (s = 0; s < GT_NS; s++) bf[s] = f[s]; }
            }
        }
    }
#undef REL
    if (best == -100000) bf[0] = bf[1] = bf[2] = bf[3] = bf[4] = bf[5] = 0;   /* (nothing fits: the open strings) */
    for (s = 0; s < GT_NS; s++) gt.fret[s] = bf[s];
    gt.root = (uint8_t)rpc;
    gt.mask = (uint16_t)pcs;
    gt.gen++;
    {   /* the CHORD view, the LIST and the lights: the chord as played (its four lowest notes) */
        uint8_t nn[CHORD_MAX];
        uint32_t m = 0, lowest = 0;
        for (s = 0; s < GT_NS && m < CHORD_MAX; s++)
            if (gt.fret[s] >= 0) { nn[m] = (uint8_t)gt_note(s); if (!m) lowest = nn[m]; m++; }
        if (m) chord_remember(trk_index(t), (int32_t)(lowest - (lowest + 1200u - rpc) % 12u), (uint16_t)pcs, nn, m);
    }
}

/* the strings a stroke of that kind strikes (ascending) -> their number */
static uint32_t gt_strings(uint32_t kind, uint8_t *l)
{
    uint32_t s, n = 0, all[GT_NS], na = 0, from = 0, to;
    for (s = 0; s < GT_NS; s++) if (gt.fret[s] >= 0) all[na++] = s;
    to = na;
    if (kind == GK_TOP4 && na > 4u) from = na - 4u;
    if (kind == GK_TOP3 && na > 3u) from = na - 3u;
    if (kind == GK_LOW3 && na > 3u) to = 3u;
    for (s = from; s < to; s++) l[n++] = (uint8_t)all[s];
    return n;
}
/* a stroke across them: down from the bass, up from the top, at the hand's speed */
static void gt_strum(uint32_t up, uint32_t kind, uint32_t vel, uint32_t gate)
{
    static const uint8_t MS[7] = {0, 6, 12, 22, 38, 60, 120};
    uint8_t l[GT_NS];
    uint32_t n = gt_strings(kind, l), i, ms, h, human = gtr_set[GS_SPEED] == 0, all = 0, part = 0;
    if (!n) return;
    gt.seed = gt.seed * 1664525u + 1013904223u;
    h = gt.seed;
    ms = human ? ((h >> 8) % 5u ? 12u + (h >> 12) % 23u : 5u + (h >> 12) % 5u) : MS[(uint32_t)gtr_set[GS_SPEED] % 7u];
    if (gate == GG_MUTE) ms = ms < 10u ? ms : 10u;
    if (up) {
        ms = ms * 2u / 3u;
        for (i = 0; i < n / 2u; i++) { uint8_t x = l[i]; l[i] = l[n - 1u - i]; l[n - 1u - i] = x; }
    }
    gt.qn = 0;                                        /* (one hand: a new stroke drops what was left of the last) */
    for (i = 1; i < n; i++) all += human ? 6u + human_hash(h, i) % 7u : 1u;
    for (i = 0; i < n; i++) {
        int32_t v = (int32_t)vel;
        if (i) part += human ? 6u + human_hash(h, i) % 7u : 1u;
        if (human) v += (int32_t)(human_hash(h, 20u + i) % 13u) - 6;
        if (i == 0u) v += 5;                          /* (the first string struck) */
        gt_push(all ? human_units(ms) * part / all : 0u, l[i], (uint32_t)clamp(v, 1, 127), gate);
    }
    gt_fire();
}
/* string s in a pattern (muted in the shape: the next one up that sounds, else down) */
static uint32_t gt_near(uint32_t s)
{
    int32_t i;
    for (i = (int32_t)s; i < (int32_t)GT_NS; i++) if (gt.fret[i] >= 0) return (uint32_t)i;
    for (i = (int32_t)s; i >= 0; i--) if (gt.fret[i] >= 0) return (uint32_t)i;
    return GT_NS;
}
static uint32_t gt_bass(int other)                    /* the bass string; other: the next one up on a root or fifth */
{
    uint32_t s, b = gt_near(0);
    if (!other || b >= GT_NS) return b;
    for (s = b + 1u; s < GT_NS; s++)
        if (gt.fret[s] >= 0) {
            uint32_t rel = (uint32_t)((int32_t)gt_note(s) - (int32_t)gt.root + 1200) % 12u;
            if (rel == 0u || rel == 7u) return s;
        }
    return gt_near(b + 1u);
}
static void gt_pick1(uint32_t s, uint32_t v)
{
    if (s >= GT_NS) return;
    gt_push(0, s, v, GG_RING);
}
static void gt_pinch(uint32_t v)                      /* the fingers on the three highest strings, nearly together */
{
    uint8_t l[GT_NS];
    uint32_t n = gt_strings(GK_TOP3, l), i;
    for (i = 0; i < n; i++) gt_push(human_units(4u * i), l[i], v - 4u * (n - 1u - i), GG_RING);
}
static const char *gt_pat(void) { return GT_PAT[(uint32_t)gtr_set[GS_PAT] % NELEM(GT_PAT)]; }
static uint32_t gt_pat_len(void) { return gt_pat() ? str_len(gt_pat()) : 16u; }
static void gt_pat_step(int press)                    /* press: the chord just pressed, always heard */
{
    const char *p = gt_pat();
    char c;
    if (!p) return;
    c = p[gt.step % gt_pat_len()];
    if (press && c == '.') c = p[0] == '.' ? 'd' : p[0];
    switch (c) {
    case 'D': gt_strum(0, GK_ALL, 104, GG_RING); break;
    case 'd': gt_strum(0, GK_ALL, 80, GG_RING); break;
    case 'A': gt_strum(1, GK_TOP4, 99, GG_RING); break;
    case 'U': gt_strum(1, GK_TOP4, 86, GG_RING); break;
    case 'u': gt_strum(1, GK_TOP3, 68, GG_RING); break;
    case 'X': gt_strum(0, GK_ALL, 48, GG_MUTE); break;
    case 'P': gt_strum(0, GK_LOW3, 100, GG_PALM); break;
    case 'k': gt_strum(1, GK_TOP3, 88, GG_SHORT); break;
    case 'x': gt_strum(0, GK_ALL, 34, GG_MUTE); break;
    case '*': gt_pick1(gt_bass(0), 98); gt_pinch(84); break;
    case 'C': gt_pinch(88); break;
    case 'c': gt_pinch(62); break;
    case 'B': gt_pick1(gt_bass(0), 100); break;
    case 'b': gt_pick1(gt_bass(1), 92); break;
    case '+': gt_pick1(gt_bass(0), 100); gt_pick1(gt_near(5), 84); break;
    case '&': gt_pick1(gt_bass(1), 96); gt_pick1(gt_near(4), 86); break;
    default:
        if (c >= '0' && c <= '5') gt_pick1(gt_near((uint32_t)(c - '0')), 78 + (uint32_t)(c - '0') * 3u);
        break;
    }
    gt_fire();
}
/* the pattern from now, on the clock's 16ths (a press past the middle of a 16th: the next one). The transport running
 * and the pattern a bar of 4/4: from the bar's place, so its accents fall on the song's; else from its first step */
static uint8_t gt_in;                                 /* the 16th of the bar */
static void gt_pat_start(void)
{
    uint32_t frac = beat_pos % GT_STEP;
    gt.run = 1;
    gt_in = song.playing ? (uint8_t)((bar_pos + GT_STEP / 2u) / GT_STEP % (sig_bar_units() / GT_STEP)) : 0u;
    gt.step = song.playing && (gt_pat_len() % 16u == 0u || song_sig != SIG_44) ? (uint8_t)(gt_in % gt_pat_len()) : 0u;
    gt.pos = frac < GT_STEP / 2u ? (int32_t)frac : (int32_t)frac - (int32_t)GT_STEP;
    gt_pat_step(1);
}
static void gt_lift(void)                             /* the fretting hand off the neck */
{
    gt.run = 0;
    gt.qn = 0;
    gt.rkey = 0;
    if (gtr_set[GS_DAMP] != 1) gt_stop_all();
    gt_open_strings();
}
/* a panic, another sound or project on the track (midi_forget_track): its notes are gone, the strings own none */
static void gt_forget(uint32_t track)
{
    if (track == gt.trk) gt_stop_all();
}
static void gt_reset(void)                            /* everything off (STRUM off, another track) */
{
    gt.run = 0;
    gt_stop_all();
    gt.rkey = 0;
    gt.roots = 0;
    gt_open_strings();
}

/* a chord on root key k: how 0 another key's (the hand moves), 1 pressed (struck or the pattern), 2 its type changed
 * (the strings that moved sound again: a hammer-on) */
static void gt_chord(track_t *t, uint32_t k, uint32_t how)
{
    int8_t old[GT_NS];
    uint32_t s, had = gt.has, rang = 0;
    for (s = 0; s < GT_NS; s++) { old[s] = gt.fret[s]; if (gt.snd[s]) rang |= 1u << s; }
    gt_shape(t, 53 + (int32_t)k + t->p[P_TRANS]);
    gt.has = 1;
    for (s = 0; s < GT_NS; s++)
        if (old[s] != gt.fret[s]) gt_stop(s);         /* (a finger moved: its string stops) */
        else rang &= ~(1u << s);
    if (how == 1u) {
        if (gtr_set[GS_PAT]) {
            if (!gt.run) gt_pat_start();
        } else {
            uint32_t up = gtr_set[GS_STROKE] == 1 || (gtr_set[GS_STROKE] == 2 && (gt.alt++ & 1u));
            gt_strum(up, up ? GK_TOP4 : GK_ALL, 100, GG_RING);
        }
    } else if (how == 2u && had && !gt.run) {
        for (s = 0; s < GT_NS; s++)
            if ((rang >> s) & 1u) gt_push(human_units(3u * s), s, 82, GG_RING);
        gt_fire();
    }
}

/* key k pressed (down) or let go, the guitar's */
static void gtr_key(uint32_t k, uint32_t down)
{
    track_t *t = &trk[kb_trk[k] % NTRK];
    uint32_t bit = 1u << k;
    gt.busy = 1;
    if (down && trk_index(t) != gt.trk) { gt_reset(); gt.trk = (uint8_t)trk_index(t); }
    if (k < CSEL_N) {                                 /* the type */
        if (down) chord_keys_down(k); else chord_keys_up(k);
        if (gt.rkey && gt.roots) gt_chord(t, gt.rkey - 1u, 2);
    } else if (k < CSEL_N + 12u) {                    /* a root */
        if (down) {
            gt.roots |= bit;
            gt.rkey = (uint8_t)(k + 1u);
            gt_chord(t, k, 1);
        } else {
            gt.roots &= ~bit;
            if (gt.rkey == k + 1u) {
                if (gt.roots) {                       /* another root still down: its chord */
                    uint32_t j;
                    for (j = CSEL_N; !((gt.roots >> j) & 1u); j++) {}
                    gt.rkey = (uint8_t)(j + 1u);
                    gt_chord(t, j, 0);
                } else if (!key_hold_on(t)) gt_lift();
            }
        }
    } else if (k < CSEL_N + 18u) {                    /* a string */
        uint32_t s = k - CSEL_N - 12u;
        if (down) {
            if (gt.fret[s] < 0) {                     /* muted in the shape: a dead thump */
                int8_t f = gt.fret[s];
                gt.fret[s] = 0;
                gt_pluck(s, 34, GG_MUTE);
                gt.fret[s] = f;
            } else gt_pluck(s, 100, GG_RING);
        } else if (!gt.roots && !key_hold_on(t) && gtr_set[GS_DAMP] != 1 && !gt.run) gt_stop(s);
    }
    gt.busy = 0;
}

/* the clock: the next boundary within limit (a string due, a note's damping, the pattern's 16th) */
static uint32_t gt_next(uint32_t limit)
{
    uint32_t i;
    for (i = 0; i < gt.qn; i++) if (gt.q[i].at < limit) limit = gt.q[i].at;
    for (i = 0; i < GT_NS; i++) if (gt.snd[i] && gt.off[i] && gt.off[i] < limit) limit = gt.off[i];
    if (gt.run && (int32_t)GT_STEP - gt.pos > 0 && (uint32_t)((int32_t)GT_STEP - gt.pos) < limit)
        limit = (uint32_t)((int32_t)GT_STEP - gt.pos);
    return limit;
}
static void gt_tick(uint32_t n)
{
    uint32_t i;
    if (gt.busy) return;                              /* (a note it starts may advance the clock: not again here) */
    gt.busy = 1;
    gt_one();
    if (!gtr_set[GS_ON]) {
        if (gt.has || gt.run || gt.qn || gt.sent || gt.snd[0] | gt.snd[1] | gt.snd[2] | gt.snd[3] | gt.snd[4] | gt.snd[5])
            gt_reset();
        gt.busy = 0;
        return;
    }
    if (gt.has && !gt.roots && !key_hold_on(&trk[gt.trk])) gt_lift();   /* (HOLD turned off with nothing held) */
    for (i = 0; i < GT_NS; i++)
        if (gt.snd[i] && gt.off[i]) {
            if (gt.off[i] <= n) gt_stop(i);
            else gt.off[i] -= n;
        }
    for (i = 0; i < gt.qn; i++) gt.q[i].at = gt.q[i].at > n ? gt.q[i].at - n : 0u;
    gt_fire();
    if (gt.run) {
        if (!gtr_set[GS_PAT]) gt.run = 0;
        gt.pos += (int32_t)n;
        while (gt.run && gt.pos >= (int32_t)GT_STEP) {
            gt.pos -= (int32_t)GT_STEP;
            gt.step = (uint8_t)((gt.step + 1u) % gt_pat_len());
            if (++gt_in >= sig_bar_units() / GT_STEP) {      /* a bar that is not 4/4: the pattern from its top, cut or gone round */
                gt_in = 0;
                if (song_sig != SIG_44 && gt_pat_len() % (sig_bar_units() / GT_STEP)) gt.step = 0;
            }
            gt_pat_step(0);
        }
    }
    gt.busy = 0;
}
