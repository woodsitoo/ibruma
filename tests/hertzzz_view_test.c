/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* hertzzz's molecule (firmware/src/mol.c) through the real UI: HOME's chain of tracks, the knobs over it, CHORD's and
 * STRUM's whole views. Checks what is drawn and when it gives way to the settings, in every colourway; with an argument
 * writes the screens as DIR/NAME.ppm. Run: cc -w -Ibuild/gen -Ifirmware/src tests/hertzzz_view_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static const char *out_dir;
static void shot(const char *name)
{
    char path[512];
    FILE *f;
    if (!out_dir) return;
    snprintf(path, sizeof path, "%s/%s.ppm", out_dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n240 240\n255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        uint8_t b[3] = {(uint8_t)((c >> 11) * 255u / 31u), (uint8_t)(((c >> 5) & 63u) * 255u / 63u), (uint8_t)((c & 31u) * 255u / 31u)};
        fwrite(b, 1, 3, f);
    }
    fclose(f);
}
static void draws(uint32_t n) { while (n--) { ui.msg_t = 0; ui_draw(); } }
static uint16_t at(uint32_t x, uint32_t y) { return swap16(host_screen[y * 240u + x]); }
static uint32_t count_of(uint16_t c, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
    uint32_t x, y, n = 0;
    for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) n += at(x, y) == c;
    return n;
}
static void strike(track_t *t, uint32_t i, uint32_t note)
{
    step_t *s = &seq_steps(t)[i];
    memset(s, 0, sizeof *s);
    s->note[0] = (uint8_t)note; s->n = 1; s->time = ST_NOTE; s->vel = 100;
}
static void idle_s(uint32_t ms) { ui.hot_t = 0; fm1_ms += ms; draws(8); }

