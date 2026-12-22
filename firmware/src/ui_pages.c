/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The pages the proposal did not draw, in the redesign's language (docs/design: mock/r5_pages, ref/env, lfo, ..), set in
 * the large type (docs/design/README.md "Large type": B, focus): no footer; the header names the page and shows where
 * it is in its family (dots); the four knobs as the strip under the header (a cell a knob: its label over its value,
 * the knob just turned lifted in the track's colour); the page's own picture in the panel under them; the sound being
 * edited at the foot. The knob turning shows in its cell alone: nothing over the picture.
 * CURVE (ENV, LFO, LFO 2): the curve is the picture (the panel, 124 rows).
 * RINGS (the pages of plain values: EDIT, the engines' own ..): what the page shapes: a filter's
 * response (a page with a cutoff), FM6's algorithm (its chart), else the sound itself (the scope, smooth, live).
 * NOTES (SEQ > STEP; a melodic track): the roll the whole height (PR_TOP, PR_H: ui_graph.c, in two slices),
 * the knobs as chips under it (the one turning filled).
 * MIXER: Stage's columns as channel strips: the sound, its level (a ring, dB in it) and meter, PAN, MUTE,
 * armed;
 * the selected track's lifted, the knob just turned (its control) in text.
 * Each part remembers what it drew. draw_column draws the knobs in the style col_style asks. Included by
 * ui_draw.c */
enum { PV_NONE, PV_CURVE, PV_RINGS, PV_FADERS, PV_MIXER, PV_NOTES, PV_MOD, PV_GRID, PV_RACK };
#define PV_GRID_Y Y_GRAPH                               /* the drum grid: its panel, rows 84 .. 237 (under the strip) */
#define PV_GRID_H 154
static void list_words(char *d, const char *label, uint32_t n);   /* ui_list.c */
static void menu_words(char *d, const char *s, uint32_t n);         /* ui_menu.c */
#define PV_PANEL_X BOX_X                                /* a panel: x 2 .. 237 */
#define PV_PANEL_W BOX_W
#define PV_SLICE 124                                    /* rows of a panel slice (236 x 124 fits CV_MAX) */
#define PV_CURVE_Y Y_GRAPH                              /* CURVE: the panel, rows 84 .. 207 */
#define PV_CURVE_H H_GRAPH
#define PV_SOUND_Y Y_FOOT                               /* the sound: rows 212 .. 239 */
#define PV_PIC_Y Y_GRAPH                                /* RINGS: the picture, rows 84 .. 207 */
#define PV_PIC_H H_GRAPH

static struct { uint32_t panel, sound; int32_t slice0, gplay, pplay; } pv;   /* gplay, pplay: the step playing drawn
                                                                               * (drum grid, PATTERN; -1 none) */
static int32_t pv_tab_h;                                /* an engine in sections: its tabs under the header (rows 30 ..
                                                         * 55): the strip and the panel that much lower, the panel
                                                         * shorter */
static struct { int16_t x0, y0, x1, y1; } pv_box[6];   /* the labels on a panel (pv_text) */
static uint32_t pv_nbox;

static uint32_t pv_kind(void)
{
    const page_t *pg = cur_page();
    if (!ui.home && grid_on() && (pg->graph == GR_ROLL || pg->graph == GR_DRUMHIT) && !ui.layer)
        return PV_GRID;
    if (ui.home || act_cols() || grid_on())
        return PV_NONE;
    if ((pg->graph == GR_ADSR && pg->scope == SC_TRACK) || pg->graph == GR_LFO || pg->graph == GR_FMEG ||
        pg->graph == GR_FMPEG)
        return PV_CURVE;
    if (pg->graph == GR_NONE || pg->graph == GR_ARP || pg->graph == GR_STEPS ||
        pg->graph == GR_CHORD)
        return PV_RINGS;
    if (pg->graph == GR_TRK)
        return PV_MIXER;
    if (pg->graph == GR_ROLL && !drum_track(TSEL))
        return PV_NOTES;
    if (pg->graph == GR_MOD)
        return PV_MOD;
    if (pg->graph == GR_FXRACK)
        return PV_RACK;
    return PV_NONE;
}

/* ---------------------------------------------------------- knobs --- */
/* a knob's words as the mockups write them: a name value in sentence case ("SAW" -> "Saw"; numbers and notes as they
 * are), a unit in lower case ("STEP" -> "steps"); its label as the page has it */
static void pv_words(const char *label, const char *val, const char *unit, char *lb, char *v, char *u)
{
    uint32_t i, word = val[0] >= 'A' && val[0] <= 'Z' && val[1];
    str_cpy(lb, label, 12);
    for (i = 0; val[i] && word; i++)                    /* (a name: letters, spaces and signs only) */
        word = !(val[i] >= '0' && val[i] <= '9');
    if (word) menu_words(v, val, 16);
    else str_cpy(v, val, 16);
    str_cpy(u, unit, 8);
    if (str_eq(unit, "STEP")) {
        str_cpy(u, str_eq(val, "1") ? "step" : "steps", 8);
    } else if (unit[0] && unit[1] && !str_eq(unit, "dB") && !str_eq(unit, "Hz") && !str_eq(unit, "kHz")) {
        for (i = 0; u[i]; i++)
            if (u[i] >= 'A' && u[i] <= 'Z') u[i] = (char)(u[i] + 32);
    }
}
/* ---------------------------------------------------------- parts --- */
/* the sound bar: the track's numeral (filled in its colour) and the sound's name (the text face, secondary), capitals
 * centred on the bar's middle row (en: a page of no track's, its words in the name's place when there is no name) */
static void pv_sound_bar(int32_t y, uint32_t k, const char *en, const char *nm, uint16_t tc, uint16_t bg)
{
    const aafont_t *lf = TY_LB, *tf = TY_TX;
    char d[2] = {(char)('1' + k % NTRK), 0};
    int32_t cy = y + H_FOOT / 2;
    cv_rrect(4, cy - 11, 22, 22, 6, tc, bg);
    cv_text_c(15, ty_y(cy, lf), lf, d, T_INK, tc);
    cv_free_text(34, ty_y(cy, tf), tf, nm[0] ? nm : en, T_SEC, bg, 236 - 34);
}
/* the sound being edited: its track, engine and name (pv_sound_bar) */
static void pv_sound(void)
{
    char nm[20];
    const char *en = ENGINES[eng_idx(TSEL->eng_req)]->name;
    uint32_t sig;
    if (designer_on() && designer_foot())                /* the sound designer: its keys (ui_designer.c) */
        return;
    uint32_t all = cur_page()->fam == FAM_FX && cur_page()->scope == SC_GLOBAL;   /* a shared FX slot: every track's */
    if (all) nm[0] = 0;
    else { char up[20]; sound_name(TSEL, up); mol_low(nm, up, sizeof nm); }
    sig = str_hash(str_hash(song.sel * 7u + ux.gen * 977u + ux.pal * 31u + all * 4099u, en), nm);
    if (!ui.force && sig == pv.sound)
        return;
    pv.sound = sig;
    cv_begin(240, 240 - PV_SOUND_Y, T_BG);
    if (all) {                                          /* the four tracks' colours for the numeral */
        int32_t cy = H_FOOT / 2;
        uint32_t k;
        for (k = 0; k < 4u; k++)
            cv_rrect(4 + (int32_t)(k & 1u) * 12, cy - 11 + (int32_t)(k >> 1) * 12, 10, 10, 3, T_TRK(k), T_BG);
        cv_free_text(34, ty_y(cy, TY_TX), TY_TX, "All tracks", T_SEC, T_BG, 236 - 34);
    } else {
        pv_sound_bar(0, song.sel, en, nm, T_THEME, T_BG);
    }
    cv_blit(0, PV_SOUND_Y);
}
/* a panel h rows tall at y, drawn by fn in slices (fn draws in panel coordinates; pv.slice0: the slice's first row) */
static void pv_panel(int32_t y, int32_t h, void (*fn)(int32_t h))
{
    int32_t top;
    for (top = 0; top < h; top += PV_SLICE) {
        int32_t sh = h - top < PV_SLICE ? h - top : PV_SLICE;
        for (uint32_t band = 0; band < (uint32_t)((uint32_t)sh); band += CV_MAX / (PV_PANEL_W)) {
            cv_begin_band(PV_PANEL_W,(uint32_t)sh,T_BG,band);
            cv_oy = -top;
            pv.slice0 = top;
            cv_rrect(0, 0, PV_PANEL_W, h, 6, T_PANEL, T_BG);
            cv_bg = T_PANEL;
            pv_nbox = 0;
            fn(h);
            cv_oy = 0;
            cv_blit_band(PV_PANEL_X, (uint32_t)(y + top));
        }
    }
}
/* EG RATE / EG LVL: the operators as tabs over the panel, the one shown filled */
#define PV_OPTAB_H 24
static void pv_optabs(int32_t y)
{
    uint32_t i;
    char b[4] = {'O', 'P', '1', 0};
    cv_begin(240, PV_OPTAB_H + 2, T_BG);                /* (and the 2 rows down to the panel) */
    for (i = 0; i < 6u; i++) {
        int on = i == fm6_opsel % 6u;
        int32_t x = 2 + (int32_t)i * 40;
        b[2] = (char)('1' + i);
        cv_rrect(x, 0, 36, PV_OPTAB_H, 6, on ? T_THEME : T_SURF, T_BG);
        cv_text_c(x + 18, ty_y(PV_OPTAB_H / 2, TY_LB), TY_LB, b, on ? T_INK : T_MID, on ? T_THEME : T_SURF);
    }
    cv_blit(0, (uint32_t)y);
}
static uint32_t pv_curve_sig(void)
{
    const page_t *pg = cur_page();
    uint32_t h = 2166136261u, c;
    for (c = 0; c < 4u; c++)                            /* (a global page's knobs: song.g's, the shared FX slots') */
        h = (h ^ (uint32_t)(pg->scope == SC_GLOBAL ? (pg->id[c] < G_COUNT ? song.g[pg->id[c]] : 0) :
                            pg->id[c] < P_COUNT ? TSEL->p[pg->id[c]] : 0)) * 16777619u;
    h = (h ^ (uint32_t)(TSEL->p[P_LD_PIT] + 131 * TSEL->p[P_LD_FLT] + 17161 * TSEL->p[P_LD_SHP])) * 16777619u;
    h = (h ^ (uint32_t)(TSEL->p[P_LD_AMP] + 256 * TSEL->p[P_LPOL] + 65536 * TSEL->p[P_LWAVE])) * 16777619u;
    h ^= fm6_pgen[song.sel % NTRK] * 2654435761u + fm6_opsel * 131u;   /* (FM6's EG pages: its patch, the operator) */
    return h ^ (uint32_t)(hz_hot()) * 40503u ^ ux.gen * 977u ^ ux.pal * 31u ^ ui.page * 7919u ^ song.sel * 13u;
}

/* ---------------------------------------------------------- RINGS --- */

/* which picture: 3 a filter (cut, res: its knobs), 4 FM6's chart, 6 PATTERN's steps, 0 none: four rows */
static uint32_t pv_pic(int32_t *cut, int32_t *res)
{
    const page_t *pg = cur_page();
    uint32_t e = TSEL->eng_req % NENGINES, c;
    *cut = -1;
    *res = 0;
    if (pg->fam == FAM_FX || pg->graph == GR_ARP || pg->fam == FAM_ARP) return 0u;
    if (pg->graph == GR_STEPS) return 6u;
    if ((pg->scope == SC_ENGINE || pg->scope == SC_FM6 || pg->scope == SC_FMOP) && e == ENGI_FM6)
        return 4;
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        const param_desc_t *d = page_desc(pg, c, &vp);
        if (!d || !vp)
            continue;
        if (d->fmt == F_CUTOFF || str_eq(d->label, "CUTOFF")) *cut = *vp;   /* (the Prophet's: by its label) */
        else if (str_eq(d->label, "RES") || str_eq(d->label, "RESO")) *res = *vp;
    }
    return *cut >= 0 ? 3u : 0u;
}
/* ----------------------------------------------------------- draw --- */
static void pv_clear(int32_t y) { if (ui.force) lcd_fill(0, (uint32_t)y, 240, 240u - (uint32_t)y, T_BG); }
static void pv_draw(void)
{
    uint32_t kind = pv_kind(), sig, pic;
    int32_t cut = -1, res = 0, y, h;
    void (*fn)(int32_t h) = 0;
    if (kind == PV_NOTES || kind == PV_GRID) {
        pv_clear(H_HEAD);
        draw_head();
        hz_seq(graph_sig(0) ^ recording_generation * 7919u ^ ui.cursor * 613u, kind == PV_GRID);
        return;
    }
    if (kind == PV_MOD || kind == PV_RACK) {
        pv_clear(H_HEAD);
        draw_head();
        if (kind == PV_MOD) { pv_mod_rows(); pv_sound(); }
        else pv_rack_rows();
        return;
    }
    if (kind == PV_MIXER) {
        pv_clear(H_HEAD);
        draw_head();
        hz_mixer();
        return;
    }
    pv_tab_h = (kind == PV_RINGS || kind == PV_CURVE) && designer_on() && designer_tabs_on() ? SEC_TAB_H : 0;
    if (kind == PV_CURVE && cur_page()->graph == GR_FMEG)   /* (EG RATE / LVL: the operators' tabs) */
        pv_tab_h = SEC_TAB_H;
    if (ui.force) {
        lcd_fill(0, H_HEAD, 240, PV_SOUND_Y - H_HEAD, T_BG);
        ui.graph_sig = 0;
    }
    draw_head();
    if (pv_tab_h && designer_on()) designer_tabs();     /* the sound designer: its stages */
    else if (kind == PV_CURVE && cur_page()->graph == GR_FMEG) pv_optabs(H_HEAD + 1);
    if (sec_on()) sec_note();                           /* an engine in sections: the page noted */
    pv_sound();
    sig = hz_cap();
    y = Y_LABEL + pv_tab_h;
    if (cur_page()->id[0] == G_BPM && cur_page()->scope == SC_GLOBAL) { hz_tempo(sig); return; }
    pic = kind == PV_CURVE ? 1u : pv_pic(&cut, &res);
    if (cur_page()->fam == FAM_FX && kind == PV_RINGS) {   /* an effect without its buffer says so */
        if (cur_page()->scope == SC_GLOBAL && fx_state[(cur_page()->id[0] - G_MFXMIX) / FX_PARAMS].failed) {
            str_cpy(lcap[0].label, "memory full", 12);
            lcap[0].vc = T_DIM;
        }
    }
    if (!pic && str_eq(lcap[0].label, "attack") && str_eq(lcap[3].label, "release")) pic = 5u;   /* (any engine's envelope) */
    if (!pic) { hz_four(y, 176 - pv_tab_h, sig); return; }
    h = 132 - pv_tab_h;                                 /* the picture, its four values under it */
    {
        uint32_t d = pv_curve_sig() ^ pic * 131u ^ (uint32_t)(cut + 1) * 7919u ^ (uint32_t)h * 613u;
        if (pic == 4u) { fn = hz_algo; d ^= up_gen * 104729u + (uint32_t)TSEL->p[P_E0] * 613u + (uint32_t)TSEL->p[P_E1] * 31u; }
        else if (pic == 5u) { fn = hz_env; d = sig; }
        else if (pic == 3u) { fn = hz_filter; hz_cut = cut; hz_res = res; }
        else if (pic == 6u) {
            fn = hz_steps;
            hz_ph = song.playing ? (int32_t)(TSEL->seq_idx % (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP)) : -1;
            d ^= steps_hash(TSEL) + (uint32_t)(hz_ph + 1) * 2246822519u;
        } else {
            fn = cur_page()->graph == GR_FMEG || cur_page()->graph == GR_FMPEG ? hz_dxeg : cur_page()->graph == GR_ADSR ? hz_env : hz_lfo;
            if (fn == hz_env) d = sig;
            if (fn == hz_lfo) d ^= (TSEL->lfo_ph >> 26) * 40503u;
        }
        if (ui.force || d != pv.panel) {
            pv.panel = d;
            hz_paint(y, h, fn);
        }
    }
    hz_vals(166, sig);
}
