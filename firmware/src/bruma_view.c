/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* Chords as colours, icons, numerals and where they lead: what SCL > LIST (ui_guide.c) and the molecule (mol.c) share.
 * The creature that was drawn from them is gone: mol_chord. */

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
