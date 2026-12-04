/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* The FM-1 as an arpeggiating controller for a computer's instrument: a MIDI Track (track 5) in CHRD SCALE with the
 * ARP on, a chord held on the keys. Checks what leaves over USB MIDI: the arp's notes one at a time on the track's
 * channel, in time with the tempo, every chord tone in turn; a chord key added while held (the 9) joins the arp; a
 * pattern (ALBERTI) plays its figure with its accents; HARP runs three octaves; letting go ends it with nothing left
 * hanging. Run: cc -w -Ibuild/gen -Ifirmware/src tests/bruma_arp_test.c -lm && ./a.out [-v] */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

typedef struct { uint32_t at, pkt; } ev_t;
static ev_t ev[4096];
static uint32_t nev, now, verbose;

static void run(uint32_t samples)                     /* audio blocks; USB MIDI drained as a host would */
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
static uint32_t ons(uint32_t from, uint8_t *notes, uint8_t *vels, uint32_t max)   /* note-ons since event from */
{
    uint32_t n = 0;
    for (uint32_t i = from; i < nev && n < max; i++) {
        uint32_t st = (ev[i].pkt >> 8) & 0xFFu, d2 = ev[i].pkt >> 24;
        if ((st & 0xF0u) == 0x90u && d2) { notes[n] = (uint8_t)(ev[i].pkt >> 16); if (vels) vels[n] = (uint8_t)d2; n++; }
    }
    return n;
}
static int held_after(void)                           /* notes on that never got an off */
{
    int on[128] = {0};
    for (uint32_t i = 0; i < nev; i++) {
        uint32_t st = (ev[i].pkt >> 8) & 0xF0u, nt = (ev[i].pkt >> 16) & 127u, d2 = ev[i].pkt >> 24;
        if (st == 0x90u && d2) on[nt]++;
        else if (st == 0x80u || (st == 0x90u && !d2)) on[nt] = 0;
    }
    for (int i = 0; i < 128; i++) if (on[i]) return 1;
    return 0;
}

