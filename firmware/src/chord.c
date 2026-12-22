/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Chord keys (SCL > CHORD: P_CHRD, P_VOIC): one key, MIDI note or arp input plays a chord. Included by seq.c
 * after kb_map; runs in the audio ISR with the rest of the note input.
 *   CHRD OFF; DIA3 / DIA7: the triad / seventh of the track's scale (ROOT, SCALE) built on the key, every tone
 *        in key (a key outside the scale takes the scale note below it, as QNT SNAP does; CHR builds on the
 *        major scale of ROOT); MAJ MIN DOM7 MAJ7 MIN7 SUS4 POW: that shape on the key, whatever the scale.
 *   VOIC CLOSE (root position); OPEN (the second tone an octave up: 1-5-3); INV1 / INV2 (the lowest tone, then
 *        the next, an octave up); +OCT (the root an octave down added; a seventh drops its fifth). At most
 *        CHORD_MAX notes, notes outside 0..127 left out.
 * The key is mapped first (kb_map: QNT SNAP / WHITE, TRN, the octave), the chord is built on the note it gives.
 * MONO / LEGATO / UNISON parts play the chord's root only; a kit (the DRUM engine, SAMPLE PERC, slices: an
 * engine that maps the keys itself) ignores CHRD. Every source keeps the notes it started (kb_chord for a
 * key, mchord for a MIDI note) and its release ends exactly those, so CHRD / VOIC changed while it is held
 * leave nothing hanging. A note several sources hold sounds once and ends with the last of them. */
/* Append modes: these values are stored in songs, presets and editor files. */
enum { CH_OFF, CH_DIA3, CH_DIA7, CH_MAJ, CH_MIN, CH_DOM7, CH_MAJ7, CH_MIN7, CH_SUS4, CH_POW, CH_AUTO, CH_MELODY, CH_KEYS, CH_SCALE, CH_BORROW };
enum { VC_CLOSE, VC_OPEN, VC_INV1, VC_INV2, VC_BASS, VC_LEAD };
#define CHORD_MAX 4u
#define MCHORD_N 24u                     /* MIDI notes held as chords at once (more: their root alone) */

static const int8_t CHORD_SHAPE[CH_POW - CH_MAJ + 1][CHORD_MAX] = {
    {0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 5, 7, -1}, {0, 7, 12, -1},
};

static uint8_t kb_chord[27][CHORD_MAX], kb_chn[27];   /* the notes key k started (kb_chn 0: none) */
/* Pending tones are separate from started ownership: early release never emits
 * an unmatched note-off or lets an unplayed tone keep another source alive. */
typedef struct { uint32_t pos, beat; uint8_t total, rate, vel, seed; } chord_strum_t;   /* seed: HUMAN's (in the padding) */
static chord_strum_t kb_strum[27];
static uint32_t kb_strum_pending, midi_strum_pending;
static uint8_t chord_alternate[NTRK];
typedef struct { uint8_t id, ch, src, n, note[CHORD_MAX]; chord_strum_t strum; } mchord_t;   /* id: track + 1, 0 = free */
static mchord_t mchord[MCHORD_N];
/* the last chord played per track (the CHORD page shows it): its root, notes, and the shape's tones above the
 * root (bit i = i semitones, 0..11) */
static struct { uint8_t root, n, note[CHORD_MAX]; uint16_t mask; uint8_t gen; } chord_last[NTRK];
static struct { uint8_t root; uint16_t mask; } chord_prev[NTRK];   /* the chord before chord_last (BRÜMA's view) */
#define CHORD_HIST 8u
static uint16_t chord_hist[NTRK][CHORD_HIST];      /* the last chords' masks, newest last (BRÜMA's emotional map) */

/* 1 = the track's keys are a kit: no chords */
static int chord_kit(const track_t *t)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    return e->oneshot || (e->keys && e->keys(t, 0) >= 0);
}

#include "chord_auto.c"
#include "chord_melody.c"
/* the scale's triad (DIA3) or seventh (DIA7) on *root (may move down onto the scale) -> iv, their number.
 * (Its own function: chord_keys_tones uses it too, and the stack audit allows no recursion.) */
