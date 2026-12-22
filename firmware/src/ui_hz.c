/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* hertzzz's pages in discs and bars (included by ui_draw.c before ui_pages.c, whose pv_draw picks one):
 *   hz_four    a page of four settings: a row a knob, its name in full, its value, its place on a bar
 *   hz_vals    the four values along the foot of a page with a picture
 *   hz_curve   an envelope as a line with a disc at each point; hz_line a thick wave
 *   hz_notes   NOTES as a metro: the melody one line, the notes its stations, what sounds the train
 *   hz_grid    a kit's steps as towers, a floor a drum; the asterisk goes over the roofs
 *   hz_mixer, hz_mod, hz_rack, hz_tempo */
static struct { char label[12], val[16], unit[8]; uint16_t vc; int16_t ratio; uint8_t on, opts; } lcap[4];   /* (CS_CAPTURE) */
static uint8_t lcap_opts;                               /* (draw_columns: how many names the value has) */
static void list_words(char *d, const char *label, uint32_t n);
static void list_capture(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc, int32_t ratio)
{
    c &= 3u;
    str_cpy(lcap[c].label, label, sizeof lcap[c].label);
    str_cpy(lcap[c].val, val, sizeof lcap[c].val);
    str_cpy(lcap[c].unit, unit, sizeof lcap[c].unit);
    lcap[c].vc = vc;
    lcap[c].ratio = (int16_t)ratio;
    lcap[c].opts = lcap_opts;
    lcap_opts = 0;
    lcap[c].on = label[0] || val[0];
}
/* the arp's modes in full where there is room for them (N_AMODE has five letters) */
static void hz_arp_word(char *v, uint32_t n)
{
    static const char *const W[][2] = {{"dn", "down"}, {"updn", "up-down"}, {"rnd", "random"}, {"ord", "as played"}, {"albrt", "alberti"},
        {"brokn", "broken"}, {"cscd", "cascade"}, {"galop", "gallop"}, {"laddr", "ladder"}, {"balld", "ballad"}};
    for (uint32_t i = 0; i < NELEM(W); i++) if (str_eq(v, W[i][0])) { str_cpy(v, W[i][1], n); return; }
}
/* the page's four columns as they would be drawn: names in full and small, the unit joined; their hash */
static uint32_t hz_cap(void)
{
    uint32_t c, h = ux.gen * 977u + ux.pal * 31u + song.sel * 13u + ui.page * 1031u + (ui.hot_t ? ui.hot_col + 1u : 0u) * 65537u;
    uint8_t cs = col_style;
    memset(lcap, 0, sizeof lcap);
    col_style = CS_CAPTURE;
    draw_columns();
    col_style = cs;
    for (c = 0; c < 4u; c++) {
        char w[16], v[16], u[8];
        if (!lcap[c].on) continue;
        list_words(w, lcap[c].label, 12);
        mol_low(lcap[c].label, w, sizeof lcap[c].label);
        pv_words("", lcap[c].val, str_eq(lcap[c].unit, lcap[c].label) ? "" : lcap[c].unit, w, v, u);
        if (binary_value(v) < 0 && v[0] != '[') mol_low(lcap[c].val, v, sizeof lcap[c].val);
        if (!c && cur_page()->graph == GR_ARP && !ui.home) hz_arp_word(lcap[c].val, sizeof lcap[c].val);
        str_cpy(lcap[c].unit, u, sizeof lcap[c].unit);
        h = str_hash(str_hash(str_hash(h, lcap[c].label), lcap[c].val), u) + (uint32_t)(uint16_t)lcap[c].ratio * 7919u + lcap[c].vc;
    }
    return h;
}
static uint32_t hz_hot(void) { return ui.hot_t ? ui.hot_col & 3u : 4u; }
static uint16_t hz_c(void) { return mol_col(0); }       /* what is turning: a disc's colour .. */
static uint16_t hz_ct(void) { return T_KNOB(0); }       /* .. and the same for words */
static uint16_t hz_line_c(void) { return ux_mix(T_BG, T_TEXT, 55); }
static void hz_dot(int32_t x, int32_t y, int32_t r, uint16_t c)      /* a stop on a bar */
{
    mol_disc(x, y, r + 2, T_BG);
    mol_disc(x, y, r, c);
}
static void hz_tgt(int32_t x, int32_t y, int32_t r, uint16_t c, uint16_t hub)
{
    mol_disc(x, y, r + 2, T_BG);
    mol_disc(x, y, r, c);
    mol_disc(x, y, r * 74 / 100, T_BG);
    mol_disc(x, y, r * 47 / 100, hub);
}
/* rows y .. y + h of the screen drawn by fn (which draws from its own row 0) */
static void hz_paint(int32_t y, int32_t h, void (*fn)(int32_t h))
{
    for (uint32_t band = 0; band < (uint32_t)h; band += CV_MAX / 240u) {
        cv_begin_band(240, (uint32_t)h, T_BG, band);
        cv_bg = T_BG;
        fn(h);
        cv_blit_band(0, (uint32_t)y);
    }
}
/* text without a ground of its own, x its left, right or centre (a: 0, 1, 2) */
static int32_t hz_text(int32_t x, int32_t cy, const aafont_t *f, const char *s, uint16_t c, uint32_t a)
{
    int32_t w = text_w(f, s);
    cv_over = 1;
    cv_text_on(a ? x - (a == 1u ? w : w / 2) : x, ty_y(cy, f), f, s, c, T_BG);
    cv_over = 0;
    return w;
}
static void hz_switch(int32_t xr, int32_t cy, int on)   /* on / off, its right end at xr */
{
    mol_pill(xr - 40, xr, cy, 20, on ? hz_c() : hz_line_c());
    if (!on) mol_pill(xr - 38, xr - 2, cy, 16, T_BG);
    mol_disc(on ? xr - 10 : xr - 30, cy, on ? 7 : 5, on ? mol_on(hz_c()) : hz_line_c());
}
/* a value with its unit, right-aligned at xr; its left edge */
static int32_t hz_val(uint32_t c, int32_t xr, int32_t cy, const aafont_t *f, uint16_t col, int32_t room)
{
    int kid;
    uint32_t n;
    if ((kid = binary_value(lcap[c].val)) >= 0) { hz_switch(xr, cy, kid); return xr - 40; }
    if ((kid = kc_tag(lcap[c].val, &n)) >= 0) {
        cv_keycap(xr - kc_w((uint32_t)kid), cy - KC_PH / 2, (uint32_t)kid, T_KEY, T_INK, T_BG);
        return xr - kc_w((uint32_t)kid);
    }
    if (lcap[c].unit[0] && text_w(f, lcap[c].val) + text_w(TY_LB, lcap[c].unit) + 3 <= room)
        xr -= hz_text(xr, cy + (f->cap - TY_LB->cap) / 2, TY_LB, lcap[c].unit, T_MID, 1) + 3;
    if (text_w(f, lcap[c].val) > room) f = text_w(TY_TX, lcap[c].val) <= room ? TY_TX : TY_LB;
    return xr - hz_text(xr, cy, f, lcap[c].val, col, 1);
}

