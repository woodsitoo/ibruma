/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's chord view (SCL > CHORD with CHRD KEYS or SCALE; included by ui_graph.c, drawn by graph_chord): no words,
 * a living picture of the chord and where it wants to go.
 *
 *   the creature  the chord last played, a mist organism in the panel's middle. Its SHAPE is the chord's quality:
 *                 major round and full, minor heavier below (drooping), diminished spiked, augmented stretched,
 *                 sus pinched into two nuclei, a power chord squared. Its COLOUR is the emotion its kind carries
 *                 (bv_emotion: major yellow, minor grey blue, ...). Its role in the scale (rest I iii vi, motion
 *                 ii IV, tension V vii) sets, with its kind, its tension. Its MOTION is the tension: still at rest, breathing in motion, trembling
 *                 when tense. Extensions: a seventh a nucleus circling inside, a 9 a halo ring, a 6 ripples.
 *   the orbit     the scale's chords as small beings on an ellipse round it (one per degree, I at the top, each in
 *                 its triad's colour); the creature's own degree is a ring.
 *   the arp       its sounding note a white spark on the creature's rim, at the note's place in the octave (the
 *                 root at the top, clockwise), so it hops round the chord as the arp or a pattern plays.
 *   the next      a strip at the bottom: the chords it leads to (the strongest first, three at most), each with an
 *                 icon of the emotion it would bring (bv_icon: a sun joy, a drop melancholy, a bolt tension, a
 *                 crescent mystery, an arrow a pull onward, a heart tenderness, a ring open, a square power) and its
 *                 name in its colour.
 *   the map       the last eight chords along the bottom edge in their colours, oldest left and faintest: the
 *                 emotional arc of the progression.
 *   the words     while a chord sounds: its name at the top left, its degree as a numeral at the top right.
 *   the threads   from the creature to the chords it leads to (I -> IV V vi, ii -> V vii, iii -> vi IV, IV -> V I ii,
 *                 V -> I vi, vi -> ii IV, vii -> I iii), sparks running along them, the strongest the thickest;
 *                 a faint trail from the chord before (chord_prev).
 * At rest (nothing sounding on the track) the middle is the Bruma logo, the Ü, breathing; a chord melts it into the
 * creature (both as soft fields, mixed: bv_morph_draw; bv_morph 0..16, eased), and back when the chord ends.
 * Redrawn every other frame (graph_sig); integer maths only, a 64-step sine table. */
#include "boot_logo.h"

#define BV_CX 120
#define BV_CY 56
#define BV_RX 94                                 /* the orbit */
#define BV_RY 32
#define BV_N 40                                  /* the creature's outline: points */
static uint8_t bv_morph;                         /* 0: the Ü, 16: the chord's creature */
enum { BV_REST, BV_MOVE, BV_TENSE, BV_OUT };

static const int16_t BV_SIN[64] = {                /* sin(2 pi i / 64) x 1024 */
    0, 100, 200, 297, 392, 483, 569, 650, 724, 792, 851, 903, 946, 980, 1004, 1019,
    1024, 1019, 1004, 980, 946, 903, 851, 792, 724, 650, 569, 483, 392, 297, 200, 100,
    0, -100, -200, -297, -392, -483, -569, -650, -724, -792, -851, -903, -946, -980, -1004, -1019,
    -1024, -1019, -1004, -980, -946, -903, -851, -792, -724, -650, -569, -483, -392, -297, -200, -100};
static int32_t bv_sin(int32_t a) { return BV_SIN[a & 63]; }
static int32_t bv_cos(int32_t a) { return BV_SIN[(a + 16) & 63]; }
static int32_t bv_s(int32_t a)                             /* a in 1/256 turns, interpolated */
{
    int32_t i = (a >> 2) & 63, fr = a & 3;
    return (BV_SIN[i] * (4 - fr) + BV_SIN[(i + 1) & 63] * fr) / 4;
}
static int32_t bv_c(int32_t a) { return bv_s(a + 64); }
static const uint8_t BV_ATAN[33] = {0, 1, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
                                    25, 25, 26, 27, 28, 29, 29, 30, 31, 31, 32};
static int32_t bv_atan(int32_t dx, int32_t dy)              /* the angle of (dx, dy), 1/256 turns, y down */
{
    int32_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, a;
    if (!ax && !ay) return 0;
    a = ax >= ay ? BV_ATAN[ay * 32 / ax] : 64 - BV_ATAN[ax * 32 / ay];
    if (dx < 0) a = 128 - a;
    if (dy < 0) a = 256 - a;
    return a & 255;
}

