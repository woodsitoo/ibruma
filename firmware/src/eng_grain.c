/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* GRAIN (BRÜMA): a granular engine over sounds it grows itself, in the botánica (petalcore) spirit: organic and
 * electronic, bright, optimistic, a little nostalgic. Felucca's GRAIN (retired by Melodee with the SAMPLE sets it
 * read) gave the grain core: the Hann window, the grain pool shared by a part's voices, POS SIZE DENS PTCH SPRD
 * RAND TONE as it had them. What is new: no samples in flash. SRC picks a recipe and the part synthesizes its 1.2 s
 * source into its own RAM (engines.c eng_state, from the pool: 8 bit mu-law, ~27 KB a part, so three fit at once), GB_CHUNK samples per block in the
 * block hook (the first grains can start as soon as the start of the source is there: a sound is whole in ~0.4 s).
 *
 * The sources (22050 Hz, mono, 16 bit), all synthesized here, none recorded:
 *   PETAL  a soft bright piano note (C5): eight slightly stretched partials, each its own decay, a felt hammer
 *   AHH    an airy "ah" (C4): harmonics shaped by three vowel formants, slow vibrato, breath
 *   BIRDS  chirps and trills over a faint forest air (unpitched: C5 its own speed)
 *   DROPS  water drops, each a ping that rises as it rings, over a trickle
 *   GLASS  a struck glass (C6): a free bar's inharmonic partials, struck twice
 *   WIND   noise through a band-pass that wanders, in gusts
 *   SEEDS  a kalimba's C over three octaves, a tine every 0.15 s: sine tines with their bright overtone and a click
 *   HALO   a pad on C over four octaves (a key a note: no chord in it), each two detuned soft voices, swelling in
 * hertzzz's own, for close, sweet, slightly worn R&B and bedroom pop. A note on them starts with the attack as grown
 * (one long grain from the top), then goes on in grains round POS, so it sounds played and still holds:
 *   TINE   an electric piano (C4): a tine under a bar, warm, with its bark on the way in
 *   CHOP   a sung "eh-oh" (C4) that scoops up to its note: the pitched vocal chop
 *   TAPE   three detuned saws (C4) behind a dull tape, with its wow and a little hiss
 *   NYLON  a plucked nylon string (C4)
 *   BELL   a sweet two-operator bell (C5)
 *   SUB    a round bass (C2): a sine pressed into a soft saturation
 * A note plays its grains at its pitch against the source's (C: as recorded); the unpitched ones: a speed.
 *
 * Grains: GB_NG a part, shared by its voices (each holds GB_NG / sounding voices, at least 2), GB_POLY voices (a
 * four-note chord). A grain: position, length (SIZE, 10..390 ms), rate (note, PTCH, RAND's detune up to +-1
 * octave), direction (RAND: up to half reversed), a Hann window and a level 1 / sqrt(overlap). DENS 1..98 grains a
 * second per voice (SPRD jitters when); POS (+ the track's SHP modulation) the centre, SPRD the random spread round
 * it (0: a frozen point). TONE a one-pole low-pass (+ FLT modulation). Cost bound: a grain reads at most 2 source
 * samples per output sample, a part's grains together at most GB_LOAD_MAX. Per voice s[0] the countdown to its
 * next grain, s[1] the low-pass. */
#define GB_RATE 22050u
#define GB_LEN 26460u                      /* 1.2 s */
#define GB_CHUNK 48u                       /* source samples grown a block (all of it in ~0.4 s; light on the audio path) */
#define GB_POLY 8                          /* (a six-string strum, a five-note chord over what still rings) */
#define GB_NG 24
#define GB_STEP_MAX (2u << 16)
#define GB_LOAD_MAX (16u << 16)
#define GB_NSRC 14u
#define GB_KEYS 8u                         /* the sources from here on are struck: a note starts with their attack */
static const char *const GB_SRC_NAMES[GB_NSRC] = {"PETAL", "AHH", "BIRDS", "DROPS", "GLASS", "WIND", "SEEDS", "HALO",
                                                   "TINE", "CHOP", "TAPE", "NYLON", "BELL", "SUB"};
static const uint8_t GB_ROOT[GB_NSRC] = {72, 60, 72, 72, 84, 72, 72, 60, 60, 60, 60, 60, 72, 36};   /* the note that plays it as grown */

/* sin^2(pi i / 256), Q15: the grain window (Felucca's) */
static const int16_t GB_HANN[257] = {
    0, 5, 20, 44, 79, 123, 177, 241, 315, 398, 491, 593, 705, 827, 958, 1098,
    1247, 1406, 1573, 1749, 1935, 2128, 2331, 2542, 2761, 2989, 3224, 3468, 3719, 3978, 4244, 4518,
    4799, 5086, 5381, 5682, 5990, 6304, 6624, 6950, 7281, 7618, 7961, 8308, 8660, 9017, 9379, 9744,
    10114, 10487, 10864, 11244, 11628, 12014, 12403, 12794, 13187, 13583, 13980, 14378, 14778, 15178, 15580, 15981,
    16383, 16786, 17187, 17589, 17989, 18389, 18787, 19184, 19580, 19973, 20364, 20753, 21139, 21523, 21903, 22280,
    22653, 23023, 23388, 23750, 24107, 24459, 24806, 25149, 25486, 25817, 26143, 26463, 26777, 27085, 27386, 27681,
    27968, 28249, 28523, 28789, 29048, 29299, 29543, 29778, 30006, 30225, 30436, 30639, 30832, 31018, 31194, 31361,
    31520, 31669, 31809, 31940, 32062, 32174, 32276, 32369, 32452, 32526, 32590, 32644, 32688, 32723, 32747, 32762,
    32767, 32762, 32747, 32723, 32688, 32644, 32590, 32526, 32452, 32369, 32276, 32174, 32062, 31940, 31809, 31669,
    31520, 31361, 31194, 31018, 30832, 30639, 30436, 30225, 30006, 29778, 29543, 29299, 29048, 28789, 28523, 28249,
    27968, 27681, 27386, 27085, 26777, 26463, 26143, 25817, 25486, 25149, 24806, 24459, 24107, 23750, 23388, 23023,
    22653, 22280, 21903, 21523, 21139, 20753, 20364, 19973, 19580, 19184, 18787, 18389, 17989, 17589, 17187, 16786,
    16383, 15981, 15580, 15178, 14778, 14378, 13980, 13583, 13187, 12794, 12403, 12014, 11628, 11244, 10864, 10487,
    10114, 9744, 9379, 9017, 8660, 8308, 7961, 7618, 7281, 6950, 6624, 6304, 5990, 5682, 5381, 5086,
    4799, 4518, 4244, 3978, 3719, 3468, 3224, 2989, 2761, 2542, 2331, 2128, 1935, 1749, 1573, 1406,
    1247, 1098, 958, 827, 705, 593, 491, 398, 315, 241, 177, 123, 79, 44, 20, 5, 0,
};
static const int16_t GB_NORM[GB_NG + 1] = {32767, 32767, 23170, 18918, 16384, 14654, 13377, 12385, 11585, 10922, 10362,
                                           9880, 9459, 9088, 8757, 8460, 8192, 7948, 7723, 7517, 7327, 7151, 6986,
                                           6832, 6689};

typedef struct {
    uint32_t pos;                          /* forward: the next source sample; reverse: a's */
    int32_t frac;                          /* Q16 between a and b */
    uint32_t step, wph, winc, left;
    int32_t gain;
    uint8_t owner, rev, first;             /* first: a struck source's attack, level until its last quarter */
} gb_grain_t;

typedef struct {                           /* a recipe's running state while it grows */
    float env[8];
    uint32_t ph[10];
    float y1, y2, y3;
    int32_t rng;
} gb_gen_t;

typedef struct {
    uint8_t src[GB_LEN];                   /* mu-law (gb_ulaw, GB_DEC) */
    gb_grain_t g[GB_NG];
    gb_gen_t gen;
    uint32_t made;                         /* source samples grown */
    int32_t rng;
    uint8_t which;                         /* SRC + 1 grown (or growing), 0 = none */
} gb_part_t;
static gb_part_t *gb_part_of(const track_t *t);    /* engines.c eng_state */
static int16_t GB_DEC[256];                /* mu-law to 16 bit, made with the first source */
static void gb_dec_init(void)
{
    for (uint32_t c = 0; c < 256u; c++) {
        int32_t m = ((((int32_t)c & 15) << 3) + 132) << ((c >> 4) & 7u);
        GB_DEC[c] = (int16_t)(c & 128u ? 132 - m : m - 132);
    }
}
static uint8_t gb_ulaw(int32_t x)
{
    uint32_t s = x < 0 ? 128u : 0u, e = 7u;
    uint32_t m = (uint32_t)(x < 0 ? -x : x);
    m = (m > 32635u ? 32635u : m) + 132u;
    while (e && !(m >> (e + 7u))) e--;
    return (uint8_t)(s | e << 4 | ((m >> (e + 3u)) & 15u));
}

/* ---- the recipes */
#define GB_INC(hz) ((uint32_t)((float)(hz) * (4294967296.0f / (float)GB_RATE)))
static inline float gb_sin(uint32_t ph) { return (float)sine_i(ph) * (1.0f / 32768.0f); }
static inline float gb_noise(gb_gen_t *G) { return (float)(int32_t)noise32(&G->rng) * (1.0f / 2147483648.0f); }
static inline uint32_t gb_hash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x;
}
static inline float gb_unit(uint32_t k) { return (float)(gb_hash(k) >> 8) * (1.0f / 16777216.0f); }   /* 0..1 */
/* a raised-cosine window 0 -> 1 -> 0 over len samples, at i */
static inline float gb_bump(uint32_t i, uint32_t len) { return i >= len ? 0.0f : 0.5f - 0.5f * gb_sin((uint32_t)((uint64_t)i * 0xFFFFFFFFu / len) + 0x40000000u); }
static inline float gb_fade(uint32_t i, uint32_t in, uint32_t out)   /* the source's own edges */
{
    float a = i < in ? (float)i / (float)in : 1.0f;
    return i + out > GB_LEN ? a * (float)(GB_LEN - i) / (float)out : a;
}