/* ------------------------------------------------------ four rows --- */
static uint32_t hz_row;
static void hz_row_draw(int32_t h)
{
    uint32_t c = hz_row, hot = c == hz_hot(), i;
    uint16_t col = lcap[c].vc == T_DIM ? T_DIM : hot ? hz_ct() : T_TEXT, bc = hot ? hz_c() : hz_line_c();
    int32_t cy = h * 36 / 100, by = h - 11, xl, dim = lcap[c].vc == T_DIM;
    if (!lcap[c].on) return;
    xl = hz_val(c, 230, cy, hot ? TY_VL : TY_TX, col, 130);
    {
        const aafont_t *f = ty_fit(TY_TX, lcap[c].label, xl - 20);
        hz_text(10, cy, f, lcap[c].label, dim ? T_DIM : hot ? T_TEXT : T_SEC, 0);
    }
    mol_bar(10, by, 230, by, hot ? 64 : 40, dim ? T_LINE : bc);
    if (lcap[c].ratio < 0 || dim) return;
    if (lcap[c].opts > 2u && lcap[c].opts <= 20u)       /* a name of a few: its place among them */
        for (i = 0; i < lcap[c].opts; i++) mol_disc(16 + (int32_t)(i * 208u / (lcap[c].opts - 1u)), by, 1, T_BG);
    i = 16u + (uint32_t)lcap[c].ratio * 208u / 1000u;
    if (hot) hz_tgt((int32_t)i, by, 8, hz_c(), hz_c());
    else hz_dot((int32_t)i, by, 4, T_TEXT);
}
static void hz_four(int32_t y, int32_t h, uint32_t sig)
{
    static uint32_t drawn[4];
    int32_t rh = h / 4;
    for (hz_row = 0; hz_row < 4u; hz_row++) {
        uint32_t s = str_hash(str_hash(str_hash((hz_hot() == hz_row) + ui.page * 1031u + ux.gen * 977u + ux.pal * 31u + song.sel * 13u + (uint32_t)rh,
                              lcap[hz_row].label), lcap[hz_row].val), lcap[hz_row].unit) + (uint32_t)(uint16_t)lcap[hz_row].ratio * 7919u + lcap[hz_row].vc;
        if (!ui.force && s == drawn[hz_row]) continue;
        drawn[hz_row] = s;
        hz_paint(y + (int32_t)hz_row * rh, rh, hz_row_draw);
    }
    (void)sig;
}
/* --------------------------------------------- the values at the foot --- */
static void hz_vals_draw(int32_t h)
{
    uint32_t c, hot = hz_hot(), l;
    (void)h;
    for (c = 0; c < 4u; c++) {
        int32_t x = 8 + (int32_t)c * 58;
        int bin = binary_value(lcap[c].val);
        uint16_t col = lcap[c].vc == T_DIM ? T_DIM : c == hot ? hz_ct() : T_TEXT;
        const aafont_t *f = TY_TX;
        if (!lcap[c].on) continue;
        if (text_w(TY_LB, lcap[c].label) > 55) {             /* a word that has a short one, before it is cut */
            if (str_eq(lcap[c].label, "velocity")) lcap[c].label[3] = 0;
            else if (str_eq(lcap[c].label, "resonance")) lcap[c].label[4] = 0;
        }
        for (l = str_len(lcap[c].label); l > 3u && text_w(TY_LB, lcap[c].label) > 55; l--) lcap[c].label[l - 1u] = 0;
        cv_free_text(x, 0, TY_LB, lcap[c].label, c == hot ? hz_ct() : T_MID, T_BG, 56);
        if (bin >= 0) { hz_switch(x + 40, 31, bin); continue; }
        if (text_w(f, lcap[c].val) > 55) f = TY_LB;
        cv_free_text(x, ty_y(31, f), f, lcap[c].val, col, T_BG, 57);
        if (lcap[c].unit[0] && text_w(f, lcap[c].val) + text_w(TY_LB, lcap[c].unit) <= 53)
            cv_text(x + text_w(f, lcap[c].val) + 2, ty_y(31, f) + f->asc - TY_LB->asc, TY_LB, lcap[c].unit, T_MID);
    }
}
static void hz_vals(int32_t y, uint32_t sig)
{
    static uint32_t drawn;
    if (!ui.force && sig == drawn) return;
    drawn = sig;
    hz_paint(y, 44, hz_vals_draw);
}

/* --------------------------------------------------------- curves --- */
/* a line through n points (px) in the first 240 columns, 6 px thick, the area to row bot tinted; discs on points
 * 1 .. n - 1, the one turning (hot, -1 none) a target */