int main(int argc, char **argv)
{
    int bad = 0;
    uint32_t i, p, k;
    char nm[40];
    track_t *t = &trk[0];
    out_dir = argc > 1 ? argv[1] : 0;
    ui_power_on(); events_block(CTL);
    bad += check("HERTZZZ is the default, INVERTIDA the second of 17", !strcmp(UI_PALETTES[UI_DEFAULT_INDEX].name, "HERTZZZ") &&
                 UI_DEFAULT_INDEX == 0u && !strcmp(UI_PALETTES[1].name, "INVERTIDA") && NELEM(UI_MOL) >= 17u);
    palette_set(UI_DEFAULT_INDEX);
    set_engine_of(t, HOST_SYNTH);
    for (i = 0; i < 16u; i += 4u) strike(&trk[0], i, 60);
    for (i = 0; i < 16u; i++) if (i % 4u < 2u) strike(&trk[1], i, 64);
    strike(&trk[2], 0, 48); strike(&trk[2], 8, 50);
    for (i = 0; i < 16u; i += 2u) strike(&trk[3], i, 42);
    events_block(CTL);
    ui.home = 1; ui.home_pg = 0; ui.force = 1; draws(4); shot("home");
    bad += check("HOME: track 1's hub lime, track 2's white, 3 lime round white, 4 white round lime",
                 at(29, 53) == mol_hub(0) && at(23, 97) == mol_hub(1) && at(36, 141) == mol_hub(2) && at(25, 185) == mol_hub(3) &&
                 mol_hub(0) == mol_col(2) && mol_hub(1) == mol_col(3));
    for (k = 0; k < 4u; k++) {
        song.sel = (uint8_t)k; draws(4);
        snprintf(nm, sizeof nm, "home-sel%u", k + 1u); shot(nm);
    }
    song.sel = 0; trk[1].p[P_MUTE] = 1; song.rec = 4; draws(4); shot("home-mute-rec");
    trk[1].p[P_MUTE] = 0; song.rec = 0;
    {   /* drawn part by part = drawn whole */
        static uint16_t a[240 * 240];
        draws(4); memcpy(a, host_screen, sizeof a); ui.force = 1; draws(2);
        bad += check("  a change drawn alone is the screen drawn whole", !memcmp(a, host_screen, 240u * 206u * 2u));
    }
    turn(EN_K1, 4); draws(2); shot("knobs");
    bad += check("a knob turned: the four knobs' molecule", stage.out && count_of(mol_col(ui.hot_col), 60, 80, 160, 190) > 400u);
    turn(EN_K3, -5); draws(2); shot("knobs-3");
    idle_s(4000);
    bad += check("  left alone: the rows again", !stage.out && at(29, 53) == mol_hub(0));
    /* CHORD */
    t->p[P_VOICE] = V_POLY; t->p[P_SCALE] = 1; t->p[P_ROOT] = 0; t->p[P_CHRD] = CH_SCALE;
    events_block(CTL);
    go_page(GR_CHORD); ui.force = 1; draws(2); shot("chord-in");
    bad += check("CHORD entered: its settings", !mol.full);
    idle_s(5000); shot("chord-rest");
    bad += check("  left alone: the whole view, the asterisk", mol.full && count_of(mol_col(0), 40, 60, 200, 180) > 800u);
    turn(EN_K2, 1); draws(3); shot("chord-list");
    turn(EN_K2, -1); draws(3);
    bad += check("  a knob: the menu again", !mol.full);
    key_down(7); events_block(CTL); draws(8); shot("chord-c");
    bad += check("  a key played: the picture without waiting", mol.full);
    bad += check("  a key: the piano at once, the discs on its keys", count_of(mol_hub(1), 0, 110, 240, 200) > 4000u && count_of(mol_col(0), 0, 110, 240, 200) > 300u);
    key_up(7); events_block(CTL);
    key_down(1); key_down(14); events_block(CTL); draws(8); shot("chord-7");
    key_up(14); key_up(1); events_block(CTL);
    turn(EN_K2, 1); draws(2); shot("chord-knob");
    bad += check("  a knob: the settings at once", !mol.full);
    for (i = 0; i < 200u; i++) { fm1_ms += 40u; draws(1); }     /* (the value list closes) */
    {   /* the asterisk with each kind of chord, and asleep */
        static const struct { uint16_t m; const char *n; uint8_t f; } F[] = {{0x091, "maj", FC_REST}, {0x891, "maj7", FC_REST},
            {0x089, "min", FC_REST}, {0x489, "min7", FC_REST}, {0x491, "dom7", FC_REST}, {0x095, "add9", FC_REST},
            {0x049, "dim", FC_REST}, {0x111, "aug", FC_REST}, {0x0A1, "sus4", FC_REST}, {0x081, "pow", FC_POW}, {0x495, "nine", FC_REST}};
        uint32_t ok = 1;
        for (i = 0; i < NELEM(F); i++) {
            ok &= mol_face_of(F[i].m) == F[i].f;
            chord_last[0].mask = F[i].m; chord_last[0].gen++; chord_last[0].root = (uint8_t)(48u + i);
            for (chord_last[0].n = 0, k = 0; k < 12u; k++) if ((F[i].m >> k) & 1u && chord_last[0].n < CHORD_MAX) chord_last[0].note[chord_last[0].n++] = (uint8_t)(48u + i + k);
            mol_life.quiet = fm1_ms; mol.touch = fm1_ms - 9000u; ui.hot_t = 0;
            for (k = 0; k < 6u; k++) { mol_life.hit = fm1_ms - 60u * k; if (fm1_ms % 3700u < 130u) fm1_ms += 200u; mol_life.quiet = fm1_ms; draws(1);
                snprintf(nm, sizeof nm, "face-%s-%u", F[i].n, k); shot(nm); }
        }
        bad += check("the asterisk: its own face, > < for a power chord alone", ok);
        idle_s(13000); shot("face-sleep");
        bad += check("  asleep after twelve quiet seconds", mol_face.f == FC_SLEEP);
        chord_last[0].n = 0; mol_life.quiet = fm1_ms; draws(2); shot("face-rest"); chord_last[0].n = 3;
    }
    /* STRUM */
    gtr_set[GS_COLOR] = GQ_TRIAD;
    uint32_t on2 = 1;
    t->p[P_CHRD] = CH_OFF;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "PLAY"); i++) {}
    ui.home = 0; ui.page = (uint8_t)i; gtr_set[GS_ON] = 0; ui.force = 1; draws(2); shot("strum-off");
    idle_s(9000);
    bad += check("NOTES: left alone, its picture too", mol.full);
    gtr_set[GS_ON] = 1; gtr_set[GS_PAT] = 0; key_down(7); events_block(CTL); events_block(CTL);
    idle_s(9000); shot("strum-chord");
    bad += check("  on: the neck", mol.full);
    key_up(7); events_block(CTL);
    gtr_set[GS_PAT] = 11; key_down(9); for (i = 0; i < 4u; i++) events_block(CTL);
    idle_s(9000); shot("strum-loto");
    key_up(9); events_block(CTL);
    gtr_set[GS_PAT] = 2; key_down(12); for (i = 0; i < 4u; i++) events_block(CTL);
    idle_s(9000); shot("strum-pattern");
    turn(EN_K2, 1); draws(2); shot("strum-list");
    bad += check("  a knob: its eight rows", !mol.full);
    {   /* the chord's name and, along the foot, where it leads: with a pattern and without */
        uint32_t q, h[3];
        key_up(12); events_block(CTL);
        for (q = 0; q < 3u; q++) {
            uint32_t k2 = q == 1u ? 16u : 7u;                                  /* C, Am; C with no pattern */
            gtr_set[GS_PAT] = q == 2u ? 0 : 2; key_down(k2); for (i = 0; i < 4u; i++) events_block(CTL);
            draws(4); h[q] = 0; for (i = 34u * 240u; i < 74u * 240u; i++) if (i % 240u < 120u) h[q] = h[q] * 33u + (host_screen[i] != swap16(T_BG));
            on2 &= mol.full && count_of(mol_col(0), 20, 208, 60, 238) > 300u;
            key_up(k2); events_block(CTL);
        }
        bad += check("  the chord's name over the pattern, its next chords under it", on2 && h[0] != h[1] && h[0] == h[2]);
        key_down(12);
    }
    key_up(12); gtr_set[GS_ON] = 0; t->p[P_CHRD] = CH_SCALE; events_block(CTL);
    key_down(7); events_block(CTL); key_up(7); events_block(CTL);
    for (p = 0; p < 17u; p++) {
        palette_set(p);
        ui.home = 1; ui.force = 1; idle_s(3000);
        snprintf(nm, sizeof nm, "pal%02u-home", p); shot(nm);
        go_page(GR_CHORD); ui.force = 1; draws(1); idle_s(5000);
        snprintf(nm, sizeof nm, "pal%02u-chord", p); shot(nm);
    }
    palette_set(0);
    {
        static const uint16_t G[] = {GR_ADSR, GR_TRK, GR_SCALE, GR_ROLL, GR_ARP, GR_BROWSE, GR_PATGRID};
        for (i = 0; i < NELEM(G); i++) { go_page(G[i]); ui.force = 1; draws(3); snprintf(nm, sizeof nm, "page-%u", i); shot(nm); }
    }
    {   /* the pages' pictures (ui_vis.c): when they come and go */
        uint32_t q, on = 1, drawn = 1;
        static const char *const PG[] = {"TEMPO", "MIXER", "LFO", "EDIT 1", "PRESETS"};
        gtr_set[GS_ON] = 0; ui.layer = 0; song.playing = 0; pop_close();
        for (q = 0; q < NELEM(PG); q++) {
            for (p = 0; p < NPAGES && !str_eq(PAGES[p].title, PG[q]); p++) {}
            ui.home = 0; ui.page = (uint8_t)p; page_entered(); ui.force = 1; draws(2); on &= !vis.on;
            fm1_ms += 6000u; draws(2); on &= vis.on;
            drawn &= count_of(T_BG, 0, 30, 240, 240) < 50400u - 1500u;
            turn(EN_K2, 1); draws(1); on &= !vis.on; pop_close();
        }
        bad += check("TEMPO MIXER LFO EDIT PRESETS: left alone a picture, a knob: the page", on && drawn);
        for (p = 0; p < NPAGES && !str_eq(PAGES[p].title, "ARP"); p++) {}
        t->p[P_AMODE] = 3; ui.page = (uint8_t)p; page_entered(); draws(2); fm1_ms += 700u;
        song.sel = 0; song.grid = 0; t->p[P_CHRD] = CH_SCALE; draws(1); fm1_ms += 700u;
        events_block(CTL);
        input_on(t, 60, 100); input_on(t, 64, 100); for (q = 0; q < 40u; q++) events_block(CTL);
        draws(2);
        bad += check("ARP: played, the kalimba at once", vis.on && vis.kind == VI_ARP);
        input_off(t, 60); input_off(t, 64); t->p[P_AMODE] = 0; events_block(CTL); draws(1);
        bad += check("  its mode OFF: the page", !vis.on);
        for (q = 0; q < PUNCH_NFX; q++) {               /* the FX layer: one for each effect, none like another */
            static uint32_t seen[PUNCH_NFX]; uint32_t h = 2166136261u, j;
            vis_punch((int32_t)q, (int32_t)q, 0, 210); 
            for (i = 30u * 240u; i < 200u * 240u; i++) h = (h ^ host_screen[i]) * 16777619u;
            for (j = 0; j < q; j++) drawn &= seen[j] != h;
            seen[q] = h;
        }
        bad += check("FX layer: 27 effects, 27 pictures", drawn);
        ui.home = 1; ui.force = 1; draws(2);
    }
    printf("%s\n", bad ? "HERTZZZ VIEW TEST FAILED" : "hertzzz view test passed");
    return bad != 0;
}
