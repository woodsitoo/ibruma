/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's drum kits (drum_kits.c) through the real DRUM engine: every kit's 16 drums each heard, never clipping;
 * then a beat per kit (kick, snare, hats; a fill on the toms, a crash) written as DIR/NN_KIT.wav. Run:
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src tests/bruma_kits_demo.c -lm && ./a.out [DIR] */
#define main hostsim_main
#include "hostsim.c"
#undef main

static track_t *const T = &trk[3];
static int32_t peak;
static void render(FILE *w, uint32_t frames)
{
    static int32_t o[2 * CTL];
    for (uint32_t i = 0; i < frames; i += CTL) {
        mix_block(o, CTL);
        for (uint32_t j = 0; j < 2u * CTL; j++) { int32_t a = o[j] < 0 ? -o[j] : o[j]; if (a > peak) peak = a; }
        if (w) for (uint32_t j = 0; j < CTL; j++) wav_put(w, o[2 * j], o[2 * j + 1]);
    }
}
static void fresh(uint32_t preset)
{
    memset(trk, 0, sizeof trk); trk_voices_bind();
    eng_state_reset();
    host_tracks_init();
    host_preset(T, ENGI_DRUM, preset);
}
int main(int argc, char **argv)
{
    static const uint8_t GM16[16] = {36, 38, 41, 45, 48, 37, 39, 42, 46, 49, 56, 63, 61, 60, 75, 70};
    const char *dir = argc > 1 ? argv[1] : 0;
    int bad = 0;
    uint32_t pi, d, step;
    for (pi = 0; pi < ENGINES[ENGI_DRUM]->npresets; pi++) {
        const preset_t *pr = &ENGINES[ENGI_DRUM]->presets[pi];
        uint32_t quiet = 0;
        if (pr->e[0] < DK_505) continue;
        for (d = 0; d < 16u; d++) {                       /* each drum alone */
            fresh(pi); render(0, CTL * 8u);
            peak = 0;
            trk_note_on(T, GM16[d], 110); render(0, FS / 4u); trk_note_off(T, GM16[d]); render(0, FS / 4u);
            if (peak < 600) { quiet++; printf("  %s: drum %u (note %u) quiet (peak %d)\n", pr->name, d, GM16[d], peak); }
            if (peak >= 32767) { printf("  %s: drum %u clips\n", pr->name, d); bad++; }
        }
        fresh(pi); render(0, CTL * 8u);
        FILE *w = 0;
        if (dir) { char p[512]; snprintf(p, sizeof p, "%s/%02u_%s.wav", dir, pi, pr->name); for (char *c = p + strlen(dir); *c; c++) if (*c == ' ') *c = '_'; if ((w = fopen(p, "wb"))) wav_hdr(w, 0); }
        peak = 0;
        for (step = 0; step < 32u; step++) {             /* 2 bars at 100 BPM, 16ths */
            uint32_t s = step % 16u;
            if (s == 0 || s == 6 || s == 10) trk_note_on(T, 36, 115);
            if (s == 4 || s == 12) trk_note_on(T, 38, 110);
            if (step == 31) trk_note_on(T, 39, 100);
            if (s % 2 == 0 && !(step == 30)) trk_note_on(T, s == 14 ? 46 : 42, s % 4 ? 70 : 95);
            if (step >= 28 && step < 31) trk_note_on(T, step == 28 ? 48 : step == 29 ? 45 : 41, 105);
            render(w, FS * 60u / 100u / 4u);
        }
        trk_note_on(T, 36, 120); trk_note_on(T, 49, 110);
        render(w, FS * 2u);
        if (w) { uint32_t b = (uint32_t)ftell(w) - 44u; fseek(w, 0, SEEK_SET); wav_hdr(w, b / 4u); fclose(w); }
        double pk = 20.0 * log10(peak / 32768.0 + 1e-9);
        int ok = !quiet && peak < 32767 && pk > -14.0;
        printf("%-9s beat peak %6.1f dB, all 16 drums heard: %s  %s\n", pr->name, pk, quiet ? "no" : "yes", ok ? "ok" : "FAIL");
        bad += !ok;
    }
    printf("%s\n", bad ? "BRUMA KITS FAILED" : "bruma kits passed");
    return bad != 0;
}