static void hz_curve(const int32_t (*p)[2], uint32_t n, int32_t bot, int32_t hot)
{
    uint32_t i;
    int32_t x;
    uint16_t fill = ux_mix(T_BG, hz_c(), 24);
    for (i = 0; i + 1u < n; i++)
        for (x = p[i][0]; x < p[i + 1u][0]; x++) {
            int32_t y = p[i][1] + (p[i + 1u][1] - p[i][1]) * (x - p[i][0]) / (p[i + 1u][0] - p[i][0]);
            cv_rect(x, y, 1, bot - y, fill);
        }
    for (i = 0; i + 1u < n; i++) mol_bar(p[i][0], p[i][1], p[i + 1u][0], p[i + 1u][1], 96, T_TEXT);
    mol_disc(p[0][0], p[0][1], 4, T_TEXT);
    for (i = 1; i < n; i++)
        if ((int32_t)i != hot) hz_dot(p[i][0], p[i][1], 7, T_TEXT);
    if (hot > 0) hz_tgt(p[hot][0], p[hot][1], 13, hz_c(), hz_c());
}
/* a wave through n rows (1/16 px), one every dx px from x0 */
static void hz_wave(const int16_t *y, uint32_t n, int32_t x0, int32_t dx, uint16_t c)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t x = (x0 + (int32_t)i * dx) * 16;
        if (i + 1u < n) mol_bar16(x, y[i], x + dx * 16, y[i + 1u], 96, c);
        mol_disc16(x, y[i], 48, c);
    }
}
static void hz_env(int32_t h)                           /* any page of attack, decay, sustain, release: from their places */
{
    int32_t a = lcap[0].ratio, d = lcap[1].ratio, s = lcap[2].ratio, r = lcap[3].ratio, p[5][2], hot = (int32_t)hz_hot();
    p[0][0] = 12; p[0][1] = h - 8;
    p[1][0] = 26 + a * 44 / 1000; p[1][1] = 16;
    p[2][0] = p[1][0] + 16 + d * 44 / 1000; p[2][1] = h - 8 - s * (h - 24) / 1000;
    p[3][0] = 204 - r * 48 / 1000; p[3][1] = p[2][1];
    p[4][0] = 226; p[4][1] = h - 8;
    hz_curve((const int32_t (*)[2])p, 5, h - 8, hot < 4 ? hot + 1 : -1);
}
static void hz_dxeg(int32_t h)                          /* FM6's EG RATE / LVL (operator fm6_opsel), PITCH EG / LV */
{
    const uint8_t *v = fm6_patch_of(song.sel % NTRK);
    int pitch = cur_page()->graph == GR_FMPEG, lv = cur_page()->id[0] == FP_L1 || cur_page()->id[0] == FP_PL1;
    const uint8_t *r = pitch ? v + FP_PR1 : v + (5u - fm6_opsel % 6u) * FP_OP + FP_R1;
    const uint8_t *l = pitch ? v + FP_PL1 : v + (5u - fm6_opsel % 6u) * FP_OP + FP_L1;
    int32_t p[6][2], w[5], sum = 30, i, hot = (int32_t)hz_hot();
    for (i = 0; i < 4; i++) sum += w[i < 3 ? i : 4] = 8 + (99 - r[i]) * 38 / 99;
    w[3] = 30;
    p[0][0] = 12;
    for (i = 0; i < 5; i++) p[i + 1][0] = p[i][0] + w[i] * 214 / sum;
    for (i = 0; i < 6; i++) p[i][1] = h - 8 - l[i == 0 || i == 5 ? 3 : i == 4 ? 2 : i - 1] * (h - 24) / 99;
    hz_curve((const int32_t (*)[2])p, 6, h - 8, hot > 3 ? -1 : hot < 3 ? hot + 1 : 5);
    (void)lv;
}
static void hz_lfo(int32_t h)                           /* two cycles from its phase, fading in; the disc where it is now */
{
    track_t *t = TSEL;
    int16_t y[57];
    int32_t uni = t->p[P_LPOL] != 0, cy = uni ? h - 12 : h / 2, amp = uni ? h - 34 : h / 2 - 16, fw = t->p[P_LFADE] * 120 / 127, i;
    uint32_t ph = (uint32_t)t->p[P_LPHASE] << 25, at = 8u + (uint32_t)(((uint64_t)(t->lfo_ph - ph) * 112u) >> 32);
    for (i = 0; i < 57; i++) {
        int32_t wv = lfo_wave(t, ph + (uint32_t)i * (0xFFFFFFFFu / 28u)), f = fw && i * 4 < fw ? i * 4 * 1024 / fw : 1024;
        if (t->p[P_LWAVE] == 4) wv = (int32_t)(((uint32_t)i / 5u * 2654435761u) >> 16) - 32768;
        y[i] = (int16_t)(uni ? cy * 16 - (wv + 32768) * amp / 4096 * f / 1024 : cy * 16 - wv * amp / 2048 * f / 1024);
    }
    cv_rect(8, cy, 224, 2, T_LINE);
    hz_wave(y, 57, 8, 4, T_TEXT);
    hz_tgt((int32_t)at, y[(at - 8u) / 4u] / 16, 12, hz_c(), hz_c());
}
static int32_t hz_cut, hz_res;
static void hz_filter(int32_t h)                        /* a low-pass: flat, the resonance's hill at the cutoff, the slope */
{
    int16_t y[57];
    int32_t fc = 16 + clamp(hz_cut, 0, 127) * 190 / 127, pk = clamp(hz_res, 0, 127) * 44 / 127, i, x, py = 0;
    uint16_t fill = ux_mix(T_BG, hz_c(), 24);
    for (i = 0; i < 57; i++) {
        int32_t d = 8 + i * 4 - fc, v = 62 * 16 - pk * 16 * 160 / (160 + d * d) + (d > 0 ? d * 22 : 0);
        y[i] = (int16_t)(v > (h - 8) * 16 ? (h - 8) * 16 : v);
    }
    for (x = 8; x < 232; x++) {
        i = (x - 8) / 4;
        py = (y[i] * (4 - (x & 3)) + y[i + 1] * (x & 3)) / 64;
        cv_rect(x, py, 1, h - 5 - py, fill);
    }
    hz_wave(y, 57, 8, 4, T_TEXT);
    hz_tgt(fc, 62 - pk, 13, hz_c(), hz_c());
}
static int32_t hz_ph;                                   /* the step playing, -1 */
static void hz_steps(int32_t h)                         /* PATTERN: the bar shown (playing: its own) in two lines, its length */
{
    const track_t *t = TSEL;
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), bar = hz_ph >= 0 ? (uint32_t)hz_ph / 16u : ui.bank, i, nb = (len + 15u) / 16u;
    (void)h;
    if (bar >= nb) bar = 0;
    for (i = 0; i < 2u; i++) mol_bar(20, 34 + (int32_t)i * 44, 222, 34 + (int32_t)i * 44, 80, mol_gy());
    for (i = 0; i < 16u; i++) {
        uint32_t s = bar * 16u + i;
        int32_t x = 20 + (int32_t)(i % 8u) * 202 / 7, y = 34 + (int32_t)(i / 8u) * 44;
        if (s >= len) { if (s == len) mol_bar(x - 14, y, 240, y, 100, T_BG); else if (i == 8u) mol_bar(0, y, 240, y, 100, T_BG); continue; }
        if ((int32_t)s == hz_ph) hz_tgt(x, y, 14, hz_c(), step_on(&seq_steps(t)[s]) ? hz_c() : T_BG);
        else if (step_on(&seq_steps(t)[s])) hz_dot(x, y, 10, i % 4u ? T_TEXT : hz_c());
        else mol_disc(x, y, 3, T_BG);
    }
    for (i = 0; i < 4u; i++)                            /* the bars of its length */
        mol_bar(72 + (int32_t)i * 26, 114, 90 + (int32_t)i * 26, 114, 64, i == bar ? hz_c() : i < nb ? T_TEXT : T_LINE);
}

