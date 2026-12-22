/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* hertzzz's look, the molecule: discs joined by bars. A disc is a target (its colour, a dark dotted ring, its colour
 * again); four colours a palette (UI_DISCS). Everything here is anti-aliased with exact spans (four sub-rows a pixel,
 * 1/16 px across), clipped to the band being drawn, so a big disc costs its rows and not 16 samples a pixel.
 *   HOME      ui_stage.c stage_row (mol_track): a track a disc, its name, and its underscore a bar carrying its steps
 *   knobs     mol_knobs: the knob turning in the middle, the other three round it, each as big as its value
 *   CHORD     mol_chord: the chord's notes bonded to its root, and the chords it leads to
 *   STRUM     mol_guitar: the right hand's strokes as a chain, the neck beside it
 * Included by ui_graph.c. */
#include "mol_glyphs.h"
#define MOL_W 240
static uint16_t mol_cov[MOL_W];
static uint32_t mol_isqrt(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    for (; b; b >>= 2)
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
    return r;
}
static void mol_span(int32_t a, int32_t b, int32_t *lo, int32_t *hi)   /* 1/16 px */
{
    int32_t pa, pb, i, w = (int32_t)cv_w * 16;
    if (a < 0) a = 0;
    if (b > w) b = w;
    if (b <= a) return;
    pa = a >> 4;
    pb = b >> 4;
    if (pa < *lo) *lo = pa;
    if ((b + 15) >> 4 > *hi) *hi = (b + 15) >> 4;
    if (pa == pb) { mol_cov[pa] = (uint16_t)(mol_cov[pa] + b - a); return; }
    mol_cov[pa] = (uint16_t)(mol_cov[pa] + 16 - (a & 15));
    for (i = pa + 1; i < pb; i++) mol_cov[i] = (uint16_t)(mol_cov[i] + 16);
    if (b & 15) mol_cov[pb] = (uint16_t)(mol_cov[pb] + (b & 15));
}
static void mol_put(int32_t py, int32_t lo, int32_t hi, uint16_t c)    /* the row's coverage (0..64) blended, cleared */
{
    uint16_t *row = cv_px + ((uint32_t)py - cv_top) * cv_w, s = swap16(c);
    for (; lo < hi; lo++) {
        uint32_t a = mol_cov[lo];
        mol_cov[lo] = 0;
        if (a >= 63u) row[lo] = s;
        else if (a) row[lo] = swap16(mix565(swap16(row[lo]), c, a / 2u));
    }
}
static int mol_rows(int32_t y0, int32_t y1, int32_t *a, int32_t *b)    /* 1/16 px -> the band's canvas rows */
{
    *a = (y0 >> 4) + cv_oy;
    *b = ((y1 + 15) >> 4) + cv_oy;
    if (*a < (int32_t)cv_top) *a = (int32_t)cv_top;
    if (*b > (int32_t)(cv_top + cv_rows)) *b = (int32_t)(cv_top + cv_rows);
    return *a < *b;
}
static void mol_disc16(int32_t x, int32_t y, int32_t r, uint16_t c)    /* centre, radius: 1/16 px */
{
    int32_t py, a, b, s, lo, hi;
    if (r <= 0 || !mol_rows(y - r, y + r, &a, &b)) return;
    for (py = a; py < b; py++) {
        lo = MOL_W, hi = 0;
        for (s = 0; s < 4; s++) {
            int32_t dy = (py - cv_oy) * 16 + 2 + 4 * s - y, h;
            if (dy >= r || dy <= -r) continue;
            h = (int32_t)mol_isqrt((uint32_t)(r * r - dy * dy));
            mol_span(x - h, x + h, &lo, &hi);
        }
        mol_put(py, lo, hi, c);
    }
}
static void mol_disc(int32_t x, int32_t y, int32_t r, uint16_t c) { mol_disc16(x * 16 + 8, y * 16 + 8, r * 16, c); }
static void mol_poly(const int32_t (*p)[2], uint32_t n, uint16_t c)    /* convex, 1/16 px */
{
    int32_t y0 = p[0][1], y1 = y0, py, a, b, s, lo, hi;
    uint32_t i;
    for (i = 1; i < n; i++) {
        if (p[i][1] < y0) y0 = p[i][1];
        if (p[i][1] > y1) y1 = p[i][1];
    }
    if (!mol_rows(y0, y1, &a, &b)) return;
    for (py = a; py < b; py++) {
        lo = MOL_W, hi = 0;
        for (s = 0; s < 4; s++) {
            int32_t yy = (py - cv_oy) * 16 + 2 + 4 * s, l = 1 << 20, r = -(1 << 20);
            for (i = 0; i < n; i++) {
                const int32_t *u = p[i], *v = p[(i + 1u) % n];
                int32_t x;
                if ((u[1] <= yy) == (v[1] <= yy)) continue;
                x = u[0] + (v[0] - u[0]) * (yy - u[1]) / (v[1] - u[1]);
                if (x < l) l = x;
                if (x > r) r = x;
            }
            if (r > l) mol_span(l, r, &lo, &hi);
        }
        mol_put(py, lo, hi, c);
    }
}
static void mol_bar16(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w, uint16_t c)   /* 1/16 px */
{
    int32_t p[4][2], dx = x1 - x0, dy = y1 - y0, l = (int32_t)mol_isqrt((uint32_t)(dx * dx + dy * dy)), nx, ny;
    if (!l) return;
    nx = -dy * w / (2 * l);
    ny = dx * w / (2 * l);
    p[0][0] = x0 + nx; p[0][1] = y0 + ny;
    p[1][0] = x1 + nx; p[1][1] = y1 + ny;
    p[2][0] = x1 - nx; p[2][1] = y1 - ny;
    p[3][0] = x0 - nx; p[3][1] = y0 - ny;
    mol_poly((const int32_t (*)[2])p, 4, c);
}
static void mol_bar(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w, uint16_t c)   /* px; w: 1/16 px */
{
    mol_bar16(x0 * 16 + 8, y0 * 16 + 8, x1 * 16 + 8, y1 * 16 + 8, w, c);
}

