/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's kits on drum_lanes.c's lanes, drawn with KIT CR78's recipe (drum_cr78.c cr_sound_t): bridged-T networks
 * kicked by the trigger, filtered noise (a clap's in bursts), square pairs through a band-pass. All synthesized:
 * no samples. Three boxes in the spirit of mid-80s rhythm machines and five played kits:
 *   505      thin and tight: a short low kick with a little click, a crisp snare, short bright hats
 *   606      a long boomy kick, a bright snappy snare, fizzy hats
 *   707      a punchy short kick with a click, a fat mid snare, a long crash
 *   FAIRFAX  warm and roomy: a round kick, a dark snare with a long tail, loose hats
 *   INDIE    a rounder low kick, a dark woody snare, hats in between
 *   DEAD     the muffled 70s kit: everything damped, short and dark
 *   CORVAIRE vintage and roomy: a ringing high-tuned snare, long toms
 *   GARAGE   short and bright: a tight kick, a cracking snare, very short hats
 * The played kits' "room" is the tails: longer noise, slower networks, a lower TONE. The 16 drums in DRUM_SOUND_NAME
 * order (KICK SNARE TOM L M H RIM CLAP HAT C HAT O CYMB BELL CONGA BONGO L H CLAVE MARAC); the acoustic kits' BELL
 * is a ride. TUNE TONE DECY SNAP as CR78's. Field order: {hz}, {ms}, {g}, drop, nf, nhz, nq, nms, nrise, dk, ng,
 * {sq}, shz, sms, sg, lp, out, bursts */

/* the percussion the boxes share (conga, bongos, clave, maracas), at a TONE */
#define DK_PERC(lp)                                                                                                    \
    {{200, 0}, {150, 0}, {8800, 0}, 4, DLK_NONE, 0, 0, 0, 0, 0, 0, {0, 0}, 0, 0, 0, lp, 2581, 0},                      \
    {{300, 0}, {90, 0}, {12000, 0}, 0, DLK_NONE, 0, 0, 0, 0, 0, 0, {0, 0}, 0, 0, 0, lp, 1839, 0},                      \
    {{420, 0}, {70, 0}, {16800, 0}, 0, DLK_NONE, 0, 0, 0, 0, 0, 0, {0, 0}, 0, 0, 0, lp, 1615, 0},                      \
    {{2450, 0}, {35, 0}, {12250, 0}, 0, DLK_NONE, 0, 0, 0, 0, 0, 0, {0, 0}, 0, 0, 0, 16000, 3519, 0},                  \
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 6000, 71, 70, 12, 0, 8940, {0, 0}, 0, 0, 0, 16000, 4096, 0}
/* toms: one network at hz, ringing ms, falling drop %; a played kit's has a little stick noise */
#define DK_TOM(hz, ms, drop, ng, lp, out)                                                                              \
    {{hz, 0}, {ms, 0}, {5500, 0}, drop, DLK_BP, 900, 80, 40, 0, 0, ng, {0, 0}, 0, 0, 0, lp, out, 0}
#define DK_RIM {{520, 1650}, {18, 10}, {27000, 43000}, 0, DLK_NONE, 0, 0, 0, 0, 0, 0, {0, 0}, 0, 0, 0, 12000, 1341, 0}
#define DK_COWBELL(lp) {{0, 0}, {0, 0}, {0, 0}, 0, DLK_NONE, 0, 0, 0, 0, 0, 0, {562, 845}, 845, 230, 2600, lp, 3422, 0}
/* a played kit's ride: a band of noise and a pair of squares (its bell), long */
#define DK_RIDE(lp) {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 5200, 180, 1500, 0, 1, 1500, {2390, 3460}, 3000, 900, 650, lp, 6200, 0}