/* FM6's algorithm: the operators as discs as large as their level, joined to what they modulate, the carriers (the
 * first colour) standing on the output; the loop on the one with feedback; the operator the page shows a target */
static void hz_algo(int32_t h)
{
    const track_t *t = TSEL;
    uint32_t a = fm6_alg_of(t), k, j, car = fm6_car_ops(a), top = 0, hi = 0, fb = fm6_fb_op(a), src = fm6_fb_source(a, fm6_fn[(t - trk) % NTRK][FN_ENGINE]);
    const uint8_t *pt = fm6_patch_of((t - trk) % NTRK);
    int32_t x[6], y[6], r[6], dx, dy, base = h - 12, x0;
    uint8_t m[6];
    char b[4];
    fm6_routes(a, m);
    for (k = 0; k < 6u; k++) {
        if ((FM6_CELL[a][k] & 7u) > hi) hi = FM6_CELL[a][k] & 7u;
        if ((FM6_CELL[a][k] >> 4) > (int32_t)top) top = FM6_CELL[a][k] >> 4;
    }
    dx = hi ? 156 / (int32_t)hi : 0;
    if (dx > 62) dx = 62;
    dy = top ? (h - 44) / (int32_t)top : 0;
    if (dy > 44) dy = 44;
    x0 = 140 - dx * (int32_t)hi / 2;
    for (k = 0; k < 6u; k++) {
        int32_t mx = dx && dx < dy ? dx : dy ? dy : dx;
        x[k] = x0 + (int32_t)(FM6_CELL[a][k] & 7u) * dx;
        y[k] = base - 22 - (int32_t)(FM6_CELL[a][k] >> 4) * dy;
        r[k] = 9 + pt[(5u - k) * FP_OP + FP_OL] * 9 / 99;
        if (r[k] > mx * 45 / 100) r[k] = mx * 45 / 100;
    }
    mol_bar(x0 - 24, base, 232, base, 48, hz_line_c());
    for (k = 0; k < 6u; k++) {
        for (j = 0; j < 6u; j++) if ((m[k] >> j) & 1u) mol_bar(x[j], y[j], x[k], y[k], 72, mol_gy());
        if ((car >> k) & 1u) mol_bar(x[k], y[k], x[k], base, 72, hz_c());
    }
    {   /* the feedback, round the right side */
        int32_t rx = x[fb] + r[fb] + 7, y1 = y[src] + 4;
        uint16_t c = clamp(pt[FP_FB] + t->p[P_E1], 0, 7) ? T_TEXT : T_LINE;
        mol_bar(x[src], y1, rx, y1, 40, c);
        mol_bar(rx, y1 + 1, rx, y[fb] - r[fb] - 5, 40, c);
        mol_bar(rx + 1, y[fb] - r[fb] - 5, x[fb], y[fb] - r[fb] - 5, 40, c);
        mol_bar(x[fb], y[fb] - r[fb] - 6, x[fb], y[fb], 40, c);
    }
    for (k = 0; k < 6u; k++) {
        uint32_t on = pt[(5u - k) * FP_OP + FP_OL] != 0, op = cur_page()->scope == SC_FMOP && k == fm6_opsel % 6u;
        uint16_t c = !on ? T_LINE : (car >> k) & 1u ? hz_c() : T_TEXT;
        if (op) mol_disc(x[k], y[k], r[k] + 6, T_BG), mol_disc(x[k], y[k], r[k] + 4, hz_c());
        hz_dot(x[k], y[k], r[k], c);
        b[0] = (char)('1' + k);
        b[1] = 0;
        mol_text_c(x[k], y[k], TY_LB, b, on ? mol_on(c) : T_MID);
    }
    cv_text(8, ty_y(12, TY_LB), TY_LB, "algo", T_MID);
    fmt_int(b, (int32_t)a + 1);
    mol_big(8, 60, 44, b, hz_c());
}