static uint16_t mol_col(uint32_t k) { return UI_MOL[ux.pal].disc[k & 3u]; }
static uint16_t mol_hub(uint32_t k) { return UI_MOL[ux.pal].hub[k & 3u]; }
static uint16_t mol_gy(void) { return UI_MOL[ux.pal].bond; }           /* the bonds */
static uint16_t mol_on(uint16_t c) { return ux.mono ? (ux_luma(c) > 120u ? T_BG : T_TEXT) : ux_luma(c) > 120u ? 0x18C4u : 0xFFFFu; }
/* a target: the disc, its dotted ring, its hub */
static void mol_target(int32_t x, int32_t y, int32_t r, uint16_t c, uint16_t gy, uint16_t hub)
{
    uint16_t dot = ux_mix(gy, ux.mono ? T_TEXT : ux_luma(gy) > 150u ? 0u : 0xFFFFu, 38);
    int32_t r1 = r * 76 / 100, r2 = r * 48 / 100, a, b, py, px;
    mol_disc(x, y, r, c);
    if (r < 7) return;
    mol_disc(x, y, r1, gy);
    if (r >= 11 && mol_rows((y - r1) * 16, (y + r1) * 16, &a, &b))
        for (py = a; py < b; py++) {
            int32_t dy = py - cv_oy - y;
            if ((dy + 300) % 3) continue;
            for (px = x - r1; px <= x + r1; px++) {
                int32_t dx = px - x;
                if ((dx + 300) % 3 || dx * dx + dy * dy > (r1 - 2) * (r1 - 2) || (uint32_t)px >= cv_w) continue;
                cv_px[((uint32_t)py - cv_top) * cv_w + (uint32_t)px] = swap16(dot);
            }
        }
    mol_disc(x, y, r2, hub);
}
static void mol_tgt(int32_t x, int32_t y, int32_t r, uint32_t k)       /* .. number k's */
{
    mol_target(x, y, r, mol_col(k), UI_MOL[ux.pal].mid[k & 3u], mol_hub(k));
}
static void mol_pill(int32_t x0, int32_t x1, int32_t y, int32_t h, uint16_t c)   /* a bar with round ends, x0 .. x1 */
{
    int32_t r = h / 2;
    mol_disc(x0 + r, y, r, c);
    mol_disc(x1 - r, y, r, c);
    mol_bar(x0 + r, y, x1 - r, y, 2 * r * 16, c);
}
static void mol_low(char *d, const char *s, uint32_t n)                /* hertzzz writes small */
{
    uint32_t i;
    for (i = 0; s[i] && i + 1u < n; i++) d[i] = s[i] >= 'A' && s[i] <= 'Z' ? (char)(s[i] + 32) : s[i];
    d[i] = 0;
}
static void mol_chord_low(char *b)                                     /* "bmaj7"; a flat keeps its capital: "Bbm7" */
{
    if (b[0] >= 'A' && b[0] <= 'G' && b[1] != 'b') b[0] = (char)(b[0] + 32);
}
/* text centred on (x, y), over what is drawn there */
static void mol_text_c(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t c)
{
    cv_over = 1;
    cv_text_on(x - text_w(f, s) / 2, ty_y(y, f), f, s, c, T_BG);
    cv_over = 0;
}

/* ---------------------------------------------------- the asterisk --- */
static uint32_t stage_hit(uint32_t lane);                              /* ui_stage.c: a kit's lane, frames since it hit */
/* hertzzz's asterisk with a face (its drawing: 2048 px wide, centre 1030, 740, a unit = 1/594 of its radius), the face cut
 * out of it in punctuation: what sounds chooses the expression, and it moves: it blinks, looks about, jumps and opens its
 * mouth on each strike, falls asleep (zzz) when nothing has sounded for a while.
 * Only characters (tools/gen_faces.py), all the size of the drawing's: an eye in 168 x 168, the mouth 362 wide.
 *   nothing, one note :!   major ^^)   maj7 uu)   minor ;;(   m7 TT~   7 ;)   6, 9 **D   dim xx#   aug !!O   sus oO?
 *   power ><=   kick 00O   snare ><x   asleep --.  */