/* PETAL: partial k (1..8) at k f0 sqrt(1 + B k^2) */
static const float GB_PETAL_F[8] = {523.25f, 1046.9f, 1571.3f, 2097.0f, 2624.6f, 3154.6f, 3687.6f, 4223.9f};
static const float GB_PETAL_A[8] = {0.55f, 0.30f, 0.16f, 0.10f, 0.06f, 0.035f, 0.02f, 0.012f};
static const float GB_PETAL_D[8] = {0.99996f, 0.99993f, 0.99989f, 0.99984f, 0.99978f, 0.99972f, 0.99965f, 0.99958f};
/* AHH: C4's harmonics 1..16, shaped by the formants of "ah" (730, 1090, 2440 Hz) */
static const float GB_AHH_A[16] = {0.20f, 0.24f, 0.36f, 0.30f, 0.12f, 0.05f, 0.03f, 0.02f,
                                   0.02f, 0.03f, 0.04f, 0.03f, 0.015f, 0.01f, 0.006f, 0.004f};
/* GLASS: a free bar's partials over C6, levels, decays */
static const float GB_GLASS_R[4] = {1.0f, 2.756f, 5.404f, 8.933f};
static const float GB_GLASS_A[4] = {0.42f, 0.22f, 0.11f, 0.05f};
static const float GB_GLASS_D[4] = {0.99997f, 0.99993f, 0.99985f, 0.99970f};
/* SEEDS: its tines, one every 0.15 s */
static const float GB_SEEDS_F[8] = {523.25f, 1046.5f, 523.25f, 2093.0f, 1046.5f, 523.25f, 1046.5f, 523.25f};
/* HALO: C, in octaves */
static const float GB_HALO_F[5] = {261.63f, 130.81f, 523.25f, 262.41f, 1046.5f};