static uint32_t chord_dia_tones(const track_t *t, uint32_t mode, int32_t *root, int32_t *iv)
{
    uint32_t mask = scale_mask(t), deg[12], c = 0, at = 0, guard = 12, n = 0, i;
    int32_t r = t->p[P_ROOT];
    if (mask == 0xFFFu)
        mask = SCALE_MASK[1];                       /* CHR: no key of its own, the major scale of ROOT */
    while (guard-- && !((mask >> (uint32_t)((*root - r + 120) % 12)) & 1u))
        (*root)--;                                  /* outside the scale: the scale note below */
    for (i = 0; i < 12u; i++)
        if ((mask >> i) & 1u) {
            if (i == (uint32_t)((*root - r + 120) % 12))
                at = c;
            deg[c++] = i;
        }
    for (i = 0; i < (mode == CH_DIA7 ? 4u : 3u); i++) {   /* every other note of the scale */
        uint32_t k = at + 2u * i;
        iv[n++] = (int32_t)deg[k % c] + 12 * (int32_t)(k / c) - (int32_t)deg[at];
    }
    return n;
}

#include "chord_keys.c"

/* the tones of the chord (semitones above *root, ascending, iv[0] = 0) -> their number; DIA may move *root
 * down onto the scale */
static uint32_t chord_tones(const track_t *t, uint32_t mode, int32_t *root, int32_t *iv)
{
    uint32_t n = 0, i;
    if ((mode == CH_KEYS || mode == CH_SCALE || mode == CH_BORROW || (mode < CH_AUTO && chord_sel)) && !micro_active(t))
        return chord_keys_tones(t, root, iv);
    if (micro_active(t)) {
        if (mode < CH_MAJ || mode >= CH_KEYS) {      /* KEYS on a microtonal scale: its triads */
            n = mode == CH_DIA7 ? 4u : 3u;
            for (i = 0; i < n; i++) iv[i] = 2 * (int32_t)i;
        } else {
            for (i = 0; i < CHORD_MAX && CHORD_SHAPE[mode - CH_MAJ][i] >= 0; i++) {
                int32_t target = micro_pitch(t, *root) + CHORD_SHAPE[mode - CH_MAJ][i] * 10000;
                int32_t lo = 0, hi = 127;
                while (lo < hi) {
                    int32_t mid = (lo + hi) / 2;
                    if (micro_pitch(t, mid) < target) lo = mid + 1; else hi = mid;
                }
                if (lo && target - micro_pitch(t, lo - 1) < micro_pitch(t, lo) - target) lo--;
                iv[n++] = lo - *root;
            }
        }
        return n;
    }
    if (mode >= CH_MAJ) {
        for (i = 0; i < CHORD_MAX && CHORD_SHAPE[mode - CH_MAJ][i] >= 0; i++)
            iv[n++] = CHORD_SHAPE[mode - CH_MAJ][i];
        return n;
    }
    return chord_dia_tones(t, mode, root, iv);
}

/* the chord on note `root` as track t plays it now -> out (ascending), the number of notes (1..CHORD_MAX);
 * *rp its root, *maskp its tones above the root (bit i: i semitones; 0 = no chord). The root alone when CHRD
 * is OFF, on a kit, or for MONO / LEGATO / UNISON (their chord's root) */