/* ----------------------------------------------------------- metro --- */
typedef struct { int16_t x, xe; uint8_t note, sel; } hz_ev_t;
#define HZ_EV 48u
static struct { hz_ev_t ev[HZ_EV]; uint32_t n; int32_t play; } hz;   /* (the notes in view, by onset, the highest first) */
static int32_t hz_nx(int32_t x) { return 10 + (x - PR_X0) * 220 / (16 * PR_CW); }
static void hz_put(int32_t x, int32_t xe, int32_t note, int sel)
{
    uint32_t i;
    if (hz.n >= HZ_EV) return;
    for (i = hz.n++; i > 0u && (hz.ev[i - 1u].x > x || (hz.ev[i - 1u].x == x && hz.ev[i - 1u].note < note)); i--) hz.ev[i] = hz.ev[i - 1u];
    hz.ev[i] = (hz_ev_t){(int16_t)x, (int16_t)xe, (uint8_t)note, (uint8_t)sel};
}
static void hz_collect(const track_t *t)
{
    uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]), a, b, chosen = notes_selected(t), len = step_pattern_len(t);
    uint32_t base = notes_base(), end = base + notes_span(), ms = notes_manual_start(t), si, i, j;
    if (end > (uint32_t)t->p[P_SLEN]) end = (uint32_t)t->p[P_SLEN];
    notes_window(t, period, &a, &b);
    hz.n = 0;
    for (si = base; si < end; si++) {
        uint32_t src = pr_src(t, si, len), e = si + 1u;
        const step_t *st;
        if (src == NSTEP || (seq_steps(t)[src].flags & SF_RECORDED) || (src != si && si != base)) continue;
        st = &seq_steps(t)[src];
        while (e < end && pr_src(t, e, len) == src) e++;
        for (j = 0; j < st->n; j++)
            hz_put(hz_nx(notes_x(recording_prefix(t, period, si), a, b)), hz_nx(notes_x(recording_prefix(t, period, e), a, b)), st->note[j],
                   (bulk.on && bulk_has(src)) || (chosen >= RECORD_MAX && src == ms && (j == notes_manual_slot(st) ||
                   (st->n > 1u && ui.hot_t && (ui.hot_col == 2u || ui.hot_col == 3u)))));
    }
    for (i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i]) {
        recorded_note_t r;
        uint32_t at;
        uint64_t gate;
        if (!recording_active(t, i)) continue;
        r = recording_snapshot(i);
        at = recording_raw_on(t, &r, period);
        if (at < a || at >= b) continue;
        gate = at + (uint64_t)r.duration * (1u << (recorded_exponent(&r))) * period / RECORD_UNIT;
        hz_put(hz_nx(notes_x(at, a, b)), hz_nx(notes_x(gate > b ? b : (uint32_t)gate, a, b)), recorded_note(&r),
               i == chosen || (bulk.on && bulk_note_has(i)));
    }
}
static int32_t hz_lo, hz_px;                            /* the lowest note, 1/16 px a semitone */
static int32_t hz_ny(int32_t note) { return 128 - (note - hz_lo) * hz_px / 16; }
static void hz_metro(int32_t h)
{
    const track_t *t = TSEL;
    uint32_t i, j, base = notes_base(), span = notes_span(), sel = HZ_EV;
    int32_t x, y, ty = 100, tx = hz.play, lx = -99, px = -12, py, hi = 0;
    uint16_t lc = mol_gy();
    (void)h;
    hz_lo = 127;
    for (i = 0; i < hz.n; i++) {
        if (hz.ev[i].note < hz_lo) hz_lo = hz.ev[i].note;
        if (hz.ev[i].note > hi) hi = hz.ev[i].note;
        if (hz.ev[i].sel) sel = i;
    }
    if (!hz.n) hz_lo = hi = last_note;
    hz_px = hi > hz_lo ? 100 * 16 / (hi - hz_lo) : 0;
    if (hz_px > 160) hz_px = 160;
    if (hi - hz_lo < 10) hz_lo -= (10 - (hi - hz_lo)) / 2, hz_px = hz_px ? hz_px : 160;
    for (i = 0; i <= span; i++) {                       /* the steps along the foot: the one picked, the one playing */
        int32_t w = 220 / (int32_t)span, sx = 10 + (int32_t)(i * 220u / span);
        if (i == span || base + i >= (uint32_t)t->p[P_SLEN]) break;
        cv_rect(sx + 1, 152, w - 3, base + i == ui.cursor ? 6 : 3, base + i == ui.cursor ? hz_c() : i % 4u ? T_LINE : hz_line_c());
    }
    py = hz.n ? hz_ny(hz.ev[0].note) : 78;
    if (tx < 0) tx = sel < HZ_EV ? hz.ev[sel].x + 4 : 10 + (int32_t)((ui.cursor - base) * 220u / span) + 4;
    ty = py;
    for (i = 0; i <= hz.n; i = j) {                     /* the line, by the highest note of each onset */
        int32_t xe, nx;
        x = i < hz.n ? hz.ev[i].x : 252;
        y = i < hz.n ? hz_ny(hz.ev[i].note) : py;
        for (j = i + 1u; j < hz.n && hz.ev[j].x < x + 4; j++) {}
        if (tx >= px && tx <= x && x > px) ty = py + (y - py) * (tx - px) / (x - px);
        mol_bar(px, py, x, y, 15 * 16, lc);
        mol_disc(x, y, 7, lc);
        if (i >= hz.n) break;
        nx = j < hz.n ? hz.ev[j].x - 8 : 252;
        xe = hz.ev[i].xe < nx ? hz.ev[i].xe : nx;
        if (xe <= x) xe = x + 1;
        if (tx >= x && tx <= xe) ty = y;
        mol_bar(x, y, xe, y, 15 * 16, lc);
        mol_disc(xe, y, 7, lc);
        px = xe;
        py = y;
    }
    for (i = 0; i < hz.n; i = j) {                      /* the stations; a chord's lower notes hang under theirs */
        x = hz.ev[i].x;
        y = hz_ny(hz.ev[i].note);
        for (j = i + 1u; j < hz.n && hz.ev[j].x < x + 4; j++) {
            int32_t yy = hz_ny(hz.ev[j].note);
            mol_bar(x + 2, y, x + 2, yy, 48, lc);
            mol_disc(x + 2, yy, 7, lc);
            mol_disc(x + 2, yy, 4, hz.ev[j].sel ? hz_c() : T_BG);
        }
        mol_disc(x + 2, y, 5, T_BG);
        mol_disc(x + 2, y, hz.ev[i].sel ? 4 : 2, hz.ev[i].sel ? hz_c() : T_TEXT);
        if (x - lx > 17 && (x - tx > 22 || tx - x > 22) && !micro_active(t)) {
            char nm[4];
            str_cpy(nm, N_NOTE[hz.ev[i].note % 12u], sizeof nm);
            mol_chord_low(nm);
            hz_text(x + 4, y > 24 ? y - 17 : y + 18, TY_LB, nm, T_MID, 2);
            lx = x;
        }
    }
    {   /* the train: what sounds; stopped, the note picked or the step's place */
        char nm[4] = "";
        for (i = 0; i < hz.n; i++)
            if (hz.play >= 0 ? hz.ev[i].x <= tx && tx < hz.ev[i].xe : i == sel) { str_cpy(nm, N_NOTE[hz.ev[i].note % 12u], sizeof nm); if (hz.play >= 0) y = hz_ny(hz.ev[i].note); else ty = hz_ny(hz.ev[i].note); break; }
        mol_chord_low(nm);
        i = nm[0] ? 15u + mol_face.kick / 5u : 10u;
        mol_disc(tx, ty, (int32_t)i + 3, T_BG);
        mol_disc(tx, ty, (int32_t)i, hz_c());
        if (nm[0] && !micro_active(t)) mol_text_c(tx, ty, TY_TX, nm, mol_on(hz_c()));
        else mol_disc(tx, ty, 5, T_BG);
    }
}

