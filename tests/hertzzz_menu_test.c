/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* The buttons' menus: what each opens and in what order; SCL > PLAY (NOTES, CHORD, STRUM); ARP and PLAY held; GLOBAL,
 * SYSTEM and WEIGHTS in HOME's menu. Run: cc -O1 -w -Ibuild/gen -Ifirmware/src tests/hertzzz_menu_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int round_is(uint32_t b, const char *const *want)     /* taps from HOME: these pages, then the first again */
{
    uint32_t i;
    int ok = 1;
    memset(ui.fam_last, 0, sizeof ui.fam_last);
    go_home();
    for (i = 0; want[i]; i++) { press(b); ok &= !ui.home && str_eq(cur_page()->title, want[i]); }
    press(b);
    return ok && str_eq(cur_page()->title, want[0]);
}
#define P(...) (const char *const[]){__VA_ARGS__, 0}

int main(void)
{
    int bad = 0, ok;
    uint32_t i;
    track_t *t;
    ui_power_on(); events_block(CTL); keys_plain(); song.sel = 0; t = &trk[0];
    bad += check("SCL: PLAY SCL LIST", round_is(B_SCL, P("PLAY", "SCL", "LIST")));
    bad += check("ENV: ENV, ENV DEST", round_is(B_ENV, P("ENV", "ENV DEST")));
    bad += check("LFO: LFO, LFO 2, LFO DEST, MOD", round_is(B_LFO, P("LFO", "LFO 2", "LFO DEST", "MOD")));
    bad += check("EDIT: PRESETS, EDIT 1, EDIT 2, VOICE", round_is(B_EDIT, P("PRESETS", "EDIT 1", "EDIT 2", "VOICE")));
    bad += check("GLO: MIXER, TEMPO", round_is(B_GLO, P("MIXER", "TEMPO")));
    bad += check("SAVE: PROJECT, USER", round_is(B_SAVE, P("PROJECT", "USER")));
    bad += check("ARP: ARP, ARP 2", round_is(B_ARP, P("ARP", "ARP 2")));
    bad += check("SEQ: NOTES, PATTERN, PATTERNS, SONG", round_is(B_SEQ, P("NOTES", "PATTERN", "PATTERNS", "SONG")));
    go_home(); memset(ui.fam_last, 0, sizeof ui.fam_last); press(B_SCL); events_block(CTL);
    bad += check("PLAY in NOTES: one row", list_on() && list_n(list_on()) == 1u);
    turn(EN_K1, 1); events_block(CTL);
    bad += check("  a detent: CHORD in SCALE, its five rows", t->p[P_CHRD] == CH_SCALE && !gtr_set[GS_ON] && list_n(list_on()) == 6u);
    turn(EN_K1, 1); events_block(CTL);
    bad += check("  another: STRUM alone, in that scale, its seven", !t->p[P_CHRD] && gtr_set[GS_ON] && gt_mode[0] == CH_SCALE && list_n(list_on()) == 8u);
    turn(EN_K1, -1); events_block(CTL); ok = t->p[P_CHRD] == CH_SCALE && !gtr_set[GS_ON];
    turn(EN_K1, -1); events_block(CTL);
    bad += check("  and back: CHORD, NOTES", ok && !t->p[P_CHRD] && !gtr_set[GS_ON]);
    {   /* NOTES names what the keys make, keeps it once let go; no scale: a chord leads on in its own key */
        static const struct { uint32_t keys; const char *name; } N[] = {{1u << 7 | 1u << 11 | 1u << 14, "c"}, {1u << 4 | 1u << 7 | 1u << 11 | 1u << 14, "am7"},
            {1u << 11 | 1u << 14 | 1u << 19, "c/e"}, {1u << 9, "d"}, {1u << 7 | 1u << 9, "c d"}};
        uint32_t k;
        t->p[P_AMODE] = 0; events_block(CTL);
        for (i = 0, ok = 1; i < NELEM(N); i++) {
            for (k = 0; k < 27u; k++) if ((N[i].keys >> k) & 1u) { key_down(k); events_block(CTL); frame(); }
            ok &= mol.full && str_eq(mol_hand.name, N[i].name);
            for (k = 0; k < 27u; k++) if ((N[i].keys >> k) & 1u) { key_up(k); events_block(CTL); frame(); }
            ok &= str_eq(mol_hand.name, N[i].name);
        }
        bad += check("PLAY in NOTES: the chord the keys make, its name kept", ok);
        bad += check("  a triad on each degree of C", mol_triad(0xAB5, 0) == 0x91u && mol_triad(0xAB5, 2) == 0x89u && mol_triad(0xAB5, 11) == 0x49u);
    }
    go_home(); t->p[P_AMODE] = 0; hold(B_ARP); ok = t->p[P_AMODE] != 0; hold(B_ARP);
    bad += check("ARP held: on, off, wherever one is", ok && !t->p[P_AMODE] && ui.home);
    settings_click = CLICK_OFF; hold(B_PLAY); ok = settings_click == CLICK_ON; hold(B_PLAY);
    bad += check("PLAY held: the metronome on, off", ok && settings_click == CLICK_OFF);
    transport_req = 2; events_block(CTL);
    for (i = 0, ok = 1; i < 3u; i++) {
        static const char *const W[] = {"GLOBAL", "SYSTEM", "WEIGHTS 2"};
        hold(B_HOME); ok &= ui.menu == 1; ui.menu_sel = (uint8_t)(MI_GLOBAL + i); press(B_OCTUP);
        ok &= !ui.menu && !ui.home && str_eq(cur_page()->title, W[i]);
        press(B_OCTDN); ok &= ui.home;
    }
    bad += check("HOME's menu: GLOBAL, SYSTEM, WEIGHTS; OCT- leaves", ok);
    puts(bad ? "HERTZZZ MENU TEST FAILED" : "hertzzz menu test passed");
    return bad != 0;
}