static uint32_t chord_make(const track_t *t, uint32_t root, uint8_t *out, int32_t *rp, uint16_t *maskp)
{
    int32_t iv[CHORD_MAX + 1u], r = (int32_t)root, x;
    uint32_t mode = (uint32_t)t->p[P_CHRD], n, i, j, m = 0;
    int32_t period = (int32_t)scale_note_period(t);
    uint16_t mask = 0;
    *rp = r;
    *maskp = 0;
    int automatic = mode == CH_AUTO || mode == CH_MELODY;
    if (automatic && micro_scale(t)) *maskp = 1;
    if (!mode || mode > CH_BORROW || chord_kit(t) || (automatic && micro_scale(t))) {
        out[0] = (uint8_t)root;
        return 1;
    }
    if (mode == CH_AUTO) return chord_auto_make(t, root, out, rp, maskp);
    if (mode == CH_MELODY) return chord_melody_make(t, root, out, rp, maskp);
    n = chord_tones(t, mode, &r, iv);
    for (i = 0; i < n; i++)
        mask |= (uint16_t)(1u << (micro_active(t) ?
            ((micro_pitch(t, r + iv[i]) - micro_pitch(t, r) + 5000) / 10000 % 12) : iv[i] % 12));
    *rp = r;
    *maskp = mask;
    if (trk_vmode(t) != V_POLY) {                       /* one voice: the root */
        out[0] = (uint8_t)clamp(r, 0, 127);
        return 1;
    }
    switch (t->p[P_VOIC]) {
    case VC_OPEN:                                       /* 1-5-3(-7): the second tone an octave up */
        if (n >= 3u)
            iv[1] += period;
        break;
    case VC_INV2:
    case VC_INV1:
        for (j = 0; j < (t->p[P_VOIC] == VC_INV2 ? 2u : 1u); j++) {   /* the lowest tone an octave up */
            x = iv[0] + period;
            for (i = 1; i < n; i++)
                iv[i - 1u] = iv[i];
            iv[n - 1u] = x;
        }
        break;
    case VC_BASS:                                       /* the root an octave down; a seventh drops its fifth */
        if (n == CHORD_MAX) {
            iv[2] = iv[3];
            n--;
        }
        for (i = n; i > 0; i--)
            iv[i] = iv[i - 1u];
        iv[0] = -period;
        n++;
        break;
    case VC_LEAD: {                                     /* BRÜMA: voice leading. The inversion and octave nearest
                                                         * the track's chord before (each tone to its closest one
                                                         * there, summed): the voices move as little as they can */
        uint32_t k = trk_index(t), pn = chord_last[k].n, best = ~0u, bj = 0, c;
        int32_t bo = 0, o, tmp[CHORD_MAX + 1u];
        if (!pn || n < 2u || micro_active(t))
            break;
        for (j = 0; j < n; j++)
            for (o = -1; o <= 1; o++) {
                for (i = 0, c = 0; i < n; i++) {
                    int32_t v = r + (i + j < n ? iv[i + j] : iv[i + j - n] + period) + o * period, d = 1000;
                    uint32_t q;
                    for (q = 0; q < pn; q++) {
                        int32_t e = v - (int32_t)chord_last[k].note[q];
                        e = e < 0 ? -e : e;
                        if (e < d) d = e;
                    }
                    c += (uint32_t)d + (v < 24 || v > 108 ? 100u : 0u);
                }
                if (c < best) { best = c; bj = j; bo = o; }
            }
        for (i = 0; i < n; i++)
            tmp[i] = (i + bj < n ? iv[i + bj] : iv[i + bj - n] + period) + bo * period;
        for (i = 0; i < n; i++)
            iv[i] = tmp[i];
        break;
    }
    default:
        break;
    }
    for (i = 1; i < n; i++)                             /* ascending */
        for (j = i; j > 0 && iv[j - 1u] > iv[j]; j--) {
            x = iv[j];
            iv[j] = iv[j - 1u];
            iv[j - 1u] = x;
        }
    for (i = 0; i < n && m < CHORD_MAX; i++) {          /* inside 0..127, each note once */
        x = r + iv[i];
        if (x < 0 || x > 127 || (m && out[m - 1u] == (uint8_t)x))
            continue;
        if (micro_active(t) && (micro_pitch(t, x) < 0 || micro_pitch(t, x) > 1270000)) continue;
        out[m++] = (uint8_t)x;
    }
    if (!m) {
        out[0] = (uint8_t)clamp(r, 0, 127);
        return 1;
    }
    return m;
}