/* ---------------------------------------------------------- towers --- */
static int32_t hz_pos;                                  /* the place playing in the bar shown, 1/16 step; -1 */
static void hz_towers(int32_t h)
{
    static const uint8_t FH[8] = {42, 32, 22, 16, 28, 24, 16, 14};   /* a floor's height: the drum's */
    const track_t *t = TSEL;
    uint32_t i, l, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u, snd = ui.drum_sound % drum_sound_count(t), m[16], cnt = 0;
    int32_t top[17], tall = 1, gy = 146, sx, sy, f;
    int pick = cur_page()->scope == SC_DRUMHIT && drum_lane(drum_sound_note(t, snd)) == ui.lane;
    char b[16];
    (void)h;
    for (i = 0; i < 16u; i++) {
        int32_t s = 0;
        m[i] = base + i < len ? step_lanes(&seq_steps(t)[base + i]) : 0u;
        for (l = 0; l < NLANE; l++) if ((m[i] >> l) & 1u) s += FH[l];
        if (s > tall) tall = s;
        cnt += (m[i] >> ui.lane) & 1u;
    }
    if (tall < 104) tall = 104;
    for (i = 0; i < 16u; i++) {
        const step_t *st = &seq_steps(t)[base + i];
        int32_t x = (int32_t)i * 15 + 1, y = gy, now = hz_pos >= 0 && hz_pos / 16 == (int32_t)i;
        if (now) y -= (16 - hz_pos % 16) * (hz_pos % 16) / 14;   /* (its tower hops) */
        for (l = 0; l < NLANE; l++) {
            int32_t fh = FH[l] * 104 / tall, w;
            uint16_t c = now || l == ui.lane ? hz_c() : ux_mix(T_BG, T_TEXT, 95 - (int32_t)((l * 5u) % 8u) * 8);
            if (!((m[i] >> l) & 1u)) continue;
            cv_rect(x, y - fh, 13, fh - 1, c);
            if (l == ui.lane && pick && step_sound_note(t, st, snd) < 0) cv_rect(x + 2, y - fh + 2, 9, fh - 5, T_BG);   /* (another of its drums) */
            else
                for (w = y - fh + 4; w < y - 6; w += 9) {
                    uint16_t wc = (step_accents(st) >> l) & 1u ? T_TEXT : T_BG;   /* (an accent: the lights on) */
                    cv_rect(x + 3, w, 2, 4, wc);
                    cv_rect(x + 8, w, 2, 4, wc);
                }
            y -= fh;
        }
        top[i] = y;
        if (base + i < len) cv_rect(x, gy + 2, 13, base + i == ui.cursor ? 7 : 3, base + i == ui.cursor ? hz_c() : i % 4u ? T_LINE : hz_line_c());
        else cv_rect(x, gy + 2, 13, 1, T_LINE);
    }
    top[16] = top[0];
    i = hz_pos >= 0 ? (uint32_t)hz_pos / 16u : ui.cursor - base < 16u ? ui.cursor - base : 0u;   /* the asterisk */
    f = hz_pos >= 0 ? hz_pos % 16 : 0;
    sx = (int32_t)i * 15 + 8 + f * 15 / 16;
    sy = top[i] + (f > 8 ? (top[i + 1u] - top[i]) * (f - 8) / 8 : 0) - f * (16 - f) / 5 - 14;
    mol_asterisk(sx < 15 ? 15 : sx > 225 ? 225 : sx, sy < 14 ? 14 : sy, 15, T_TEXT, T_BG, &mol_face);
    mol_low(b, pick ? drum_sound_name(t, snd) : drum_lane_name(t, ui.lane), sizeof b);   /* the drum picked, its hits */
    cv_over = 1;
    if (sx > 110) hz_text(8, 12, TY_TX, b, hz_ct(), 0);
    else hz_text(232, 12, TY_TX, b, hz_ct(), 1);
    cv_over = 0;
    (void)cnt;
}
/* NOTES and the drum grid: the picture (rows 32 .. 191), the four values under it */
static void hz_seq(uint32_t sig, int grid)
{
    static uint32_t drawn;
    const track_t *t = TSEL;
    uint32_t cap = hz_cap(), idx = t->seq_idx;
    int32_t px;
    mol_face = mol_face_now(t);
    if (grid) {
        uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]), pos = t->seq_pos;
        px = song.playing && idx < (uint32_t)t->p[P_SLEN] && idx / 16u == ui.bank ?
             (int32_t)(idx % 16u * 16u + (pos < period ? (uint32_t)((uint64_t)pos * 16u / period) : 15u)) : -1;
        hz_pos = px;
    } else {
        px = notes_play_x(t);
        hz.play = px = px < 0 ? -1 : hz_nx(px);
    }
    sig += (uint32_t)(px + 2) * 65599u + mol_face_sig(&mol_face) * 40503u + (ui.hot_t != 0u) * 3u;
    if (ui.force || sig != drawn) {
        drawn = sig;
        if (!grid) hz_collect(t);
        hz_paint(32, 160, grid ? hz_towers : hz_metro);
    }
    hz_vals(194, cap);
}

