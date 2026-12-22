/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio) */
/* Adapted from Felucca's metronome (1.1). The time signature's beats (meter.c), with an
 * accented downbeat. A decaying sine at 1760/1320 Hz sounds only at the DAC,
 * after effects and USB capture, at its own level (CLICK LEVEL 0..100 %, apart from MASTER and the mixer).
 * Preferences are device settings; seq.c requests the regular and count-in beats. */
enum { CLICK_OFF, CLICK_REC, CLICK_ON };
static volatile uint8_t click_req;          /* seq.c: 1 a beat, 2 the bar's first; the next block starts it */
/* the magic circle (s, c: a sine and its quadrature) at k = 2 sin(pi f / FS), Q15; env Q15, decaying 1/256 a sample */
#define CLICK_K_DOWN 8195                    /* 1760 Hz */
#define CLICK_K_BEAT 6154                    /* 1320 Hz */
#define CLICK_AMP 16384                      /* the circle's amplitude */
#define CLICK_GAIN_FULL 8192                 /* Q12 at 100 %: the downbeat's peak at DAC full scale (Q15) */
static struct { int32_t s, c, k, env, g; } clk;

/* hertzzz: the panel's own sounds (SETTINGS > UI SOUNDS): a tick a detent of a knob, a short knock a button. Here with
 * the metronome, so only the DAC has them: not the USB audio, a take or the effects. They follow MASTER. The main loop asks
 * (ui_input.c, panel.c), the next block starts it; a tick still at its start is not started again (a fast spin) */
#define UIS_TICK_K 9768                      /* 2100 Hz */
#define UIS_KNOCK_K 4199                     /* 900 Hz */
static volatile uint8_t uis_req, uis_on = 1;
static struct { int32_t s, c, k, env, nenv, dec, g, ng, rng; } uis;
static volatile uint32_t uis_t;              /* fm1_ms of the panel's last touch (ui_vis.c: a page left alone) */
static void uis_ask(uint32_t what) { uis_t = fm1_ms; if (uis_on && uis_req < what) uis_req = (uint8_t)what; }   /* 1 a tick, 2 a knock */
static __attribute__((noinline)) void uis_render(int32_t *out, uint32_t n)
{
    uint32_t i, q = uis_req;
    if (q) {
        uis_req = 0;
        if (q == 2u || uis.env < 1 << 20) {
            int32_t m = (int32_t)song.master_q12;
            m = m > 4096 ? 4096 : m < 0 ? 0 : m;
            uis.s = 0;
            uis.c = 16384;
            uis.k = q == 2u ? UIS_KNOCK_K : UIS_TICK_K;
            uis.dec = q == 2u ? 111 : 312;
            uis.env = 32767 << 8;
            uis.nenv = q == 2u ? 32767 << 8 : 0;
            uis.g = (q == 2u ? 6900 : 3860) * m / 2048;     /* (the circle is half of Q15) */
            uis.ng = 1930 * m / 2048;
            if (!uis.rng) uis.rng = 0x1234567;
        }
    }
    if (uis.env <= 256) return;
    for (i = 0; i < n; i++) {
        int32_t v, l, r, e = uis.env >> 8;
        uis.s += (uis.k * uis.c) >> 15;
        uis.c -= (uis.k * uis.s) >> 15;
        v = (((uis.s * e) >> 15) * uis.g) >> 15;
        uis.env -= ((e * uis.dec) >> 7) + 16;
        if (uis.env < 0) uis.env = 0;
        if (uis.nenv > 256) {
            int32_t ne = uis.nenv >> 8;
            uis.rng = (int32_t)((uint32_t)uis.rng * 1664525u + 1013904223u);
            v += (((uis.rng >> 17) * ne >> 15) * uis.ng) >> 14;
            uis.nenv -= ((ne * 371) >> 7) + 16;
        }
        l = out[2u * i] + v;
        r = out[2u * i + 1u] + v;
        out[2u * i] = l > 32767 ? 32767 : l < -32767 ? -32767 : l;
        out[2u * i + 1u] = r > 32767 ? 32767 : r < -32767 ? -32767 : r;
    }
}

/* add the click to one block of DAC samples (stereo Q15, after the master): out of line, a loop only while it sounds */
static __attribute__((noinline)) void click_render(int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t s, c, k, env, g;
    if (click_req) {
        uint32_t down = click_req == 2u;
        clk.s = 0;                                  /* (from 0: no step at the start) */
        clk.c = CLICK_AMP;
        clk.k = down ? CLICK_K_DOWN : CLICK_K_BEAT;
        clk.env = 32767;
        clk.g = (int32_t)((settings_click_level > 100u ? 100u : settings_click_level) * CLICK_GAIN_FULL / 100u) >> (down ? 0 : 1);
                                                    /* Q12: the downbeat x1, a beat x0.5 (-6 dB) */
        click_req = 0;
    }
    if (clk.env <= 0)
        return;
    s = clk.s; c = clk.c; k = clk.k; env = clk.env; g = clk.g;
    for (i = 0; i < n; i++) {
        int32_t v, l, r;
        s += (k * c) >> 15;
        c -= (k * s) >> 15;
        v = (((s * env) >> 15) * g) >> 12;
        env -= (env >> 8) + 1;
        if (env < 0)
            env = 0;
        l = out[2u * i] + v;
        r = out[2u * i + 1u] + v;
        out[2u * i] = l > 32767 ? 32767 : l < -32767 ? -32767 : l;
        out[2u * i + 1u] = r > 32767 ? 32767 : r < -32767 ? -32767 : r;
    }
    clk.s = s; clk.c = c; clk.env = env;
}
