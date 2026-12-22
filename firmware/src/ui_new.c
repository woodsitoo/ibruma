/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio) */
/* NEW SONG (SAVE > PROJECT, KNOB 1 past TMPL: NEW, then LOAD's OCT+): a new project from the template (none saved:
 * the power-on sounds), every pattern empty, in two screens. KEY: KNOB 1 ROOT, 2 SCALE, 3 TEMPO. ROLES: KNOB k track
 * k's role: -- (no track), KEEP (the template's sound) or DRUMS BASS CHORDS LEAD PAD: the first sound of that category,
 * unless the template's sound already is one. The tracks with a role are the song's, in their order (the template's
 * KEEP, the others --; without a template all four KEEP). OCT+ next / create, OCT- back / cancel. Stopped only: the
 * base loads like a project */
static void template_key(uint32_t *root, uint32_t *scale, int32_t *bpm);   /* project.c */
static uint32_t template_tracks(void);
static int track_remove(uint32_t k);                                       /* tracks.c */
static void track_blank(uint32_t k);
static int32_t accel(uint32_t role, int32_t s, int32_t range);            /* ui_input.c */
static void project_new_blank(void);
static int project_dirty(void);
enum { NR_NONE, NR_KEEP, NR_DRUMS, NR_BASS, NR_CHORDS, NR_LEAD, NR_PAD, NR_N };
static const char *const NR_NAME[NR_N] = {"--", "KEEP", "DRUMS", "BASS", "CHORDS", "LEAD", "PAD"};
static const uint8_t NR_CAT[NR_N] = {CAT_NONE, CAT_NONE, CAT_DRUM, CAT_BASS, CAT_KEYS, CAT_LEAD, CAT_PAD};
static struct {
    uint8_t on;                                     /* 0 closed, 1 KEY, 2 ROLES */
    uint8_t root, scale, role[NPART];                 /* (the parts: a new song's MIDI-only tracks come later) */
    int16_t bpm;
} nw;
static int new_on(void) { return nw.on != 0; }
static void new_close(void) { if (nw.on) { nw.on = 0; ui.new_active=0; ui.force = 1; } }
static void new_open(void)
{
    ui.new_active=1;
    uint32_t r = (uint32_t)TSEL->p[P_ROOT], s = (uint32_t)TSEL->p[P_SCALE];
    int32_t b = song.g[G_BPM];
    template_key(&r, &s, &b);                       /* (the template's, when there is one) */
    memset(&nw, 0, sizeof nw);
    for (uint32_t k = 0; k < template_tracks() && k < NPART; k++)
        nw.role[k] = NR_KEEP;                       /* (the others: --) */
    nw.root = (uint8_t)r;
    nw.scale = (uint8_t)s;
    nw.bpm = (int16_t)b;
    nw.on = 1;
    ui.force = 1;
}

/* the first sound of role r's category (its LIST order; DRUMS: the DRUM engine's first kit): its source, *k;
 * USER_NONE: none */
static uint32_t new_role_sound(uint32_t r, uint32_t *k)
{
    uint32_t i, total, src;
    if (r == NR_DRUMS) {
        *k = 0;
        return ENGI_DRUM;
    }
    for (i = 0; i < NELEM(CAT_ORDER) && CAT_ORDER[i] != NR_CAT[r]; i++)
        ;
    if (i == NELEM(CAT_ORDER))
        return USER_NONE;
    list_scan(LM_CAT + i, 0xFFFFFFFFu, 0, 0, &src, k, &total);
    return total ? src : USER_NONE;
}
/* the base loaded: each role's sound (selected track k meanwhile: the loads are the selected track's), the key, tempo */
static void new_create(void)
{
    uint32_t k, sel;
    if (transport_busy()) { ui_message("STOP FIRST"); return; }
    if (template_used()) template_load();
    else project_new_blank();
    song.ntrk = NPART;                              /* (every part's place: the roles say which stay) */
    sel = song.sel % NPART;
    undo_depth++;                                   /* (no undo levels: a new project) */
    for (k = 0; k < NPART; k++) {
        uint32_t src, kk, cs, ck;
        track_t *t = &trk[k];
        if (nw.role[k] <= NR_KEEP)
            continue;
        song.sel = (uint8_t)k;
        cur_entry(&cs, &ck);
        if (entry_cat(cs, ck) == NR_CAT[nw.role[k]])
            continue;                               /* the template's sound is one already */
        if ((src = new_role_sound(nw.role[k], &kk)) == USER_NONE)
            continue;
        if (src == USER_NATIVE_P5 || src == USER_NATIVE_FM || src == USER_NATIVE_CZ)
            native_load(src_engine(src, kk), kk, k);
        else if (src == USER_GENERAL)
            up_load(kk);
        else {
            if (src != t->eng_req) set_engine_of(t, src);
            apply_preset_to(t, kk);
        }
    }
    undo_depth--;
    song.sel = (uint8_t)sel;
    for (k = NPART; k-- > 0u;) {                    /* the places with no role: the last ones empty, one between moves */
        if (nw.role[k] != NR_NONE || trk_n() < 2u)  /* the tracks after down (one track stays) */
            continue;
        if (k + 1u == trk_n()) {
            track_blank(k);
            song.ntrk = (uint8_t)k;
        } else {
            track_remove(k);
        }
    }
    if (song.sel >= trk_n())
        song.sel = 0;
    for (k = 0; k < NTRK; k++)
        trk[k].p[P_ROOT] = (int16_t)nw.root;
    TSEL->p[P_SCALE] = (int16_t)nw.scale;
    scale_share(TSEL);
    song.g[G_BPM] = nw.bpm;
    undo_clear();
    nw.on = 0; ui.new_active = 0;
    go_home();
    sync_reload = 1;
    ui_message("NEW SONG");
}

