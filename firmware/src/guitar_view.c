/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* SCL > STRUM's picture (guitar.c; included by ui_graph.c, drawn by graph_chord while STRUM is on): the chord as a
 * chord box laid on its side, as tab reads: the high E on top, the nut (or the capo) at the left, four frets from the
 * shape's lowest; a dot on each fretted string (the root's the accent), a ring on the open ones, a cross on the muted
 * ones, a barre's bar; a string just plucked shakes, dying out over 600 ms. Its name at the top left, the capo and the
 * tuning at the right; the position (its first fret) under the neck. */
#define GV_X0 50                                       /* the nut */
#define GV_W 44                                        /* a fret */
#define GV_Y0 30                                       /* the high E */
#define GV_DY 13
static void graph_gtr(const track_t *t)
{
    char b[16];
    uint32_t s, base = 1, maxf = 0, minf = 99, atmin = 0, lo = GT_NS, hi = 0, nfr = 0;
    int32_t y, x;
    uint16_t bg = T_SURF;
    (void)t;
    for (s = 0; s < GT_NS; s++)
        if (gt.fret[s] > 0) {
            nfr++;
            if ((uint32_t)gt.fret[s] > maxf) maxf = (uint32_t)gt.fret[s];
            if ((uint32_t)gt.fret[s] < minf) minf = (uint32_t)gt.fret[s];
        }
    if (maxf > 4u) base = minf;
    if (gt.has) chord_name(b, gt.root, gt.mask);
    else str_cpy(b, "OPEN", sizeof b);
    cv_text(12, ty_y(12, TY_TX), TY_TX, b, gt.has ? T_TEXT : T_MID);
    str_cpy(b, N_GTUNE[(uint32_t)gtr_set[GS_TUNE] % 7u], sizeof b);
    if (gtr_set[GS_CAPO]) {
        uint32_t l = str_len(b);
        str_cpy(b + l, "  C", sizeof b - l);
        fmt_int(b + str_len(b), (uint32_t)gtr_set[GS_CAPO]);
    }
    cv_text_r(228, ty_y(12, TY_LB), TY_LB, b, T_MID, bg);
    for (x = 1; x <= 4; x++)                           /* the frets */
        cv_rect(GV_X0 + x * GV_W, GV_Y0, 1, 5 * GV_DY + 1, ux_mix(bg, T_MID, 45));
    if (base == 1u)                                    /* the nut, or the capo */
        cv_rect(GV_X0 - 3, GV_Y0 - 2, gtr_set[GS_CAPO] ? 5 : 3, 5 * GV_DY + 5, gtr_set[GS_CAPO] ? T_ACCENT : T_TEXT);
    else {
        fmt_int(b, base);
        str_cpy(b + str_len(b), "fr", sizeof b - str_len(b));
        cv_text_c(GV_X0 + GV_W / 2, ty_y(GV_Y0 + 5 * GV_DY + 13, TY_LB), TY_LB, b, T_MID, bg);
        cv_rect(GV_X0, GV_Y0, 1, 5 * GV_DY + 1, ux_mix(bg, T_MID, 45));
    }
    for (s = 0; s < GT_NS; s++) {                      /* the strings, shaking when just plucked */
        uint32_t age = fm1_ms - gt.pick_ms[s];
        int32_t amp = gt.snd[s] && age < 600u ? (int32_t)(600u - age) * 3 / 600 : 0, px = GV_X0, py;
        uint16_t c = gt.snd[s] ? T_THEME : gt.fret[s] >= 0 ? ux_mix(bg, T_TEXT, 70) : ux_mix(bg, T_MID, 40);
        y = GV_Y0 + (int32_t)(5u - s) * GV_DY;
        py = y;
        for (x = GV_X0 + 8; x <= GV_X0 + 4 * GV_W; x += 8) {
            int32_t yy = y + (amp ? amp * BV_SIN[(uint32_t)(x / 2 + (int32_t)ui.frame * 9) & 63u] / 1024 : 0);
            cv_line_t(px, py, x, yy, c, s < 3u ? 2 : 1);
            px = x;
            py = yy;
        }
        if (gt.fret[s] < 0) {                          /* muted: a cross */
            cv_line(GV_X0 - 18, y - 4, GV_X0 - 10, y + 4, T_MID);
            cv_line(GV_X0 - 18, y + 4, GV_X0 - 10, y - 4, T_MID);
        } else if (gt.fret[s] == 0)                    /* open: a ring */
            cv_ring(GV_X0 - 14, y, 9, gt.snd[s] ? T_THEME : T_TEXT);
        if (gt.fret[s] > 0 && (uint32_t)gt.fret[s] == minf) {
            atmin++;
            if (s < lo) lo = s;
            if (s > hi) hi = s;
        }
    }
    if ((atmin >= 3u || (atmin >= 2u && nfr > 4u)) && minf < 99u)   /* a barre */
        cv_rect(GV_X0 + (int32_t)(minf - base) * GV_W + GV_W / 2 - 4, GV_Y0 + (int32_t)(5u - hi) * GV_DY,
                8, (int32_t)(hi - lo) * GV_DY, T_THEME);
    for (s = 0; s < GT_NS; s++)                        /* the fingers */
        if (gt.fret[s] > 0) {
            uint32_t rel = (uint32_t)((int32_t)gt_note(s) - (int32_t)gt.root + 1200) % 12u;
            x = GV_X0 + (int32_t)((uint32_t)gt.fret[s] - base) * GV_W + GV_W / 2;
            y = GV_Y0 + (int32_t)(5u - s) * GV_DY;
            cv_disc(x, y, 11, gt.has && rel == 0u ? T_ACCENT : T_THEME, 0);
        }
}
