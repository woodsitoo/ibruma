/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio) */
/* Melodee's Stage (HOME), in the large type (docs/design/README.md "Large type": C, rows).
 * Stage: the header (where you are: the engine, a kit's name); a full-width row per track in use, sharing rows
 * 32 .. 205 (four 42 px, three 56, two 86, one 174): the track's numeral filled in its colour, the sound (20 px; two
 * tracks 28 px; one track 48 px when it fits), under it its role (the sound's category) in its colour and what plays
 * (the pattern, the next one waiting for the bar; one track: ARP, HOLD, CHORD, the scale too), the bar playing as
 * 4 x 4 steps at the right (one, two tracks: 16 in a row under the words); each row tinted in its track's colour, the
 * selected one more and outlined in it; the pattern a pill in it. No level (MIXER has it). Under them the band (rows 210 .. 239): the notes the selected track played and
 * their chord over its waveform, faint (a DRUM track: its lanes, lit as they hit). The first turn of a knob drops the
 * track's four knobs (its engine's, stage_page) in as the pages' strip (ST_DROP frames) and under them what the knob
 * turning shapes (a filter's response, an envelope, the waveform), nothing over it; ST_KNOB_MS after the last turn they
 * go and the rows are whole again. An armed track's row has a soft red border (stage_rec_paint): breathing while it
 * waits, a flash on each beat while it records.
 * Each part remembers what it drew: a row redraws when its sound, pattern or steps change, the playhead its steps
 * alone; the band follows the scope every other frame, drawn last (the SPI, 12 MHz, sends it while the next frame is
 * worked out: a blit right after it would wait for it, lcd_window).
 */
#define ST_ROW_Y 32                                     /* the rows: 32 .. 205, 2 px apart */
#define ST_ROWS_H 174
#define ST_BAND_Y 210                                   /* the band: rows 210 .. 239 */
#define ST_BAND_H 30
#define ST_KNOB_MS 1500u                                /* the knobs stay this long after the last turn */
#define ST_DROP 4u                                      /* .. and drop in over this many frames */
#define ST_PMIN 5                                       /* the steps' smallest dot pitch (px) */
#define ST_PMAX 12                                      /* .. and the largest */

static uint32_t stage_hit(uint32_t lane);
static int32_t st_row_h(void)
{
    int32_t n = (int32_t)stage_rows();
    return (ST_ROWS_H - 2 * (n - 1)) / n;
}
static int32_t st_row_y(uint32_t k) { return ST_ROW_Y + (int32_t)k * (st_row_h() + 2); }
/* the x of a text centred on cx in at most maxw px */
static int32_t st_mid_x(int32_t cx, const aafont_t *f, const char *s, int32_t maxw)
{
    int32_t w = text_w(f, s);
    return cx - (w < maxw ? w : maxw) / 2;
}
static int pattern_empty(uint32_t k, uint32_t b);       /* ui_patterns.c */
/* track k plays no pattern: all eight empty (no note, no motion), none waiting, not armed (the synth's Stage) */
static int stage_seq_idle(uint32_t k)
{
    uint32_t b;
    if (trk[k].pattern_next < NPAT || ((song.rec >> k) & 1u))
        return 0;
    for (b = 0; b < trk_npat(k); b++)
        if (!pattern_empty(k, b))
            return 0;
    return 1;
}

static struct {
    uint32_t col[NTRK], grid[NTRK];                     /* each row's drawn state, its steps' */
    uint8_t hit_t[NLANE];                               /* frames a DRUM lane's name stays lit */
    uint8_t hit_trk;                                    /* .. of this track */
    uint32_t knob_ms;                                   /* the last knob turn on Stage (| 1), 0 none */
    uint8_t out, drop;                                  /* the knobs out; frames still dropping */
} stage;

static void view_reset(void);                           /* ui_view.c */
static uint32_t stage_hit(uint32_t lane) { return stage.hit_t[lane % NLANE]; }
static void stage_knob_touch(void) { stage.knob_ms = fm1_ms | 1u; }   /* (ui_input.c: a knob on Stage) */
static int stage_knobs_out(void) { return stage.knob_ms && fm1_ms - (stage.knob_ms & ~1u) < ST_KNOB_MS; }