int main(int argc, char **argv)
{
    int bad = 0;
    uint8_t nt[256], vl[256];
    uint32_t n, i, from, step = 0, chan = 0;
    track_t *t;
    verbose = argc > 1;
    ui_power_on(); usb.config = 1; song.ntrk = 8; events_block(CTL);
    song.sel = 4; t = &trk[4];                        /* track 5: a MIDI Track */
    t->p[P_E0] = 3;                                   /* its channel: 3 */
    t->p[P_CHRD] = CH_SCALE; t->p[P_SCALE] = 1; t->p[P_ROOT] = 0;
    t->p[P_AMODE] = 1; t->p[P_ARATE] = 2; t->p[P_AOCT] = 1;   /* UP, 1/16 */
    song.g[G_BPM] = 120;
    mo_r = mo_w; nev = 0;
    key_down(7);                                      /* C4: C major */
    run(FS * 2u);                                     /* 2 s: 16 sixteenths at 120 BPM */
    n = ons(0, nt, vl, 256);
    for (i = 0; i < nev; i++) chan |= 1u << (((ev[i].pkt >> 8) & 15u));
    if (verbose) { for (i = 0; i < n; i++) printf(" %u", nt[i]); printf("\n"); }
    bad += check("MIDI Track + SCALE + ARP: notes go out one at a time, C E G C E G ...", n >= 12u &&
                 nt[0] == 60 && nt[1] == 64 && nt[2] == 67 && nt[3] == 60 && nt[4] == 64 && nt[5] == 67);
    bad += check("  on the track's channel (3) only", chan == 1u << 2);
    for (i = 1, step = 0; i < nev; i++) {             /* the gaps between note-ons */
        uint32_t st = (ev[i].pkt >> 8) & 0xF0u;
        if (st == 0x90u && (ev[i].pkt >> 24)) { if (step) break; step = ev[i].at; }
    }
    {
        uint32_t a = 0, b = 0, k = 0;
        for (i = 0; i < nev && k < 3u; i++)
            if (((ev[i].pkt >> 8) & 0xF0u) == 0x90u && (ev[i].pkt >> 24)) { if (k == 1u) a = ev[i].at; if (k == 2u) b = ev[i].at; k++; }
        bad += check("  in time: a sixteenth at 120 BPM apart (125 ms, within a block)",
                     b > a && (b - a) + CTL >= FS / 8u && (b - a) <= FS / 8u + CTL);
    }
    from = nev;
    key_down(2);                                      /* SCALE's 9 (G3) added while held: D joins */
    run(FS * 2u);
    n = ons(from, nt, vl, 256);
    {
        int d = 0;
        for (i = 0; i < n; i++) d |= nt[i] == 74;
        bad += check("  the 9 pressed while held: D (74) joins the arp", d);
    }
    key_up(2);
    from = nev;
    t->p[P_AMODE] = 7;                                /* ALBERTI: low high mid high */
    run(FS);
    n = ons(from, nt, vl, 256);
    {
        uint32_t k;                                   /* find the figure's start: the accented low note */
        for (k = 0; k + 4u < n && !(nt[k] == 60 && vl[k] >= 105); k++);
        bad += check("  ALBERTI: C G E G, the C accented",
                     k + 4u <= n && nt[k] == 60 && nt[k + 1u] == 67 && nt[k + 2u] == 64 && nt[k + 3u] == 67 && vl[k] > vl[k + 1u]);
    }
    from = nev;
    t->p[P_AMODE] = 17;                               /* HARP: three octaves up */
    run(FS * 2u);
    n = ons(from, nt, vl, 256);
    {
        uint32_t top = 0;
        for (i = 0; i < n; i++) if (nt[i] > top) top = nt[i];
        bad += check("  HARP: runs up three octaves (to G6)", top == 67u + 24u);
    }
    key_up(7);
    run(FS / 2u);
    bad += check("  let go: the arp stops, no note left on", !held_after() && !t->arp_note);
    /* track 1 (a sound of its own) with the ARP: its arp goes out over MIDI too, not the chord held */
    song.sel = 0; t = &trk[0];
    t->p[P_CHRD] = CH_SCALE; t->p[P_SCALE] = 1; t->p[P_ROOT] = 0;
    t->p[P_AMODE] = 1; t->p[P_ARATE] = 2; t->p[P_AOCT] = 1;
    from = nev;
    key_down(7);
    run(FS);
    n = ons(from, nt, vl, 256);
    bad += check("track 1 + ARP: MIDI out plays the arp, C E G C .. (not the chord at once)", n >= 6u &&
                 nt[0] == 60 && nt[1] == 64 && nt[2] == 67 && nt[3] == 60);
    {
        uint32_t most = 0, on = 0;                    /* never more than one note on at a time */
        for (i = from; i < nev; i++) {
            uint32_t st = (ev[i].pkt >> 8) & 0xF0u;
            if (st == 0x90u && (ev[i].pkt >> 24)) on++; else if (st == 0x80u && on) on--;
            if (on > most) most = on;
        }
        bad += check("  one note at a time", most == 1u);
    }
    key_up(7);
    run(FS / 4u);
    bad += check("  let go: nothing left on", !held_after());
    t->p[P_AMODE] = 0;
    from = nev;
    key_down(7);
    run(CTL * 4u);
    n = ons(from, nt, vl, 256);
    bad += check("track 1, ARP off: the chord goes out whole (C E G)", n == 3u && nt[0] == 60 && nt[1] == 64 && nt[2] == 67);
    t->p[P_AMODE] = 1;                                /* the ARP turned on while the chord is held .. */
    run(FS / 2u);
    key_up(7);
    t->p[P_AMODE] = 0;
    run(FS / 4u);
    bad += check("  ARP switched on while held, then let go: every note ended", !held_after());
    printf("%s\n", bad ? "BRUMA ARP TEST FAILED" : "bruma arp test passed");
    return bad != 0;
}
