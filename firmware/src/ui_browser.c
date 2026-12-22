/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio) */
/* SAVE > PRESETS, the sound browser, a screen of its own in the large type (docs/design/README.md "Large type": C,
 * rows). At the top the track's numeral and the list (KNOB 1: ALL, the favourites, RECENT, the categories) in its
 * colour, the sound's place in it at the right (a message in its place while there is one; a fast turn's acceleration
 * beside it, "x4"). Under it the sounds (KNOB 2, PRESETS): the one shown a card tinted in the track's colour (its
 * name, its engine, its star: KNOB 3), two before and two after it, fading; the place as a bar at the right edge.
 * OCT- back (the sound from before the browser, when it loaded one), OCT+ keep; both go back to Stage.
 * Each part remembers what it drew and redraws when that changes. Included by ui_draw.c */
#define BR_TOP_H H_HEAD                                 /* the top: rows 0 .. 29 */
#define BR_BODY_Y 32                                    /* the sounds: rows 32 .. 237 */
#define BR_ROW 34
#define BR_CARD 60

static struct { uint32_t top, side, list, foot; } brv;  /* what each part drew */

/* LIST's names on the screen; the categories by CAT_* */
static const char *const BR_CAT[CAT_N] = {"-", "Bass", "Lead", "Pad", "Pluck", "Keys", "Drums", "FX", "Other",
                                          "Organ", "Strings", "Brass", "Wind", "Bells"};
static const char *browser_list_name(uint32_t m)
{
    return m == LM_ALL ? "All" : m == LM_FAV ? "Faves" : m == LM_RECENT ? "Recent" :
           BR_CAT[m - LM_CAT < NELEM(CAT_ORDER) ? CAT_ORDER[m - LM_CAT] : CAT_OTHER];
}
static int browser_shown_fav(void)                      /* the sound shown is a favourite */
{
    uint32_t k, src;
    if (!browse_pending())
        return preset_favorite();
    src = preset_at(brw.n, &k);
    return favorite_has(src, k);
}
static int browser_can_back(void) { return browse_loads != browse_mark || browse_pending(); }

/* the top: the track's numeral (filled in its colour), the list in its colour, the place at the right (or the message) */
static void browser_top(uint32_t cur, uint32_t total)
{
    if (head_shared_status() || song_picker.active) { draw_head(); return; }
    char d[2] = {(char)('1' + song.sel % NTRK), 0}, r[20];
    const aafont_t *tf = TY_TX, *lf = TY_LB;
    int pending = browse_pending(), badge = pending && brw.x > 1u;
    int32_t x, cy = BR_TOP_H / 2;
    uint32_t sig = song.sel * 7u + list_mode() * 131u + total * 1031u + cur * 3001u + ux.gen * 977u + ux.pal * 31u +
                   (ui.msg_t ? str_hash(3u, ui.msg) : 0u) + (badge ? brw.x : 0u) * 40503u;
    if (!ui.force && sig == brv.top)
        return;
    brv.top = sig;
    cv_begin(240, BR_TOP_H, T_BG);
    cv_rrect(4, cy - 11, 22, 22, 6, T_THEME, T_BG);
    cv_text_c(15, ty_y(cy, lf), lf, d, T_INK, T_THEME);
    x = cv_text_on(34, ty_y(cy, tf), tf, browser_list_name(list_mode()), T_THEME, T_BG) + 10;
    if (ui.msg_t) {
        cv_free_text(x, ty_y(cy, lf), lf, ui.msg, T_ACCENT, T_BG, 236 - x);
    } else if (total) {
        fmt_int(r, (int32_t)(cur < total ? cur : 0u) + 1);
        str_cpy(r + str_len(r), "/", 2);
        fmt_int(r + str_len(r), (int32_t)total);
        x = cv_text_r(236, ty_y(cy, lf), lf, r, T_MID, T_BG);
        if (badge) {                                    /* a fast turn: its acceleration */
            char b[4] = {'x', 0, 0, 0};
            fmt_int(b + 1, brw.x);
            cv_text_r(x - 8, ty_y(cy, lf), lf, b, T_THEME, T_BG);
        }
    }
    cv_blit(0, 0);
}

/* the sounds: the one shown huge in a band of the first colour with its star, two before and two after it, fading; the
 * lists (KNOB 1) along the foot, the one shown lit, the sound's place at the right */