/* ------------------------------------------------------- the knobs --- */
/* a knob's label: the panel's, plain words for CZ-1's (its panel says R1, L1 ..) */
static const char *stage_label(uint32_t k, const param_desc_t *d)
{
    static const char *const CZ_L[4] = {"WAVE", "DCW", "DETUNE", "VIBRATO"};
    return stage_pg.scope == SC_CZ1 ? CZ_L[k & 3u] : d->label;
}
/* a knob's value as Stage shows it: the Prophet's 0..127 panel values in % (the mockup's CUTOFF 62 %) */
static void stage_value(const page_t *sp, const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    if (sp->scope == SC_P5 && d->fmt == F_INT && d->min == 0 && d->max == 127) {
        fmt_int(val, (v * 100 + 63) / 127);
        *unit = "%";
        return;
    }
    param_format(d, v, val, unit);
}
/* the four cards (while the knobs are out): a value without effect on the sound as it is drawn dim */
static void stage_columns(void)
{
    const page_t *sp = stage_page();
    uint32_t c;
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        const char *unit;
        char val[12];
        const param_desc_t *d = page_desc(sp, c, &vp);
        int dim = (sp->scope == SC_CZ1 && !cz_ed_active(cz_patch_of(song.sel % NTRK)->raw, sp->id[c])) ||
                  (sp->scope == SC_P5 && !p5_ed_active(TSEL, sp->id[c]));
        if (!d || !vp || !d->label || d->label[0] == '-') {
            draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
            continue;
        }
        stage_value(sp, d, *vp, val, &unit);
        draw_column(c, stage_label(c, d), val, unit, dim ? T_DIM : VAL(c), d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, *vp),
                    ICON_NONE);
    }
}

/* ------------------------------------------------------- the band --- */
/* the output's waveform over w px from x 8, smooth: triggered on a rising zero crossing, auto-scaled, each sample
 * the mean of three, 2 px anti-aliased (gfx.c cv_vspan_aa); rows top .. top + h */
static void stage_wave(uint16_t c, int32_t top, int32_t h)
{
    int16_t *snap = scope_snap;
    uint32_t w = scope_w, i, trig = 1;
    int32_t peak = 1500, x, py = 0, cy = (top + h / 2) * 16 - 16;
    for (i = 0; i < SCOPE_N; i++) {
        if(!cv_top)snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        if (snap[i] > peak) peak = snap[i];
        else if (-snap[i] > peak) peak = -snap[i];
    }
    for (i = 2; i < SCOPE_N - 240u; i++)
        if (snap[i - 1] < 0 && snap[i] >= 0) { trig = i; break; }
    for (x = 0; x < (h < ST_BAND_H ? 194 : 224); x++) {
        uint32_t k = trig + (uint32_t)x;
        int32_t v = ((int32_t)snap[k - 1u] + 2 * snap[k] + snap[k + 1u]) / 4;
        int32_t y = cy - v * (h / 2 - 4) * 16 / peak;
        cv_vspan_aa(8 + x, x ? py : y, y, c);
        py = y;
    }
}

/* the notes the selected track played (live_last: its last voicing, held or let go), the chord they make, in front of
 * what is on the canvas (cv_over), capitals centred on row cy: the chord (the text face), then the notes (the label
 * face, the track's colour). Held: in text; let go: faded into the background. 0 none, 1 let go, 2 held */
static int stage_notes(int32_t x1, int32_t cy)
{
    uint32_t bits[4], i, n = 0, pcs = 0, root = 0, bass, held = 0, k = song.sel % NTRK;
    uint8_t note[8];
    char b[48];
    const char *q;
    uint16_t c, cn;
    int32_t x = 10;
    const aafont_t *tf = TY_TX, *lf = TY_LB;
    fm1_irq_off();                                      /* one coherent ISR snapshot, nothing drawn meanwhile */
    for (i = 0; i < 4u; i++) {
        bits[i] = live_last[k][i];
        held |= live_held[k][i];
    }
    fm1_irq_on();
    for (i = 0; i < 128u; i++)
        if ((bits[i >> 5] >> (i & 31u)) & 1u) {
            pcs |= 1u << (i % 12u);
            if (n < sizeof note) note[n] = (uint8_t)i;
            n++;
        }
    if (!n) return 0;
    c = held ? T_TEXT : ux_mix(T_BG, T_THEME, 75);
    cn = held ? T_THEME : ux_mix(T_BG, T_THEME, 55);
    bass = note[0] % 12u;
    q = micro_active(TSEL) ? 0 : chord_of(pcs, bass, &root);
    if (q) {
        x = cv_text(x, ty_y(cy, tf), tf, N_NOTE[root], c);
        x = cv_text(x, ty_y(cy, tf), tf, q, c);
        if (root != bass) {
            x = cv_text(x + 2, ty_y(cy, tf), tf, "/", c);
            x = cv_text(x, ty_y(cy, tf), tf, N_NOTE[bass], c);
        }
        x += 10;
    }
    notes_fit(b, note, n, lf, x1 - x);
    cv_text(x, ty_y(cy, lf), lf, b, cn);
    return (int)(1u + (held != 0u));
}
/* HOME's notes alone (tests/ui_test.c): 1 = there were notes */
static int graph_notes(void) { return stage_notes(220, ST_BAND_H / 2) != 0; }

/* a DRUM track: its eight lanes across the band, a lane's name lit (the track's colour, a bar under it) while it hits
 * (drum_flash: the ISR's), else dim */