/* TINE, NYLON: partials that ring down, level and decay a partial */
static const float GB_NYL_A[8] = {0.62f, 0.34f, 0.17f, 0.11f, 0.05f, 0.035f, 0.02f, 0.012f};
static const float GB_NYL_D[8] = {0.99994f, 0.99990f, 0.99984f, 0.99976f, 0.99966f, 0.99954f, 0.99940f, 0.99920f};
/* CHOP: the formants of "eh" and of "oh", their widths and levels */
static const float GB_CHOP_F[2][3] = {{560.0f, 1840.0f, 2550.0f}, {500.0f, 900.0f, 2450.0f}};
static const float GB_CHOP_W[3] = {110.0f, 150.0f, 240.0f}, GB_CHOP_L[3] = {1.0f, 0.55f, 0.22f};
static inline float gb_soft(float x) { return x > 1.5f ? 1.0f : x < -1.5f ? -1.0f : x - x * x * x * (4.0f / 27.0f); }
static const uint32_t GB_PERIOD[GB_NSRC - 8u] = {21576u, 21576u, 21576u, 21576u, 10788u, 86299u};   /* source samples, Q8 */
static float gb_struck(gb_gen_t *G, uint32_t src, uint32_t i, float t)
{
    float s = 0.0f, e;
    uint32_t k;
    switch (src) {
    case 8: {                                       /* TINE */
        G->env[0] *= 0.999955f; G->env[1] *= 0.99982f; G->env[2] *= 0.9988f;
        e = gb_sin(GB_INC(261.63f) * i) * (0.35f + 1.5f * G->env[1]);         /* the bar over the tine: 1:1 FM */
        s = G->env[0] * gb_sin(GB_INC(261.63f) * i + (uint32_t)(int32_t)(e * 683565275.0f));
        s += 0.10f * G->env[1] * gb_sin(GB_INC(523.9f) * i) + 0.10f * G->env[2] * gb_sin(GB_INC(3663.0f) * i);
        s = 0.80f * gb_soft(s * 1.15f) * (i < 30u ? (float)i / 30.0f : 1.0f);
        break;
    }
    case 9: {                                       /* CHOP */
        float f0 = 261.63f * (t < 0.09f ? 0.84f + 0.16f * t / 0.09f : 1.0f + 0.006f * (t > 0.35f ? 1.0f : 0.0f) * gb_sin(GB_INC(5.6f) * i));
        float v = t < 0.16f ? 0.0f : t > 0.42f ? 1.0f : (t - 0.16f) / 0.26f;
        if (i % 64u == 0u)
            for (k = 0; k < 8u; k++) {              /* harmonics 1..8 under the moving formants */
                float f = f0 * (float)(k + 1u), a = 0.0f;
                for (uint32_t m = 0; m < 3u; m++) {
                    float d = (f - (GB_CHOP_F[0][m] + (GB_CHOP_F[1][m] - GB_CHOP_F[0][m]) * v)) / GB_CHOP_W[m];
                    a += GB_CHOP_L[m] / (1.0f + d * d * 0.35f);
                }
                G->env[k] = a * (k ? 0.50f : 0.62f);
            }
        G->ph[0] += (uint32_t)(f0 * (4294967296.0f / (float)GB_RATE));
        for (k = 0; k < 8u; k++) s += G->env[k] * gb_sin(G->ph[0] * (k + 1u));
        G->y1 += 0.45f * (gb_noise(G) - G->y1);
        s = 0.62f * gb_soft(s) + (G->y1) * 0.018f + (i < 500u ? G->y1 * 0.12f * (1.0f - (float)i / 500.0f) : 0.0f);
        s *= gb_fade(i, 260u, 2600u);
        break;
    }
    case 10: {                                      /* TAPE */
        float w = 1.0f + 0.0035f * gb_sin(GB_INC(0.9f) * i) + 0.0009f * gb_sin(GB_INC(6.3f) * i);
        static const float d[3] = {0.9945f, 1.0f, 1.0062f};
        for (k = 0; k < 3u; k++) {
            G->ph[k] += (uint32_t)(261.63f * d[k] * w * (4294967296.0f / (float)GB_RATE));
            s += (float)(int32_t)G->ph[k] * (1.0f / 2147483648.0f) * 0.42f;
        }
        s += 0.012f * gb_noise(G);
        e = 0.13f + 0.20f * (t < 0.5f ? 1.0f - t * 2.0f : 0.0f);
        G->y1 += e * (s - G->y1); G->y2 += e * (G->y1 - G->y2);
        s = 0.95f * gb_soft(G->y2 * 1.5f) * gb_fade(i, 330u, 2600u);
        break;
    }
    case 11:                                        /* NYLON */
        for (k = 0; k < 8u; k++) {
            G->env[k] *= GB_NYL_D[k];
            s += G->env[k] * gb_sin(GB_INC(261.63f) * (i * (k + 1u)));
        }
        G->y1 += 0.3f * (gb_noise(G) - G->y1);      /* the finger */
        if (i < 260u) s += G->y1 * 0.5f * (1.0f - (float)i / 260.0f);
        s = 0.78f * gb_soft(s) * (i < 24u ? (float)i / 24.0f : 1.0f);
        break;
    case 12:                                        /* BELL */
        G->env[0] *= 0.99992f; G->env[1] *= 0.99975f;
        e = G->env[1] * gb_sin(GB_INC(523.25f * 3.0f) * i);
        s = 0.62f * G->env[0] * gb_sin(GB_INC(523.25f) * i + (uint32_t)(int32_t)(e * 600000000.0f));
        s += 0.14f * G->env[1] * gb_sin(GB_INC(523.25f * 4.02f) * i);
        s *= i < 20u ? (float)i / 20.0f : 1.0f;
        break;
    default:                                        /* SUB */
        G->env[0] *= 0.99986f;
        s = gb_sin(GB_INC(65.41f) * i) * (1.0f + 0.9f * G->env[0]) + 0.12f * gb_sin(GB_INC(130.81f) * i);
        s = 0.85f * gb_soft(s * 1.1f) * gb_fade(i, 90u, 1200u);
        break;
    }
    return s;
}