/* OCT+ next / create, OCT- back / cancel; KNOB 1..4 the screen's; HOME tapped: cancel */
static void new_input(uint32_t oct, int home_tap)
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        int32_t s = panel_enc(EN_K1 + k);
        if (!s) continue;
        ui.hot_col = (uint8_t)k;
        ui.hot_t = 40;
        if (nw.on == 1) {
            if (k == 0u) nw.root = (uint8_t)clamp((int32_t)nw.root + (s > 0 ? 1 : -1), TP[P_ROOT].min, TP[P_ROOT].max);
            else if (k == 1u) nw.scale = (uint8_t)clamp((int32_t)nw.scale + (s > 0 ? 1 : -1), 0, SCALE_TOTAL - 1);
            else if (k == 2u) nw.bpm = (int16_t)clamp(nw.bpm + accel(EN_K1 + k, s, GP[G_BPM].max - GP[G_BPM].min), GP[G_BPM].min, GP[G_BPM].max);
        } else {
            nw.role[k] = (uint8_t)clamp((int32_t)nw.role[k] + (s > 0 ? 1 : -1), 0, NR_N - 1);
        }
    }
    if (home_tap)
        new_close();
    else if (oct & 2u) {
        if (nw.on == 1) { nw.on = 2; ui.force = 1; }
        else new_create();
    } else if (oct & 1u) {
        if (nw.on == 2) { nw.on = 1; ui.force = 1; }
        else new_close();
    }
}

/* the scale in a word or two: "Natural minor" -> "Minor" (big: "minor", after the root) */
static void new_scale_word(char *b, uint32_t n, int small)
{
    const char *t = SCALE_TITLE[nw.scale % SCALE_TOTAL];
    if (!memcmp(t, "Natural ", 8))
        t += 8;
    str_cpy(b, t, n);
    if (small && b[0] >= 'A' && b[0] <= 'Z') b[0] = (char)(b[0] + 32);
    if (!small && b[0] >= 'a' && b[0] <= 'z') b[0] = (char)(b[0] - 32);
}
/* a sound's name as words: "FUNK BASS II" -> "Funk Bass II" (two letters or fewer kept: II, EP) */
static void new_words(char *d, const char *s, uint32_t n)
{
    uint32_t i, w = 0;
    str_cpy(d, s, n);
    for (i = 0; d[i]; i++) {
        uint32_t e = i;
        while (d[e] && d[e] != ' ') e++;
        if (e - i > 2u)
            for (w = i + 1u; w < e; w++)
                if (d[w] >= 'A' && d[w] <= 'Z') d[w] = (char)(d[w] + 32);
        i = d[e] ? e : e - 1u;
    }
}
/* the keys under NEW SONG (mock/r6_pages NEW SONG): OCT- back on the left, OCT+ on the right in the track's colour
 * (go, its icon; the text face); the sound designer's START too */