static void stage_hits(void)
{
    uint32_t l;
    const aafont_t *lf = TY_LB;
    cv_over = 0;
    for (l = 0; l < NLANE; l++) {
        int32_t xc = 2 + 25 * (int32_t)l + 12;
        int lit = stage.hit_t[l] != 0u;
        cv_text_c(xc, ty_y(ST_BAND_H / 2 - 2, lf), lf, drum_lane_abbr(TSEL, l), lit ? T_THEME : T_DIM, T_BG);
        if (lit)
            cv_rrect(xc - 9, ST_BAND_H - 5, 18, 3, 1, T_THEME, T_BG);
    }
}

/* While the knobs are out, the picture under them: what the one turning shapes (a filter's response: cutoff, resonance,
 * the Prophet's envelope amount too; an envelope: its attack .. release); 0 = the waveform */
enum { SP_NONE, SP_FILTER, SP_ENV };
static uint32_t stage_picture(int32_t *v)
{
    const page_t *sp = stage_page();
    uint32_t hot = ui.hot_col & 3u, id = sp->id[hot], k;
    if (!stage.out)                                     /* (the frame's: the clock may pass ST_KNOB_MS while it draws) */
        return SP_NONE;
    if (sp->scope == SC_P5) {
        const uint8_t *r = p5_patch_of(TSEL)->raw;
        if (id == P5_CUTOFF || id == P5_RESONANCE || id == P5_ENV_FILTER) {
            v[0] = r[P5_CUTOFF];
            v[1] = r[P5_RESONANCE];
            return SP_FILTER;
        }
        if (id == P5_RELEASE_AMP) {
            v[0] = r[P5_ATTACK_AMP]; v[1] = r[P5_DECAY_AMP]; v[2] = r[P5_SUSTAIN_AMP]; v[3] = r[P5_RELEASE_AMP];
            return SP_ENV;
        }
        return SP_NONE;
    }
    if (sp->scope != SC_ENGINE)
        return SP_NONE;
    if (id >= P_COUNT) return SP_NONE;
    if (id >= P_ATK && id <= P_REL) {
        for (k = 0; k < 4u; k++)
            v[k] = TSEL->p[P_ATK + k];
        return SP_ENV;
    }
    {   /* an engine's filter: its F_CUTOFF knob and the RES beside it */
        int32_t cut = -1, res = 0;
        for (k = 0; k < 4u; k++) {
            if (sp->id[k] >= P_COUNT) continue;
            const param_desc_t *d = track_desc(TSEL, sp->id[k]);
            if (d->fmt == F_CUTOFF) cut = (int32_t)k;
            else if (str_eq(d->label, "RES")) res = TSEL->p[sp->id[k]];
        }
        if (cut < 0 || (hot != (uint32_t)cut && !str_eq(track_desc(TSEL, id)->label, "RES")))
            return SP_NONE;
        v[0] = TSEL->p[sp->id[cut]];
        v[1] = res;
        return SP_FILTER;
    }
}
/* a low-pass response: flat, the resonance's peak at the cutoff (a dotted line), then the slope; cut, res 0..127;
 * rows top .. bot */
static void stage_filter(int32_t cut, int32_t res, uint16_t c, int32_t top, int32_t bot)
{
    int32_t x, fc = 10 + clamp(cut, 0, 127) * 200 / 127, peak = clamp(res, 0, 127) * (bot - top) / 4 / 127;
    int32_t y0 = (top + (bot - top) * 2 / 5) * 16, py = 0;
    for (x = top; x < bot; x += 5)
        cv_rect(fc, x, 1, 2, ux_mix(T_BG, c, 60));
    for (x = 0; x < 220; x++) {
        int32_t d = 8 + x - fc, y = y0 - peak * 16 * 64 / (64 + d * d) + (d > 0 ? d * 14 : 0);
        y = clamp(y, top * 16, bot * 16);
        cv_vspan_aa(8 + x, x ? py : y, y, c);
        py = y;
    }
}

static void stage_panel_hits(void)                      /* every frame: the DRUM lanes hit since the last one */
{
    uint8_t f[NTRK];
    uint32_t k, sel = song.sel % NTRK, l;
    fm1_irq_off();
    for (k = 0; k < NTRK; k++) {
        f[k] = drum_flash[k];
        drum_flash[k] = 0;
    }
    fm1_irq_on();
    if (stage.hit_trk != sel + 1u) {
        stage.hit_trk = (uint8_t)(sel + 1u);
        memset(stage.hit_t, 0, sizeof stage.hit_t);
    }
    for (l = 0; l < NLANE; l++)
        stage.hit_t[l] = (f[sel] >> l) & 1u ? 10u : stage.hit_t[l] ? stage.hit_t[l] - 1u : 0u;
}
/* the band: the selected track's waveform, faint, the chord and notes in front (a DRUM track: its lanes) */
static void stage_band(void)
{
    uint32_t sel = song.sel % NTRK, drum = (uint32_t)drum_track(TSEL), i;
    int held = 0;
    cv_begin(240, ST_BAND_H, T_BG);
    if (!drum) {
        fm1_irq_off();
        for (i = 0; i < 4u; i++) held |= live_held[sel][i] != 0u;
        fm1_irq_on();
    }
    cv_over = 1;                                        /* (blended over what is there) */
    if (drum)
        stage_hits();
    else if (!stage_notes(200, ST_BAND_H / 2)) {        /* nothing played yet: the waveform alone */
        cv_over = 0;
        stage_wave(ux_mix(T_BG, T_THEME, 45), 1, ST_BAND_H - 2);
    }
    cv_over = 0;
    {   /* the asterisk, listening */
        mol_face_t f = mol_face_now(TSEL);
        mol_asterisk(222, 16, 14, mol_col(song.sel), T_BG, &f);
    }
    (void)held;
    cv_blit(0, ST_BAND_Y);
}