static void gb_grow(gb_part_t *P, uint32_t src, uint32_t n)
{
    gb_gen_t *G = &P->gen;
    uint32_t i, k, end = P->made + n > GB_LEN ? GB_LEN : P->made + n;
    if (P->made == 0u) {
        memset(G, 0, sizeof *G);
        G->rng = 0x1234567 + (int32_t)src * 7919;
        if (src == 0u) for (k = 0; k < 8u; k++) G->env[k] = GB_PETAL_A[k];
        if (src == 4u) for (k = 0; k < 4u; k++) G->env[k] = GB_GLASS_A[k];
        if (src == 11u) for (k = 0; k < 8u; k++) G->env[k] = GB_NYL_A[k];
        if (src == 8u || src >= 12u) for (k = 0; k < 3u; k++) G->env[k] = 1.0f;
        if (!GB_DEC[0]) gb_dec_init();
    }
    for (i = P->made; i < end; i++) {
        float s = 0.0f, t = (float)i * (1.0f / (float)GB_RATE);
        if (src >= GB_KEYS) s = gb_struck(G, src, i, t);
        else switch (src) {
        case 0:                                         /* PETAL */
            for (k = 0; k < 8u; k++) {
                s += G->env[k] * gb_sin(GB_INC(GB_PETAL_F[k]) * i);
                G->env[k] *= GB_PETAL_D[k];
            }
            if (i < 200u) {                             /* the felt hammer */
                G->y1 += 0.25f * (gb_noise(G) - G->y1);
                s += G->y1 * 0.35f * (1.0f - (float)i / 200.0f);
            }
            s *= i < 60u ? (float)i / 60.0f : 1.0f;
            break;
        case 1: {                                       /* AHH */
            float vib = t > 0.25f ? 0.004f * (t - 0.25f > 0.3f ? 1.0f : (t - 0.25f) / 0.3f) : 0.0f;
            G->ph[1] += GB_INC(5.2f);
            G->ph[0] += (uint32_t)((float)GB_INC(261.63f) * (1.0f + vib * gb_sin(G->ph[1])));
            for (k = 0; k < 16u; k++) s += GB_AHH_A[k] * gb_sin(G->ph[0] * (k + 1u));
            G->y1 += 0.5f * (gb_noise(G) - G->y1);      /* breath: soft noise in the vowel's band */
            G->y2 += 0.25f * (G->y1 - G->y2);
            s = s * 0.92f + (G->y1 - G->y2) * 0.035f;
            s *= gb_fade(i, 3300u, 2200u);
            break;
        }
        case 2: {                                       /* BIRDS */
            G->y1 += 0.02f * (gb_noise(G) - G->y1);     /* forest air */
            s = G->y1 * 0.15f;
            for (k = 0; k < 6u; k++) {                  /* six calls, each a sweep that trills */
                uint32_t at = (uint32_t)(gb_unit(k * 3u + 1u) * 0.85f * GB_LEN) + 600u * k;
                uint32_t len = 1300u + (uint32_t)(gb_unit(k * 3u + 2u) * 2400.0f), j;
                float f0, f1, tr;
                if (i < at || i >= at + len) continue;
                j = i - at;
                f0 = 2600.0f + 1800.0f * gb_unit(k * 3u + 3u);
                f1 = f0 * (gb_unit(k + 40u) < 0.5f ? 1.45f : 0.7f);
                G->ph[k] += GB_INC(f0 + (f1 - f0) * (float)j / (float)len + 260.0f * gb_sin(GB_INC(38.0f) * j));
                tr = 0.55f + 0.45f * gb_sin(GB_INC(22.0f + 9.0f * gb_unit(k + 50u)) * j);
                s += 0.5f * gb_bump(j, len) * tr * gb_sin(G->ph[k]);
            }
            s *= gb_fade(i, 400u, 1500u);
            break;
        }
        case 3: {                                       /* DROPS */
            G->y1 += 0.05f * (gb_noise(G) - G->y1);     /* the trickle */
            G->y2 += 0.3f * (G->y1 - G->y2);
            s = (G->y1 - G->y2) * 0.5f;
            for (k = 0; k < 10u; k++) {
                uint32_t at = (uint32_t)(gb_unit(k * 5u + 7u) * (GB_LEN - 3000u)), j;
                float f, e;
                if (i < at || i >= at + 2600u) continue;
                j = i - at;
                f = (1100.0f + 1500.0f * gb_unit(k * 5u + 8u)) * (1.0f + 0.6f * (j < 400u ? (float)j / 400.0f : 1.0f));
                G->ph[k] += GB_INC(f);
                e = j < 30u ? (float)j / 30.0f : 1.0f;
                for (uint32_t d = 30u; d < j; d += 120u) e *= 0.82f;   /* (a ring of ~25 ms) */
                s += 0.42f * e * gb_sin(G->ph[k]);
            }
            s *= gb_fade(i, 300u, 1500u);
            break;
        }
        case 4:                                         /* GLASS: struck at 0 and 0.55 s */
            if (i == 12100u) for (k = 0; k < 4u; k++) G->env[k] += GB_GLASS_A[k] * 0.6f;
            for (k = 0; k < 4u; k++) {
                s += G->env[k] * gb_sin(GB_INC(1046.5f * GB_GLASS_R[k]) * i);
                G->env[k] *= GB_GLASS_D[k];
            }
            s *= (i < 40u ? (float)i / 40.0f : 1.0f) * gb_fade(i, 1u, 1200u);
            break;
        case 5: {                                       /* WIND */
            float fc = 0.06f + 0.05f * gb_sin(GB_INC(0.45f) * i) + 0.02f * gb_sin(GB_INC(1.3f) * i);
            float gust = 0.55f + 0.45f * gb_sin(GB_INC(0.8f) * i + 0x30000000u);
            float x = gb_noise(G);
            G->y1 += fc * (x - G->y1 - 0.35f * G->y2);       /* a state-variable band-pass (y2: band) */
            G->y2 += fc * G->y1;
            s = G->y2 * 1.15f * gust;
            s *= gb_fade(i, 4000u, 4000u);
            break;
        }
        case 6: {                                       /* SEEDS */
            uint32_t note = i / 3307u, j = i % 3307u;   /* (0.15 s a note) */
            if (note > 7u) note = 7u;
            for (k = note > 0u ? note - 1u : 0u; k <= note; k++) {   /* this tine and the one before, ringing */
                uint32_t jj = i - k * 3307u;
                float e = 0.0f, f = GB_SEEDS_F[k];
                if (i < k * 3307u) continue;
                e = 1.0f;
                for (uint32_t d = 0; d < jj; d += 400u) e *= 0.86f;
                s += e * (0.45f * gb_sin(GB_INC(f) * jj) + 0.12f * (jj < 2500u ? 1.0f - (float)jj / 2500.0f : 0.0f) *
                          gb_sin(GB_INC(f * 6.27f) * jj));
                if (jj < 50u) s += gb_noise(G) * 0.2f * (1.0f - (float)jj / 50.0f);
            }
            (void)j;
            s *= gb_fade(i, 1u, 1500u);
            break;
        }
        default:                                        /* HALO */
            for (k = 0; k < 5u; k++) {
                float f = GB_HALO_F[k];
                uint32_t a = GB_INC(f * 1.0035f) * i, b = GB_INC(f * 0.9965f) * i;
                s += 0.11f * (gb_sin(a) + gb_sin(b)) + 0.035f * (gb_sin(a * 2u) + gb_sin(b * 3u));
            }
            s *= gb_fade(i, 7000u, 3000u);
            break;
        }
        P->src[i] = gb_ulaw((int32_t)(s * 32767.0f));
    }
    P->made = end;
}

