/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's chord view (firmware/src/bruma_view.c) through the real UI: CHRD SCALE in C major, a progression played
 * on the keys, the CHORD page drawn frame by frame. Checks the view moves (frames differ), stays inside the panel,
 * takes the role's colour (I rest, V tension), and the previous chord is kept; with an argument writes every
 * frame as DIR/bv_NNN.ppm (tools: make a GIF). Run: cc -w -Ibuild/gen -Ifirmware/src tests/bruma_view_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static const char *bv_dir;
static uint32_t bv_frame;
static void bv_dump(void)
{
    char path[512];
    FILE *f;
    if (!bv_dir) return;
    snprintf(path, sizeof path, "%s/bv_%03u.ppm", bv_dir, bv_frame);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n240 240\n255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint16_t c = (uint16_t)((host_screen[i] >> 8) | (host_screen[i] << 8));
        uint8_t b[3] = {(uint8_t)((c >> 11) * 255u / 31u), (uint8_t)(((c >> 5) & 63u) * 255u / 63u), (uint8_t)((c & 31u) * 255u / 31u)};
        fwrite(b, 1, 3, f);
    }
    fclose(f);
}
static void bv_frames(uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) { ui_draw(); bv_dump(); bv_frame++; }
}
static uint16_t px(uint32_t x, uint32_t y) { return (uint16_t)((host_screen[y * 240u + x] >> 8) | (host_screen[y * 240u + x] << 8)); }

int main(int argc, char **argv)
{
    int bad = 0;
    static uint16_t a[240 * 240], b0[240 * 240];
    track_t *t;
    /* the progression: keys from F3 (0); C4 7, D4 9, F4 12, G4 14, A4 16, B4 18; SCALE's 7 is F3, key 0: sel 1 */
    static const struct { uint8_t key, sel; } PROG[] = {{7, 0}, {16, 0}, {12, 0}, {14, 1}, {7, 0}, {9, 1}, {14, 0}, {18, 0}, {7, 0}};
    bv_dir = argc > 1 ? argv[1] : 0;
    ui_power_on();
    t = &trk[0];
    set_engine_of(t, HOST_SYNTH);
    palette_set(UI_DEFAULT_INDEX);
    t->p[P_VOICE] = V_POLY; t->p[P_SCALE] = 1; t->p[P_ROOT] = 0; t->p[P_CHRD] = CH_SCALE;
    events_block(CTL);                                       /* (the engine switched, as the audio would) */
    go_page(GR_CHORD);
    ui.force = 1;
    bv_frames(12);                                              /* nothing played: the Ü at rest */
    {
        uint32_t x, y, lit = 0;
        for (y = 84 + 40; y < 84 + 84; y++) for (x = 100; x < 140; x++) lit += px(x, y) == T_TEXT;
        bad += check("at rest: the Ü in the middle (white), no creature", lit > 200u && bv_morph == 0u);
    }
    for (uint32_t s = 0; s < NELEM(PROG); s++) {
        if (PROG[s].sel) key_down(PROG[s].sel - 1u);       /* (sel: the chord key + 1) */
        key_down(PROG[s].key);
        bv_frames(14);                                          /* held: the Ü turns into the chord */
        if (s == 0u) memcpy(b0, host_screen, sizeof b0);        /* C (I): rest */
        if (s == 3u) {                                          /* G7: its name at the top left of the panel */
            uint32_t x, y, ink = 0;
            for (y = 84 + 4; y < 84 + 24; y++) for (x = 10; x < 60; x++) ink += px(x, y) == T_TEXT;
            bad += check("  while it sounds: the chord's name over the view", ink > 20u);
        }
        if (s == 3u) memcpy(a, host_screen, sizeof a);          /* G7 (V): tension */
        key_up(PROG[s].key);
        if (PROG[s].sel) key_up(PROG[s].sel - 1u);
        bv_frames(s + 1u == NELEM(PROG) ? 40u : 6u);           /* let go: back towards the Ü */
    }
    bad += check("  let go: back to the Ü", bv_morph == 0u);
    bad += check("BRÜMA view: the last chord kept, the one before too (C after B dim)",
                 chord_last[0].root % 12u == 0u && chord_prev[0].root % 12u == 11u);
    ui_draw();
    {
        static uint16_t b[240 * 240];
        memcpy(b, host_screen, sizeof b);
        ui_draw(); ui_draw();
        bad += check("  it moves at rest too (the Ü breathes): two frames apart differ", memcmp(b, host_screen, sizeof b) != 0);
    }
    {   /* the creature's middle in its role's colour: I rest (track 2's), V tension (track 4's) */
        uint16_t rest = bv_rgb(255, 208, 64), tense = bv_rgb(255, 128, 40);   /* C major yellow, G7 orange */
        uint16_t mid = (uint16_t)((b0[(84 + 62) * 240 + 120] >> 8) | (b0[(84 + 62) * 240 + 120] << 8)), mid5 = (uint16_t)((a[(84 + 62) * 240 + 120] >> 8) | (a[(84 + 62) * 240 + 120] << 8));
        bad += check("  colours by emotion: C major's core yellow, G7's orange", mid == rest && mid5 == tense);
    }
    printf("%s\n", bad ? "BRUMA VIEW TEST FAILED" : "bruma view test passed");
    return bad != 0;
}
