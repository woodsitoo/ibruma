/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's kits (DRUM > KIT 9..16) on drum_lanes.c's lanes, each built the way its original made its sound. No
 * samples: everything is synthesized, then put through what the original did to it.
 *
 * 606 (Roland TR-606, analog): its bass drum is two bridged-T networks rung by the trigger pulse, the body at 60 Hz
 *   and the "click" at 130 Hz (decaying sines); its snare two networks and white noise; its hats and cymbal the
 *   "metal": six square oscillators at 245 306 365 415 437 619 Hz, band- and high-passed, enveloped. Toms: networks.
 * 707, 505 (TR-707 1985, TR-505 1986: PCM): they played recordings of real drums: 8-bit samples at 25 kHz (the
 *   707's crash and ride at 6 bits), the hats and cymbals one steady sample shaped by an analog envelope after the
 *   DAC. Here an acoustic drum is synthesized (below), then held at 25 kHz and cut to 8 (6) bits: the grainy, packed
 *   80s punch; the hats and cymbals quantized steady and enveloped after, as theirs. The 505 is the thinner, shorter
 *   one with the 727's latin percussion.
 * FAIRFAX INDIE DEAD CORVAIRE GARAGE (played kits: recorded acoustic drums in a room) by physical modelling: a
 *   drum head's modes (an ideal membrane's: 1, 1.594, 2.136, 2.296, 2.653, 2.918 x its fundamental), the higher
 *   dying first; the head's tension bending the pitch up at the hit (falling back in tens of ms); the beater's or
 *   stick's click (a short high mode); the snare's wires (band-passed noise); cymbals and hats: high inharmonic
 *   metal and noise; then the room: early reflections (bk_room). FAIRFAX: a warm 60s kit in a big live room (a
 *   round 22" kick, a ringing brass snare); INDIE: dark and woody, a mid room; DEAD: the damped 70s kit, towels on
 *   the heads, no room; CORVAIRE: vintage, a high-tuned short snare, long toms; GARAGE: a cheap kit close-miked in
 *   a small room: boxy, bright, trashy.
 * TUNE TONE DECY SNAP and the HIT page as the other lane kits (DECY the decays of the drums marked dk). */

/* the metal sets: six squares (0: none) */
static const uint16_t BK_METAL[5][6] = {
    {0, 0, 0, 0, 0, 0},
    {245, 306, 365, 415, 437, 619},              /* 1: the TR-606's */
    {540, 800, 0, 0, 0, 0},                      /* 2: a cowbell (two squares, as the TR boxes') */
    {1580, 2230, 3070, 3640, 4510, 5880},        /* 3: a real hat's high inharmonic ring */
    {420, 615, 945, 1320, 1880, 2650},           /* 4: a ride's or crash's body */
};
typedef struct {
    uint16_t f[6], ms[6], a[6];                  /* the modes: Hz (0: none), ring (-40 dB ms), level (Q12) */
    uint8_t glide, gms;                          /* the pitch at the hit above rest (%), falling over gms ms */
    uint8_t nf;                                  /* noise: DLK_NONE, DLK_HP, DLK_BP */
    uint16_t nhz, nq, nms;                       /* its filter Hz, Q x 100, decay */
    int16_t ng;                                  /* its level (Q12; the snare's by SNAP) */
    uint8_t bursts;                              /* a clap's */
    uint8_t metal;                               /* BK_METAL's set */
    uint16_t mhz, mms;                           /* its band-pass Hz, decay */
    int16_t mg;                                  /* its level (Q12) */
    uint8_t pcm;                                 /* the box's bits at 25 kHz (8, 6), 0: none (analog, acoustic) */
    uint16_t ems;                                /* the analog envelope after the DAC (ms; 0: none) */
    uint16_t lp, out;                            /* TONE 64's low-pass Hz (16000: none); the drum's level (Q12) */
    uint8_t dk;                                  /* DECY sets this drum's decays */
} bk_sound_t;

/* an ideal membrane's modes over f0, their rings (the higher shorter) */
#define BK_MEM(f0) {(f0), (f0) * 1594 / 1000, (f0) * 2136 / 1000, (f0) * 2296 / 1000, (f0) * 2653 / 1000, (f0) * 2918 / 1000}
#define BK_RING(ms) {(ms), (ms) * 6 / 10, (ms) * 45 / 100, (ms) * 38 / 100, (ms) * 3 / 10, (ms) / 4}
/* a kick: the membrane (its low two strong), the beater's click as the sixth mode */
#define BK_KICK(f0, ms, click, cg, glide, gms, lp, pcm, out)                                                         \
    {{(f0), (f0) * 1594 / 1000, (f0) * 2136 / 1000, (f0) * 2296 / 1000, (f0) * 2653 / 1000, (click)},               \
     {(ms), (ms) * 5 / 10, (ms) * 35 / 100, (ms) * 3 / 10, (ms) / 4, 6},                                            \
     {4096, 1500, 700, 450, 300, (cg)}, (glide), (gms), DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, (pcm), 0, (lp), (out), 1}
/* a snare: the head's modes, the wires (band-passed noise) */
#define BK_SNARE(f0, ms, whz, wq, wms, wg, lp, pcm, out)                                                              \
    {BK_MEM(f0), BK_RING(ms), {4096, 2900, 2300, 1600, 1200, 800}, 6, 12, DLK_BP, (whz), (wq), (wms), (wg), 0, 0, 0, \
     0, 0, (pcm), 0, (lp), (out), 0}
/* a tom: the head's modes, bending a little more, a little stick */
#define BK_TOM(f0, ms, glide, lp, pcm, out)                                                                           \
    {BK_MEM(f0), BK_RING(ms), {4096, 2000, 1300, 900, 600, 400}, (glide), 40, DLK_BP, 1200, 70, 30, 500, 0, 0, 0, 0, \
     0, (pcm), 0, (lp), (out), 0}
/* a hat or cymbal: noise and metal; the PCM boxes': steady through the DAC, then their analog envelope */
#define BK_METALS(nf, nhz, nms, ng, set, mhz, mms, mg, pcm, ems, lp, out, dk)                                        \
    {{0}, {0}, {0}, 0, 0, (nf), (nhz), 70, (nms), (ng), 0, (set), (mhz), (mms), (mg), (pcm), (ems), (lp), (out), (dk)}
#define BK_CLAP(hz, ms, lp, pcm, out)                                                                                 \
    {{0}, {0}, {0}, 0, 0, DLK_BP, (hz), 110, (ms), 3400, 3, 0, 0, 0, 0, (pcm), 0, (lp), (out), 0}
#define BK_RIM(pcm) {{520, 1650}, {20, 10}, {4096, 2600}, 0, 0, DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, (pcm), 0, 12000, 2600, 0}
#define BK_BELL(pcm) {{0}, {0}, {0}, 0, 0, DLK_NONE, 0, 0, 0, 0, 0, 2, 820, 260, 3000, (pcm), 0, 9000, 3400, 0}
/* hand percussion (struck heads, wood, a shaker) */
#define BK_PERC(pcm)                                                                                                  \
    {{200, 315, 425}, {170, 90, 60}, {4096, 1600, 800}, 4, 15, DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, (pcm), 0, 7000, 2600, 0}, \
    {{300, 478}, {100, 50}, {4096, 1500}, 3, 10, DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, (pcm), 0, 8000, 2000, 0},     \
    {{420, 670}, {80, 40}, {4096, 1500}, 3, 10, DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, (pcm), 0, 9000, 1800, 0},      \
    {{2450}, {35}, {4096}, 0, 0, DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, (pcm), 0, 16000, 3000, 0},                    \
    {{0}, {0}, {0}, 0, 0, DLK_HP, 6000, 70, 70, 6000, 0, 0, 0, 0, 0, (pcm), 0, 16000, 3600, 0}

/* KICK SNARE TOM L M H RIM CLAP HAT C HAT O CYMB BELL CONGA BONGO L H CLAVE MARAC (DRUM_SOUND_NAME's order) */
static const bk_sound_t BK_606[16] = {
    /* the bass drum: the two networks, 60 Hz and the 130 Hz click */
    {{60, 130}, {700, 90}, {4096, 1500}, 4, 15, DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3000, 4600, 1},
    /* the snare: two networks and white noise, snappy */
    {{238, 476}, {90, 45}, {4096, 1700}, 0, 0, DLK_HP, 1800, 71, 220, 3800, 0, 0, 0, 0, 0, 0, 0, 5000, 4200, 0},
    {{105}, {320}, {4096}, 6, 30, DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5000, 4200, 0},
    {{135}, {300}, {4096}, 6, 30, DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5000, 4200, 0},
    {{170}, {280}, {4096}, 6, 30, DLK_NONE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5500, 4200, 0},
    BK_RIM(0),
    BK_CLAP(1100, 170, 10000, 0, 5000),
    /* the metal: closed, open (long), the cymbal (lower, longer) */
    BK_METALS(DLK_NONE, 0, 0, 0, 1, 7400, 55, 4096, 0, 0, 16000, 6200, 0),
    BK_METALS(DLK_NONE, 0, 0, 0, 1, 7400, 330, 4096, 0, 0, 16000, 5800, 1),
    BK_METALS(DLK_HP, 5000, 1000, 1200, 1, 4800, 1100, 4096, 0, 0, 16000, 6000, 1),
    BK_BELL(0),
    BK_PERC(0),
};
static const bk_sound_t BK_707[16] = {
    BK_KICK(56, 120, 2800, 2600, 35, 25, 5000, 8, 4700),
    BK_SNARE(185, 140, 2500, 60, 210, 3000, 4500, 8, 4500),
    BK_TOM(100, 420, 18, 6000, 8, 4300), BK_TOM(135, 380, 18, 6000, 8, 4300), BK_TOM(180, 340, 18, 6500, 8, 4300),
    BK_RIM(8),
    BK_CLAP(1050, 200, 9000, 8, 5200),
    BK_METALS(DLK_HP, 7000, 30000, 2600, 3, 8000, 30000, 2400, 8, 75, 11000, 6400, 0),
    BK_METALS(DLK_HP, 7000, 30000, 2600, 3, 8000, 30000, 2400, 8, 420, 11000, 6000, 1),
    BK_METALS(DLK_BP, 6000, 30000, 2800, 4, 5200, 30000, 1800, 6, 1800, 11000, 6400, 1),
    BK_BELL(8),
    BK_PERC(8),
};
static const bk_sound_t BK_505[16] = {
    BK_KICK(62, 80, 3200, 2400, 30, 20, 4500, 8, 4600),
    BK_SNARE(200, 140, 4200, 60, 240, 3000, 8500, 8, 4400),
    BK_TOM(115, 320, 16, 6000, 8, 4300), BK_TOM(150, 290, 16, 6000, 8, 4300), BK_TOM(195, 260, 16, 6500, 8, 4300),
    BK_RIM(8),
    BK_CLAP(1200, 170, 9000, 8, 5200),
    BK_METALS(DLK_HP, 7500, 30000, 2600, 3, 8500, 30000, 2400, 8, 65, 10500, 6400, 0),
    BK_METALS(DLK_HP, 7500, 30000, 2600, 3, 8500, 30000, 2400, 8, 360, 10500, 6000, 1),
    BK_METALS(DLK_BP, 6500, 30000, 2800, 4, 5600, 30000, 1800, 8, 1300, 10500, 6400, 1),
    BK_BELL(8),
    BK_PERC(8),
};
static const bk_sound_t BK_FAIRFAX[16] = {
    BK_KICK(56, 170, 2900, 1100, 14, 35, 4200, 0, 4500),
    BK_SNARE(205, 220, 3400, 55, 230, 2800, 6000, 0, 4400),
    BK_TOM(92, 700, 12, 5000, 0, 4300), BK_TOM(122, 620, 12, 5500, 0, 4300), BK_TOM(160, 560, 12, 6000, 0, 4300),
    BK_RIM(0),
    BK_CLAP(1000, 240, 8000, 0, 5000),
    BK_METALS(DLK_HP, 6500, 150, 2200, 3, 7000, 120, 2600, 0, 0, 12000, 6000, 0),
    BK_METALS(DLK_HP, 6500, 700, 2200, 3, 7000, 650, 2600, 0, 0, 12000, 5600, 1),
    BK_METALS(DLK_BP, 5200, 2600, 2600, 4, 4400, 2400, 2000, 0, 0, 12000, 6200, 1),
    BK_METALS(DLK_BP, 5500, 1600, 1600, 4, 3800, 1800, 2600, 0, 0, 11000, 5600, 1),
    BK_PERC(0),
};
static const bk_sound_t BK_INDIE[16] = {
    BK_KICK(52, 170, 2400, 900, 12, 35, 3400, 0, 4600),
    BK_SNARE(190, 240, 2400, 55, 280, 2400, 4000, 0, 4500),
    BK_TOM(88, 620, 10, 4200, 0, 4300), BK_TOM(116, 560, 10, 4600, 0, 4300), BK_TOM(152, 500, 10, 5000, 0, 4300),
    BK_RIM(0),
    BK_CLAP(950, 220, 7000, 0, 5000),
    BK_METALS(DLK_HP, 6500, 110, 2200, 3, 6800, 100, 2400, 0, 0, 10000, 6000, 0),
    BK_METALS(DLK_HP, 6500, 560, 2200, 3, 6800, 520, 2400, 0, 0, 10000, 5600, 1),
    BK_METALS(DLK_BP, 5000, 2200, 2600, 4, 4200, 2000, 2000, 0, 0, 10000, 6200, 1),
    BK_METALS(DLK_BP, 5200, 1400, 1600, 4, 3600, 1500, 2600, 0, 0, 9000, 5600, 1),
    BK_PERC(0),
};
static const bk_sound_t BK_DEAD[16] = {
    BK_KICK(50, 190, 1800, 700, 6, 25, 2400, 0, 4900),
    BK_SNARE(175, 120, 2400, 60, 190, 2400, 4000, 0, 4700),
    BK_TOM(90, 220, 5, 3200, 0, 4500), BK_TOM(118, 200, 5, 3500, 0, 4500), BK_TOM(155, 180, 5, 3800, 0, 4500),
    BK_RIM(0),
    BK_CLAP(950, 150, 6000, 0, 5000),
    BK_METALS(DLK_HP, 7000, 80, 2200, 3, 7200, 70, 2200, 0, 0, 9000, 6000, 0),
    BK_METALS(DLK_HP, 7000, 320, 2200, 3, 7200, 300, 2200, 0, 0, 9000, 5600, 1),
    BK_METALS(DLK_BP, 5000, 900, 2600, 4, 4200, 900, 2000, 0, 0, 8000, 6000, 1),
    BK_METALS(DLK_BP, 5200, 700, 1600, 4, 3600, 700, 2600, 0, 0, 8000, 5600, 1),
    BK_PERC(0),
};
static const bk_sound_t BK_CORVAIRE[16] = {
    BK_KICK(60, 230, 2600, 1000, 12, 35, 3800, 0, 4600),
    BK_SNARE(330, 170, 3000, 50, 160, 2200, 5000, 0, 4400),
    BK_TOM(100, 820, 12, 4800, 0, 4300), BK_TOM(132, 740, 12, 5200, 0, 4300), BK_TOM(175, 660, 12, 5600, 0, 4300),
    BK_RIM(0),
    BK_CLAP(1050, 230, 7500, 0, 5000),
    BK_METALS(DLK_HP, 6500, 120, 2200, 3, 7000, 110, 2400, 0, 0, 11000, 6000, 0),
    BK_METALS(DLK_HP, 6500, 620, 2200, 3, 7000, 600, 2400, 0, 0, 11000, 5600, 1),
    BK_METALS(DLK_BP, 5000, 2800, 2600, 4, 4300, 2600, 2000, 0, 0, 11000, 6200, 1),
    BK_METALS(DLK_BP, 5400, 1700, 1600, 4, 3700, 1900, 2600, 0, 0, 10000, 5600, 1),
    BK_PERC(0),
};
static const bk_sound_t BK_GARAGE[16] = {
    BK_KICK(64, 220, 3600, 1800, 18, 25, 5500, 0, 4500),
    BK_SNARE(240, 80, 4500, 60, 90, 3600, 12000, 0, 4400),
    BK_TOM(110, 380, 14, 6000, 0, 4300), BK_TOM(145, 340, 14, 6500, 0, 4300), BK_TOM(190, 300, 14, 7000, 0, 4300),
    BK_RIM(0),
    BK_CLAP(1300, 150, 10000, 0, 5200),
    BK_METALS(DLK_HP, 7500, 45, 2600, 3, 8000, 42, 2800, 0, 0, 16000, 6400, 0),
    BK_METALS(DLK_HP, 7500, 380, 2600, 3, 8000, 360, 2800, 0, 0, 16000, 6000, 1),
    BK_METALS(DLK_BP, 6000, 1400, 2800, 4, 5000, 1300, 2200, 0, 0, 16000, 6400, 1),
    BK_BELL(0),
    BK_PERC(0),
};
static const bk_sound_t *const BK_KITS[8] = {BK_505, BK_606, BK_707, BK_FAIRFAX, BK_INDIE, BK_DEAD, BK_CORVAIRE, BK_GARAGE};
/* the rooms: early reflections (ms) and their levels (Q12); 0: dry */
static const struct { uint8_t ms[5]; uint16_t g[5]; } BK_ROOM[8] = {
    {{0}, {0}}, {{0}, {0}}, {{0}, {0}},                                          /* the boxes: dry */
    {{9, 13, 17, 19, 23}, {1500, 1250, 1050, 900, 750}},                         /* FAIRFAX: a big live room */
    {{7, 11, 14, 17, 21}, {1100, 900, 750, 600, 480}},                           /* INDIE: a mid room */
    {{0}, {0}},                                                                  /* DEAD: towels, no room */
    {{8, 12, 15, 18, 22}, {1250, 1050, 850, 700, 560}},                          /* CORVAIRE */
    {{4, 6, 9, 11, 13}, {1400, 1150, 900, 700, 520}},                            /* GARAGE: a small hard room */
};

static const bk_sound_t *bk_sound(uint32_t kit, uint32_t rec) { return &BK_KITS[(kit - DK_505) & 7u][rec & 15u]; }
static inline int bk_isenv(const bk_sound_t *s) { return s->pcm && s->ems; }

/* the lane struck: its drum at the hit's pitch and the knobs (q: P_E0..P_E7, dk: the HIT page's decay) */
static int bk_hit(dlk_ch_t *c, uint32_t kit, uint32_t sound, int32_t tune, const int16_t *q, int32_t dk)
{
    const bk_sound_t *s = bk_sound(kit, sound);
    bk_ch_t *b = &c->bk;
    int32_t dec = dk + (s->dk ? q[3] - 64 : 0);
    float r = dlk_exp2((float)tune / 192.0f), dm = dlk_exp2((float)dec / 24.0f);
    float lp = (float)s->lp * dlk_exp2((float)(q[2] - 64) / 21.0f);
    uint32_t k;
    c->rec = (uint8_t)sound;
    c->gain = (int32_t)(((int64_t)c->gain * s->out) >> 12);
    for (k = 0; k < 6u; k++) {
        float ms = (float)s->ms[k] * dm;
        b->hz[k] = (float)s->f[k] * r;
        b->d[k] = s->f[k] ? dlk_exp2(-6.644f / (fm_clampf(ms, 1.0f, 20000.0f) * (float)FS / 1000.0f)) : 0.0f;
        b->zr[k] = s->f[k] ? (float)s->a[k] * (1.0f / 4096.0f) : 0.0f;
        b->zi[k] = 0.0f;
    }
    b->gl = (float)s->glide / 100.0f;
    b->gk = s->gms ? dlk_exp2(-6.644f * (float)CTL / ((float)s->gms * (float)FS / 1000.0f)) : 0.0f;
    if (s->nf)
        dlk_noise_set(c, s->nf, (float)s->nhz * r, (float)s->nq / 100.0f, bk_isenv(s) ? 30000u : s->nms, 0,
                      s->bursts, dec, sound == D9_SD ? s->ng * q[4] / 64 : s->ng);
    if (s->metal) {
        b->mf = dlk_svf((float)s->mhz * r, 1.2f);
        b->mss[0] = b->mss[1] = b->mhp = 0;
        dlk_set(&c->e[2], bk_isenv(s) ? 30000u : s->mms, dec);
        for (k = 0; k < 6u; k++)
            b->minc[k] = (uint32_t)((float)BK_METAL[s->metal][k] * r * (4294967296.0f / (float)FS));
    }
    if (bk_isenv(s))
        dlk_set(&c->e[3], s->ems, dec);          /* the analog envelope after the DAC */
    b->hph = 0;
    b->held = 0;
    c->tk = lp >= 16000.0f ? 16384 : (int32_t)clamp(dr_lp1((uint32_t)fm_clampf(lp, 40.0f, 15999.0f)), 1, 16384);
    c->ts = 0;
    return 1;
}

/* the lane's drum, one block into y; 0 once it has rung out */
static __attribute__((noinline)) int bk_run(dlk_ch_t *restrict c, uint32_t kit, int32_t *y, uint32_t n)
{
    const bk_sound_t *s = bk_sound(kit, c->rec);
    bk_ch_t *b = &c->bk;
    float acc[CTL];
    uint32_t i, k;
    int live = c->t < DR_PEND;
    for (i = 0; i < n; i++)
        acc[i] = 0.0f;
    for (k = 0; k < 6u; k++) {                   /* the modes: phasors turning at their (bending) pitch, decaying */
        float zr = b->zr[k], zi = b->zi[k], d = b->d[k], cs, sn, m;
        uint32_t ph;
        if (!s->f[k] || (zr * zr + zi * zi) < 1e-9f)
            continue;
        ph = (uint32_t)(b->hz[k] * (1.0f + b->gl) * (4294967296.0f / (float)FS));
        cs = (float)sine_i(ph + 0x40000000u);
        sn = (float)sine_i(ph);
        m = d / fm_sqrtf(cs * cs + sn * sn + 1e-12f);
        cs *= m;
        sn *= m;
        for (i = 0; i < n; i++) {
            float t = zr * cs - zi * sn;
            zi = zr * sn + zi * cs;
            zr = t;
            acc[i] += zi;
        }
        b->zr[k] = zr;
        b->zi[k] = zi;
        live = 1;
    }
    b->gl *= b->gk;
    for (i = 0; i < n; i++)
        y[i] += (int32_t)(acc[i] * 40000.0f);
    if (s->nf)
        live |= dlk_noise(c, y, n, s->nf, s->bursts);
    if (s->metal) {                              /* the metal: six squares, band-passed, high-passed */
        int32_t e0, de = dre_next(&c->e[2], &e0);
        for (i = 0; i < n; i++) {
            int32_t x = 0, f;
            for (k = 0; k < 6u; k++)
                if (b->minc[k]) {
                    x += b->mph[k] < 0x80000000u ? 2730 : -2730;
                    b->mph[k] += b->minc[k];
                }
            f = drf_bp(&b->mf, x, b->mss);
            b->mhp += (f - b->mhp) >> 3;
            y[i] += ((((f - b->mhp) * DRE_AT(e0, de, i)) >> 15) * s->mg) >> 11;
        }
        live |= c->e[2].e >= DRE_LOW;
    }
    if (s->pcm) {                                /* the box: held at 25 kHz, cut to its bits */
        int32_t step = 1 << (17 - s->pcm), e0 = 0, de = 0;
        uint32_t inc = (uint32_t)(25000.0 / FS * 4294967296.0);
        if (bk_isenv(s))
            de = dre_next(&c->e[3], &e0);
        for (i = 0; i < n; i++) {
            uint32_t was = b->hph;
            b->hph += inc;
            if (b->hph < was || (!c->t && !i))
                b->held = (clamp(y[i], -65535, 65535) + 65536 + step / 2) / step * step - 65536;
            y[i] = b->held;
            if (bk_isenv(s))                     /* .. then the analog envelope */
                y[i] = (y[i] * DRE_AT(e0, de, i)) >> 15;
        }
        if (bk_isenv(s))
            live &= c->e[3].e >= DRE_LOW;
    }
    if (c->tk < 16384)                           /* TONE (and the boxes' output filter) */
        for (i = 0; i < n; i++)
            y[i] = c->ts += (int32_t)(((int64_t)(y[i] - c->ts) * c->tk) >> 14);
    return live && c->t < DR_LIFE;
}

/* the played kits' room: early reflections of the kit's sum, added to it */
static void bk_room(dlk_part_t *K, int32_t *y, uint32_t n)
{
    uint32_t kit = (K->kit - DK_505) & 7u, i, j;
    if (!BK_ROOM[kit].ms[0])
        return;
    for (i = 0; i < n; i++) {
        int32_t r = 0;
        K->room[K->rw & 1023u] = (int16_t)clamp(y[i] >> 2, -32767, 32767);
        for (j = 0; j < 5u; j++)
            r += K->room[(K->rw - BK_ROOM[kit].ms[j] * (FS / 1000u)) & 1023u] * BK_ROOM[kit].g[j];
        K->rw++;
        y[i] += r >> 10;
    }
}