enum { FC_KICK = 12, FC_SNARE = 13 };
enum { FC_REST, FC_SLEEP, FC_MAJ, FC_MAJ7, FC_MIN, FC_MIN7, FC_DOM, FC_NINE, FC_DIM, FC_AUG, FC_SUS, FC_POW, FC_N };
typedef struct { uint8_t f, open, kick, look, blink, t; } mol_face_t;  /* open, kick: 0..16, the strike dying away */
static uint32_t mol_face_of(uint32_t m)                                /* a chord's (bit i: i semitones over its root) */
{
    uint32_t mi = (m >> 3) & 1u, ma = (m >> 4) & 1u, b5 = (m >> 6) & 1u, p5 = (m >> 7) & 1u, s5 = (m >> 8) & 1u;
    if (mi && !ma && b5 && !p5) return FC_DIM;
    if (ma && s5 && !p5) return FC_AUG;
    if (!mi && !ma) return (m >> 2) & 1u || (m >> 5) & 1u ? FC_SUS : FC_POW;
    if (ma && (m >> 10) & 1u) return FC_DOM;
    if ((m >> 2) & 1u || (ma && (m >> 9) & 1u)) return FC_NINE;
    if (ma) return (m >> 11) & 1u ? FC_MAJ7 : FC_MAJ;
    return (m >> 10) & 1u || (m >> 11) & 1u ? FC_MIN7 : FC_MIN;
}
static struct { uint32_t key, hit, quiet; uint8_t trk; } mol_life;
/* the face of the track now. A strike: another chord, the same one struck again, an arp's note, a drum's lane */
static mol_face_t mol_face_now(const track_t *t)
{
    static const int8_t LOOK[8] = {0, 0, 1, 1, 0, 2, 0, 0};            /* ahead, right, left */
    uint32_t k = trk_index(t), i, on = 0, key, since, drum = (uint32_t)drum_track(t), ms = fm1_ms;
    mol_face_t f;
    memset(&f, 0, sizeof f);
    for (i = 0; i < NVOICE; i++) on |= t->v[i].active && t->v[i].gate;
    for (i = 0; i < 4u; i++) on |= live_held[k][i] != 0u;
    key = chord_last[k].gen * 257u + t->arp_note * 65537u + on * 3u + k * 7u;
    if (drum) { key = mol_life.key; for (i = 0; i < NLANE; i++) if (stage_hit(i) >= 9u) key = ms | 1u, on = 1; }
    else for (i = 0; i < 4u; i++) key = key * 33u + live_last[k][i];
    if (mol_life.trk != k + 1u) mol_life.trk = (uint8_t)(k + 1u), mol_life.key = key, mol_life.hit = ms - 5000u, mol_life.quiet = ms;
    if (key != mol_life.key) {
        mol_life.key = key;
        if (on) mol_life.hit = ms;
    }
    if (on) mol_life.quiet = ms;
    since = ms - mol_life.hit;
    f.open = (uint8_t)(since < 480u ? 16u - since / 30u : 0u);
    f.kick = (uint8_t)(since < 240u ? 16u - since / 15u : 0u);
    f.t = (uint8_t)(ms / 125u);
    f.blink = ms % 3700u < 130u || ms % 9100u - 4000u < 120u;
    f.look = (uint8_t)LOOK[(ms / 900u) & 7u];
    if (ms - mol_life.quiet > 12000u) f.f = FC_SLEEP;
    else if (drum) {                                    /* a kit: the kick a shout, the snare a squint, the hats a wink */
        f.f = stage_hit(0) ? FC_KICK : stage_hit(1) || stage_hit(2) ? FC_SNARE : stage_hit(3) || stage_hit(4) ? FC_DOM : FC_REST;
    } else if (chord_last[k].n && (chord_keys_on(t) || gt_on(t) || t->p[P_CHRD]) && ms - mol_life.quiet < 6000u)
        f.f = (uint8_t)mol_face_of(chord_last[k].mask | 1u);
    else if (on) {                                      /* notes by hand: the chord they make */
        uint32_t m = 0, lo = 0, any = 0, n = 0;
        for (i = 0; i < 128u; i++)
            if ((live_last[k][i >> 5] >> (i & 31u)) & 1u) {
                if (!any) lo = i, any = 1;
                m |= 1u << ((i - lo) % 12u);
            }
        for (i = 0; i < 12u; i++) n += (m >> i) & 1u;
        f.f = (uint8_t)(n > 1u ? mol_face_of(m) : FC_REST);
        if (n == 1u) f.look = lo < 55u ? 2u : lo > 67u ? 1u : 0u;   /* (one note: it looks down or up the keys) */
    }
    return f;
}
static uint32_t mol_face_sig(const mol_face_t *f)
{
    return f->f + f->open * 16u + f->kick * 512u + f->look * 16384u + f->blink * 65536u + (f->f == FC_REST ? 0u : f->t) * 131072u;
}
typedef struct { int32_t x, y, r; uint16_t c; } mol_pen_t;             /* the face's place; units -> 1/16 px */
static void mp_line(const mol_pen_t *p, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w)
{
    int32_t ww = w * p->r * 16 / 594;
    if (ww < 20) ww = 20;                               /* (never thinner than reads) */
    mol_bar16(p->x + x0 * p->r * 16 / 594, p->y + y0 * p->r * 16 / 594, p->x + x1 * p->r * 16 / 594, p->y + y1 * p->r * 16 / 594, ww, p->c);
}
/* character g filled in the box w x h round (x, y); lie: a quarter turn clockwise; turn: 1/64 turns more; st: made
 * heavier by that much. Its outlines (GL_PT) by the nonzero rule, as the font's */