/* ----------------------------------------------------------- mixer --- */
static struct { uint32_t strip[NPART]; uint8_t meter[NTRK]; } pvm;
static uint32_t hz_trk;
static void hz_fader(int32_t h)
{
    uint32_t k = hz_trk, sel = k == song.sel, hot = sel && ui.hot_t ? ui.hot_col + 1u : 0u, lvl = trk_level(k);
    const track_t *t = &trk[k];
    int mute = t->p[P_MUTE] != 0;
    int32_t x = 29, top = 26, bot = 140, y = bot - (int32_t)lvl * (bot - top) / 127, pan = clamp(t->p[P_PAN], -64, 63);
    uint16_t c = mute ? T_DIM : sel ? hz_c() : T_TEXT;
    char b[20], nm[20];
    (void)h;
    mol_bar(x, bot, x, top - 14, sel ? 160 : 112, T_LINE);
    mol_bar(x, bot, x, y, sel ? 160 : 112, mute ? T_LINE : ux_mix(T_BG, c, 45));
    if (pvm.meter[k] && !mute) mol_bar(x, bot, x, bot - pvm.meter[k] * (bot - y) / (TS_MH - 2), sel ? 160 : 112, c);   /* what sounds now */
    hz_tgt(x, y, sel ? 18 : 12, c, mute ? T_BG : mol_hub(k));
    if ((song.rec >> k) & 1u) mol_disc(x, y, sel ? 8 : 5, T_REC);
    sound_name(t, b);
    mol_low(nm, b, sizeof nm);
    {   /* its name: the first word that fits */
        uint32_t i;
        for (i = 0; nm[i] && nm[i] != ' '; i++) {}
        if (text_w(TY_LB, nm) > 56) nm[i] = 0;
        cv_free_text(x - (text_w(TY_LB, nm) < 56 ? text_w(TY_LB, nm) : 56) / 2, ty_y(158, TY_LB), TY_LB, nm, sel ? hz_ct() : T_TEXT, T_BG, 57);
    }
    if (mute) str_cpy(b, "mute", sizeof b);
    else if (!lvl) str_cpy(b, "off", sizeof b);
    else { int32_t db = LEVEL_DB_X10[lvl]; fmt_int(b, (db + (db < 0 ? -5 : 5)) / 10); str_cpy(b + str_len(b), " dB", 4); }
    hz_text(x, 177, TY_LB, b, mute ? T_REC : hot == 1u ? hz_ct() : T_MID, 2);
    mol_bar(x - 18, 195, x + 18, 195, 48, T_LINE);
    hz_dot(x + pan * 18 / 64, 195, hot == 2u ? 6 : 4, hot == 2u ? hz_c() : T_TEXT);
}
static void hz_mixer(void)
{
    uint32_t j;
    for (j = 0; j < NPART; j++) {
        uint32_t k = trk_group() + j, sig;
        int32_t m;
        if (k >= trk_n()) {
            if (ui.force) lcd_fill(2 + j * 59u, 32, 58, 206, T_BG);
            continue;
        }
        m = trk[k].p[P_MUTE] ? 0 : meter_px(trk[k].peak);
        trk[k].peak = 0;
        if (m < pvm.meter[k] - 1) m = pvm.meter[k] - 1; /* (falls ~2 dB a frame) */
        pvm.meter[k] = (uint8_t)(m < 0 ? 0 : m);
        { char nm[20]; sound_name(&trk[k], nm); sig = str_hash((uint32_t)(k == song.sel) * 2u + (ui.hot_t ? ui.hot_col + 1u : 0u) * 16u, nm); }
        sig += trk_level(k) * 7919u + (uint32_t)(trk[k].p[P_PAN] + 128) * 104729u + ux.gen * 977u + ux.pal * 31u + pvm.meter[k] * 613u +
               (uint32_t)(trk[k].p[P_MUTE] != 0) * 5u + ((song.rec >> k) & 1u) * 11u + k;
        if (!ui.force && sig == pvm.strip[j]) continue;
        pvm.strip[j] = sig;
        hz_trk = k;
        for (uint32_t band = 0; band < 206u; band += CV_MAX / 58u) {
            cv_begin_band(58, 206, T_BG, band);
            cv_bg = T_BG;
            hz_fader(206);
            cv_blit_band(2u + j * 59u, 32);
        }
    }
}

/* ------------------------------------------------------------- mod --- */
static void hz_mod_draw(int32_t h)
{
    uint32_t k = hz_row, hot = k == mod_ui_slot && ui.hot_t ? ui.hot_col + 1u : 0u;
    const int16_t *p = &TSEL->p[P_M1SRC + 3u * k];
    int sel = k == mod_ui_slot, on = p[0] && p[1] && p[2];
    int32_t a = clamp(p[2], TP[P_M1AMT].min, TP[P_M1AMT].max), cy = h / 2, x0, x1, w;
    uint16_t c = sel ? hz_c() : on ? T_TEXT : T_LINE;
    char s[2][16], v[16], u[16];
    const char *unit;
    const aafont_t *f = TY_TX;
    list_words(v, p[0] ? N_MSRC[clamp(p[0], 0, MS_N - 1)] : "--", sizeof v);
    list_words(u, p[1] ? mod_dst_name(TSEL, p[1]) : "--", sizeof u);
    mol_low(s[0], v, sizeof s[0]);
    mol_low(s[1], u, sizeof s[1]);
    if (text_w(f, s[0]) + text_w(f, s[1]) > 134) f = TY_LB;
    x0 = 8 + text_w(f, s[0]) + 22;
    x1 = 232 - text_w(f, s[1]) - 22;
    mol_bar(x0 - 6, cy, x1 + 6, cy, sel ? 80 : 48, sel ? hz_c() : hz_line_c());
    mol_pill(8, x0, cy, 32, hot == 1u ? T_TEXT : c);
    mol_pill(x1, 232, cy, 32, hot == 3u ? T_TEXT : c);
    hz_text((8 + x0) / 2, cy, f, s[0], on || sel ? mol_on(hot == 1u ? T_TEXT : c) : T_MID, 2);
    hz_text((x1 + 232) / 2, cy, f, s[1], on || sel ? mol_on(hot == 3u ? T_TEXT : c) : T_MID, 2);
    if (!p[0] && !p[1] && !a) return;
    param_format(&TP[P_M1AMT], a, v, &unit);
    w = text_w(TY_LB, v) / 2 + 8;
    if (w < 15) w = 15;
    mol_pill((x0 + x1) / 2 - w - 2, (x0 + x1) / 2 + w + 2, cy, 34, T_BG);
    mol_pill((x0 + x1) / 2 - w, (x0 + x1) / 2 + w, cy, 30, sel ? T_TEXT : T_LINE);
    hz_text((x0 + x1) / 2, cy, TY_LB, v, sel ? mol_on(T_TEXT) : T_TEXT, 2);
}
static void pv_mod_rows(void)
{
    static uint32_t sig;
    uint32_t k, sg = mod_ui_slot * 7u + ux.gen * 977u + ux.pal * 31u + song.sel * 13u + TSEL->eng_req * 613u + (ui.hot_t ? ui.hot_col + 1u : 0u) * 101u;
    for (k = 0; k < NMSLOT * 3u; k++) sg = (sg ^ (uint16_t)TSEL->p[P_M1SRC + k]) * 16777619u;
    if (!ui.force && sg == sig) return;
    sig = sg;
    for (hz_row = 0; hz_row < NMSLOT; hz_row++) hz_paint(33 + (int32_t)hz_row * 44, 44, hz_mod_draw);
}

/* ------------------------------------------------------------ rack --- */
/* FX's racks: the effects as a chain, in the order the sound goes through them; each its amount on a bar. The track's
 * three slots and what it sends to the shared ones; SHARED: its three and the return (and their ROUTE). The row picked large */
