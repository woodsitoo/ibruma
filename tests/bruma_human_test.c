/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* STRUM HUMAN (chord.c): a chord pressed again and again on track 1 in CHRD SCALE, heard over MIDI out. Each press
 * rolls its strings over 4..42 ms (no two presses alike), each string with its own velocity, the whole press its own
 * loudness; DOWN mostly low to high, now and then an upstroke; every note ends. -v prints the presses.
 * Run: cc -O1 -w -Ibuild/gen -Ifirmware/src tests/bruma_human_test.c -lm && ./a.out [-v] */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

typedef struct { uint32_t at, pkt; } ev_t;
static ev_t ev[8192];
static uint32_t nev, now;
static void run(uint32_t samples)
{
    for (uint32_t s = 0; s < samples; s += CTL) {
        events_block(CTL);
        now += CTL;
        while (mo_r != mo_w) {
            if (nev < NELEM(ev)) ev[nev++] = (ev_t){now, midi_out_q[mo_r % 64u]};
            mo_r++;
        }
    }
}

int main(int argc, char **argv)
{
    int bad = 0, verbose = argc > 1;
    track_t *t;
    uint32_t p, i, presses = 40, ups = 0, spans[64], vsum[64], distinct = 0, ok_span = 1, ok_vel = 1, ok_n = 1, varied = 0;
    ui_power_on(); usb.config = 1; events_block(CTL);
    song.sel = 0; t = &trk[0];
    t->p[P_CHRD] = CH_SCALE; t->p[P_SCALE] = 1; t->p[P_ROOT] = 0; t->p[P_AMODE] = 0;
    t->p[P_STRUM] = 8; t->p[P_STROKE] = 0;
    song.g[G_BPM] = 120;
    bad += check("STRUM's last value is HUMAN", str_eq(N_STRUM[8], "HUMAN") && NELEM(N_STRUM) == 9u);
    for (p = 0; p < presses; p++) {
        uint32_t from = nev, first = 0, last = 0, n = 0, nt[8], vl[8];
        key_down(6); key_down(7);                    /* C4 with the 9: C E G D, four strings */
        run(FS / 5u);
        for (i = from; i < nev; i++) {
            uint32_t st = (ev[i].pkt >> 8) & 0xF0u, d2 = ev[i].pkt >> 24;
            if (st == 0x90u && d2 && n < 8u) {
                if (!n) first = ev[i].at;
                last = ev[i].at;
                nt[n] = (ev[i].pkt >> 16) & 127u; vl[n] = d2; n++;
            }
        }
        key_up(7); key_up(6);
        run(FS / 10u);
        ok_n &= n == 4u;
        spans[p] = (last - first) * 1000u / FS;      /* ms */
        ok_span &= spans[p] <= 46u;
        vsum[p] = 0;
        for (i = 0; i < n; i++) { ok_vel &= vl[i] >= 70u && vl[i] <= 127u; vsum[p] += vl[i]; }
        for (i = 1; i < n; i++) varied |= vl[i] != vl[0];
        if (n == 4u && nt[0] > nt[3]) ups++;
        if (verbose) {
            printf("press %2u: %2u ms ", p, spans[p]);
            for (i = 0; i < n; i++) printf(" %u/%u", nt[i], vl[i]);
            printf("\n");
        }
    }
    for (p = 1; p < presses; p++) distinct += spans[p] != spans[p - 1u] || vsum[p] != vsum[p - 1u];
    {
        uint32_t lo = 999, hi = 0, vlo = 999, vhi = 0;
        for (p = 0; p < presses; p++) {
            if (spans[p] < lo) lo = spans[p]; if (spans[p] > hi) hi = spans[p];
            if (vsum[p] < vlo) vlo = vsum[p]; if (vsum[p] > vhi) vhi = vsum[p];
        }
        bad += check("HUMAN: every press plays all four strings", ok_n);
        bad += check("  rolled like a hand: 0..46 ms first to last, some tight, some slow", ok_span && lo <= 12u && hi >= 20u);
        bad += check("  each string its own velocity, all 70..127", ok_vel && varied);
        bad += check("  no two presses in a row alike (time or touch)", distinct >= presses - 3u);
        bad += check("  presses louder and softer", vhi - vlo >= 12u);
        bad += check("  DOWN: mostly low to high, now and then an upstroke", ups >= 1u && ups <= presses / 3u);
    }
    {
        int on[128] = {0}, left = 0;
        for (i = 0; i < nev; i++) {
            uint32_t st = (ev[i].pkt >> 8) & 0xF0u, nt = (ev[i].pkt >> 16) & 127u, d2 = ev[i].pkt >> 24;
            if (st == 0x90u && d2) on[nt]++; else if (st == 0x80u || st == 0x90u) on[nt] = 0;
        }
        for (i = 0; i < 128u; i++) left |= on[i] != 0;
        bad += check("  every note ended", !left);
    }
    t->p[P_STRUM] = 0;                                /* OFF: the chord at once, velocity 100 */
    {
        uint32_t from = nev, n = 0, same = 1;
        key_down(7); run(CTL * 2u);
        for (i = from; i < nev; i++)
            if (((ev[i].pkt >> 8) & 0xF0u) == 0x90u && (ev[i].pkt >> 24)) { n++; same &= (ev[i].pkt >> 24) == 100u; }
        key_up(7); run(CTL * 4u);
        bad += check("STRUM OFF: the chord at once, as before", n == 3u && same);
    }
    printf("%s\n", bad ? "BRUMA HUMAN TEST FAILED" : "bruma human test passed");
    return bad != 0;
}