/* chord_make for a note played now: a chord is kept in chord_last (the CHORD page shows it) */
static void chord_remember(uint32_t k, int32_t r, uint16_t mask, const uint8_t *out, uint32_t m)
{
    uint32_t i;
    {
        if (chord_last[k].n && (chord_last[k].root % 12u != (uint32_t)clamp(r, 0, 127) % 12u || chord_last[k].mask != mask)) {
            chord_prev[k].root = chord_last[k].root;     /* a new chord: the last one becomes the one before */
            chord_prev[k].mask = chord_last[k].mask;
        }
        if (chord_hist[k][CHORD_HIST - 1u] != mask || chord_last[k].root % 12u != (uint32_t)clamp(r, 0, 127) % 12u) {
            uint32_t h;                                   /* the emotional map: shift in the new chord */
            for (h = 0; h + 1u < CHORD_HIST; h++) chord_hist[k][h] = chord_hist[k][h + 1u];
            chord_hist[k][CHORD_HIST - 1u] = mask;
        }
        chord_last[k].root = (uint8_t)clamp(r, 0, 127);
        chord_last[k].mask = mask;
        chord_last[k].n = (uint8_t)m;
        for (i = 0; i < CHORD_MAX; i++)
            chord_last[k].note[i] = i < m ? out[i] : 0u;
        chord_last[k].gen++;
    }
}
static uint32_t chord_build(track_t *t, uint32_t root, uint8_t *out)
{
    int32_t r;
    uint16_t mask;
    uint32_t m = chord_make(t, root, out, &r, &mask), k = trk_index(t);
    if (t->p[P_CHRD] == CH_AUTO && !micro_scale(t) && !chord_kit(t) && trk_vmode(t) == V_POLY)
        chord_auto_remember(t, r, mask, out, m);
    if (m > 1u || t->p[P_CHRD] == CH_MELODY)
        chord_remember(k, r, mask, out, m);
    return m;
}

/* a chord's name from its root and tones (bit i: i semitones above the root): "C", "Cm7", "F#m7b5", "Gsus4",
 * "A5" -> b (12 bytes) */
static void chord_name(char *b, uint32_t root, uint32_t mask)
{
    uint32_t mi = (mask >> 3) & 1u, ma = (mask >> 4) & 1u, b5 = (mask >> 6) & 1u, p5 = (mask >> 7) & 1u;
    uint32_t s5 = (mask >> 8) & 1u, d7 = (mask >> 9) & 1u, m7 = (mask >> 10) & 1u, M7 = (mask >> 11) & 1u;
    const char *q, *x = "";
    str_cpy(b, N_NOTE[root % 12u], 12);
    if (mi && !ma && b5 && !p5)
        q = d7 ? "dim7" : m7 ? "m7b5" : "dim";
    else if (ma && !mi && s5 && !p5)
        q = m7 ? "+7" : M7 ? "+M7" : "aug";
    else if (ma && !mi) {                               /* (BRÜMA 2: SCALE's 11 and 13) */
        uint32_t e11 = (mask >> 5) & 1u, s11 = b5 && (p5 || m7 || M7);
        q = m7 ? (d7 ? "13" : e11 ? "11" : "7") : M7 ? (d7 ? "maj13" : e11 ? "maj11" : "maj7") : d7 ? "6" :
            e11 ? "add11" : "";
        if (s11) { x = "#11"; if (!*q) { q = "(#11)"; x = ""; } else if (str_eq(q, "maj7")) q = "M7"; }
    } else if (mi)
        q = m7 ? (d7 ? "m13" : (mask >> 5) & 1u ? "m11" : "m7") : M7 ? "mM7" : d7 ? "m6" :
            (mask >> 5) & 1u ? "m(11)" : "m";
    else if ((mask >> 5) & 1u) {                        /* no third: suspended */
        q = m7 ? (d7 ? "13" : "7") : M7 ? "M7" : "";
        x = (mask >> 2) & 1u && (m7 || M7) ? "" : (m7 && d7) || M7 ? "sus" : "sus4";   /* (7 characters at most) */
        if (!*x) q = m7 ? (d7 ? "13" : "11") : "maj11";  /* (7 9 11, no third: the eleventh chord) */
        if (m7 && d7 && !*x) x = "sus";
    } else if ((mask >> 2) & 1u) {
        q = m7 ? "7" : "";
        x = "sus2";
    } else
        q = "5";
    if (((mask >> 2) & 1u) && (mi || ma || ((mask >> 5) & 1u))) {   /* a 9th over a third or a sus4 (CHRD KEYS) */
        static const char *const NINE[][2] = {      /* (at most 7 characters with a sharp root) */
            {"", "add9"}, {"m", "madd9"}, {"7", "9"}, {"maj7", "maj9"}, {"m7", "m9"}, {"mM7", "mM9"},
            {"6", "6/9"}, {"m6", "m6/9"}, {"m7b5", "m9b5"}, {"dim", "dim9"}, {"dim7", "dim9"},
            {"aug", "aug9"}, {"+7", "+9"}, {"+M7", "+M9"},
        };
        uint32_t i;
        if (str_eq(q, "11") || str_eq(q, "maj11") || str_eq(q, "m11") || str_eq(q, "13") || str_eq(q, "m13") ||
            str_eq(q, "maj13")) {
            /* (an 11th or 13th chord holds its 9 by name) */
        } else if (*x && str_eq(x, "#11")) {             /* (M7#11 holds its 9 by name too) */
            for (i = 0; !str_eq(q, "M7") && i < NELEM(NINE); i++)
                if (str_eq(q, NINE[i][0])) { q = NINE[i][1]; break; }
        } else if (*x) {                            /* sus4: 9sus4, or sus2 and sus4 together */
            if (m7) q = "9";
            else { q = "sus24"; x = ""; }
        } else
            for (i = 0; i < NELEM(NINE); i++)
                if (str_eq(q, NINE[i][0])) { q = NINE[i][1]; break; }
    }
    str_cpy(b + str_len(b), q, 12 - str_len(b));
    str_cpy(b + str_len(b), x, 12 - str_len(b));
}

