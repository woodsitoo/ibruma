/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's FM6 presets (tools/gen_fm6_patches.py BRUMA, F25..) playing chords through the real engine and
 * effects: the lo-fi ones a I vi IV V progression (C Am F G, sevenths on the keys), the ambient ones long held
 * chords with more reverb, the bass its roots. Checks each is loud enough to hear next to the factory's TINE EP
 * and never clips; writes DIR/NN_NAME.wav to listen to.
 * Run: cc -O2 -w -Ibuild/gen -Ifirmware/src tests/bruma_presets_demo.c -lm && ./a.out DIR */
#define main hostsim_main
#include "hostsim.c"
#undef main

static track_t *const T = &trk[0];
static int32_t peak;
static double sum2;
static uint32_t count;

static void render(FILE *w, uint32_t frames)
{
    static int32_t o[2 * CTL];
    for (uint32_t i = 0; i < frames; i += CTL) {
        mix_block(o, CTL);
        for (uint32_t j = 0; j < 2u * CTL; j++) {
            int32_t a = o[j] < 0 ? -o[j] : o[j];
            if (a > peak) peak = a;
            sum2 += (double)o[j] * o[j];
            count++;
        }
        if (w)
            for (uint32_t j = 0; j < CTL; j++) wav_put(w, o[2 * j], o[2 * j + 1]);
    }
}

static void chord(FILE *w, const uint8_t *n, uint32_t k, uint32_t hold)
{
    uint32_t i;
    for (i = 0; i < k; i++) trk_note_on(T, n[i], 96);
    render(w, hold);
    for (i = 0; i < k; i++) trk_note_off(T, n[i]);
}

/* one preset: its progression; returns the RMS in dBFS of what sounded (peak in *pk) */
static double play(const char *dir, uint32_t pi, double *pk)
{
    static const uint8_t POP[4][4] = {{60, 64, 67, 71}, {57, 60, 64, 67}, {53, 57, 60, 64}, {55, 59, 62, 65}};
    static const uint8_t AMB[3][4] = {{48, 55, 64, 71}, {45, 52, 60, 67}, {41, 48, 57, 64}};
    static const uint8_t BASS[4] = {36, 33, 29, 31};
    const preset_t *pr = &ENG_FM6.presets[pi];
    uint32_t amb = pi >= 30u && pi <= 34u, bass = pr->mono, s, i;
    char path[512], nm[32];
    FILE *w = 0;
    for (i = 0; pr->name[i] && i < 31u; i++) nm[i] = pr->name[i] == ' ' ? '_' : pr->name[i];
    nm[i] = 0;
    if (dir) {
        snprintf(path, sizeof path, "%s/%02u_%s.wav", dir, pi, nm);
        w = fopen(path, "wb");
        if (w) wav_hdr(w, 0);
    }
    memset(trk, 0, sizeof trk); trk_voices_bind();
    eng_state_reset();
    host_tracks_init();
    host_preset(T, ENGI_FM6, pi);
    T->p[P_RESERVED34] = amb ? 40 : 36;                  /* chorus, delay, reverb sends: ambient wetter */
    T->p[P_RESERVED35] = amb ? 34 : 16;
    T->p[P_RESERVED36] = amb ? 80 : 34;
    peak = 0; sum2 = 0; count = 0;
    for (s = 0; s < (amb ? 3u : 4u); s++) {
        if (bass) chord(w, &BASS[s], 1, FS * 3u / 4u), chord(w, &BASS[s], 1, FS * 3u / 4u);
        else if (amb) chord(w, AMB[s], 4, FS * 3u);
        else chord(w, POP[s], 4, FS * 3u / 2u);
    }
    render(w, FS * 3u);                                   /* the tails */
    if (w) {
        uint32_t bytes = (uint32_t)ftell(w) - 44u;
        fseek(w, 0, SEEK_SET);
        wav_hdr(w, bytes / 4u);
        fclose(w);
    }
    *pk = 20.0 * log10((double)peak / 32768.0 + 1e-9);
    return 10.0 * log10(sum2 / (count ? count : 1) / (32768.0 * 32768.0) + 1e-12);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : 0;
    double pk, ref = play(0, 0, &pk), r;                   /* TINE EP, the factory's, through the same chords */
    int bad = 0;
    printf("presets: TINE EP (reference) rms %.1f dB\n", ref);
    for (uint32_t pi = 24; pi < 24u + FM6_NBRUMA; pi++) {
        r = play(dir, pi, &pk);
        int ok = pk < -0.5 && pk > -12.0 && r > ref - 18.0;   /* no clipping; heard (plucks decay: their peak) */
        printf("presets: %-11s rms %6.1f dB  peak %6.1f dB  %s\n", ENG_FM6.presets[pi].name, r, pk, ok ? "ok" : "FAIL");
        bad += !ok;
    }
    printf("%s\n", bad ? "BRUMA PRESETS FAILED" : "bruma presets passed");
    return bad != 0;
}
