/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* SCL > LIST (firmware/src/ui_guide.c) and SCL > NOTES through the real UI: SCL pressed until LIST, its four tabs
 * (KNOB 1) and rows (KNOB 2, PRESETS), the chords spelt in the track's key, the chord keys each needs, the
 * progressions' out-of-scale marks, sharps and flats. With an argument writes screens as DIR/NAME.ppm.
 * Run: cc -O1 -w -Ibuild/gen -Ifirmware/src tests/bruma_guide_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static const char *gd_dir;
static void gd_dump(const char *name)
{
    char path[512];
    FILE *f;
    if (!gd_dir) return;
    snprintf(path, sizeof path, "%s/%s.ppm", gd_dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n240 240\n255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint16_t c = (uint16_t)((host_screen[i] >> 8) | (host_screen[i] << 8));
        uint8_t b[3] = {(uint8_t)((c >> 11) * 255u / 31u), (uint8_t)(((c >> 5) & 63u) * 255u / 63u), (uint8_t)((c & 31u) * 255u / 31u)};
        fwrite(b, 1, 3, f);
    }
    fclose(f);
}

static void frames_n(uint32_t n) { while (n--) frame(); }
static void name_of(char *b, uint32_t root, uint32_t m) { chord_name(b, root, m); }

int main(int argc, char **argv)
{
    int bad = 0;
    track_t *t;
    char b[16];
    uint32_t m3, m7, m9, i, k;
    int32_t root;
    gd_dir = argc > 1 ? argv[1] : 0;
    ui_power_on();
    t = &trk[0];
    palette_set(UI_DEFAULT_INDEX);
    t->p[P_SCALE] = 1; t->p[P_ROOT] = 0; t->p[P_CHRD] = CH_SCALE;
    /* SCL pressed again and again reaches LIST */
    for (i = 0; i < 6u && cur_page()->graph != GR_GUIDE; i++) press(B_SCL);
    bad += check("SCL again and again: LIST, one of SCL's pages", !ui.home && cur_page()->graph == GR_GUIDE);
    frames_n(2);
    gd_dump("1_iconos");
    bad += check("LIST opens on the icons", gd.tab == GT_ICONS);
    turn(EN_K2, 4); frames_n(2);
    gd_dump("2_iconos_empuje");
    bad += check("  KNOB 2: the rows (Empuje, the dominant 7)", gd.row[GT_ICONS] == 4u && bv_kind(GD_ICON[4].m) == BK_PULL);
    for (i = 0; i < NELEM(GD_ICON); i++)
        bad += check("  each icon's row shows its own kind", bv_kind(GD_ICON[i].m) == i);
    turn(EN_K1, 1); frames_n(2);
    gd_dump("3_acordes_C");
    bad += check("KNOB 1: Acordes, C major's seven degrees", gd.tab == GT_CHORDS && gd_rows(GT_CHORDS) == 7u);
    root = gd_degree(t, 1, &m3, &m7, &m9);
    name_of(b, (uint32_t)root, m9);
    bad += check("  ii in C: D, Dm7, Dm9", root % 12 == 2 && m7 == GM_M7 && str_eq(b, "Dm9"));
    bad += check("  ..its keys in SCALE: 7 + 9 (the scale gives the minor third)",
                 gd_keys(t, root, m9) == (1u << CSS_7 | 1u << CSS_9));
    root = gd_degree(t, 2, &m3, &m7, &m9);
    bad += check("  iii: Em7, no 9 (F is a b9)", m7 == GM_M7 && !m9);
    root = gd_degree(t, 6, &m3, &m7, &m9);
    name_of(b, (uint32_t)root, m7);
    bad += check("  vii: Bm7b5", str_eq(b, "Bm7b5"));
    root = gd_degree(t, 0, &m3, &m7, &m9);
    name_of(b, (uint32_t)root, m9);
    bad += check("  I: Cmaj9, keys 7 + 9", str_eq(b, "Cmaj9") && gd_keys(t, root, m9) == (1u << CSS_7 | 1u << CSS_9));
    bad += check("  G11 (7 9 11), Csus2, D7sus4, C6/9: their SCALE keys",
                 gd_keys(t, 67, 0x425u) == (1u << CSS_7 | 1u << CSS_9 | 1u << CSS_11) &&
                 gd_keys(t, 60, 0x085u) == 1u << CSS_SUS2 && gd_keys(t, 62, 0x4A1u) == (1u << CSS_7 | 1u << CSS_SUS4) &&
                 gd_keys(t, 60, 0x215u) == (1u << CSS_9 | 1u << CSS_13));
    bad += check("  E7 in C (outside: SCALE+ / KEYS) shows MAJ + m7", gd_keys(t, 64, GM_DOM7) == (1u << CSEL_MAJ | 1u << CSEL_M7));
    events_block(CTL);
    key_down(0); key_down(2); key_down(9);           /* SCALE's 7 + 9 held, D4: Dm9 sounds */
    for (i = 0; i < 6u; i++) { events_block(CTL); frame(); }
    gd_dump("3b_acordes_tocando_Dm9");
    bad += check("  playing Dm9: Acordes jumps to ii, its Dm9 cell lit", gd.row[GT_CHORDS] == 1u && gd_is_now(t, 62, GM_M9));
    turn(EN_K2, 3); frames_n(1);
    bad += check("  ..and KNOB 2 still scrolls while it sounds", gd.row[GT_CHORDS] == 4u);
    turn(EN_K1, 1); frames_n(2);
    gd_dump("4_jazz_tocando_Dm9");
    bad += check("  Jazz: the ii-V-I's Dm9 is the one sounding", gd_is_now(t, 62 + 12, GM_M9));
    key_up(9); key_up(2); key_up(0);
    for (i = 0; i < 40u; i++) { events_block(CTL); frame(); }
    bad += check("  let go: nothing lit", !gd_is_now(t, 62, GM_M9));
    turn(EN_K1, -1); frames_n(1);
    turn(EN_K1, 1); frames_n(2);
    gd_dump("4_jazz");
    bad += check("Jazz: ii-V-I in C all in the scale",
                 gd_in_scale(t, 2, GM_M9) && gd_in_scale(t, 7, GM_DOM9) && gd_in_scale(t, 0, GM_MAJ9));
    bad += check("  backdoor's Bb7: outside (+)", !gd_in_scale(t, 10, GM_DOM7));
    turn(EN_PRESET, 6); frames_n(2);
    gd_dump("5_jazz_menor");
    bad += check("  PRESETS turns the rows too: the minor ii-V-i", gd.row[GT_JAZZ] == 6u);
    bad += check("  ..in C major on the relative minor A", gd_tonic(t, &GD_JAZZ[6]) == 9u);
    turn(EN_K1, 1); frames_n(2);
    gd_dump("6_rnb");
    bad += check("R&B: neo-soul's Am9 in C", gd_in_scale(t, 9, GM_M9));
    /* another key: Eb minor (natural), flats by AUTO */
    t->p[P_SCALE] = 2; t->p[P_ROOT] = 3;
    turn(EN_K2, 6); frames_n(2);
    gd_dump("7_rnb_Ebm_groove");
    bad += check("  in Eb minor the minor groove sits on Eb", gd_tonic(t, &GD_RNB[6]) == 3u);
    name_of(b, 63, GM_M9);
    bad += check("  AUTO NOTES in Eb minor: flats (Ebm9)", str_eq(b, "Ebm9"));
    turn(EN_K1, -1); turn(EN_K1, -1); frames_n(2);
    gd_dump("8_acordes_Ebm");
    root = gd_degree(t, 0, &m3, &m7, &m9);
    name_of(b, (uint32_t)root, m3);
    bad += check("  Acordes follow the scale: i = Ebm", str_eq(b, "Ebm"));
    /* NOTES in SCL's list: sharps */
    press(B_OCTDN); frames_n(1);
    for (i = 0; i < 6u && !(cur_page()->graph == GR_SCALE && list_on()); i++) press(B_SCL);
    bad += check("SCL's list", list_on() != 0);
    {
        const list_t *l = list_on();
        for (k = 0; l && k < list_n(l) && !str_eq(list_at(l, k)->page, "SCL NOTES"); k++) {}
        bad += check("  NOTES is one of its rows", l && k < list_n(l));
        while (l && lst.row < k) turn(EN_K2, 1);
        frames_n(2);
        gd_dump("9_scl_notes_auto");
        turn(EN_K1, 1); frames_n(2);
        gd_dump("10_scl_notes_sharp");
        bad += check("  KNOB 1 there: # (sharps)", note_accid == ACC_SHARP);
        name_of(b, 63, GM_M9);
        bad += check("  ..Ebm9 now D#m9", str_eq(b, "D#m9"));
        turn(EN_K1, 1);
        bad += check("  ..then b: C# is Db everywhere", note_accid == ACC_FLAT && (name_of(b, 61, GM_MAJ), str_eq(b, "Db")));
        turn(EN_K1, -2);
        bad += check("  ..and AUTO again", note_accid == ACC_AUTO);
    }
    {   /* saved with the device's settings */
        static persist_t p;
        note_accid = ACC_FLAT;
        settings_export(&p);
        note_accid = ACC_AUTO;
        bad += check("NOTES saved with the device (b) and read back", settings_import(&p, (int)sizeof p) && note_accid == ACC_FLAT);
        bad += check("  LIGHTS kept beside it", (p.ext.lights & 0xFFu) <= LIGHTS_N);
        note_accid = ACC_AUTO;
    }
    printf(bad ? "bruma guide test FAILED (%d)\n" : "bruma guide test passed\n", bad);
    return bad != 0;
}