static void new_keys_row(const char *go, uint32_t icon)
{
    char l[16];
    int32_t gw;
    (void)icon;
    mol_low(l, go, sizeof l);
    gw = text_w(TY_TX, l) + 34;
    cv_begin(240, H_FOOT, T_BG);
    hz_text(12, 13, TY_TX, "back", T_MID, 0);
    mol_pill(234 - gw, 234, 13, 24, hz_c());
    hz_text(234 - gw / 2, 13, TY_TX, l, mol_on(hz_c()), 2);
    cv_blit(0, Y_FOOT);
}
static void new_keys(int create) { new_keys_row(create ? "Create" : "Next", create ? ICON_X_CHECK : ICON_X_RIGHT); }
/* the four tracks as HOME has them, each with what it will do (KNOB k) */
static void new_roles_paint(int32_t h)
{
    uint32_t k;
    int32_t px = 0, py = 0;
    (void)h;
    for (k = 0; k < NPART; k++) {
        int32_t x = 26 + ((k & 1u) ? -5 : 3), y = 20 + (int32_t)k * 42;
        if (k) mol_bar(px, py, x, y, 80, nw.role[k] == NR_NONE ? hz_line_c() : mol_gy());
        px = x; py = y;
    }
    for (k = 0; k < NPART; k++) {
        uint32_t kk, src = nw.role[k] > NR_KEEP ? new_role_sound(nw.role[k], &kk) : USER_NONE;
        int hot = ui.hot_t && ui.hot_col == k, none = nw.role[k] == NR_NONE;
        int32_t x = 26 + ((k & 1u) ? -5 : 3), y = 20 + (int32_t)k * 42;
        char tag[6], nm[16], w[20], l[20];
        if (none) { mol_disc(x, y, 14, T_BG); mol_disc(x, y, 11, T_DIM); mol_disc(x, y, 8, T_BG); }
        else mol_tgt(x, y, hot ? 17 : 14, k);
        mol_low(l, none ? "No track" : NR_NAME[nw.role[k]], sizeof l);
        hz_text(56, none ? y : y - 8, hot ? TY_VL : TY_TX, l, none ? T_DIM : hot ? hz_ct() : T_TEXT, 0);
        if (none) continue;
        if (src != USER_NONE) entry_label(src, kk, tag, nm);
        else if (nw.role[k] == NR_KEEP && !template_used()) entry_label(TRK_DEF[k][0], TRK_DEF[k][1], tag, nm);
        else str_cpy(nm, nw.role[k] > NR_KEEP ? "--" : "Template", sizeof nm);
        new_words(w, nm, sizeof w);
        mol_low(l, w, sizeof l);
        hz_text(56, y + 13, TY_LB, l, T_MID, 0);
    }
}
/* the key: its letter as tall as the page allows, the scale beside it with its notes, a dot a degree, the tempo */
static void new_key_paint(int32_t h)
{
    char v[24], l[24];
    const char *unit;
    uint32_t i, hot = ui.hot_t ? ui.hot_col : 9u, mask;
    int32_t x;
    (void)h;
    mask = nw.scale < SCALE_LEGACY ? SCALE_MASK[nw.scale] : 0xFFFu;      /* (a microtonal one: the whole line) */
    param_format(&TP[P_ROOT], nw.root, v, &unit);
    mol_low(l, v, sizeof l);
    for (i = 1; l[i]; i++) if (l[i] != '#') l[i] = 0;
    x = mol_big(8, 96, 118, l, hot == 0u || hot == 9u ? hz_c() : T_TEXT) + 10;
    if (x < 96) x = 96;
    new_scale_word(v, 20, 1);
    mol_low(l, v, sizeof l);
    {
        const aafont_t *f = text_w(TY_VL, l) <= 234 - x ? TY_VL : ty_fit(TY_TX, l, 234 - x);
        hz_text(x, 40, f, l, hot == 1u ? hz_ct() : T_TEXT, 0);
    }
    for (i = 0; i < 12u; i++) {                         /* the twelve semitones on a line: the scale's are stops */
        int32_t px = 14 + (int32_t)i * 19, in = (int32_t)(mask >> i & 1u);
        if (i < 11u) mol_bar(px, 120, px + 19, 120, 40, hz_line_c());
        if (!i) hz_tgt(px, 120, 9, hz_c(), hz_c());
        else if (in) hz_dot(px, 120, 6, T_TEXT);
    }
    hz_text(12, 154, TY_TX, "tempo", hot == 2u ? hz_ct() : T_TEXT, 0);
    fmt_int(v, nw.bpm);
    hz_text(230, 154, TY_HR, v, hot == 2u ? hz_ct() : T_TEXT, 1);
}
static void new_draw(void)
{
    static uint32_t sig;
    uint32_t k, s = nw.on * 7u + nw.root * 131u + nw.scale * 1031u + (uint32_t)nw.bpm * 40503u + ux.gen * 977u +
                    (ui.hot_t ? ui.hot_col + 1u : 0u) * 7u + ux.pal * 31u;
    for (k = 0; k < NPART; k++)
        s = s * 33u + nw.role[k];
    if (ui.force)
        lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    draw_head();
    if (!ui.force && s == sig) {
        if (ui.hot_t) ui.hot_t--;
        return;
    }
    sig = s;
    if (nw.on == 1) { hz_paint(H_HEAD, Y_FOOT - H_HEAD, new_key_paint); new_keys(0); }
    else { hz_paint(H_HEAD, Y_FOOT - H_HEAD, new_roles_paint); new_keys(1); }
    ui.force = 0;
    if (ui.hot_t) ui.hot_t--;
}