/* ---- the grains */
static inline uint32_t gb_scale(uint32_t n, uint32_t f16) { return (n >> 16) * f16 + (((n & 0xFFFFu) * f16) >> 16); }
static uint32_t gb_spawn(gb_part_t *P, const track_t *t, uint32_t vi, uint32_t iv, const vmod_t *m, uint32_t first)   /* its length, 0 none */
{
    const int16_t *p = t->p;
    gb_grain_t *g = 0;
    uint32_t i, n = P->made, len, step, span, c, sp, r1 = noise32(&P->rng), r2 = noise32(&P->rng), ov, rev, src;
    int32_t d16, amt, posq, pos, coh = 0;
    for (i = 0; i < GB_NG && !g; i++)
        if (!P->g[i].owner) g = &P->g[i];
    if (!g || n < 64u) return 0;
    src = (uint32_t)p[P_E0] % GB_NSRC;
    len = (441u * pow2_q16(p[P_E2] * 8)) >> 16;                 /* 10 ms .. 390 ms */
    amt = first ? 0 : p[P_E6] * p[P_E6] * 192 / (127 * 127);
    d16 = m->pitch16 - GB_ROOT[src] * 16 + p[P_E4] * 16 + (((int32_t)(r1 & 0xFFFFu) - 32768) * amt >> 15);
    step = pow2_q16(clamp(d16, -1536, 576)) >> 1;               /* (the source at half the rate) */
    step = step > GB_STEP_MAX ? GB_STEP_MAX : step < 256u ? 256u : step;
    rev = !first && ((r1 >> 16) & 255u) < (uint32_t)p[P_E6];
    if (first) len = ((GB_LEN * 13u / 20u) << 8) / (step >> 8);   /* (the attack: the first 0.78 s of it) */
    span = (len * (step >> 8)) >> 8;
    if (span + 3u > GB_LEN) { span = GB_LEN - 3u; len = (span << 8) / (step >> 8); }
    if (len < 16u) return 0;
    posq = clamp((p[P_E1] << 8) + m->shape - (64 << 8), 0, 127 << 8);
    c = gb_scale(GB_LEN - 1u, (uint32_t)posq * 65535u / (127u << 8));
    sp = gb_scale(GB_LEN, (uint32_t)p[P_E5] * 516u);
    pos = (int32_t)c + (int32_t)gb_scale(sp, r2 & 0xFFFFu) - (int32_t)(sp >> 1);
    if (rev) pos = clamp(pos, (int32_t)span + 1, (int32_t)GB_LEN - 2);
    else pos = clamp(pos, 0, (int32_t)(GB_LEN - 3u - span));
    if (first) pos = 0;
    else if (src >= GB_KEYS && !rev && p[P_E5] < 48) {          /* a struck source holds in phase: whole periods off the grain
                                                                 * sounding, so a bass stays round and a key does not beat */
        uint32_t at = 0, most = 0, per = GB_PERIOD[src - GB_KEYS], d;
        for (i = 0; i < GB_NG; i++)
            if (P->g[i].owner == vi + 1u && !P->g[i].rev && P->g[i].left > most) most = P->g[i].left, at = P->g[i].pos;
        if (most) {
            d = (uint32_t)(pos > (int32_t)at ? pos - (int32_t)at : (int32_t)at - pos);
            d = ((d << 8) + per / 2u) / per * per + 128u;
            pos = pos > (int32_t)at ? (int32_t)(at + (d >> 8)) : (int32_t)at - (int32_t)(d >> 8);
            pos = clamp(pos, 0, (int32_t)(GB_LEN - 3u - span));
            coh = 1;
        }
    }
    if ((uint32_t)pos + span + 2u >= n && !(first && n > GB_LEN / 10u && step <= 65536u)) return 0;   /* not grown that far yet
                                                                 * (an attack may start: the source grows faster) */
    for (i = 0, c = step; i < GB_NG; i++)
        if (P->g[i].owner) c += P->g[i].step;
    if (c > GB_LOAD_MAX) return 0;
    g->pos = (uint32_t)pos;
    g->step = step;
    g->frac = 0;
    g->wph = 0;
    g->winc = 0xFFFFFFFFu / len;
    g->left = len;
    g->rev = (uint8_t)rev;
    ov = len / (iv ? iv : 1u);
    g->gain = first ? 32767 : coh ? (ov < 2u ? 32767 : (int32_t)(65534u / ov)) : GB_NORM[ov < 1u ? 1u : ov > GB_NG ? GB_NG : ov];
    g->first = (uint8_t)first;
    g->owner = (uint8_t)(vi + 1u);
    return len;
}
static inline int32_t gb_win(uint32_t wph)
{
    uint32_t wi = wph >> 24;
    return GB_HANN[wi] + (((GB_HANN[wi + 1u] - GB_HANN[wi]) * (int32_t)((wph >> 9) & 0x7FFFu)) >> 15);
}
static inline int32_t gb_shape(const gb_grain_t *g)          /* an attack: level, then down over its last quarter */
{
    if (!g->first) return gb_win(g->wph);
    return g->wph < 0xC0000000u ? 32767 : gb_win(0x80000000u + (g->wph - 0xC0000000u) * 2u);
}
static int gb_run(gb_part_t *P, gb_grain_t *g, int32_t *acc, uint32_t n)
{
    uint32_t i, m = n < g->left ? n : g->left, step = g->step, pos = g->pos;
    int32_t frac = g->frac, w0, w1, wq, dq;
    const uint8_t *S = P->src;
    w0 = mulq15(gb_shape(g), g->gain);
    g->wph += g->winc * m;
    g->left -= m;
    w1 = g->left ? mulq15(gb_shape(g), g->gain) : 0;
    wq = w0 * 1024;
    dq = m ? (w1 - w0) * 1024 / (int32_t)m : 0;
    for (i = 0; i < m; i++) {
        int32_t a, b, s;
        if (pos + 1u >= GB_LEN) break;
        a = GB_DEC[S[pos]]; b = GB_DEC[S[pos + 1u]];
        s = a + (((b - a) * (frac >> 1)) >> 15);
        acc[i] += (s * (wq >> 10)) >> 15;
        wq += dq;
        if (!g->rev) {
            frac += (int32_t)step;
            pos += (uint32_t)frac >> 16;
            frac &= 0xFFFF;
        } else {
            frac -= (int32_t)step;
            while (frac < 0) { frac += 65536; pos = pos ? pos - 1u : 0u; }
        }
    }
    g->pos = pos;
    g->frac = frac;
    if (!g->left) g->owner = 0;
    return g->left != 0;
}