/* the knobs out: under their strip, what the knob turning shapes (its value: the strip) */
static void stage_shape(void)
{
    int32_t pv[4];
    uint32_t pic = stage_picture(pv);
    for (uint32_t band = 0; band < (uint32_t)(H_GRAPH); band += CV_MAX / (240)) {
        cv_begin_band(240,H_GRAPH,T_BG,band);
        cv_bg = T_BG;
        if (pic == SP_FILTER)
            stage_filter(pv[0], pv[1], ux_mix(T_BG, T_THEME, 70), 8, H_GRAPH - 8);
        else if (pic == SP_ENV)
            graph_adsr_v(pv[0], pv[1], pv[2], pv[3], 8, H_GRAPH - 8, ux_mix(T_BG, T_THEME, 70));
        else
            stage_wave(ux_mix(T_BG, T_THEME, 70), 8, H_GRAPH - 16);
        cv_blit_band(0, Y_GRAPH);
    }
}

/* ------------------------------------------------------- the rows --- */
/* track k's sound as a list entry (browse.c cur_entry, which reads the selected track) */
static void stage_entry(uint32_t k, uint32_t *src, uint32_t *kk)
{
    uint8_t s = song.sel;
    song.sel = (uint8_t)k;
    cur_entry(src, kk);
    song.sel = s;
}
/* a name in two lines of w px in face f: the first ends at the last space, '.' or '-' that fits (one long word: cut),
 * the rest below (MIXER's strips) */
static void stage_two_lines(const char *s, char *a, char *b, int32_t w, const aafont_t *f)
{
    uint32_t i, cut = 0;
    for (i = 0; s[i] && i < 15u; i++)                   /* (cut: the first line's length; a space goes) */
        if (s[i] == ' ' || s[i] == '.' || s[i] == '-') {
            uint32_t n = i + (s[i] != ' ');
            str_cpy(a, s, n + 1u);
            if (n && text_w(f, a) <= w) cut = n;
        }
    if (!cut || text_w(f, s) <= w) {
        str_cpy(a, s, 16);
        b[0] = 0;
        return;
    }
    str_cpy(a, s, cut + 1u);
    str_cpy(b, s + cut + (s[cut] == ' '), 16);
}
/* every step of track t's pattern in a place w x h, a bar (16 steps) a block: a line of 16, two rows of 8 or four of 4
 * (the steps of a beat together, a little apart from the next beat's), the blocks in rows and columns; of these the
 * shape that gives the largest dots (pitch ST_PMIN .. ST_PMAX). The dots as an LED matrix: a hit in the track's colour,
 * a tie half of it, a rest faintly, the step playing in text */
typedef struct { int8_t r, c, br, bc, p; int16_t w, h; } st_lay_t;
static int32_t st_bgap(int32_t p) { return p / 3; }                     /* (between two beats in a row) */
static int32_t st_gap(int32_t p) { return p / 2 + 2; }                  /* (between two bars side by side) */
static int32_t st_vgap(int32_t r, int32_t p) { return r == 1 ? (p / 3 > 2 ? p / 3 : 2) : st_gap(p); }   /* (.. one under
                                                                         * the other: lines close, as one pattern) */
