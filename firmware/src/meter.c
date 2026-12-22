/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* The time signature (SEQ > TEMPO KNOB 4, TIME): song_sig, one of SIG[] (params.c). Included by song_chain.c. The bar it makes
 * is the metronome's (a click a beat, an eighth in x/8, the first higher), the count-in's, STRUM's, CAPTURE's, a song's
 * rests' and the patterns': turned, every pattern that is whole bars long keeps as many bars, of the new length
 * (sig_set), as many as fit in NSTEP. A step stays what DIV says and BPM counts quarters. Steps past the new end are
 * kept, silent, and come back with the longer bar. Saved in a project and the template on the wire of G_LOAD (an
 * action's cell, never read before; SIG_WIRE marks it): one without it is in 4/4. */
#define SIG_WIRE 0x5100
static volatile uint32_t bar_pos;                       /* clock units into the bar */
static uint8_t sig_len[NTRK][NPAT], sig_bars[NTRK][NPAT];  /* the length sig_set gave a pattern, the bars it stands for
                                                         * (more than fit in one meter come back in the next) */
static uint32_t sig_i(void) { return (uint32_t)song_sig % NELEM(SIG); }
static uint32_t sig_beats(void) { return SIG[sig_i()].n; }
static uint32_t sig_beat_units(void) { return MIDI_BEAT_UNITS * 4u / SIG[sig_i()].d; }
static uint32_t sig_bar_units(void) { return sig_beats() * sig_beat_units(); }
static uint32_t sig_beat(void) { return bar_pos / sig_beat_units() % sig_beats(); }   /* the beat of the bar, 0.. */
/* the bar in steps of div, 0 when it is not whole */
static uint32_t sig_steps(uint32_t div)
{
    uint32_t p = seq_div_samples(div), b = sig_bar_units();
    return p && b % p == 0u ? b / p : 0u;
}
/* n units on: 0, 1 a beat starts, 2 a bar */
static uint32_t bar_tick(uint32_t n)
{
    uint32_t u = sig_beat_units(), bar = sig_bar_units(), was = bar_pos / u, at = bar_pos + n, wrap = 0;
    while (at >= bar) { at -= bar; wrap = 1; }
    bar_pos = at;
    return wrap ? (at < u ? 2u : 1u) : at / u != was;
}
static void sig_put_wire(int16_t *g) { g[G_LOAD] = (int16_t)(SIG_WIRE | (int32_t)sig_i()); }
static void sig_take_wire(const int16_t *g)
{
    uint32_t v = (uint32_t)(uint16_t)g[G_LOAD], i = v & 0xFFu;
    song_sig = (int16_t)((v & 0xFF00u) == SIG_WIRE && i < NELEM(SIG) ? i : SIG_44);
    memset(sig_len, 0, sizeof sig_len);
}
/* track k's patterns from the meter `from` to the song's */
static void sig_refit(uint32_t k, uint32_t from)
{
    uint32_t b, f, to = sig_i();
    for (b = 0; b < NPAT; b++) {
        uint32_t len, div, old, now, bars;
        f = pattern_guard();
        len = (uint32_t)pattern_timing(k, b, 0); div = (uint32_t)pattern_timing(k, b, 1);
        song_sig = (int16_t)from; old = sig_steps(div);
        song_sig = (int16_t)to; now = sig_steps(div);
        if (len && old && now && now <= NSTEP && len % old == 0u) {
            bars = sig_len[k][b] == len && sig_bars[k][b] ? sig_bars[k][b] : len / old;
            sig_bars[k][b] = (uint8_t)bars;
            len = now * (bars * now > NSTEP ? NSTEP / now : bars);
            sig_len[k][b] = (uint8_t)len;
            if (b == trk[k].pattern) trk[k].p[P_SLEN] = (int16_t)len;
            if (pattern_stage[k].bank == b) pattern_stage[k].data.timing[0] = (int16_t)len;
            pattern_timings[k][b][0] = (int16_t)len;
        }
        pattern_unguard(f);
    }
}
static void sig_set(uint32_t s)
{
    uint32_t from = sig_i(), k, f, p;
    if (s >= NELEM(SIG) || s == from) return;
    song_sig = (int16_t)s;
    for (k = 0; k < NTRK; k++) sig_refit(k, from);
    f = pattern_guard();                                /* the bar where track 1 is in its pattern */
    p = trk[0].seq_pos < 0x7FFFFFFFu ? trk[0].seq_idx * seq_div_samples((uint32_t)trk[0].p[P_SDIV]) + trk[0].seq_pos : 0u;
    bar_pos = p % sig_bar_units();
    pattern_unguard(f);
}
