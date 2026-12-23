/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* SCL > STRUM (guitar.c) heard: C G Am F played on the keys as a guitarist would, through the real engine and
 * effects: strummed by hand (ALT), then the patterns POP, TRAVIS, BALLAD (RING), FUNK (sevenths), ROCK (POWER, PALM).
 * Checks every section sounds and never clips; writes DIR/strum_N_NAME.wav. Run:
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src tests/bruma_strum_demo.c -lm && ./a.out [DIR] [PRESET] */
#define main hostsim_main
#include "hostsim.c"
#undef main
static void key_down(uint32_t k) { fm1_in.notes |= 1u << k; keyboard_block(); }
static void key_up(uint32_t k) { fm1_in.notes &= ~(1u << k); keyboard_block(); }

static track_t *T;
static int32_t peak;
static FILE *w;
static void render(uint32_t frames)
{
    static int32_t o[2 * CTL];
    for (uint32_t i = 0; i < frames; i += CTL) {
        mix_block(o, CTL);
        for (uint32_t j = 0; j < 2u * CTL; j++) { int32_t a = o[j] < 0 ? -o[j] : o[j]; if (a > peak) peak = a; }
        if (w) for (uint32_t j = 0; j < CTL; j++) wav_put(w, o[2 * j], o[2 * j + 1]);
    }
}
static uint32_t beat(void) { return FS * 60u / (uint32_t)song.g[G_BPM]; }
static const uint8_t PROG[4] = {7, 14, 16, 12};       /* C G Am F (the scale's I V vi IV) */
static void bars(const uint8_t *roots, const uint8_t *types, uint32_t n)
{
    for (uint32_t b = 0; b < n; b++) {
        if (types && types[b] < 99u) key_down(types[b]);
        key_down(roots[b]);
        render(beat() * 4u - CTL * 2u);
        key_up(roots[b]);
        if (types && types[b] < 99u) key_up(types[b]);
        render(CTL * 2u);
    }
}
static int section(const char *dir, uint32_t i, const char *name)
{
    char p[512];
    if (w) { uint32_t b = (uint32_t)ftell(w) - 44u; fseek(w, 0, SEEK_SET); wav_hdr(w, b / 4u); fclose(w); w = 0; }
    if (!name) return 0;
    if (dir) { snprintf(p, sizeof p, "%s/strum_%u_%s.wav", dir, i, name); if ((w = fopen(p, "wb"))) wav_hdr(w, 0); }
    peak = 0;
    return 1;
}
static int done(const char *name)
{
    int ok = peak > 2000 && peak < 32767;
    printf("%-8s peak %6.1f dB  %s\n", name, 20.0 * log10(peak / 32768.0 + 1e-9), ok ? "ok" : "FAIL");
    return !ok;
}
int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : 0, *want = argc > 2 ? argv[2] : "NYLON";
    uint32_t pi, b;
    int bad = 0;
    memset(trk, 0, sizeof trk); trk_voices_bind(); eng_state_reset(); host_tracks_init();
    song.sel = 0; T = &trk[0];
    for (pi = 0; pi < ENGINES[8]->npresets && !str_eq(ENGINES[8]->presets[pi].name, want); pi++) {}
    if (pi < ENGINES[8]->npresets) host_preset(T, 8u, pi);
    gtr_set[GS_COLOR] = GQ_TRIAD; T->p[P_SCALE] = 1; T->p[P_ROOT] = 0; T->p[P_CHRD] = CH_OFF; T->p[P_AMODE] = 0;
    song.g[G_BPM] = 92;
    gtr_set[GS_ON] = 1;
    render(CTL * 8u);

    section(dir, 1, "BY_HAND");                      /* by hand: eighths, down and up (ALT) */
    gtr_set[GS_STROKE] = 2;
    for (b = 0; b < 4u; b++)
        for (uint32_t e = 0; e < 8u; e++) {
            key_down(PROG[b]);
            render(beat() / 2u - CTL * 4u);
            key_up(PROG[b]);
            render(CTL * 4u);
        }
    render(beat());
    bad += done("BY HAND");
    gtr_set[GS_STROKE] = 0;

    section(dir, 2, "POP");   gtr_set[GS_PAT] = 3; bars(PROG, 0, 4); render(beat()); bad += done("POP");
    section(dir, 3, "TRAVIS"); gtr_set[GS_PAT] = 9; bars(PROG, 0, 4); render(beat()); bad += done("TRAVIS");
    section(dir, 4, "BALLAD"); gtr_set[GS_PAT] = 8; gtr_set[GS_DAMP] = 1; bars(PROG, 0, 4); render(beat() * 2u);
    bad += done("BALLAD");
    gtr_set[GS_DAMP] = 0;
    {
        static const uint8_t R[4] = {16, 9, 14, 7}, TY[4] = {2, 2, 2, 2};   /* Am7 Dm7 G7 Cmaj7 */
        static const uint8_t TY2[4] = {2, 2, 2, 4};
        (void)TY2;
        section(dir, 5, "FUNK"); gtr_set[GS_PAT] = 6;
        for (b = 0; b < 4u; b++) {                    /* (G7: MAJ + m7 keys) */
            if (b == 2u) key_down(5);
            key_down(TY[b]); key_down(R[b]); render(beat() * 4u - CTL * 2u); key_up(R[b]); key_up(TY[b]);
            if (b == 2u) key_up(5);
            render(CTL * 2u);
        }
        render(beat()); bad += done("FUNK");
    }
    {
        static const uint8_t R[4] = {11, 7, 9, 14};   /* E5 C5 D5 G5 */
        section(dir, 6, "ROCK"); gtr_set[GS_PAT] = 5; gtr_set[GS_SHAPE] = 2; bars(R, 0, 4); render(beat());
        bad += done("ROCK");
    }
    for (uint32_t v = 0; v < 2u; v++) {               /* LOTO, LOTO 2: F# major over a capo at 2, two bars of 6/8 each */
        static const uint8_t R[4] = {18, 8, 13, 8};   /* Bmaj7 (7 held) C# F# C# */
        song.g[G_BPM] = 130; T->p[P_ROOT] = 6;
        gtr_set[GS_SHAPE] = 0; gtr_set[GS_CAPO] = 2; gtr_set[GS_PAT] = (int16_t)(11u + v);
        section(dir, 7u + v, v ? "LOTO_2" : "LOTO");
        for (b = 0; b < 8u; b++) {
            if (b % 4u == 0u) key_down(2);
            key_down(R[b % 4u]); render(beat() * 6u - CTL * 2u); key_up(R[b % 4u]);
            if (b % 4u == 0u) key_up(2);
            render(CTL * 2u);
        }
        render(beat()); bad += done(v ? "LOTO 2" : "LOTO");
    }
    for (uint32_t v = 0; v < NELEM(GT_HAND); v++) {   /* the R&B ones, each with its hand: IV iii vi ii */
        static const uint8_t R[4] = {12, 11, 16, 9}, H[5] = {GS_SHAPE, GS_SPEED, GS_STROKE, GS_DAMP, GS_COLOR};
        uint32_t q = str_len(GT_PAT[GT_SOUL + v]) == 12u ? 3u : 4u;
        song.g[G_BPM] = 72; T->p[P_ROOT] = 0; gtr_set[GS_CAPO] = 0;
        for (b = 0; b < 5u; b++) gtr_set[H[b]] = GT_HAND[v][b];
        gtr_set[GS_PAT] = (int16_t)(GT_SOUL + v);
        section(dir, 9u + v, N_GPAT[GT_SOUL + v]);
        for (b = 0; b < 4u; b++) { key_down(R[b]); render(beat() * q - CTL * 2u); key_up(R[b]); render(CTL * 2u); }
        render(beat()); bad += done(N_GPAT[GT_SOUL + v]);
    }
    section(dir, 0, 0);
    printf("%s\n", bad ? "STRUM DEMO FAILED" : "strum demo: all sections ok");
    return bad != 0;
}