static uint32_t st_bars(const track_t *t) { return ((uint32_t)clamp(t->p[P_SLEN], 1, NSTEP) + 15u) / 16u; }
static int st_fit(st_lay_t *l, uint32_t nb, int32_t r, int32_t c, int32_t p, int32_t w, int32_t h)   /* shape r x c at
                                                                                               * pitch p in w x h */
{
    int32_t br;
    for (br = 1; br <= (int32_t)nb; br++) {
        int32_t bc = ((int32_t)nb + br - 1) / br, bw = c * p + (c / 4 - 1) * st_bgap(p);
        int32_t tw = bc * bw + (bc - 1) * st_gap(p), th = br * r * p + (br - 1) * st_vgap(r, p);
        if (tw <= w && th <= h) {
            l->r = (int8_t)r, l->c = (int8_t)c, l->br = (int8_t)br, l->bc = (int8_t)bc, l->p = (int8_t)p;
            l->w = (int16_t)tw, l->h = (int16_t)th;
            return 1;
        }
    }
    return 0;
}
static st_lay_t st_layout(uint32_t nb, int32_t w, int32_t h)   /* the largest dots; lines of 16 if they come close */
{
    static const int8_t SH[3][2] = {{1, 16}, {2, 8}, {4, 4}};
    st_lay_t l = {4, 4, 1, (int8_t)nb, ST_PMIN, 0, 0}, line = l;
    int32_t p, k, lp = 0;
    for (p = ST_PMAX; p >= ST_PMIN && !lp; p--)
        lp = st_fit(&line, nb, 1, 16, p, w, h) ? p : 0;
    for (p = ST_PMAX; p >= ST_PMIN; p--)
        for (k = 0; k < 3; k++)
            if (st_fit(&l, nb, SH[k][0], SH[k][1], p, w, h))
                return lp && lp >= p - 2 ? line : l;
    if (lp)
        return line;
    l.w = (int16_t)(nb * 4u * ST_PMIN + (nb - 1u) * (uint32_t)st_gap(ST_PMIN));   /* (none fits: the smallest blocks) */
    l.h = 4 * ST_PMIN;
    return l;
}
static void stage_steps(const track_t *t, uint32_t ph, uint16_t tc, uint16_t bg, int32_t x, int32_t y, const st_lay_t *l)
{
    uint32_t i, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    int32_t p = l->p, d = p <= 6 ? p - 1 : p - (p / 4 > 2 ? p / 4 : 2);   /* (the dots: 4 px at a pitch of 5, 9 at 12) */
    int32_t bw = l->c * p + (l->c / 4 - 1) * st_bgap(p), bh = l->r * p;
    for (i = 0; i < len; i++) {
        const step_t *st = &seq_steps(t)[i];
        uint32_t b = i / 16u, j = i % 16u, col = j % (uint32_t)l->c, row = j / (uint32_t)l->c;
        uint16_t c = i == ph ? T_TEXT : step_on(st) ? tc : st->time == ST_TIE ? ux_mix(bg, tc, 55) : ux_mix(bg, tc, 22);
        int32_t px = x + (int32_t)(b % (uint32_t)l->bc) * (bw + st_gap(p)) + (int32_t)col * p + (int32_t)(col / 4u) * st_bgap(p);
        int32_t py = y + (int32_t)(b / (uint32_t)l->bc) * (bh + st_vgap(l->r, p)) + (int32_t)row * p;
        cv_disc(px + p / 2, py + p / 2, d, c, 0);
    }
}
/* An armed track's row: its edge lit in REC's red, soft: faded in from the row's rounded edge, squared, over ST_RB px
 * (the Stage light's edge fade, ui_glow.c glow_paint_at until 1.4.0-rc.4). Its level: 0 not armed; breathing while it
 * waits (stopped, waiting for the loop: the REC LED's grammar); a flash on each beat, fading over it, while it records */
#define ST_RB 7                                         /* the border's reach into a row (one track's card: 10) */
static uint32_t stage_rec_lv(uint32_t k)
{
    static const uint8_t BR[8] = {8, 7, 5, 3, 2, 3, 5, 7}, BT[4] = {8, 5, 3, 2};
    uint32_t b = seq_beat_samples();
    if (!((song.rec >> k) & 1u))
        return 0;
    if ((((song.rec & ~song.rec_wait) >> k) & 1u) && song.playing && !seq_counting() && !chain.running && b)
        return BT[(beat_pos * 4u / b) & 3u];
    return BR[(fm1_ms / 125u) & 7u];
}
/* .. painted over the canvas as it is (the row's tint, before its words): the canvas's corner at (ox, oy) in the row
 * (w x h, corners of radius r), its rows from -cv_oy (a slice). Level lv: 3 lv of 32 of the way to red at the edge */
static void stage_rec_paint(int32_t ox, int32_t oy, int32_t w, int32_t h, int32_t r, uint32_t lv)
{
    int32_t rb = h >= 80 ? 10 : ST_RB, x, y;
    uint8_t f[10];
    if (!lv)
        return;
    for (x = 0; x < rb; x++)
        f[x] = (uint8_t)((uint32_t)((rb - x) * (rb - x)) * 3u * lv / (uint32_t)(rb * rb));
    for (y = (int32_t)cv_top; y < (int32_t)(cv_top+cv_rows); y++) {
        int32_t Y = oy + y - cv_oy, dy = Y < h - 1 - Y ? Y : h - 1 - Y;
        uint16_t *row = cv_px + ((uint32_t)y-cv_top) * cv_w;
        if (dy < 0)
            continue;
        for (x = 0; x < (int32_t)cv_w; x++) {
            int32_t X = ox + x, dx = X < w - 1 - X ? X : w - 1 - X, d = dx < dy ? dx : dy;
            if (dx < 0)
                continue;
            if (d >= rb) {                              /* (the middle, out of reach: on to the right edge's) */
                if (X < w / 2 && w - rb - ox > x)
                    x = w - rb - ox - 1;
                continue;
            }
            if (dx < r && dy < r) {                     /* (a corner: from its arc; outside it, the background) */
                int32_t q = (r - dx) * (r - dx) + (r - dy) * (r - dy), s = 0;
                while ((s + 1) * (s + 1) <= q)
                    s++;
                if (s > r)
                    continue;
                d = r - s;
            }
            if (f[d])
                row[x] = swap16(mix565(swap16(row[x]), T_REC, f[d]));
        }
    }
}