static const cr_sound_t DK_505_SOUNDS[16] = {
    {{58, 0}, {60, 0}, {9000, 0}, 40, DLK_BP, 2500, 100, 8, 0, 1, 1800, {0, 0}, 0, 0, 0, 6000, 4400, 0},
    {{185, 330}, {90, 50}, {3000, 2600}, 0, DLK_HP, 2000, 71, 210, 0, 0, 2800, {0, 0}, 0, 0, 0, 5500, 4300, 0},
    DK_TOM(110, 260, 12, 0, 4000, 4253), DK_TOM(150, 230, 12, 0, 4000, 4369), DK_TOM(200, 200, 12, 0, 4000, 4303),
    DK_RIM,
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 1200, 120, 180, 0, 0, 3200, {0, 0}, 0, 0, 0, 9000, 5200, 3},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 7500, 71, 117, 0, 0, 3000, {0, 0}, 0, 0, 0, 16000, 6800, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 7500, 71, 420, 0, 1, 3000, {0, 0}, 0, 0, 0, 16000, 6200, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 8000, 90, 1300, 0, 1, 2600, {0, 0}, 0, 0, 0, 16000, 7000, 0},
    DK_COWBELL(8000),
    DK_PERC(6000),
};
static const cr_sound_t DK_606_SOUNDS[16] = {
    {{50, 0}, {700, 0}, {9000, 0}, 30, DLK_NONE, 0, 0, 0, 0, 1, 0, {0, 0}, 0, 0, 0, 1500, 4400, 0},
    {{230, 420}, {50, 30}, {2200, 1800}, 0, DLK_HP, 4000, 71, 200, 0, 0, 3600, {0, 0}, 0, 0, 0, 9000, 4300, 0},
    DK_TOM(140, 300, 6, 0, 3500, 4253), DK_TOM(190, 280, 6, 0, 3800, 4369), DK_TOM(250, 260, 6, 0, 4200, 4303),
    DK_RIM,
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 1500, 110, 150, 0, 0, 3400, {0, 0}, 0, 0, 0, 12000, 5000, 4},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 8500, 71, 84, 0, 0, 3300, {0, 0}, 0, 0, 0, 16000, 7000, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 8500, 71, 380, 0, 1, 3300, {0, 0}, 0, 0, 0, 16000, 6400, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 7000, 80, 900, 0, 1, 2400, {1190, 1771}, 3600, 500, 900, 16000, 6800, 0},
    DK_COWBELL(8000),
    DK_PERC(7000),
};
static const cr_sound_t DK_707_SOUNDS[16] = {
    {{60, 0}, {40, 0}, {10000, 0}, 70, DLK_BP, 3000, 100, 12, 0, 1, 2600, {0, 0}, 0, 0, 0, 5000, 4600, 0},
    {{170, 280}, {110, 60}, {3400, 2400}, 0, DLK_BP, 2200, 80, 250, 0, 0, 2600, {0, 0}, 0, 0, 0, 8000, 4500, 0},
    DK_TOM(100, 380, 18, 0, 3000, 4253), DK_TOM(140, 340, 18, 0, 3300, 4369), DK_TOM(190, 300, 18, 0, 3600, 4303),
    DK_RIM,
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 1000, 110, 200, 0, 0, 3400, {0, 0}, 0, 0, 0, 9000, 5200, 4},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 8000, 71, 104, 0, 0, 3000, {0, 0}, 0, 0, 0, 16000, 6800, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 8000, 71, 380, 0, 1, 3000, {0, 0}, 0, 0, 0, 16000, 6200, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 7500, 80, 1800, 0, 1, 2700, {0, 0}, 0, 0, 0, 16000, 7200, 0},
    DK_COWBELL(8000),
    DK_PERC(6000),
};
static const cr_sound_t DK_FAIRFAX_SOUNDS[16] = {
    {{62, 0}, {170, 0}, {8000, 0}, 45, DLK_BP, 1800, 90, 40, 0, 1, 1300, {0, 0}, 0, 0, 0, 2500, 4400, 0},
    {{200, 340}, {150, 80}, {3000, 2000}, 0, DLK_BP, 2500, 60, 460, 0, 0, 2600, {0, 0}, 0, 0, 0, 5000, 4400, 0},
    DK_TOM(95, 420, 10, 700, 2500, 4253), DK_TOM(125, 400, 10, 700, 2700, 4369), DK_TOM(165, 380, 10, 700, 3000, 4303),
    DK_RIM,
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 1100, 90, 260, 0, 0, 3200, {0, 0}, 0, 0, 0, 7000, 5000, 3},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 6500, 71, 221, 0, 0, 2600, {0, 0}, 0, 0, 0, 9000, 6000, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 6500, 71, 600, 0, 1, 2600, {0, 0}, 0, 0, 0, 9000, 5600, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 6000, 70, 2400, 0, 1, 2400, {0, 0}, 0, 0, 0, 9000, 6800, 0},
    DK_RIDE(9000),
    DK_PERC(4500),
};
static const cr_sound_t DK_INDIE_SOUNDS[16] = {
    {{50, 0}, {170, 0}, {8500, 0}, 35, DLK_BP, 1600, 90, 30, 0, 1, 1100, {0, 0}, 0, 0, 0, 2200, 4500, 0},
    {{190, 310}, {160, 90}, {3100, 2100}, 0, DLK_BP, 1800, 60, 480, 0, 0, 2200, {0, 0}, 0, 0, 0, 5000, 4500, 0},
    DK_TOM(90, 400, 8, 600, 2400, 4253), DK_TOM(120, 380, 8, 600, 2600, 4369), DK_TOM(160, 360, 8, 600, 2900, 4303),
    DK_RIM,
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 1000, 90, 220, 0, 0, 3000, {0, 0}, 0, 0, 0, 6000, 5000, 3},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 7000, 71, 143, 0, 0, 2700, {0, 0}, 0, 0, 0, 10000, 6200, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 7000, 71, 520, 0, 1, 2700, {0, 0}, 0, 0, 0, 10000, 5800, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 6500, 70, 2000, 0, 1, 2400, {0, 0}, 0, 0, 0, 10000, 6800, 0},
    DK_RIDE(10000),
    DK_PERC(4500),
};
static const cr_sound_t DK_DEAD_SOUNDS[16] = {
    {{48, 0}, {180, 0}, {8500, 0}, 20, DLK_BP, 1200, 90, 20, 0, 1, 900, {0, 0}, 0, 0, 0, 1500, 4700, 0},
    {{170, 280}, {100, 50}, {3200, 2200}, 0, DLK_BP, 2000, 70, 170, 0, 0, 2400, {0, 0}, 0, 0, 0, 6500, 4600, 0},
    DK_TOM(90, 220, 6, 500, 2000, 4253), DK_TOM(120, 200, 6, 500, 2200, 4369), DK_TOM(160, 180, 6, 500, 2400, 4303),
    DK_RIM,
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 1000, 90, 140, 0, 0, 3000, {0, 0}, 0, 0, 0, 5000, 5000, 3},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 7500, 71, 104, 0, 0, 2600, {0, 0}, 0, 0, 0, 8000, 6200, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 7500, 71, 300, 0, 1, 2600, {0, 0}, 0, 0, 0, 8000, 5800, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 6500, 70, 900, 0, 1, 2400, {0, 0}, 0, 0, 0, 7000, 6600, 0},
    DK_RIDE(7000),
    DK_PERC(3500),
};
static const cr_sound_t DK_CORVAIRE_SOUNDS[16] = {
    {{55, 0}, {215, 0}, {8200, 0}, 40, DLK_BP, 1700, 90, 35, 0, 1, 1200, {0, 0}, 0, 0, 0, 2400, 4500, 0},
    {{380, 560}, {140, 70}, {3200, 1800}, 0, DLK_BP, 2200, 60, 330, 0, 0, 2200, {0, 0}, 0, 0, 0, 6500, 4500, 0},
    DK_TOM(105, 460, 10, 700, 2600, 4253), DK_TOM(140, 440, 10, 700, 2800, 4369), DK_TOM(185, 420, 10, 700, 3100, 4303),
    DK_RIM,
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 1100, 90, 240, 0, 0, 3100, {0, 0}, 0, 0, 0, 6000, 5000, 3},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 7000, 71, 124, 0, 0, 2600, {0, 0}, 0, 0, 0, 9000, 6200, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 7000, 71, 560, 0, 1, 2600, {0, 0}, 0, 0, 0, 9000, 5800, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 6000, 70, 2600, 0, 1, 2400, {0, 0}, 0, 0, 0, 9000, 6800, 0},
    DK_RIDE(9000),
    DK_PERC(4500),
};
static const cr_sound_t DK_GARAGE_SOUNDS[16] = {
    {{55, 0}, {180, 0}, {9500, 0}, 55, DLK_BP, 3500, 100, 10, 0, 1, 2000, {0, 0}, 0, 0, 0, 4500, 4500, 0},
    {{310, 520}, {60, 30}, {2800, 2000}, 0, DLK_HP, 2600, 71, 110, 0, 0, 3200, {0, 0}, 0, 0, 0, 6000, 4500, 0},
    DK_TOM(110, 260, 12, 500, 3500, 4253), DK_TOM(150, 240, 12, 500, 3800, 4369), DK_TOM(200, 220, 12, 500, 4200, 4303),
    DK_RIM,
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 1400, 110, 120, 0, 0, 3400, {0, 0}, 0, 0, 0, 10000, 5200, 3},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 8500, 71, 62, 0, 0, 3000, {0, 0}, 0, 0, 0, 16000, 7000, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_HP, 8500, 71, 300, 0, 1, 3000, {0, 0}, 0, 0, 0, 16000, 6400, 0},
    {{0, 0}, {0, 0}, {0, 0}, 0, DLK_BP, 7500, 80, 1200, 0, 1, 2600, {0, 0}, 0, 0, 0, 16000, 7000, 0},
    DK_COWBELL(8000),
    DK_PERC(6000),
};

/* the recipe table a lane kit plays (CR78's own, or BRÜMA's) */
static const cr_sound_t *cr_kit(uint32_t kit)
{
    static const cr_sound_t *const T[] = {DK_505_SOUNDS, DK_606_SOUNDS, DK_707_SOUNDS, DK_FAIRFAX_SOUNDS,
                                          DK_INDIE_SOUNDS, DK_DEAD_SOUNDS, DK_CORVAIRE_SOUNDS, DK_GARAGE_SOUNDS};
    return kit >= DK_505 && kit <= DK_GARAGE ? T[kit - DK_505] : CR_SOUNDS;
}