static void hz_rack_draw(int32_t h)
{
    static const uint8_t X[4] = {28, 22, 32, 26};
    const page_t *pg = cur_page();
    uint32_t sh = pg->scope == SC_GLOBAL, k = hz_row, keep = fx_rack_row[sh], hot = ui.hot_t ? ui.hot_col + 1u : 0u, j;
    const int16_t *fx = sh ? song.g + G_MFXTYPE : TSEL->p + P_FXTYPE;
    int sel = k == keep, on = k == FX_SLOTS || fx[k * FX_PARAMS] != FX_OFF;
    int32_t cy = 21, by = 38, xr = 232;
    const param_desc_t *d;
    int16_t *vp;
    const char *unit;
    char nm[20], b[16];
    (void)h;
    fx_rack_row[sh] = (uint8_t)k;                       /* (the row's KNOB 4, as if it were picked) */
    d = page_desc(pg, 3u, &vp);
    fx_rack_row[sh] = (uint8_t)keep;
    if (k) mol_bar(X[k], cy, X[k - 1u], cy - 50, 96, mol_gy());
    if (k < 3u) mol_bar(X[k], cy, X[k + 1u], cy + 50, 96, mol_gy());
    if (d && vp && on) {
        int32_t a = clamp(*vp, d->min, d->max);
        param_format(d, a, b, &unit);
        mol_bar(X[k], by, 232, by, sel ? 96 : 48, sel ? T_TEXT : hz_line_c());
        hz_dot(64 + (a - d->min) * 160 / (d->max - d->min), by, sel ? 8 : 5, sel ? hz_c() : T_TEXT);
        if (str_eq(unit, "%")) str_cpy(b + str_len(b), "%", 2);
        xr -= hz_text(xr, 17, sel ? TY_TX : TY_LB, b, hot == 4u && sel ? hz_ct() : sel ? hz_ct() : T_SEC, 1) + 8;
    }
    if (on) hz_tgt(X[k], cy, sel ? 19 : 13, sel ? hz_c() : T_TEXT, sel ? hz_c() : mol_hub(k));
    else { mol_disc(X[k], cy, sel ? 14 : 11, T_BG); mol_disc(X[k], cy, sel ? 13 : 10, sel ? hz_c() : T_DIM); mol_disc(X[k], cy, sel ? 9 : 7, T_BG); }
    if (k < FX_SLOTS) mol_low(nm, on ? N_FX[clamp(fx[k * FX_PARAMS], 0, FX_COUNT - 1)] : "empty", sizeof nm);
    else if (sh) str_cpy(nm, song.g[G_FXMODE] ? "return, split" : "return, chain", sizeof nm);
    else {
        str_cpy(nm, "shared", sizeof nm);
        for (j = 0; j < FX_SLOTS; j++)
            if (song.g[G_MFXTYPE + j * FX_PARAMS] != FX_OFF) {
                str_cpy(nm, "to ", sizeof nm);
                mol_low(nm + 3, N_FX[clamp(song.g[G_MFXTYPE + j * FX_PARAMS], 0, FX_COUNT - 1)], sizeof nm - 3u);
                break;
            }
    }
    {
        const aafont_t *f = sel && text_w(TY_VL, nm) <= xr - 60 ? TY_VL : ty_fit(TY_TX, nm, xr - 60);
        cv_over = 1;
        cv_free_text(60, ty_y(17, f), f, nm, on ? T_TEXT : T_DIM, T_BG, xr - 58);
        cv_over = 0;
    }
}
static void pv_rack_rows(void)
{
    static uint32_t sig;
    uint32_t sh = cur_page()->scope == SC_GLOBAL, k;
    const int16_t *fx = sh ? song.g + G_MFXTYPE : TSEL->p + P_FXTYPE;
    uint32_t sg = fx_rack_row[sh] * 7u + ux.gen * 977u + ux.pal * 31u + song.sel * 13u + sh * 5003u + (uint32_t)song.g[G_FXMODE] * 7907u + (ui.hot_t != 0u) * 17u;
    for (k = 0; k < FX_SLOTS * FX_PARAMS; k++) sg = (sg ^ (uint16_t)fx[k] ^ (uint32_t)(uint16_t)song.g[G_MFXTYPE + k] << 16) * 16777619u;
    for (k = 0; k < FX_SLOTS; k++) sg = (sg ^ (uint16_t)TSEL->p[P_FXSEND + k]) * 16777619u;
    sg = (sg ^ (uint16_t)song.g[G_FXRETURN]) * 16777619u;
    if (!ui.force && sg == sig) return;
    sig = sg;
    for (hz_row = 0; hz_row < 4u; hz_row++) hz_paint(38 + (int32_t)hz_row * 50, 50, hz_rack_draw);
}

/* ----------------------------------------------------------- tempo --- */
static int32_t hz_beat;
static void hz_tempo_draw(int32_t h)
{
    char b[8];
    int32_t i, w;
    (void)h;
    fmt_int(b, song.g[G_BPM]);
    w = song.g[G_BPM] >= 100 ? 116 : 140;               /* (the number as large as it goes) */
    w = mol_big(6, 92, w, b, hz_c());
    if (w < 196) hz_text(232, 86, TY_LB, "bpm", T_TEXT, 1);
    mol_bar(24, 116, 216, 116, 80, mol_gy());
    w = (int32_t)sig_beats();                           /* the bar's beats */
    for (i = 0; i < w; i++) {
        int32_t x = 24 + i * 192 / (w - 1);
        if (i == hz_beat) hz_tgt(x, 116, w > 7 ? 9 : 13, hz_c(), hz_c());
        else hz_dot(x, 116, w > 7 ? 5 : 8, T_TEXT);
    }
    for (i = 1; i < 4; i++)
        if (lcap[i].on) {
            int32_t x = 8 + (i - 1) * 78;
            cv_text(x, ty_y(140, TY_LB), TY_LB, lcap[i].label, T_MID);
            hz_val((uint32_t)i, x + 70, 162, TY_TX, hz_hot() == (uint32_t)i ? hz_ct() : T_TEXT, 60);
        }
}
static void hz_tempo(uint32_t sig)
{
    static uint32_t drawn;
    hz_beat = song.playing ? (int32_t)sig_beat() : 0;
    sig += (uint32_t)(hz_beat + 1) * 7919u + (uint32_t)song_sig * 104729u;
    if (!ui.force && sig == drawn) return;
    drawn = sig;
    hz_paint(32, 176, hz_tempo_draw);
}