/* the row's discs: this track's over its neighbours' (a big one reaches into their rows) and the bonds between; row k's
 * canvas (h + 2 rows a row) */
static void stage_discs(uint32_t k, int32_t h)
{
    int32_t j, base = (int32_t)trk_group(), end = base + (int32_t)stage_rows();
    static const int8_t ORD[3] = {-1, 1, 0};
    mol_trk_t me = mol_track_at(k, h, k == song.sel);
    uint32_t i;
    for (i = 0; i < 2u; i++) {
        j = (int32_t)k + ORD[i];
        if (j >= base && j < end) {
            mol_trk_t m = mol_track_at((uint32_t)j, h, (uint32_t)j == song.sel);
            mol_bar(me.x, me.y, m.x, m.y + ORD[i] * (h + 2), 6 * 16, mol_gy());
        }
    }
    for (i = 0; i < 4u; i++) {                          /* (the selected one last: it lies over the others) */
        uint32_t lv;
        mol_trk_t m;
        int32_t o = i < 3u ? ORD[i] : (int32_t)song.sel - (int32_t)k, y;
        j = (int32_t)k + o;
        if (j < base || j >= end || (i == 3u && (o < -1 || o > 1)))
            continue;
        m = mol_track_at((uint32_t)j, h, (uint32_t)j == song.sel);
        y = m.y + o * (h + 2);
        if (j >= (int32_t)trk_n()) {                    /* a place not in use */
            mol_disc(m.x, y, m.r - 3, T_DIM);
            mol_disc(m.x, y, m.r - 5, T_BG);
            continue;
        }
        if ((lv = stage_rec_lv((uint32_t)j)) != 0u) {   /* armed: a red ring, breathing or on the beat */
            mol_disc(m.x, y, m.r + 4, T_BG);
            mol_disc(m.x, y, m.r + 3, ux_mix(T_BG, T_REC, 28 + (int32_t)lv * 9));
        }
        if (trk[j].p[P_MUTE])
            mol_target(m.x, y, m.r, T_DIM, T_BG, T_BG);
        else
            mol_tgt(m.x, y, m.r, (uint32_t)j);
        if (lv) mol_disc(m.x, y, m.r * 48 / 100, T_REC);
    }
}
static void stage_row(uint32_t k)
{
    static const char *const AM[18] = {"arp", "arp up", "arp down", "arp up-down", "arp random", "arp order", "repeat",
                                       "alberti", "waltz", "broken", "cascade", "gallop", "skip", "ladder", "drive",
                                       "syncopate", "ballad", "harp"};
    const track_t *t = &trk[k];
    uint32_t sel = k == song.sel, mute = t->p[P_MUTE] != 0u, len = (uint32_t)t->p[P_SLEN], i;
    uint32_t ph = song.playing && t->seq_idx < len ? t->seq_idx : 0xFFFFu, nb = st_bars(t);
    uint32_t next = t->pattern_next < NPAT ? t->pattern_next + 1u : 0u, sig, src, kk, cat;
    uint32_t n = stage_rows(), wide = n == 1u, idle = wide && stage_seq_idle(k);
    int pending = sel && browse_pending();
    int32_t h = st_row_h(), y = st_row_y(k % NPART), H = k + 1u < trk_group() + n ? h + 2 : h, room, xr = 234, by;
    mol_trk_t m = mol_track_at(k, h, sel);
    const aafont_t *lf = TY_LB, *nf;
    char nm[24], low[24], line[64], pt[24], role[12];
    if (stage.out)                                      /* (the knobs over the rows: nothing to draw) */
        return;
    if (pending) {                                      /* browsing: the sound the list shows, not yet loaded */
        char tag[6];
        src = browse_shown(&kk);
        entry_label(src, kk, tag, nm);
        if (!nm[0]) str_cpy(nm, tag, sizeof nm);
    } else {
        sound_name(t, nm);
        if (!nm[0]) str_cpy(nm, ENGINES[eng_idx(t->eng_req)]->name, sizeof nm);
        stage_entry(k, &src, &kk);
    }
    mol_low(low, nm, sizeof low);
    cat = entry_cat(src, kk) % CAT_N;
    mol_low(role, cat == CAT_DRUM ? "DRUMS" : cat == CAT_KEYS ? "CHORDS" : cat && cat != CAT_OTHER ? CAT_NAME[cat] : "", sizeof role);
    line[0] = 0;
    if (h >= 80) {                                      /* one, two tracks: its role and what plays besides */
        str_cpy(line, role, sizeof line);
        if (t->p[P_CHRD]) {
            char c[10];
            mol_low(c, N_CHRD[clamp(t->p[P_CHRD], 0, (int32_t)NELEM(N_CHRD) - 1)], sizeof c);
            if (line[0]) str_cpy(line + str_len(line), "  ", 3);
            str_cpy(line + str_len(line), c, 10);
        }
        if (t->p[P_AMODE]) {
            if (line[0]) str_cpy(line + str_len(line), "  ", 3);
            str_cpy(line + str_len(line), AM[clamp(t->p[P_AMODE], 0, 17)], 12);
        }
        if (t->p[P_AHOLD] || t->p[P_CHOLD]) str_cpy(line + str_len(line), "  hold", 8);
    }
    pt[0] = 0;
    if (mute)
        str_cpy(pt, "mute", sizeof pt);
    else if (!idle) {                                   /* the pattern, the one waiting, the bar of a long one */
        str_cpy(pt, "p", 2);
        pat_num(pt + 1, t->pattern);
        if (next) {
            str_cpy(pt + str_len(pt), ">", 2);
            pat_num(pt + str_len(pt), next - 1u);
        } else if (nb > 1u) {
            str_cpy(pt + str_len(pt), "  ", 3);
            fmt_int(pt + str_len(pt), (int32_t)(ph < len ? ph / 16u + 1u : 1u));
            str_cpy(pt + str_len(pt), "/", 2);
            fmt_int(pt + str_len(pt), (int32_t)nb);
        }
    }
    sig = str_hash(str_hash(str_hash(1u + sel * 2u + (uint32_t)pending * 16u + idle * 32u, low), line), pt) + len * 13u +
          ux.gen * 977u + ux.pal * 31u + n * 7u + (uint32_t)h * 211u + song.sel * 40503u + steps_hash(t) + ph * 104729u;
    for (i = trk_group(); i < trk_group() + n && i < NTRK; i++)
        sig = sig * 33u + stage_rec_lv(i) + (i < trk_n() ? (uint32_t)(trk[i].p[P_MUTE] != 0) * 64u : 128u);
    if (!ui.force && sig == stage.col[k])
        return;
    stage.col[k] = sig;
    room = xr - m.tx - (pt[0] && !wide ? text_w(lf, pt) + 8 : 0);
    nf = wide && text_w(TY_HR, low) <= room && text_has(TY_HR, low) ? TY_HR : sel || h >= 80 ? TY_VL : TY_TX;
    if (text_w(nf, low) > room) nf = text_w(TY_TX, low) <= room ? TY_TX : TY_LB;
    by = m.bar - (nf == TY_HR ? 14 : 9) - nf->asc;
    for (uint32_t band = 0; band < (uint32_t)H; band += CV_MAX / 240u) {
        cv_begin_band(240, (uint32_t)H, T_BG, band);
        cv_bg = T_BG;
        mol_steps(t, &m, ph, mute ? T_DIM : mol_col(k), 0);
        stage_discs(k, h);
        cv_over = 1;
        cv_free_text(m.tx, by, nf, low, mute ? T_DIM : pending ? T_MID : T_TEXT, T_BG, room);
        if (pt[0])
            cv_text_r(xr, wide ? m.bar + 12 : m.bar - 9 - lf->asc, lf, pt, next ? T_TEXT : T_MID, T_BG);
        if (line[0]) {
            char ml[TL_MAX][32];
            uint32_t nl = text_lines(line, ml, wide ? 3u : 1u, xr - m.tx - (wide ? 50 : 0), lf);
            for (i = 0; i < nl; i++)
                cv_free_text(m.tx, m.bar + 12 + 19 * (int32_t)i, lf, ml[i], T_MID, T_BG, xr - m.tx);
        }
        cv_over = 0;
        cv_blit_band(0, (uint32_t)y);
    }
}
/* a place not in use (UNUSED TRACKS SHOW): an empty ring in the chain, "+ track" */
static void stage_add(uint32_t k)
{
    int32_t h = st_row_h(), y = st_row_y(k % NPART), H = k + 1u < trk_group() + stage_rows() ? h + 2 : h;
    mol_trk_t m = mol_track_at(k, h, 0);
    uint32_t sig = 0xADDu + (uint32_t)h * 211u + ux.gen * 977u + ux.pal * 31u + song.sel * 40503u, i;
    if (stage.out) return;
    for (i = trk_group(); i < trk_n() && i < trk_group() + stage_rows(); i++)
        sig = sig * 33u + stage_rec_lv(i) + (uint32_t)(trk[i].p[P_MUTE] != 0) * 64u;
    if (!ui.force && sig == stage.col[k]) return;
    stage.col[k] = sig;
    for (uint32_t band = 0; band < (uint32_t)H; band += CV_MAX / 240u) {
        cv_begin_band(240, (uint32_t)H, T_BG, band);
        stage_discs(k, h);
        cv_text_on(m.tx, m.bar - 9 - TY_TX->asc, TY_TX, "+ track", T_DIM, T_BG);
        cv_blit_band(0, (uint32_t)y);
    }
}