static void mp_char(const mol_pen_t *p, uint32_t g, int32_t x, int32_t y, int32_t w, int32_t h, int lie, int32_t turn, int32_t st)
{
    const int8_t *d = GL_PT + GL_AT[g], *end = GL_PT + GL_AT[g + 1u], *c;
    int32_t px[84], py[84], y0 = 1 << 20, y1 = -(1 << 20), a, b, r, s, lo, hi;
    int32_t X = p->x + x * p->r * 16 / 594, Y = p->y + y * p->r * 16 / 594, W = (w - st) * p->r * 8 / 594, H = (h - st) * p->r * 8 / 594;
    int32_t cs = bv_cos(turn), sn = bv_sin(turn), ow = st * p->r * 16 / 594;
    uint32_t n = 0, i, k = 0;
    uint8_t len[4];
    for (c = d; c < end && k < 4u; c += 2 + 2 * c[0]) {
        for (i = 0; i < (uint32_t)c[0] && n < NELEM(px); i++, n++) {
            int32_t u = c[2u + 2u * i], v = c[3u + 2u * i], q;
            if (lie) { q = -v; v = u; u = q; }
            u = u * W / 127;
            v = v * H / 127;
            px[n] = X + (turn ? (u * cs - v * sn) / 1024 : u);
            py[n] = Y + (turn ? (u * sn + v * cs) / 1024 : v);
            if (py[n] < y0) y0 = py[n];
            if (py[n] > y1) y1 = py[n];
        }
        len[k++] = (uint8_t)c[0];
    }
    if (n && mol_rows(y0, y1, &a, &b))
        for (r = a; r < b; r++) {
            lo = MOL_W, hi = 0;
            for (s = 0; s < 4; s++) {
                int32_t yy = (r - cv_oy) * 16 + 2 + 4 * s, xs[16], wd = 0, j;
                int8_t dir[16];
                uint32_t m = 0, at = 0, q;
                for (q = 0; q < k; at += len[q++])
                    for (i = 0; i < len[q]; i++) {
                        uint32_t u = at + i, v = at + (i + 1u) % len[q];
                        if ((py[u] <= yy) == (py[v] <= yy) || m >= 16u) continue;
                        xs[m] = px[u] + (px[v] - px[u]) * (yy - py[u]) / (py[v] - py[u]);
                        dir[m++] = py[u] <= yy ? 1 : -1;
                    }
                for (i = 1; i < m; i++)
                    for (j = (int32_t)i; j > 0 && xs[j - 1] > xs[j]; j--) {
                        int32_t t = xs[j]; int8_t e = dir[j];
                        xs[j] = xs[j - 1]; dir[j] = dir[j - 1];
                        xs[j - 1] = t; dir[j - 1] = e;
                    }
                for (i = 0; i + 1u < m; i++) {
                    wd += dir[i];
                    if (wd) mol_span(xs[i], xs[i + 1u], &lo, &hi);
                }
            }
            mol_put(r, lo, hi, p->c);
        }
    if (ow >= 6) {                                      /* (heavier: its outline drawn over) */
        uint32_t at = 0, q;
        for (q = 0; q < k; at += len[q++])
            for (i = 0; i < len[q]; i++) {
                uint32_t v = at + (i + 1u) % len[q];
                mol_bar16(px[at + i], py[at + i], px[v], py[v], ow, p->c);
                mol_disc16(px[at + i], py[at + i], ow / 2, p->c);
            }
    }
}
static void mol_asterisk(int32_t x, int32_t y, int32_t r, uint16_t c, uint16_t ground, const mol_face_t *f)
{
    static const int16_t ARM[5][4][2] = {              /* the drawing's five arms, run on into the middle */
        {{-150, -594}, {144, -594}, {144, 40}, {-150, 40}}, {{501, -293}, {589, -41}, {-20, 146}, {-70, -108}},
        {{459, 412}, {242, 569}, {-120, 78}, {120, -72}}, {{-238, 569}, {-462, 412}, {-120, -72}, {120, 78}},
        {{-588, -41}, {-504, -293}, {70, -108}, {20, 146}}};
    int32_t q[4][2], e, i, wob = f->f == FC_SLEEP ? bv_sin(f->t) * 14 / 1024 : 0;
    int32_t rr = r + r * f->kick / 130, dx = 0, o = f->open;
    mol_pen_t p;
    uint32_t k = f->f;
    x = x * 16 + 8;
    y = y * 16 + 8 - (k == FC_SLEEP ? 0 : f->kick * r / 10);           /* (a jump) */
    if (k == FC_DIM && o) x += (f->t & 1u ? 1 : -1) * r / 2;            /* (it shivers) */
    for (i = 0; i < 5; i++) {
        /* the arms swing: alternately with the strike, slowly asleep */
        int32_t sw = i ? ((i & 1) ? o : -o) * (k == FC_MIN || k == FC_MIN7 ? 2 : 4) + wob : 0;
        for (e = 0; e < 4; e++) {
            int32_t ax = ARM[i][e][0], ay = ARM[i][e][1];
            if (e < 2) ay += i == 0 ? -o * 3 : sw;
            q[e][0] = x + ax * rr * 16 / 594;
            q[e][1] = y + ay * rr * 16 / 594;
        }
        mol_poly((const int32_t (*)[2])q, 4, c);
    }
    {
        typedef struct { uint8_t l, r; int16_t w, h, y; uint8_t st, mouth, lie; int16_t mw, mh, my; uint8_t mst; } look_t;
        static const look_t L[14] = {                   /* the eyes, their box, the mouth, lying down or not, its box */
            {GL_DOT, GL_DOT, 168, 168, -67, 0, GL_BANG, 1, 362, 74, 108, 0},      /* rest: the drawing */
            {GL_DASH, GL_DASH, 168, 52, -67, 0, GL_DOT, 0, 84, 84, 112, 0},       /* asleep */
            {GL_HAT, GL_HAT, 168, 140, -67, 14, GL_PAR, 1, 362, 100, 108, 12},    /* major */
            {GL_U, GL_U, 160, 150, -67, 0, GL_PAR, 1, 250, 84, 108, 10},          /* maj7 */
            {GL_SEMI, GL_SEMI, 84, 190, -67, 0, GL_OPEN, 1, 362, 96, 108, 12},    /* minor */
            {GL_T, GL_T, 168, 160, -67, 0, GL_TILDE, 0, 362, 100, 108, 0},        /* m7 */
            {GL_COMMA, GL_DOT, 168, 168, -67, 0, GL_PAR, 1, 362, 100, 108, 12},   /* 7: a wink */
            {GL_STAR, GL_STAR, 176, 176, -67, 0, GL_D, 1, 362, 112, 112, 0},      /* 6, 9 */
            {GL_X, GL_X, 172, 160, -67, 0, GL_HASH, 0, 362, 112, 112, 0},         /* dim */
            {GL_BANG, GL_BANG, 76, 184, -67, 0, GL_OO, 0, 230, 112, 114, 0},      /* aug */
            {GL_O, GL_OO, 178, 178, -67, 0, GL_ASK, 1, 362, 100, 108, 0},         /* sus */
            {GL_GT, GL_LT, 168, 168, -67, 10, GL_EQ, 0, 362, 90, 108, 0},         /* power */
            {GL_ZERO, GL_ZERO, 150, 176, -67, 0, GL_OO, 0, 362, 104, 108, 0},     /* kick */
            {GL_GT, GL_LT, 168, 168, -67, 10, GL_X, 0, 362, 104, 108, 0}};        /* snare */
        const look_t *l = &L[k < 14u ? k : 0u];
        int32_t sh = k == FC_DIM && o ? (f->t & 1u ? 6 : -6) : 0, mh = l->mh + l->mh * o / 32;
        if (k == FC_REST) dx = f->look == 1u ? 24 : f->look == 2u ? -24 : 0;
        p.x = x; p.y = y; p.r = rr; p.c = ground;
        for (i = 0; i < 2; i++) {
            int32_t ex = (i ? 98 : -98) + dx + sh, w = l->w, h = l->h, ey = l->y;
            uint32_t g = i ? l->r : l->l;
            if (f->blink && (g == GL_DOT || g == GL_ZERO || g == GL_O || g == GL_OO) && k != FC_SLEEP) g = GL_DASH, w = 168, h = 52;
            else if (g == GL_COMMA) w = 96, ey = -60;
            else if (g == GL_O) w = 130, h = 126, ey = -46;
            mp_char(&p, g, ex, ey, w, h, 0, k == FC_NINE ? f->t * 5 : 0, l->st);
        }
        if (k == FC_REST) {                             /* the drawing's own ! lying down, wider as it sings */
            int32_t g = o * 2, j, m[6][2];
            static const int16_t B[6][2] = {{-80, 89}, {87, 67}, {183, 67}, {183, 145}, {87, 145}, {-80, 127}};
            for (j = 0; j < 6; j++) {
                m[j][0] = x + (B[j][0] + dx / 2) * rr * 16 / 594;
                m[j][1] = y + (B[j][1] + (j < 3 ? 0 : g)) * rr * 16 / 594;
            }
            mol_poly((const int32_t (*)[2])m, 6, ground);
            mp_line(&p, -181 + dx / 2, 108 + g / 2, -110 + dx / 2, 108 + g / 2, 74 + g);
        } else if (k == FC_SLEEP)
            mp_char(&p, GL_DOT, 0, 112, 84 + bv_sin(f->t) * 16 / 1024, 84 + bv_sin(f->t) * 16 / 1024, 0, 0, 0);
        else
            mp_char(&p, l->mouth, sh, l->my + (mh - l->mh) / 2, l->mw, mh, l->lie, 0, l->mst);
    }
    if (k == FC_SLEEP && r >= 24)                       /* zzz, as the logo's: down a stair, the other way up */
        for (i = 0; i < 3; i++) {
            int32_t s = (r / 9 + i * r / 14) * 16, ph = (f->t + i * 5) % 24, zx = x + (r * (46 + i * 24) / 100) * 16;
            int32_t zy = y - (r * (72 + i * 22) / 100) * 16 - ph * r / 12, w = s / 3 + 12;
            if (ph > 19) continue;
            {
                mol_pen_t z = {zx, zy, 594, T_TEXT};    /* (units: px) */
                (void)w;
                mp_char(&z, GL_Z, 0, 0, s * 5 / 64, s * 5 / 64, 0, 0, 0);
            }
        }
}