static void grain_note_on(track_t *t, voice_t *v)
{
    gb_part_t *P = gb_part_of(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, i;
    v->s[0] = 0;                                    /* the first grain at once */
    v->s[2] = (uint32_t)t->p[P_E0] % GB_NSRC >= GB_KEYS;   /* a struck source: its attack first */
    if (!v->env) {
        for (i = 0; i < GB_NG; i++)
            if (P->g[i].owner == vi + 1u) P->g[i].owner = 0;
        v->s[1] = 0;
    }
}
/* per part and block: a new SRC starts growing (its grains end), the ended voices' grains go, the source grows */
static void grain_block(track_t *t)
{
    gb_part_t *P = gb_part_of(t);
    uint32_t src = (uint32_t)t->p[P_E0] % GB_NSRC, i;
    if (!P->rng) P->rng = 0x2545F491;
    if (P->which != src + 1u) {
        P->which = (uint8_t)(src + 1u);
        P->made = 0;
        for (i = 0; i < GB_NG; i++) P->g[i].owner = 0;
    }
    for (i = 0; i < GB_NG; i++)
        if (P->g[i].owner && !t->v[(P->g[i].owner - 1u) % NVOICE].active) P->g[i].owner = 0;
    if (P->made < GB_LEN) gb_grow(P, src, GB_CHUNK);
}
static void grain_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    gb_part_t *P = gb_part_of(t);
    const int16_t *p = t->p;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, i, mine = 0, nact = 0, iv;
    int32_t acc[CTL], lp, y = v->s[1];
    if (n > CTL) n = CTL;
    if (P->which != (uint32_t)p[P_E0] % GB_NSRC + 1u) return;
    for (i = 0; i < n; i++) acc[i] = 0;
    for (i = 0; i < GB_POLY; i++) nact += t->v[i].active;
    for (i = 0; i < GB_NG; i++)
        if (P->g[i].owner == vi + 1u) mine += gb_run(P, &P->g[i], acc, n);
    iv = (44100u * pow2_q16(-p[P_E3] * 10)) >> 16;              /* DENS: 1..98 grains a second */
    v->s[0] -= (int32_t)n;
    if (v->s[2] && v->s[0] <= 0) {
        uint32_t len = 0;
        if (nact <= GB_POLY) len = gb_spawn(P, t, vi, iv, m, 1u);
        if (len) { v->s[2] = 0; v->s[0] = (int32_t)(len / 16u * 13u); }
        else v->s[0] = 0;
    } else if (v->s[0] <= 0) {
        uint32_t r = noise32(&P->rng);
        int32_t j = (((int32_t)(r & 0xFFFFu) - 32768) * p[P_E5]) / 254;
        v->s[0] += (int32_t)iv + mulq15((int32_t)iv, j);
        if (v->s[0] < 0) v->s[0] = 0;
        if (mine < (nact > 1u ? (GB_NG / nact > 2u ? GB_NG / nact : 2u) : GB_NG)) gb_spawn(P, t, vi, iv, m, 0);
    }
    lp = 4000 + ((clamp((p[P_E7] << 8) + m->cutoff, 0, 127 << 8) * 28767) >> 15);
    for (i = 0; i < n; i++) {
        y += mulq15(clamp(acc[i], -65535, 65535) - y, lp);
        out[i] += voice_amp(y, m, i) << 1;
    }
    v->s[1] = y;
}