/* a place not in use (UNUSED TRACKS SHOW): its row greyed, the numeral and "Add track" (Stage's sheet adds it). Stage
 * and MIXER: *drawn their row's signature */
static void stage_free(uint32_t k, uint32_t *drawn)
{
    int32_t h = st_row_h(), y = st_row_y(k % NPART), cs = h >= 80 ? 34 : 26, tx = 6 + cs + 10, top;
    const aafont_t *nf = h >= 80 ? TY_VL : TY_TX;
    uint16_t bg = ux_mix(T_BG, T_DIM, 8), nc = ux_mix(T_BG, T_DIM, 28);
    char d[2] = {(char)('1' + k), 0};
    uint32_t sig = 0xADDu + (uint32_t)h * 211u + (uint32_t)y * 7u + ux.gen * 977u + ux.pal * 31u;
    if (stage.out || (!ui.force && sig == *drawn))
        return;
    *drawn = sig;
    for (top = 0; top < h; top += (int32_t)(CV_LOGICAL_MAX / BOX_W)) {   /* (a tall row: in slices) */
        int32_t sh = h - top < (int32_t)(CV_LOGICAL_MAX / BOX_W) ? h - top : (int32_t)(CV_LOGICAL_MAX / BOX_W);
        for (uint32_t band = 0; band < (uint32_t)((uint32_t)sh); band += CV_MAX / (BOX_W)) {
            cv_begin_band(BOX_W,(uint32_t)sh,T_BG,band);
            cv_oy = -top;
            cv_rrect(0, 0, BOX_W, h, 8, bg, T_BG);
            cv_rrect(6, h / 2 - cs / 2, cs, cs, 7, nc, bg);
            cv_text_c(6 + cs / 2, ty_y(h / 2, cs > 30 ? TY_VL : TY_TX), cs > 30 ? TY_VL : TY_TX, d, T_DIM, nc);
            cv_free_text(tx, ty_y(h / 2, nf), nf, "Add track", T_DIM, bg, BOX_W - 6 - tx);
            cv_oy = 0;
            cv_blit_band(BOX_X, (uint32_t)(y + top));
        }
    }
}