/* ------------------------------------------------------------ HOME --- */
typedef struct { int32_t x, y, r, bar, tx, w, dot, step; } mol_trk_t;  /* a track's disc, its bar, its name's x */
static mol_trk_t mol_track_at(uint32_t k, int32_t h, uint32_t sel)
{
    static const uint8_t X[4] = {29, 23, 36, 25};
    mol_trk_t m;
    int32_t big = h >= 80;
    m.r = big ? (sel ? (h >= 120 ? 46 : 34) : 24) : h >= 56 ? (sel ? 27 : 18) : sel ? 21 : 15;
    m.x = X[k & 3u] + (h >= 120 ? 24 : big ? 14 : 0);
    m.y = h >= 120 ? 62 : big ? 36 : h / 2;
    m.bar = h >= 120 ? 84 : big ? 52 : h >= 56 ? 43 : 33;
    m.tx = h >= 120 ? 108 : big ? 82 : 66;
    m.w = (sel ? 6 : 4) * 16;
    m.dot = sel ? 5 : 4;
    m.step = (230 - (m.tx + 4)) * 16 / 15;
    return m;
}
/* track t's steps on its bar: the 16 of the bar playing (stopped: the first) */
static void mol_steps(const track_t *t, const mol_trk_t *m, uint32_t ph, uint16_t c, int32_t ox)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), first = ph < len ? ph & ~15u : 0u, i;
    uint16_t gy = mol_gy();
    mol_bar(m->x - ox, m->bar, 237 - ox, m->bar, m->w, gy);
    for (i = 0; i < 16u && first + i < len; i++) {
        const step_t *st = &seq_steps(t)[first + i];
        int32_t x = m->tx + 3 + (int32_t)i * m->step / 16 - ox;
        int on = step_on(st), tie = st->time == ST_TIE;
        if (first + i == ph) {
            mol_disc(x, m->bar, m->dot + 4, T_BG);
            mol_disc(x, m->bar, m->dot + 3, T_TEXT);
            mol_disc(x, m->bar, m->dot, on ? c : T_BG);
        } else if (on || tie) {
            mol_disc(x, m->bar, m->dot + 2, T_BG);
            mol_disc(x, m->bar, on ? m->dot : m->dot - 2, c);
        } else
            mol_disc16(x * 16 + 8, m->bar * 16 + 8, 20, T_BG);
    }
}