static struct { uint32_t m, at, total; int fav, out; } brd;
static void browser_words(char *d, uint32_t n)
{
    uint32_t k, src = preset_at(n, &k);
    char tag[6], nm[16], w[20];
    entry_label(src, k, tag, nm);
    menu_words(w, nm[0] ? nm : tag, sizeof w);
    mol_low(d, w, 20);
}
static void browser_paint(int32_t h)
{
    int32_t r, x;
    uint32_t i;
    char b[20];
    if (!brd.total) hz_text(120, 84, TY_TX, brd.m == LM_FAV ? "no favourites" : brd.m == LM_RECENT ? "nothing loaded yet" : "no sounds", T_MID, 2);
    else {
        uint16_t bg = brd.out ? T_LINE : hz_c(), ink = brd.out ? T_TEXT : mol_on(bg);
        for (r = -2; r <= 2; r++) {
            int32_t n = (int32_t)brd.at + r, y = r < 0 ? (r + 2) * 26 + 13 : 124 + (r - 1) * 26 + 13;
            if (!r || n < 0 || n >= (int32_t)brd.total) continue;
            browser_words(b, (uint32_t)n);
            hz_text(12, y, TY_TX, b, ux_mix(T_BG, T_TEXT, r == -1 || r == 1 ? 78 : 45), 0);
        }
        cv_rect(0, 56, 240, 62, bg);
        browser_words(b, brd.at);
        {
            const aafont_t *f = text_w(TY_HR, b) <= 186 ? TY_HR : text_w(TY_VL, b) <= 186 ? TY_VL : ty_fit(TY_TX, b, 186);
            hz_text(12, 86, f, b, ink, 0);
        }
        if (brd.fav) mol_asterisk(216, 88, 13, ink, bg, &(mol_face_t){0});
        else mol_disc(216, 88, 4, ink);
    }
    for (i = 0, x = 12; i < 4u; i++) {                  /* the list shown and the next ones */
        mol_low(b, browser_list_name((brd.m + i) % LM_N), sizeof b);
        if (x + text_w(TY_LB, b) > 176) break;
        x += hz_text(x, h - 12, TY_LB, b, i ? T_MID : hz_ct(), 0) + 12;
    }
    if (brd.total) {
        fmt_int(b, (int32_t)brd.at + 1);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)brd.total);
        hz_text(232, h - 12, TY_LB, b, T_TEXT, 1);
    }
}
static void browser_list(uint32_t cur, uint32_t total)
{
    uint32_t sig;
    brd.m = list_mode();
    brd.out = cur >= total;
    brd.at = brd.out ? 0u : cur;
    brd.total = total;
    brd.fav = browser_shown_fav();
    sig = brd.at * 7u + total * 131u + brd.m * 1031u + (uint32_t)browse_pending() * 3u + (uint32_t)brd.out * 17u + (uint32_t)brd.fav * 5u +
          song.sel * 11u + up_gen * 7919u + ux.gen * 977u + ux.pal * 31u;
    if (!ui.force && sig == brv.list) return;
    brv.list = sig;
    hz_paint(BR_BODY_Y, 240 - BR_BODY_Y, browser_paint);
}

static void browser_draw(void)
{
    uint32_t total, cur = preset_pos(&total);
    if (ui.force)                                       /* (the canvases cover the rest) */
        lcd_fill(0, BR_TOP_H, 240, BR_BODY_Y - BR_TOP_H, T_BG);
    if (ui.msg_t || (browse_pending() && brw.x > 1u)) browser_top(cur, total);   /* (a message, a fast turn) */
    else { if (brv.top) { brv.top = 0; ui.head_sig = ~0u; } draw_head(); }
    browser_list(cur, total);                           /* (the busiest last: the SPI sends it during the next frame) */
}

/* OCT+ keeps the sound shown (a pending one loads now), OCT- goes back to the one from before the browser (the loads
 * since are one undo level: ui.c load_begin); either way back to Stage */
static void browser_key(int keep)
{
    if (song_picker.active) { song_preset_finish(keep); return; }
    if (keep) {
        browse_commit();
    } else if (browser_can_back()) {
        brw.on = 0;
        if (browse_loads != browse_mark)
            undo_step(0);
    }
    go_home();
}