/* the knobs: out while one turns (and ST_KNOB_MS after), the molecule of four (mol.c) over the rows; HOME's second page
 * keeps the pages' strip */
static void stage_knob_mol(void)
{
    static uint32_t drawn;
    const page_t *sp = stage_page();
    mol_knobs_t q;
    uint32_t c, sig = ux.pal * 31u + ux.gen * 977u + (ui.hot_col & 3u) * 7u;
    memset(&q, 0, sizeof q);
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        const char *unit = "";
        const param_desc_t *d = page_desc(sp, c, &vp);
        q.label[c] = "";
        if (!d || !vp || !d->label || d->label[0] == '-') continue;
        stage_value(sp, d, *vp, q.val[c], &unit);
        if (unit && unit[0] && str_len(q.val[c]) + str_len(unit) < 6u) str_cpy(q.val[c] + str_len(q.val[c]), unit, 6);
        q.label[c] = stage_label(c, d);
        q.ratio[c] = (int16_t)clamp(RATIO(d, *vp), 0, 1000);
        q.on[c] = 1;
        sig = str_hash(str_hash(sig, q.val[c]), q.label[c]) + (uint32_t)q.ratio[c];
    }
    if (!ui.force && !stage.drop && sig == drawn) return;
    drawn = sig;
    stage.drop = 0;
    for (uint32_t band = 0; band < ST_ROWS_H; band += CV_MAX / 240u) {
        cv_begin_band(240, ST_ROWS_H, T_BG, band);
        cv_bg = T_BG;
        mol_knobs(&q, ui.hot_col & 3u);
        cv_blit_band(0, ST_ROW_Y);
    }
}
static void stage_knobs(void)
{
    int out = stage_knobs_out();
    if (out && !stage.out) {
        stage.out = 1;
        stage.drop = 1;
        if (ui.home_pg) lcd_fill(0, Y_LABEL, 240, Y_GRAPH - Y_LABEL, T_BG);
    } else if (!out && stage.out) {
        stage.out = 0;
        memset(stage.col, 0, sizeof stage.col);         /* (the rows back, HOME's second page whole) */
        view_reset();
        memset(ui.col, 0, sizeof ui.col);
        if (ui.home_pg) lcd_fill(0, Y_LABEL, 240, ST_BAND_Y - Y_LABEL, T_BG);
        return;
    }
    if (!stage.out)
        return;
    if (ui.home_pg) stage_columns();
    else stage_knob_mol();
}

/* every frame the knobs; every other frame (the scope's) the rows, then the band last */
static void stage_draw(void)
{
    uint32_t k;
    stage_panel_hits();
    stage_knobs();
    if (!ui.force && (ui.frame & 1u))
        return;
    for (k = trk_group(); k < trk_group() + stage_rows(); k++)   /* (the selected track's four) */
        if (k < trk_n())
            stage_row(k);
        else
            stage_add(k);
    stage_band();
}
