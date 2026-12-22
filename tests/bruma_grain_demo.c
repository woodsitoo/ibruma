/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* GRAIN (eng_grain.c) through the real engine and effects: each source grows (checks it is whole, in time, loud
 * enough, never clipping), then each preset plays a botánica progression (Cmaj9 Am9 Fmaj9 G6/9, chords held,
 * reverb), checked heard and never clipping. Writes DIR/src_NAME.wav (the raw sources) and DIR/NN_NAME.wav.
 * Measures the CPU of growing and of the grains (host instructions, rough). Run:
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src tests/bruma_grain_demo.c -lm && ./a.out DIR */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <time.h>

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
static FILE *wopen(const char *dir, const char *name)
{
    char path[512];
    FILE *w;
    if (!dir) return 0;
    snprintf(path, sizeof path, "%s/%s.wav", dir, name);
    if ((w = fopen(path, "wb"))) wav_hdr(w, 0);
    return w;
}
static void wclose(FILE *w)
{
    if (!w) return;
    uint32_t bytes = (uint32_t)ftell(w) - 44u;
    fseek(w, 0, SEEK_SET);
    wav_hdr(w, bytes / 4u);
    fclose(w);
}
static void fresh(uint32_t preset)
{
    memset(trk, 0, sizeof trk); trk_voices_bind();
    eng_state_reset();
    host_tracks_init();
    host_preset(T, 8u, preset);
    T->p[P_RESERVED34] = 30;                              /* chorus, delay, reverb sends */
    T->p[P_RESERVED35] = 26;
    T->p[P_RESERVED36] = 70;
}

int main(int argc, char **argv)
{
    static const uint8_t PROG[4][4] = {{48, 64, 71, 74}, {45, 60, 67, 71}, {41, 57, 64, 67}, {43, 59, 64, 69}};
    const char *dir = argc > 1 ? argv[1] : 0;
    int bad = 0;
    uint32_t s, pi, i, k;
    /* the sources: grown whole, in how many blocks, how loud */
    for (s = 0; s < GB_NSRC; s++) {
        gb_part_t *P;
        uint32_t blocks = 0, pk = 0;
        double r2 = 0;
        clock_t c0;
        fresh(0);
        T->p[P_E0] = (int16_t)s;
        P = gb_part_of(T);
        c0 = clock();
        while (P->made < GB_LEN && blocks < 5000u) { grain_block(T); blocks++; }
        double ms = (double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC;
        for (i = 0; i < GB_LEN; i++) {
            uint32_t a = (uint32_t)(GB_DEC[P->src[i]] < 0 ? -GB_DEC[P->src[i]] : GB_DEC[P->src[i]]);
            if (a > pk) pk = a;
            r2 += (double)GB_DEC[P->src[i]] * GB_DEC[P->src[i]];
        }
        double pkdb = 20.0 * log10(pk / 32768.0 + 1e-9), rdb = 10.0 * log10(r2 / GB_LEN / (32768.0 * 32768.0) + 1e-12);
        int ok = P->made == GB_LEN && blocks * CTL * 1000u / FS < 500u && pkdb < -0.3 && pkdb > -12.0 && rdb > -32.0;
        printf("source %-6s grown in %3u blocks (%3u ms of audio, host %.2f ms), peak %6.1f dB, rms %6.1f dB  %s\n",
               GB_SRC_NAMES[s], blocks, blocks * CTL * 1000u / FS, ms, pkdb, rdb, ok ? "ok" : "FAIL");
        bad += !ok;
        if (dir) {                                         /* the raw source, at 22050 Hz, as a WAV of 44100: twice */
            char nm[32];
            snprintf(nm, sizeof nm, "src_%s", GB_SRC_NAMES[s]);
            FILE *w = wopen(dir, nm);
            for (i = 0; w && i < GB_LEN; i++) { wav_put(w, GB_DEC[P->src[i]], GB_DEC[P->src[i]]); wav_put(w, GB_DEC[P->src[i]], GB_DEC[P->src[i]]); }
            wclose(w);
        }
    }
    /* the presets */
    for (pi = 0; pi < NELEM(GRAIN_PRESETS); pi++) {
        char nm[40];
        FILE *w;
        clock_t c0;
        snprintf(nm, sizeof nm, "%02u_", pi);
        for (i = 0; GRAIN_PRESETS[pi].name[i] && i < 30u; i++)
            nm[3 + i] = GRAIN_PRESETS[pi].name[i] == ' ' ? '_' : GRAIN_PRESETS[pi].name[i];
        nm[3 + i] = 0;
        fresh(pi);
        for (i = 0; i < 600u; i++) grain_block(T);        /* (grown: as after picking it) */
        w = wopen(dir, nm);
        peak = 0; sum2 = 0; count = 0;
        c0 = clock();
        for (k = 0; k < 4u; k++) {
            for (i = 0; i < 4u; i++) trk_note_on(T, PROG[k][i], 92);
            render(w, FS * 5u / 2u);
            for (i = 0; i < 4u; i++) trk_note_off(T, PROG[k][i]);
        }
        render(w, FS * 3u);
        double ms = (double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC;
        wclose(w);
        double pk = 20.0 * log10((double)peak / 32768.0 + 1e-9), r = 10.0 * log10(sum2 / (count ? count : 1) / (32768.0 * 32768.0) + 1e-12);
        int ok = pk < -0.5 && pk > -16.0 && r > -40.0;
        printf("preset %-11s rms %6.1f dB  peak %6.1f dB  (host %.0f ms for 13 s)  %s\n", GRAIN_PRESETS[pi].name, r, pk,
               ms, ok ? "ok" : "FAIL");
        bad += !ok;
    }
    printf("%s\n", bad ? "BRUMA GRAIN FAILED" : "bruma grain passed");
    return bad != 0;
}