/* ----------------------------------------------------------- knobs --- */
/* four knobs in 240 x 174: hot in the middle with its name over it, the others round it */
typedef struct { const char *label[4]; char val[4][16]; int16_t ratio[4]; uint8_t on[4]; } mol_knobs_t;
static void mol_knobs(const mol_knobs_t *q, uint32_t hot)
{
    static const uint8_t AT[3][2] = {{196, 50}, {204, 124}, {36, 128}};
    uint32_t i, n = 0, slot[3];
    int32_t cx = 108, cy = 104, r = 36 + q->ratio[hot] * 16 / 1000;
    char b[20] = "__";
    const aafont_t *f;
    for (i = 0; i < 4u; i++) if (i != hot) slot[n++] = i;
    for (i = 0; i < 3u; i++) if (q->on[slot[i]]) mol_bar(cx, cy, AT[i][0], AT[i][1], 8 * 16, mol_gy());
    mol_tgt(cx, cy, r, hot);
    mol_disc(cx, cy, r * 62 / 100, mol_hub(hot));
    f = text_w(TY_VL, q->val[hot]) <= r * 13 / 10 ? TY_VL : text_w(TY_TX, q->val[hot]) <= r * 15 / 10 ? TY_TX : TY_LB;
    if (text_w(f, q->val[hot]) > r * 11 / 10)
        mol_pill(cx - text_w(f, q->val[hot]) / 2 - 12, cx + text_w(f, q->val[hot]) / 2 + 12, cy, 28, mol_hub(hot));
    mol_text_c(cx, cy, f, q->val[hot], mol_on(mol_hub(hot)));
    mol_low(b + 2, q->label[hot], 16);
    cv_over = 1;
    cv_text_on(8, 0, TY_VL, b, T_TEXT, T_BG);
    for (i = 0; i < 3u; i++) {
        uint32_t k = slot[i];
        int32_t x = AT[i][0], y = AT[i][1], rr = 17 + q->ratio[k] * 9 / 1000, w;
        char lb[16];
        if (!q->on[k]) continue;
        mol_disc(x, y, rr + 4, T_BG);
        mol_disc(x, y, rr, mol_col(k));
        w = text_w(TY_LB, q->val[k]);
        if (w > 2 * rr - 6) {
            int32_t xc = x + w / 2 + 10 > 236 ? 226 - w / 2 : x - w / 2 - 10 < 4 ? 14 + w / 2 : x;
            mol_pill(xc - w / 2 - 9, xc + w / 2 + 9, y, 22, mol_col(k));
            mol_text_c(xc, y, TY_LB, q->val[k], mol_on(mol_col(k)));
        } else
            mol_text_c(x, y, TY_LB, q->val[k], mol_on(mol_col(k)));
        mol_low(lb, q->label[k], sizeof lb);
        cv_over = 1;
        w = text_w(TY_LB, lb);
        x = x + w / 2 > 236 ? 236 - w : x - w / 2 < 4 ? 4 : x - w / 2;
        cv_text_on(x, y + rr + 4, TY_LB, lb, T_TEXT, T_BG);
    }
    cv_over = 0;
}

/* ----------------------------------------------------------- CHORD --- */
static struct { uint8_t gen, grow, page, full, row; uint32_t touch, set; } mol;
/* the notes of the chord as discs bonded to its root; h 208: the whole view, with the chords it leads to; 124: the panel */
static mol_face_t mol_face;                             /* this frame's (mol_view, the graph's signature) */
static void mol_chord(const track_t *t, int32_t h, uint16_t bg)
{
    static const int16_t AT[2][3][2] = {{{30, 88}, {206, 92}, {186, 148}}, {{44, 54}, {196, 58}, {180, 100}}};
    uint32_t k = trk_index(t), i, j, n = 0, small = h < 200, count, pc[4], nx, m;
    int32_t cx = 116, cy = small ? 70 : 118, g = 10 + mol.grow * 2, d;
    uint16_t gy = mol_gy();
    char b[16];
    if (!chord_last[k].n || mol_face.f == FC_SLEEP) {   /* nothing played yet, or for a while: the asterisk alone */
        mol_asterisk(120, small ? 68 : 108, small ? 50 : 84, mol_col(0), bg, &mol_face);
        return;
    }
    m = chord_last[k].mask | 1u;
    for (i = 0; i < 12u && n < 4u; i++)
        if ((m >> i) & 1u) pc[n++] = i;
    chord_name(b, chord_last[k].root, chord_last[k].mask);
    mol_chord_low(b);
    if (small) cv_free_text(10, 4, TY_TX, b, T_TEXT, bg, 220);
    d = bv_degree(t, chord_last[k].root, &count);     /* where it wants to go: the strongest first */
    nx = bv_next(d, count);
    if (!small && nx) {                               /* the bar of what comes next hangs from its foot */
        mol_bar(cx - 30, cy + 40, 64, 186, 5 * 16, gy);
        mol_bar(60, 186, 237, 186, 5 * 16, gy);
    }
    for (i = 1; i < n; i++) mol_bar(cx, cy, AT[small][i - 1u][0], AT[small][i - 1u][1], (small ? 6 : 8) * 16, gy);
    for (i = 1; i < n; i++) {
        int32_t x = AT[small][i - 1u][0], y = AT[small][i - 1u][1], r = (small ? 16 : 23) * g / 16;
        uint32_t note = (chord_last[k].root + pc[i]) % 12u;
        char s[4];
        str_cpy(s, N_NOTE[note], sizeof s);
        mol_chord_low(s);
        if (t->arp_note && t->arp_note % 12u == note) mol_disc(x, y, r + 5, T_TEXT);   /* (the arp's note now) */
        mol_tgt(x, y, r, i);
        mol_disc(x, y, r * 70 / 100, mol_hub(i));
        mol_text_c(x, y, TY_LB, s, mol_on(mol_hub(i)));
    }
    mol_asterisk(cx, cy, small ? 44 : 62, mol_col(0), bg, &mol_face);   /* the root: the asterisk, feeling it */
    if (small) return;
    {
        const aafont_t *f = text_w(TY_HR, b) <= 170 && text_has(TY_HR, b) ? TY_HR : TY_VL;
        cv_over = 1;
        cv_text_on(8, f == TY_HR ? -7 : 0, f, b, T_TEXT, T_BG);
        cv_over = 0;
    }
    {
        uint32_t ord[3], o = 0, fst = count == 7u && d >= 0 ? BV_FIRST[d] : 99u;
        int32_t x = 236, w[3], sum = 0, gap;
        char nm[3][12];
        if (fst < count) ord[o++] = fst;
        for (i = 0; i < count && o < 3u; i++) if ((nx >> i) & 1u && i != fst && (int32_t)i != d) ord[o++] = i;
        for (j = 0; j < o; j++) {
            uint32_t mask = scale_mask(t), p, c = 0;
            for (p = 0; p < 12u; p++) if (((mask >> p) & 1u) && c++ == ord[j]) break;
            chord_name(nm[j], (uint32_t)(t->p[P_ROOT] + (int32_t)p), bv_deg_mask(t, ord[j]));
            mol_chord_low(nm[j]);
            w[j] = text_w(TY_TX, nm[j]) + 20;
            if (w[j] < 38) w[j] = 38;
            sum += w[j];
        }
        gap = o > 1u ? (190 - sum) / (int32_t)(o - 1u) : 0;
        x = 46;
        for (j = 0; j < o; j++) {
            uint16_t c = j ? T_TEXT : mol_col(0);
            mol_pill(x - 3, x + w[j] + 3, 186, 38, T_BG);
            mol_pill(x, x + w[j], 186, 34, c);
            mol_text_c(x + w[j] / 2, 186, TY_TX, nm[j], j ? T_BG : mol_on(c));
            x += w[j] + gap;
        }
    }
}