/* the MIDI note (ch, src) of track id - 1 that plays a chord, 0 = none */
static mchord_t *mchord_of(uint32_t ch, uint32_t src, uint32_t id)
{
    uint32_t i;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == id && mchord[i].ch == ch && mchord[i].src == src)
            return &mchord[i];
    return 0;
}

/* a MIDI-held chord of track id - 1 sounds note */
static int mchord_held(uint32_t id, uint32_t note)
{
    uint32_t i, j;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == id)
            for (j = 0; j < mchord[i].n; j++)
                if (mchord[i].note[j] == note)
                    return 1;
    return 0;
}

static void mchord_forget(uint32_t track)               /* panic: the track's MIDI chords are gone */
{
    chord_auto_forget(track);
    uint32_t i;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == track + 1u)
            mchord[i].id = 0;
}

/* STRUM HUMAN (BRÜMA): the chord played as a hand plays it, never twice the same. Each press draws a seed (one byte,
 * kept in the strum's padding: no RAM); from it, by hashing, everything else, so nothing more is stored:
 *   the sweep    most strokes roll the chord over 14..42 ms, one in four is nearly together (4..10 ms); the gaps
 *                between strings uneven (each 6..12 parts of the sweep), in milliseconds at the tempo (not a note
 *                value: a hand's speed does not follow the BPM)
 *   the stroke   STROKE as set, but a DOWN player sometimes (one in eight) strums up; ALT alternates
 *   the touch    each press its own loudness (-6..+6), each string its own (-8..+8), the first one struck a little
 *                accent (+4), the top voice (the melody) +5, the inner ones a little softer
 * rate STRUM_HUMAN (down) / STRUM_HUMAN_UP: the stroke kept for the touch (which string is the top one) */