/* the chords degree d (of a 7-note scale) leads to: bit i = degree i; the first named is the strongest */
#define BV_NEXT CK_NEXT                          /* (chord_keys.c: shared with the keys' lights) */
#define BV_FIRST CK_FIRST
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
/* a chord's colour from the emotion its kind carries (bit i of m: i semitones above the root). Two studies:
 * Palmer, Schloss, Xu & Prado-Leon (PNAS 2013): major, faster music goes with lighter, more saturated, yellower
 * colours, minor, slower music with darker, greyer, bluer ones; Lahdelma & Eerola (Psychology of Music 2016),
 * single chords: major the happiest and least tense, minor the most melancholy and nostalgic, diminished the
 * lowest valence and very tense, augmented the most tense, dominant 7 tense yet the second happiest, major 7 and
 * minor 7 the most tender and nostalgic. So: major yellow, minor a grey blue, diminished a dark red, augmented
 * violet, dominant 7 orange, major 7 a warm peach, minor 7 lavender, minor-major 7 indigo; sus (no data) a pale
 * cyan, open; a power chord light grey. */
static uint16_t bv_rgb(uint32_t r, uint32_t g, uint32_t b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
static uint16_t bv_emotion(uint32_t m)
{
    uint32_t mi = (m >> 3) & 1u, ma = (m >> 4) & 1u, b5 = (m >> 6) & 1u, p5 = (m >> 7) & 1u, s5 = (m >> 8) & 1u;
    uint32_t m7 = (m >> 10) & 1u, M7 = (m >> 11) & 1u;
    if (mi && b5 && !p5) return (m >> 9) & 1u ? bv_rgb(150, 30, 70) : bv_rgb(176, 48, 96);   /* dim7, dim */
    if (ma && s5 && !p5) return bv_rgb(150, 76, 206);                                     /* augmented */
    if (ma) return m7 ? bv_rgb(255, 128, 40) : M7 ? bv_rgb(255, 168, 150) : bv_rgb(255, 208, 64);
    if (mi) return m7 ? bv_rgb(172, 152, 236) : M7 ? bv_rgb(104, 100, 214) : bv_rgb(88, 126, 200);
    if ((m >> 5) & 1u || (m >> 2) & 1u) return bv_rgb(150, 226, 226);                     /* sus: open */
    return bv_rgb(200, 200, 200);                                                         /* power */
}
/* the scale's own triad on degree i (its mask), for the orbit's colours */
static uint32_t bv_deg_mask(const track_t *t, uint32_t i)
{
    uint32_t mask = scale_mask(t), pc, n = 0, j, m = 0;
    int32_t q, iv[CHORD_MAX + 1u];
    for (pc = 0; pc < 12u; pc++) if (((mask >> pc) & 1u) && n++ == i) break;
    q = 60 + t->p[P_ROOT] + (int32_t)pc;
    n = chord_dia_tones(t, CH_DIA3, &q, iv);
    for (j = 0; j < n; j++) m |= 1u << ((uint32_t)iv[j] % 12u);
    return m;
}
/* the chord's degree as a numeral: upper case major, lower case minor, \xB0 diminished, + augmented, 7 */
static void bv_roman(char *b, int32_t d, uint32_t m, uint32_t pc)
{
    static const char *const R[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
    static const char *const C[12] = {"I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII"};
    uint32_t mi = (m >> 3) & 1u, i = 0, dim = mi && (m >> 6) & 1u && !((m >> 7) & 1u);
    b[0] = 0;
    if (d > 6) return;
    str_cpy(b, d < 0 ? C[pc % 12u] : R[d], 8);           /* outside the scale (SCALE+ borrows): by its pitch */
    if (mi) for (i = 0; b[i]; i++) if (b[i] == 'I' || b[i] == 'V') b[i] = (char)(b[i] + 32);
    if (dim) str_cpy(b + str_len(b), "\xB0", 2);
    else if ((m >> 4) & 1u && (m >> 8) & 1u && !((m >> 7) & 1u)) str_cpy(b + str_len(b), "+", 2);
    if ((m >> 10) & 1u || (m >> 11) & 1u) str_cpy(b + str_len(b), "7", 2);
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

/* the creature's radius (px x 16) at angle a (1/256 turns from the right, y down), for chord mask m, tension te
 * (0..100), time f */
static int32_t bv_radius(int32_t a, uint32_t m, int32_t te, uint32_t f, int32_t r0)
{
    int32_t k = 0, ft = (int32_t)f;
    uint32_t mi = (m >> 3) & 1u, ma = (m >> 4) & 1u, b5 = (m >> 6) & 1u, p5 = (m >> 7) & 1u, s5 = (m >> 8) & 1u;
    if (mi && b5 && !p5) {                                    /* diminished: spikes */
        int32_t c = bv_c(a * 7), sp = c > 0 ? c * c / 1024 * c / 1024 : 0;
        k += sp * 300 / 1024;
    } else if (ma && s5 && !p5) k += bv_c(2 * a) * 220 / 1024;      /* augmented: stretched */
    else if (!mi && !ma && ((m >> 5) & 1u || (m >> 2) & 1u))        /* sus: two nuclei */
        k += bv_c(2 * a) * 260 / 1024 - 80;
    else if (!mi && !ma) k += bv_c(4 * a) * 120 / 1024;      /* power: squared */
    else if (mi) k += bv_s(a) * 190 / 1024;                   /* minor: heavier below */
    k += bv_s(3 * a + ft * 4 / 3) * 50 / 1024;                /* the slow lobes everything has */
    if ((m >> 9) & 1u) k += bv_s(5 * a - ft * 4) * 60 / 1024;   /* a 6: ripples */
    k += bv_s(11 * a + ft * 20) * te * 120 / 100 / 1024;      /* tension: trembling */
    return r0 * (1024 + k) / 1024;
}

/* the creature (centre cx, cy; base radius r0 px x 16) filled in colour c: scanlines through its outline */
static void bv_blob(int32_t cx, int32_t cy, int32_t r0, uint32_t m, int32_t te, uint32_t f, uint16_t c)
{
    int32_t px[BV_N], py[BV_N], y, ymin = 1 << 30, ymax = -(1 << 30);
    uint32_t i;
    for (i = 0; i < BV_N; i++) {
        int32_t a = (int32_t)(i * 256u / BV_N), r = bv_radius(a, m, te, f, r0);
        px[i] = cx * 16 + bv_c(a) * r / 1024;
        py[i] = cy * 16 + bv_s(a) * r / 1024;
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

/* the Ü melting into the creature: both as soft fields (the Ü: the boot logo, four samples a pixel; the
 * creature: 1.5 - distance / its radius there), mixed by the morph (smoothstep of p, 0..16), drawn in three levels
 * (halo, body, core) whose colours go from the Ü's white to the chord's colour c. p 0: the Ü alone */
#define BV_FIELD 68                              /* the Ü in the view: px */
/* the boot logo (boot_logo.h, BOOT_LOGO_W px) at (x, y) of a 2 BV_FIELD px grid: 0..15 */
static uint32_t bv_logo_at(int32_t x, int32_t y)
{
    uint32_t mx = (uint32_t)x * BOOT_LOGO_W / (2u * BV_FIELD), my = (uint32_t)y * BOOT_LOGO_H / (2u * BV_FIELD);
    uint8_t b;
    if (mx >= BOOT_LOGO_W || my >= BOOT_LOGO_H) return 0;
    b = boot_logo[my * ((BOOT_LOGO_W + 1u) / 2u) + mx / 2u];
    return mx & 1u ? b & 15u : b >> 4;
}
static const uint16_t BV_SQRT[145] = {0, 32, 45, 55, 64, 72, 78, 85, 91, 96, 101, 106, 111, 115, 120, 124, 128, 132, 136, 139, 143, 147, 150, 153, 157, 160, 163, 166, 169, 172, 175, 178, 181, 184, 187, 189, 192, 195, 197, 200, 202, 205, 207, 210, 212, 215, 217, 219, 222, 224, 226, 229, 231, 233, 235, 237, 239, 242, 244, 246, 248, 250, 252, 254, 256, 258, 260, 262, 264, 266, 268, 270, 272, 273, 275, 277, 279, 281, 283, 284, 286, 288, 290, 292, 293, 295, 297, 298, 300, 302, 304, 305, 307, 309, 310, 312, 314, 315, 317, 318, 320, 322, 323, 325, 326, 328, 329, 331, 333, 334, 336, 337, 339, 340, 342, 343, 345, 346, 348, 349, 351, 352, 353, 355, 356, 358, 359, 361, 362, 363, 365, 366, 368, 369, 370, 372, 373, 375, 376, 377, 379, 380, 381, 383, 384};   /* sqrt(t / 64) x 256 */
static void bv_morph_draw(int32_t r0, uint32_t m, int32_t te, uint32_t f, uint32_t p, uint16_t c, uint16_t bg)
{
    int32_t q = (int32_t)p * 16, e = q * q * (768 - 2 * q) / 65536;   /* 0..256, eased */
    int32_t x, y, lx0 = BV_CX - BV_FIELD / 2, ly0 = BV_CY - BV_FIELD / 2 + bv_sin((int32_t)(f / 3u)) * 2 / 1024;
    uint16_t cc = ux_mix(T_TEXT, c, e * 100 / 256), halo = ux_mix(bg, cc, 22 * e / 256);
    uint16_t body = ux_mix(bg, cc, 100 - 38 * e / 256), core = cc;
    int32_t ext = e ? 58 : BV_FIELD / 2 + 2, y0 = BV_CY - ext, y1 = BV_CY + ext;
    int32_t r2[64];                                       /* the creature's radius squared (px^2) in 64 directions */
    if (e)
        for (x = 0; x < 64; x++) {
            int32_t rr = bv_radius(x * 4, m, te, f, r0) / 16;
            r2[x] = rr > 1 ? rr * rr : 1;
        }
    if (y0 < (int32_t)cv_top) y0 = (int32_t)cv_top;           /* only this band's rows */
    if (y1 >= (int32_t)(cv_top + cv_rows)) y1 = (int32_t)(cv_top + cv_rows) - 1;
    if (y1 >= graph_h) y1 = graph_h - 1;
    for (y = y0; y <= y1; y++) {
        for (x = BV_CX - ext; x <= BV_CX + ext; x++) {
            int32_t L = 0, B = 0, F, lx = x - lx0, ly = y - ly0;
            if (lx >= 0 && ly >= 0 && lx < BV_FIELD && ly < BV_FIELD)   /* the logo, softened: four samples */
                L = (int32_t)(bv_logo_at(lx * 2, ly * 2) + bv_logo_at(lx * 2 + 1, ly * 2) + bv_logo_at(lx * 2, ly * 2 + 1) +
                              bv_logo_at(lx * 2 + 1, ly * 2 + 1)) * 256 / 60;
            if (e) {                                      /* B = 1.5 - distance / radius, from a table */
                int32_t dx = x - BV_CX, dy = y - BV_CY, t = (dx * dx + dy * dy) * 64 / r2[bv_atan(dx, dy) >> 2];
                B = t > 144 ? 0 : 384 - (int32_t)BV_SQRT[t];
                B = B < 0 ? 0 : B > 256 ? 256 : B;
            }
            F = (L * (256 - e) + B * e) / 256;
            if (F < 77) continue;
            cv_pset(x, y, F >= 205 ? core : F >= 128 ? body : F >= 112 ? ux_mix(halo, body, (F - 112) * 100 / 16) :
                          halo);
        }
    }
}

/* the emotion a chord kind carries, as bv_emotion reads it: an icon each (bv_icon) */
enum { BK_JOY, BK_SAD, BK_TENSE, BK_MYST, BK_PULL, BK_TENDER, BK_OPEN, BK_POWER };
static uint32_t bv_kind(uint32_t m)
{
    uint32_t mi = (m >> 3) & 1u, ma = (m >> 4) & 1u, b5 = (m >> 6) & 1u, p5 = (m >> 7) & 1u, s5 = (m >> 8) & 1u;
    if (mi && b5 && !p5) return BK_TENSE;                    /* diminished */
    if (ma && s5 && !p5) return BK_MYST;                     /* augmented */
    if ((m >> 11) & 1u || (mi && (m >> 10) & 1u)) return BK_TENDER;   /* major 7, minor 7: tender, nostalgic */
    if (ma && (m >> 10) & 1u) return BK_PULL;                /* dominant 7: tension that wants to resolve */
    if (ma) return BK_JOY;
    if (mi) return BK_SAD;
    if ((m >> 5) & 1u || (m >> 2) & 1u) return BK_OPEN;      /* sus */
    return BK_POWER;
}
/* the icon of kind k, about 12 px, centred on (x, y): a sun (joy), a drop (melancholy), a bolt (tension), a crescent
 * (mystery), an arrow (pulling on), a heart (tenderness), a ring (open), a square (power) */
static void bv_icon(uint32_t k, int32_t x, int32_t y, uint16_t c, uint16_t bg)
{
    int32_t i;
    switch (k) {
    case BK_JOY:
        cv_disc(x, y, 7, c, 0);
        for (i = 0; i < 8; i++)
            cv_line(x + bv_cos(i * 8) * 6 / 1024, y + bv_sin(i * 8) * 6 / 1024, x + bv_cos(i * 8) * 8 / 1024,
                    y + bv_sin(i * 8) * 8 / 1024, c);
        break;
    case BK_SAD:
        cv_disc(x, y + 2, 8, c, 0);
        for (i = 0; i < 5; i++) cv_rect(x - (4 - i) / 2, y - 5 + i, 4 - i < 1 ? 1 : (4 - i) + ((4 - i) & 1), 1, c);
        break;
    case BK_TENSE:
        cv_line_t(x + 3, y - 6, x - 2, y, c, 2);
        cv_line_t(x - 2, y, x + 2, y, c, 2);
        cv_line_t(x + 2, y, x - 3, y + 5, c, 2);
        break;
    case BK_MYST:
        cv_disc(x, y, 11, c, 0);
        cv_disc(x + 3, y - 2, 10, bg, 0);
        break;
    case BK_PULL:
        cv_line_t(x - 5, y - 1, x + 3, y - 1, c, 2);
        cv_line_t(x + 1, y - 5, x + 5, y - 1, c, 2);
        cv_line_t(x + 5, y - 1, x + 1, y + 3, c, 2);
        break;
    case BK_TENDER:
        cv_disc(x - 3, y - 2, 7, c, 0);
        cv_disc(x + 3, y - 2, 7, c, 0);
        for (i = 0; i < 6; i++) cv_rect(x - 6 + i, y + i - 1, 13 - 2 * i, 1, c);
        break;
    case BK_OPEN:
        cv_ring(x, y, 11, c);
        cv_ring(x, y, 10, c);
        break;
    default:
        cv_rect(x - 4, y - 4, 9, 9, c);
        break;
    }
}
/* the chords to go to next from degree d (the strongest first, at most 3): their roots and kinds */
static uint32_t bv_suggest(const track_t *t, int32_t d, uint32_t count, uint32_t *deg)
{
    uint32_t next = bv_next(d < 0 ? 0 : d, count), n = 0, i;
    if (count == 7u && ((next >> BV_FIRST[d < 0 ? 0 : d]) & 1u)) deg[n++] = BV_FIRST[d < 0 ? 0 : d];
    for (i = 0; i < count && n < 3u; i++)
        if (((next >> i) & 1u) && (n == 0u || deg[0] != i) && (int32_t)i != d) deg[n++] = i;
    return n;
}
/* the strip under the view: an arrow, then the next chords, each its emotion's icon and its name in its colour */
static void bv_next_strip(const track_t *t, int32_t d, uint32_t count, uint16_t bg)
{
    uint32_t deg[3], n = bv_suggest(t, d, count, deg), i, mask = scale_mask(t), pc, j, cnt;
    int32_t y = graph_h - 13, x = 30;
    cv_line_t(8, y, 16, y, ux_mix(bg, T_TEXT, 45), 1);       /* "next": a small arrow */
    cv_line(13, y - 3, 16, y, ux_mix(bg, T_TEXT, 45));
    cv_line(13, y + 3, 16, y, ux_mix(bg, T_TEXT, 45));
    for (i = 0; i < n; i++, x += 70) {
        uint32_t m = bv_deg_mask(t, deg[i]);
        uint16_t c = bv_emotion(m);
        char nm[12];
        for (pc = 0, cnt = 0; pc < 12u; pc++) if (((mask >> pc) & 1u) && cnt++ == deg[i]) break;
        j = (uint32_t)(60 + t->p[P_ROOT]) + pc;
        chord_name(nm, j, m);
        bv_icon(bv_kind(m), x, y, c, bg);
        cv_free_text(x + 10, ty_y(y, TY_LB), TY_LB, nm, i ? ux_mix(bg, c, 75) : c, bg, 54);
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
    for (i = 0; i < 4u; i++) sounding |= live_held[k][i] != 0u;   /* (a MIDI track has no voices: its notes held) */
    sounding |= t->nheld != 0u || t->arp_note != 0u;          /* the arp's chord, latched too */
    if (!cv_top) {                                            /* (once a frame: the first band) */
        if (sounding && bv_morph < 16u) bv_morph = (uint8_t)(bv_morph + 2u > 16u ? 16u : bv_morph + 2u);
        if (!sounding && bv_morph) bv_morph = (uint8_t)(bv_morph - 1u);
    }
    p = bv_morph;
    d = bv_degree(t, (uint32_t)root, &count);
    role = bv_role(d, count);
    c = bv_emotion(m);
    te = bv_tension(role, m);
    next = bv_next(d, count);
    if (chord_prev[k].mask)
        pd = bv_degree(t, chord_prev[k].root, &i);
    spin = (int32_t)(f / 24u) * te / 100;                     /* the orbit turns faster when tense */
    /* the threads: to the chords it leads to, sparks running out along them */
    for (i = 0; i < count && i < 12u; i++) {
        uint32_t strong = count == 7u && d >= 0 && i == BV_FIRST[d];
        uint16_t tc = bv_emotion(bv_deg_mask(t, i));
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
        uint32_t lead = (next >> i) & 1u;
        uint16_t oc = bv_emotion(bv_deg_mask(t, i));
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
    r0 = (22 + te / 14) * 16 * (1024 + bv_sin((int32_t)(f * prole / 2u)) * (int32_t)prole * 18 / 1024) / 1024;
    if (p >= 8u) {                                            /* the chord's name and its degree, while it sounds */
        char nm[12], rn[8];
        chord_name(nm, (uint32_t)root, m);
        bv_roman(rn, d, m, (uint32_t)(root + 1200 - t->p[P_ROOT]) % 12u);
        bv_icon(bv_kind(m), cv_text_on(12, ty_y(14, TY_TX), TY_TX, nm, T_TEXT, bg) + 10, 14, c, bg);
        if (rn[0]) cv_text_r(228, ty_y(14, TY_LB), TY_LB, rn, ux_mix(bg, T_TEXT, 62), bg);
    }
    bv_next_strip(t, d, count, bg);                           /* where to go next, and what each would feel like */
    for (i = 0; i < CHORD_HIST; i++)                          /* the emotional map: the last chords, oldest left */
        if (chord_hist[k][i])
            cv_rect(4 + (int32_t)i * 29, graph_h - 3, 27, 3, ux_mix(bg, bv_emotion(chord_hist[k][i]),
                                                                    30 + 70 * (int32_t)i / (int32_t)(CHORD_HIST - 1u)));
    if (p < 16u) {                                            /* the Ü, or the Ü melting into the creature */
        bv_morph_draw(r0, m, te, f, p, c, bg);
        return;
    }
    if ((m >> 2) & 1u && p == 16u) cv_ring(BV_CX, BV_CY, r0 * 2 / 16 + 18, ux_mix(bg, c, 55));   /* a 9: its halo */
    bv_blob(BV_CX, BV_CY, r0 * 120 / 100, m, te, f, ux_mix(bg, c, 22));
    bv_blob(BV_CX, BV_CY, r0, m, te, f, ux_mix(bg, c, 62));
    bv_blob(BV_CX, BV_CY, r0 * 70 / 100, m, te, f, c);
    if (t->arp_note && t->p[P_AMODE]) {                       /* the arp's note: a spark on the rim, at its pitch */
        int32_t a = (int32_t)((t->arp_note + 1200u - (uint32_t)root) % 12u) * 256 / 12 - 64;
        int32_t rr = bv_radius(a, m, te, f, r0) * 118 / 100;
        cv_disc(BV_CX + bv_c(a) * rr / 16 / 1024, BV_CY + bv_s(a) * rr / 16 / 1024, 11, T_TEXT, 0);
    }
    if (((m >> 10) & 1u || (m >> 11) & 1u) && p == 16u) {     /* a seventh: a nucleus circling inside */
        int32_t a = (int32_t)(f * (uint32_t)(1 + te / 30) / 2u);
        cv_disc(BV_CX + bv_cos(a) * r0 / 16 * 5 / 10 / 1024, BV_CY + bv_sin(a) * r0 / 16 * 4 / 10 / 1024, 9,
                (m >> 11) & 1u ? T_TEXT : ux_mix(c, T_TEXT, 50), 0);
    }
}