/* ----------------------------------------------------------- STRUM --- */
static const char *mol_stroke(char c, uint32_t *big, uint32_t *col)    /* a pattern's step: its word, its weight, its disc */
{
    static const char *const S[6] = {"mi", "la", "re", "sol", "si", "mi"};
    *big = c == 'D' || c == 'A' || c == 'B' || c == '+' || c == 'P';
    *col = c == 'U' || c == 'u' || c == 'A' || c == 'k' ? 2u : c == 'X' ? 3u : c >= '0' && c <= '5' ? 1u : 0u;
    switch (c) {
    case 'D': case 'd': return "abajo";
    case 'U': case 'u': case 'A': return "arriba";
    case 'X': return "mute";
    case 'P': return "palm";
    case 'k': return "corto";
    case 'B': case 'b': case '&': case '+': return "bajo";
    default: return c >= '0' && c <= '5' ? S[c - '0'] : 0;
    }
}
static void mol_guitar(void)                           /* 240 x 208 */
{
    static const uint8_t ZX[8] = {22, 34, 20, 28, 38, 22, 32, 20};
    uint32_t s, i, base = 1, maxf = 0, minf = 99, len = gt_pat_len(), n, first;
    const char *p = gt_pat();
    uint16_t gy = mol_gy();
    int32_t fy = 44;
    for (s = 0; s < GT_NS; s++)
        if (gt.fret[s] > 0) {
            if ((uint32_t)gt.fret[s] > maxf) maxf = (uint32_t)gt.fret[s];
            if ((uint32_t)gt.fret[s] < minf) minf = (uint32_t)gt.fret[s];
        }
    if (maxf > 4u) base = minf;
#define NX(st, y) (140 + (int32_t)(st) * 18 - ((y) - 20) * 12 / 100)   /* the neck leans, as held */
#define NY(st, y) ((y) + (int32_t)(st) * 2)
    for (s = 0; s < GT_NS; s++) {                      /* the strings, low E left; one just plucked lights up */
        int hot = gt.snd[s] && fm1_ms - gt.pick_ms[s] < 220u;
        mol_bar(NX(s, -4), -4, NX(s, 212), 212, (hot ? 24 : 0) + 88 - (int32_t)s * 12,
                gt.fret[s] < 0 ? ux_mix(T_BG, gy, 30) : hot ? mol_col(s) : gy);
    }
    for (i = 0; i < 5u; i++)
        mol_bar(NX(0, fy + 40 * (int32_t)i) - 9, NY(0, fy + 40 * (int32_t)i) - 1, NX(5, fy + 40 * (int32_t)i) + 9,
                NY(5, fy + 40 * (int32_t)i) + 1, i || base > 1u ? 40 : 96, gy);
    for (s = 0; s < GT_NS; s++) {
        int32_t y = gt.fret[s] > 0 ? fy - 20 + 40 * (gt.fret[s] - (int32_t)base + 1) : 24;
        if (gt.fret[s] > 0)
            mol_tgt(NX(s, y), NY(s, y), 12, s);
        else if (gt.fret[s] < 0) {
            mol_bar(NX(s, y) - 5, y - 5, NX(s, y) + 5, y + 5, 40, T_TEXT);
            mol_bar(NX(s, y) - 5, y + 5, NX(s, y) + 5, y - 5, 40, T_TEXT);
        } else if (gt.has) {
            mol_disc(NX(s, y), NY(s, y), 7, gy);
            mol_disc(NX(s, y), NY(s, y), 4, T_BG);
        }
    }
    if (base > 1u) {
        char b[8];
        fmt_int(b, (int32_t)base);
        str_cpy(b + str_len(b), "fr", 4);
        cv_free_text(104, fy + 4, TY_LB, b, T_MID, T_BG, 30);
    }
#undef NX
#undef NY
    if (!p) {                                          /* no pattern: the chord, and the hand as it is set */
        char b[12] = "strum";
        if (gt.has) chord_name(b, gt.root, gt.mask), mol_chord_low(b);
        mol_asterisk(56, 98, 50, mol_col(0), T_BG, &mol_face);
        cv_free_text(8, 6, ty_fit(TY_VL, b, 118), b, T_TEXT, T_BG, 122);
        static const char *const ST[3] = {"abajo", "arriba", "alterna"};
        static const char *const SP[7] = {"humano", "justo", "veloz", "medio", "lento", "flojo", "arpa"};
        cv_free_text(8, 156, TY_TX, ST[clamp(gtr_set[GS_STROKE], 0, 2)], T_TEXT, T_BG, 110);
        cv_free_text(8, 180, TY_LB, SP[(uint32_t)gtr_set[GS_SPEED] % 7u], T_MID, T_BG, 110);
        return;
    }
    /* the chain: an eighth a link, the bar the hand is in */
    n = len % 16u ? 6u : 8u;
    first = gt.run ? gt.step / (2u * n) * (2u * n) : 0u;
    for (i = 0; i + 1u < n; i++)
        mol_bar(ZX[i], 19 + (int32_t)i * (n == 6u ? 34 : 24), ZX[i + 1u], 19 + (int32_t)(i + 1u) * (n == 6u ? 34 : 24), 96, gy);
    for (i = 0; i < n; i++) {
        uint32_t big, col, at = first + 2u * i, now = gt.run && gt.step / 2u == at / 2u;
        char c = p[at % len] != '.' ? p[at % len] : p[(at + 1u) % len];
        const char *w = c == '.' ? 0 : mol_stroke(c, &big, &col);
        int32_t x = ZX[i], y = 19 + (int32_t)i * (n == 6u ? 34 : 24), r;
        if (!w) {                                      /* a rest: an empty link */
            mol_disc(x, y, now ? 8 : 6, now ? mol_col(0) : gy);
            mol_disc(x, y, 3, T_BG);
            continue;
        }
        r = big ? (n == 6u ? 15 : 12) : (n == 6u ? 10 : 8);
        if (now) mol_disc(x, y, r + 4, T_TEXT);
        mol_tgt(x, y, r, col);
        cv_free_text(x + r + 6, ty_y(y, big ? TY_TX : TY_LB), big ? TY_TX : TY_LB, w, now || big ? T_TEXT : T_MID, T_BG,
                     128 - x - r - 6);
    }
}
static uint32_t mol_guitar_sig(void)
{
    uint32_t h = gt.gen * 2654435761u + gtr_pack() * 40503u + gt.step * 7919u + gt.run * 31u + gt.has, s;
    for (s = 0; s < GT_NS; s++) h = h * 33u + (uint32_t)(gt.snd[s] && fm1_ms - gt.pick_ms[s] < 220u);
    return h;
}

