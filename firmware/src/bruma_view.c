/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's chord view (SCL > CHORD with CHRD KEYS or SCALE; included by ui_graph.c, drawn by graph_chord): no words,
 * a living picture of the chord and where it wants to go.
 *
 *   the creature  the chord last played, a mist organism in the panel's middle. Its SHAPE is the chord's quality:
 *                 major round and full, minor heavier below (drooping), diminished spiked, augmented stretched,
 *                 sus pinched into two nuclei, a power chord squared. Its COLOUR is the chord's role in the scale:
 *                 rest (I iii vi: track 2's colour), motion (ii IV: track 1's), tension (V vii: track 4's), outside
 *                 the scale (track 3's). Its MOTION is the tension: still at rest, breathing in motion, trembling
 *                 when tense. Extensions: a seventh a nucleus circling inside, a 9 a halo ring, a 6 ripples.
 *   the orbit     the scale's chords as small beings on an ellipse round it (one per degree, I at the top, in their
 *                 roles' colours); the creature's own degree is a ring.
 *   the threads   from the creature to the chords it leads to (I -> IV V vi, ii -> V vii, iii -> vi IV, IV -> V I ii,
 *                 V -> I vi, vi -> ii IV, vii -> I iii), sparks running along them, the strongest the thickest;
 *                 a faint trail from the chord before (chord_prev).
 * At rest (nothing sounding on the track) the middle is the Bruma logo, the Ü, breathing; a chord dissolves it into
 * mist and the creature grows out of it (bv_morph, 0..16 over about a third of a second), and back when it ends.
 * Redrawn every other frame (graph_sig); integer maths only, a 64-step sine table. */
#include "boot_logo.h"

#define BV_CX 120
#define BV_CY 62
#define BV_RX 94                                 /* the orbit */
#define BV_RY 44
#define BV_N 40                                  /* the creature's outline: points */
#define BV_LOGO 64                               /* the Ü at rest: px */
static uint8_t bv_morph;                         /* 0: the Ü, 16: the chord's creature */
enum { BV_REST, BV_MOVE, BV_TENSE, BV_OUT };

static const int16_t BV_SIN[64] = {                /* sin(2 pi i / 64) x 1024 */
    0, 100, 200, 297, 392, 483, 569, 650, 724, 792, 851, 903, 946, 980, 1004, 1019,
    1024, 1019, 1004, 980, 946, 903, 851, 792, 724, 650, 569, 483, 392, 297, 200, 100,
    0, -100, -200, -297, -392, -483, -569, -650, -724, -792, -851, -903, -946, -980, -1004, -1019,
    -1024, -1019, -1004, -980, -946, -903, -851, -792, -724, -650, -569, -483, -392, -297, -200, -100};
static int32_t bv_sin(int32_t a) { return BV_SIN[a & 63]; }
static int32_t bv_cos(int32_t a) { return BV_SIN[(a + 16) & 63]; }

/* the chords degree d (of a 7-note scale) leads to: bit i = degree i; the first named is the strongest */
static const uint8_t BV_NEXT[7] = {0x38, 0x50, 0x28, 0x13, 0x21, 0x0A, 0x05};
static const uint8_t BV_FIRST[7] = {4, 4, 5, 4, 0, 3, 0};
static const uint8_t BV_ROLE[7] = {BV_REST, BV_MOVE, BV_REST, BV_MOVE, BV_TENSE, BV_REST, BV_TENSE};

/* root's degree in the track's scale (0..count-1), -1 outside it */
static int32_t bv_degree(const track_t *t, uint32_t root, uint32_t *count)
{
    uint32_t mask = scale_mask(t), pc = (root + 1200u - (uint32_t)t->p[P_ROOT]) % 12u, i, d = 0;
    *count = 0;
    for (i = 0; i < 12u; i++) if ((mask >> i) & 1u) (*count)++;
    if (!((mask >> pc) & 1u)) return -1;
    for (i = 0; i < pc; i++) if ((mask >> i) & 1u) d++;
    return (int32_t)d;
}
static uint32_t bv_role(int32_t d, uint32_t count)
{
    if (d < 0) return BV_OUT;
    if (count == 7u) return BV_ROLE[d];
    return !d ? BV_REST : (uint32_t)d == count - 1u ? BV_TENSE : BV_MOVE;
}
static uint16_t bv_col(uint32_t role)
{
    static const uint8_t TRK_OF[4] = {1, 0, 3, 2};               /* rest green, motion blue, tension orange, white */
    return T_TRK(TRK_OF[role & 3u]);
}
static uint32_t bv_next(int32_t d, uint32_t count)
{
    if (d < 0) return 0;
    if (count == 7u) return BV_NEXT[d];
    return (1u << (((uint32_t)d + 1u) % count)) | 1u;
}
static void bv_orbit(uint32_t d, uint32_t count, int32_t spin, int32_t *x, int32_t *y)
{
    int32_t a = (int32_t)(d * 64u / (count ? count : 1u)) - 16 + spin;   /* I at the top, clockwise */
    *x = BV_CX + bv_cos(a) * BV_RX / 1024;
    *y = BV_CY + bv_sin(a) * BV_RY / 1024;
}

/* the creature's radius (px x 16) at outline point i of BV_N, for chord mask m, tension te (0..100), time f */
static int32_t bv_radius(uint32_t i, uint32_t m, int32_t te, uint32_t f, int32_t r0)
{
    int32_t a = (int32_t)(i * 64u / BV_N), k = 0;           /* a: 1/64 turns from the right, y down */
    uint32_t mi = (m >> 3) & 1u, ma = (m >> 4) & 1u, b5 = (m >> 6) & 1u, p5 = (m >> 7) & 1u, s5 = (m >> 8) & 1u;
    if (mi && b5 && !p5) {                                    /* diminished: spikes */
        int32_t c = bv_cos(a * 7), sp = c > 0 ? c * c / 1024 * c / 1024 : 0;
        k += sp * 300 / 1024;
    } else if (ma && s5 && !p5) k += bv_cos(2 * a) * 220 / 1024;    /* augmented: stretched */
    else if (!mi && !ma && ((m >> 5) & 1u || (m >> 2) & 1u))        /* sus: two nuclei */
        k += bv_cos(2 * a) * 260 / 1024 - 80;
    else if (!mi && !ma) {                                    /* power: squared */
        int32_t c = bv_cos(4 * a);
        k += c * 120 / 1024;
    } else if (mi) k += bv_sin(a) * 190 / 1024;               /* minor: heavier below */
    k += bv_sin(3 * a + (int32_t)(f / 3u)) * 50 / 1024;       /* the slow lobes everything has */
    if ((m >> 9) & 1u) k += bv_sin(5 * a - (int32_t)f) * 60 / 1024;   /* a 6: ripples */
    k += bv_sin(11 * a + (int32_t)(f * 5u)) * te * 120 / 100 / 1024;   /* tension: trembling */
    return r0 * (1024 + k) / 1024;
}

/* the creature (centre cx, cy; base radius r0 px x 16) filled in colour c: scanlines through its outline */
static void bv_blob(int32_t cx, int32_t cy, int32_t r0, uint32_t m, int32_t te, uint32_t f, uint16_t c)
{
    int32_t px[BV_N], py[BV_N], y, ymin = 1 << 30, ymax = -(1 << 30);
    uint32_t i;
    for (i = 0; i < BV_N; i++) {
        int32_t r = bv_radius(i, m, te, f, r0), a = (int32_t)(i * 64u / BV_N);
        px[i] = cx * 16 + bv_cos(a) * r / 1024;
        py[i] = cy * 16 + bv_sin(a) * r / 1024;
        if (py[i] < ymin) ymin = py[i];
        if (py[i] > ymax) ymax = py[i];
    }
    for (y = ymin / 16; y <= ymax / 16; y++) {
        int32_t xs[8], n = 0, yy = y * 16 + 8, j, k;
        for (i = 0; i < BV_N && n < 8; i++) {
            uint32_t q = (i + 1u) % BV_N;
            int32_t y0 = py[i], y1 = py[q];
            if ((y0 <= yy) != (y1 <= yy))
                xs[n++] = px[i] + (px[q] - px[i]) * (yy - y0) / (y1 - y0);
        }
        for (j = 1; j < n; j++)
            for (k = j; k > 0 && xs[k - 1] > xs[k]; k--) { int32_t x = xs[k]; xs[k] = xs[k - 1]; xs[k - 1] = x; }
        for (j = 0; j + 1 < n; j += 2)
            cv_rect((xs[j] + 8) / 16, y, (xs[j + 1] + 8) / 16 - (xs[j] + 8) / 16, 1, c);
    }
}

/* the chord's tension 0..100: its role, then its colour */
static int32_t bv_tension(uint32_t role, uint32_t m)
{
    static const int8_t BASE[4] = {8, 40, 72, 55};
    int32_t te = BASE[role & 3u];
    uint32_t mi = (m >> 3) & 1u, ma = (m >> 4) & 1u;
    if (mi && (m >> 6) & 1u && !((m >> 7) & 1u)) te += 18;   /* diminished */
    if (ma && (m >> 10) & 1u) te += 14;                       /* dominant 7 */
    if (!mi && !ma) te += 10;                                 /* suspended, open */
    if ((m >> 11) & 1u) te -= 6;                              /* maj7: soft */
    if ((m >> 2) & 1u) te += 4;
    return te < 0 ? 0 : te > 100 ? 100 : te;
}

/* the Ü at rest (the logo, BV_LOGO px, white on the panel), dissolving into mist as p goes 0..16: each pixel goes
 * when its noise falls under p, the rest thins and drifts up */
static void bv_logo(uint32_t f, uint32_t p, uint16_t bg)
{
    int32_t x, y, x0 = BV_CX - BV_LOGO / 2, y0 = BV_CY - BV_LOGO / 2 + bv_sin((int32_t)(f / 3u)) * 2 / 1024 -
                                                 (int32_t)p * 3 / 4;
    uint32_t rw = (BOOT_LOGO_W + 1u) / 2u;
    if (p >= 16u) return;
    for (y = 0; y < BV_LOGO; y++)
        for (x = 0; x < BV_LOGO; x++) {
            uint32_t mx = (uint32_t)x * BOOT_LOGO_W / BV_LOGO, my = (uint32_t)y * BOOT_LOGO_H / BV_LOGO;
            uint32_t b = boot_logo[my * rw + mx / 2u], a = mx & 1u ? b & 15u : b >> 4;
            uint32_t n = ((uint32_t)x * 73u ^ (uint32_t)y * 151u ^ (uint32_t)(x * y) * 7u) & 15u;   /* the mist's grain */
            if (a < 4u || n < p) continue;
            cv_pset(x0 + x, y0 + y, ux_mix(bg, T_TEXT, (int32_t)(a * 100u / 15u) * (int32_t)(16u - p) / 16));
        }
}

static void graph_bruma(const track_t *t)
{
    uint32_t k = trk_index(t), count, f = ui.frame, m, i, role, next, prole, sounding = 0, p;
    int32_t root, d, pd = -1, te, r0, spin, x, y, ox, oy, j;
    uint16_t c, bg = T_SURF;
    if (chord_last[k].n) {
        root = chord_last[k].root;
        m = chord_last[k].mask;
    } else {                                                  /* nothing played yet: the tonic, at rest */
        uint8_t nn[CHORD_MAX];
        uint16_t mk;
        chord_make(t, (uint32_t)clamp(60 + t->p[P_ROOT], 0, 127), nn, &root, &mk);
        m = mk;
    }
    for (i = 0; i < NVOICE; i++)                              /* something sounding on the track: the creature */
        sounding |= t->v[i].active && t->v[i].gate;
    if (!cv_top) {                                            /* (once a frame: the first band) */
        if (sounding && bv_morph < 16u) bv_morph = (uint8_t)(bv_morph + 4u > 16u ? 16u : bv_morph + 4u);
        if (!sounding && bv_morph) bv_morph = (uint8_t)(bv_morph < 2u ? 0u : bv_morph - 2u);
    }
    p = bv_morph;
    d = bv_degree(t, (uint32_t)root, &count);
    role = bv_role(d, count);
    c = bv_col(role);
    te = bv_tension(role, m);
    next = bv_next(d, count);
    if (chord_prev[k].mask)
        pd = bv_degree(t, chord_prev[k].root, &i);
    spin = (int32_t)(f / 24u) * te / 100;                     /* the orbit turns faster when tense */
    /* the threads: to the chords it leads to, sparks running out along them */
    for (i = 0; i < count && i < 12u; i++) {
        uint32_t ir = bv_role((int32_t)i, count), strong = count == 7u && d >= 0 && i == BV_FIRST[d];
        uint16_t tc = bv_col(ir);
        if (!((next >> i) & 1u) || (int32_t)i == d || p < 6u) continue;   /* (at rest: no threads) */
        bv_orbit(i, count, spin, &x, &y);
        cv_line_t(BV_CX, BV_CY, x, y, ux_mix(bg, tc, strong ? 70 : 40), strong ? 2 : 1);
        for (j = 0; j < 2; j++) {                            /* two sparks, faster when tense */
            int32_t p = (int32_t)((f * (uint32_t)(2 + te / 25) + (uint32_t)j * 128u + i * 37u) % 256u);
            cv_disc(BV_CX + (x - BV_CX) * p / 256, BV_CY + (y - BV_CY) * p / 256, strong ? 5 : 4, tc, 0);
        }
    }
    if (pd >= 0 && pd != d && p >= 6u) {                      /* the trail from the chord before */
        bv_orbit((uint32_t)pd, count, spin, &ox, &oy);
        for (j = 0; j < 8; j++)                               /* dotted, fading towards the creature */
            cv_disc(ox + (BV_CX - ox) * j / 8, oy + (BV_CY - oy) * j / 8, 3, ux_mix(bg, T_TEXT, 40 - j * 4), 0);
    }
    /* the orbit: the scale's chords */
    for (i = 0; i < count && i < 12u; i++) {
        uint32_t ir = bv_role((int32_t)i, count), lead = (next >> i) & 1u;
        uint16_t oc = bv_col(ir);
        int32_t bob = bv_sin((int32_t)(f / 2u + i * 9u)) * 2 / 1024;
        bv_orbit(i, count, spin, &x, &y);
        y += bob;
        if ((int32_t)i == d && p >= 6u) { cv_ring(x, y, 13, oc); cv_ring(x, y, 11, oc); continue; }
        if (p < 6u) { cv_disc(x, y, 6, ux_mix(bg, oc, 35), 0); continue; }   /* at rest: the scale, quiet */
        cv_disc(x, y, lead ? 11 : 8, lead ? oc : ux_mix(bg, oc, 45), 0);
        if ((int32_t)i == pd) cv_ring(x, y, 15, ux_mix(bg, T_TEXT, 60));
    }
    /* the creature: halo, body, core; breathing with the tension */
    prole = (uint32_t)(te > 60 ? 3 : te > 25 ? 2 : 1);
    r0 = (26 + te / 12) * 16 * (1024 + bv_sin((int32_t)(f * prole / 2u)) * (int32_t)prole * 18 / 1024) / 1024;
    bv_logo(f, p, bg);                                        /* the Ü, dissolving as the creature comes */
    if (!p) return;
    r0 = r0 * (int32_t)p / 16;                                /* the creature grows out of the mist */
    if ((m >> 2) & 1u && p == 16u) cv_ring(BV_CX, BV_CY, r0 * 2 / 16 + 18, ux_mix(bg, c, 55));   /* a 9: its halo */
    bv_blob(BV_CX, BV_CY, r0 + 6 * 16, m, te, f, ux_mix(bg, c, 22));
    bv_blob(BV_CX, BV_CY, r0, m, te, f, ux_mix(bg, c, 62));
    bv_blob(BV_CX, BV_CY, r0 * 55 / 100, m, te, f + 7u, c);
    if (((m >> 10) & 1u || (m >> 11) & 1u) && p == 16u) {     /* a seventh: a nucleus circling inside */
        int32_t a = (int32_t)(f * (uint32_t)(1 + te / 30) / 2u);
        cv_disc(BV_CX + bv_cos(a) * r0 / 16 * 5 / 10 / 1024, BV_CY + bv_sin(a) * r0 / 16 * 4 / 10 / 1024, 9,
                (m >> 11) & 1u ? T_TEXT : ux_mix(c, T_TEXT, 50), 0);
    }
}