static const preset_t GRAIN_PRESETS[] = {
    /* name, {SRC, POS, SIZE, DENS, PTCH, SPRD, RAND, TONE}, {ATK DEC SUS REL}, fenv, mono */
    {"PETAL CLOUD", {0, 34, 92, 92, 0, 50, 12, 112}, {60, 90, 127, 96}, 0, 0},
    {"PETAL KEYS", {0, 4, 112, 76, 0, 6, 3, 122}, {0, 84, 110, 72}, 0, 0},
    {"BLOOM", {0, 70, 88, 102, 12, 44, 20, 116}, {74, 96, 127, 104}, 0, 0},
    {"AHH CHOIR", {1, 54, 102, 98, 0, 40, 8, 106}, {72, 92, 127, 100}, 0, 0},
    {"VOX CHOPS", {1, 44, 40, 62, 12, 84, 34, 118}, {6, 62, 96, 44}, 0, 0},
    {"BIRDSONG", {2, 50, 62, 72, 0, 127, 20, 127}, {30, 84, 127, 90}, 0, 0},
    {"RAINDROPS", {3, 50, 52, 84, 0, 127, 16, 122}, {14, 84, 127, 92}, 0, 0},
    {"GLASS DUST", {4, 22, 70, 102, 12, 62, 26, 127}, {34, 92, 122, 100}, 0, 0},
    {"WIND", {5, 50, 118, 100, 0, 127, 6, 84}, {92, 100, 127, 112}, 0, 0},
    {"SEED BOX", {6, 50, 36, 82, 0, 112, 12, 122}, {0, 82, 122, 84}, 0, 0},
    {"HALO PAD", {7, 62, 108, 100, 0, 30, 6, 102}, {84, 100, 127, 112}, 0, 0},
    {"FROZEN", {7, 46, 127, 112, 0, 0, 2, 96}, {64, 100, 127, 112}, 0, 0},
    /* hertzzz's (engines.c GRAIN_TINE): SRC 8.. */
    {"TINE ROOM", {8, 52, 96, 92, 0, 14, 3, 100}, {0, 92, 78, 66}, 0, 0},
    {"WORN KEYS", {8, 40, 88, 96, 0, 34, 14, 78}, {0, 90, 88, 74}, 0, 0},
    {"CHOP HOOK", {9, 58, 84, 96, 0, 12, 2, 116}, {0, 84, 96, 52}, 0, 0},
    {"BABY VOX", {9, 62, 78, 96, 12, 18, 5, 120}, {4, 84, 100, 60}, 0, 0},
    {"TAPE PAD", {10, 50, 112, 100, 0, 40, 7, 96}, {62, 96, 120, 98}, 0, 0},
    {"SLOW DANCE", {10, 44, 104, 98, 0, 26, 10, 72}, {40, 94, 116, 90}, 0, 0},
    {"NYLON", {11, 34, 92, 92, 0, 14, 2, 108}, {0, 88, 66, 60}, 0, 0},
    {"NYLON DUST", {11, 24, 62, 88, 12, 70, 30, 118}, {20, 90, 112, 92}, 0, 0},
    {"SWEET BELL", {12, 30, 90, 94, 0, 16, 2, 118}, {0, 90, 70, 78}, 0, 0},
    {"SUGAR LEAD", {12, 44, 82, 98, -12, 10, 3, 112}, {2, 80, 104, 54}, 0, 1},
    {"SOFT SUB", {13, 55, 110, 98, 0, 6, 0, 92}, {0, 92, 116, 46}, 0, 1},
    {"SUB PLUCK", {13, 40, 96, 96, 0, 6, 0, 106}, {0, 70, 40, 40}, 0, 1},
};

static const engine_t ENG_GRAIN = {
    .name = "GRAIN",
    .page_title = {"GRAN", "SPRY"},
    .edit = {
        {"SRC", F_ENUM, 0, GB_NSRC - 1, 0, GB_SRC_NAMES, 0},
        {"POS", F_PCT, 0, 127, 34, 0, 0},
        {"SIZE", F_PCT, 0, 127, 92, 0, 0},
        {"DENS", F_PCT, 0, 127, 92, 0, 0},
        {"PTCH", F_SEMI, -24, 24, 0, 0, 0},
        {"SPRD", F_PCT, 0, 127, 50, 0, 0},
        {"RAND", F_PCT, 0, 127, 12, 0, 0},
        {"TONE", F_PCT, 0, 127, 112, 0, 0},
    },
    .presets = GRAIN_PRESETS,
    .npresets = NELEM(GRAIN_PRESETS),
    .note_on = grain_note_on,
    .render = grain_render,
    .knob = {P_E1, P_E2, P_E3, P_E5},
    .poly = GB_POLY,
    .block = grain_block,
};