/* ------------------------------------------------- the whole view --- */
/* SCL's CHORD (keys on) and STRUM (on): a knob turned, or the page just entered: its settings; left alone, the molecule
 * under the header, all of it (rows 32 .. 239). The page's draw asks each frame; 1 = the molecule is shown */
#define MOL_Y 32
#define MOL_H 208
#define MOL_IDLE 2600u
static int mol_view(void)
{
    static uint32_t sig;
    const track_t *t = TSEL;
    int gtr = cur_page()->id[0] == G_GTR || cur_page()->id[0] == G_GTR + GS_PAT, full;
    uint32_t s, chord;
    if (ui.hot_t || mol.page != ui.page + 1u || mol.row != song.sel) {
        mol.page = (uint8_t)(ui.page + 1u);
        mol.row = song.sel;
        mol.touch = fm1_ms;
    }
    full = cur_page()->graph == GR_CHORD && (gt_on(t) || (!gtr && chord_keys_on(t) && !micro_active(t) && !chord_kit(t))) &&
           fm1_ms - mol.touch > (gtr ? MOL_IDLE + 1400u : MOL_IDLE);
    if (full != (int)mol.full) {
        mol.full = (uint8_t)full;
        ui.force = 1;
    }
    if (!full) return 0;
    mol_face = mol_face_now(t);
    chord = chord_last[song.sel].root * 4099u + chord_last[song.sel].mask;
    if (chord != mol.set) mol.set = chord, mol.grow = 0;   /* a new chord: its discs grow in */
    else if (mol.grow < 3u) mol.grow++;
    s = chord + mol.grow * 31u + ux.gen * 977u + ux.pal * 31337u + song.sel * 7u + (uint32_t)TSEL->p[P_ROOT] * 613u + scale_mask(t) * 104729u;
    s = gt_on(t) ? s + mol_guitar_sig() : s + t->arp_note * 257u;
    s += mol_face_sig(&mol_face) * 2654435761u;
    if (!ui.force && s == sig) return 1;
    sig = s;
    for (uint32_t band = 0; band < MOL_H; band += CV_MAX / 240u) {
        cv_begin_band(240, MOL_H, T_BG, band);
        cv_bg = T_BG;
        if (gt_on(t)) mol_guitar();
        else mol_chord(t, MOL_H, T_BG);
        cv_oy = 0;
        cv_blit_band(0, MOL_Y);
    }
    return 1;
}