#define STRUM_HUMAN 8u
#define STRUM_HUMAN_UP 9u
static uint32_t chord_human_state = 0x6A09E667u;
static uint32_t human_hash(uint32_t seed, uint32_t i)
{
    uint32_t x = seed * 0x9E3779B1u + i * 0x85EBCA77u + 0x27D4EB2Fu;
    x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
    return x;
}
static uint32_t human_units(uint32_t ms)                /* milliseconds -> the sequencer's units at the tempo */
{
    return ms * (uint32_t)clamp(song.g[G_BPM], 20, 300) * MIDI_BEAT_UNITS / 60000u;
}
/* when string i (0 = the first struck) of a HUMAN strum of n strings starts, in units after the first */
static uint32_t human_offset(const chord_strum_t *s, uint32_t i)
{
    uint32_t h = human_hash(s->seed, 40u), ms = (h & 3u) == 0u ? 4u + (h >> 4) % 7u : 14u + (h >> 4) % 29u;
    uint32_t k, part = 0, all = 0;
    for (k = 1; k < s->total; k++) {
        uint32_t w = 6u + human_hash(s->seed, k) % 7u;
        all += w;
        if (k <= i) part += w;
    }
    return all ? human_units(ms) * part / all : 0u;
}
/* the velocity of string i of strum s (base: the press's), as the hand gives it; not HUMAN: base */
static uint32_t chord_tone_vel(const chord_strum_t *s, uint32_t i, uint32_t base)
{
    int32_t v = (int32_t)base, top;
    if (s->rate != STRUM_HUMAN && s->rate != STRUM_HUMAN_UP) return base;
    top = s->rate == STRUM_HUMAN_UP ? 0 : (int32_t)s->total - 1;
    v += (int32_t)(human_hash(s->seed, 30u) % 13u) - 6;              /* this press */
    v += (int32_t)(human_hash(s->seed, 16u + i) % 17u) - 8;          /* this string */
    if (i == 0u) v += 4;                                              /* the attack */
    if ((int32_t)i == top) v += 5;                                    /* the melody on top */
    else if (i) v -= 3;                                               /* the inner voices */
    return (uint32_t)clamp(v, 1, 127);
}

/* A division describes the complete first-to-last sweep, not each string gap.
 * Freeze its rate and pitch order at the press; tempo may still change. ARP owns
 * timing while enabled, so it receives the complete chord immediately. */
static uint32_t chord_strum_begin(track_t *t, uint8_t *notes, uint32_t n, chord_strum_t *s, uint32_t vel)
{
    memset(s, 0, sizeof *s);
    uint32_t rate = (uint32_t)t->p[P_STRUM];
    if (!rate || rate >= NELEM(N_STRUM) || n < 2u || t->p[P_AMODE]) return n;
    uint32_t up = t->p[P_STROKE] == 1, seed = 0;
    if (t->p[P_STROKE] == 2) up = chord_alternate[trk_index(t)]++ & 1u;
    if (rate == STRUM_HUMAN) {                          /* a new hand each press (above) */
        chord_human_state ^= chord_human_state << 13; chord_human_state ^= chord_human_state >> 17;
        chord_human_state ^= chord_human_state << 5;
        seed = chord_human_state >> 24;
        if (t->p[P_STROKE] == 0 && (human_hash(seed, 50u) & 7u) == 0u) up = 1;   /* now and then an upstroke */
        if (up) rate = STRUM_HUMAN_UP;
    }
    if (up) for (uint32_t i = 0; i < n / 2u; i++) {
        uint8_t x = notes[i]; notes[i] = notes[n - 1u - i]; notes[n - 1u - i] = x;
    }
    if (!up && t->p[P_CHRD] == CH_MELODY && !micro_scale(t)) {
        /* The melody sounds on the press; DOWN/UP/ALT order its accompaniment.
         * Freeze that order here so later mode changes cannot delay the tune. */
        uint8_t melody = notes[n - 1u];
        for (uint32_t i = n - 1u; i; i--) notes[i] = notes[i - 1u];
        notes[0] = melody;
    }
    s->total = (uint8_t)n; s->rate = (uint8_t)rate; s->vel = (uint8_t)vel; s->seed = (uint8_t)seed;
    s->beat = seq_beat_samples();
    return 1u;
}

/* Keep elapsed beat fraction through tempo changes and INT/MIDI clock switches. */
static uint32_t chord_strum_due(chord_strum_t *s, uint32_t started, uint32_t elapsed)
{
    static const uint8_t DEN[] = {1, 2, 4, 8, 16, 32, 6, 12};
    uint32_t beat = seq_beat_samples();
    if (s->beat != beat) {
        s->pos = (uint32_t)(((uint64_t)s->pos * beat + s->beat / 2u) / s->beat);
        s->beat = beat;
    }
    s->pos += elapsed;
    if (s->rate == STRUM_HUMAN || s->rate == STRUM_HUMAN_UP) {
        uint32_t target = human_offset(s, started);
        return s->pos < target ? target - s->pos : 0u;
    }
    uint32_t target = (beat / DEN[s->rate]) * started / (s->total - 1u);
    return s->pos < target ? target - s->pos : 0u;
}
