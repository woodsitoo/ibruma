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
/* hertzzz's asterisk (its drawing: 2048 px wide, centre 1030, 740, a unit = 1/594 of its radius), its face cut out of it:
 * always the drawing's own, alive: it blinks, looks about, jumps, moves its arms and opens its mouth on each strike. Two
 * more: a power chord's eyes > <, and asleep (- - . zzz) when nothing has sounded for twelve seconds. What a chord feels
 * like is its icon's to say (mol_icon). */
enum { FC_REST, FC_POW, FC_SLEEP };
typedef struct { uint8_t f, open, kick, look, blink, t, idle; } mol_face_t;  /* open, kick: 0..16, the strike dying away */
static uint32_t mol_face_of(uint32_t m)                                /* a chord's: no third, no second or fourth: power */
{
    return (m >> 7) & 1u && !(m & 0x7Eu) ? FC_POW : FC_REST;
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
    f.idle = ms - mol_life.quiet > 6000u;
    if (ms - mol_life.quiet > 12000u) f.f = FC_SLEEP;
    else if (chord_last[k].n && (chord_keys_on(t) || gt_on(t) || t->p[P_CHRD]) && ms - mol_life.quiet < 6000u)
        f.f = (uint8_t)mol_face_of(chord_last[k].mask | 1u);
    else if (on && !drum) {                             /* notes by hand: the chord they make */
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
    return f->f + f->open * 16u + f->kick * 512u + f->look * 16384u + f->blink * 65536u + f->idle * 131072u + (f->f == FC_SLEEP ? f->t : 0u) * 262144u;
}
typedef struct { int32_t x, y, r; uint16_t c; } mol_pen_t;             /* the face's place; units -> 1/16 px */
static void mp_line(const mol_pen_t *p, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w)
{
    int32_t ww = w * p->r * 16 / 594;
    if (ww < 20) ww = 20;                               /* (never thinner than reads) */
    mol_bar16(p->x + x0 * p->r * 16 / 594, p->y + y0 * p->r * 16 / 594, p->x + x1 * p->r * 16 / 594, p->y + y1 * p->r * 16 / 594, ww, p->c);
}
/* character g filled in the box w x h round (x, y): its outlines (GL_PT) by the nonzero rule, as the font's */
static void mp_char(const mol_pen_t *p, uint32_t g, int32_t x, int32_t y, int32_t w, int32_t h)
{
    const int8_t *d = GL_PT + GL_AT[g], *end = GL_PT + GL_AT[g + 1u], *c;
    int32_t px[120], py[120], y0 = 1 << 20, y1 = -(1 << 20), a, b, r, s, lo, hi;
    int32_t X = p->x + x * p->r * 16 / 594, Y = p->y + y * p->r * 16 / 594, W = w * p->r * 8 / 594, H = h * p->r * 8 / 594;
    uint32_t n = 0, i, k = 0;
    uint8_t len[4];
    for (c = d; c < end && k < 4u; c += 2 + 2 * c[0]) {
        for (i = 0; i < (uint32_t)c[0] && n < NELEM(px); i++, n++) {
            int32_t u = c[2u + 2u * i], v = c[3u + 2u * i];
            u = u * W / 127;
            v = v * H / 127;
            px[n] = X + u;
            py[n] = Y + v;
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
}
/* giant type: figures, note letters and # from x (px), standing on base, em px high; its width */
static int32_t mol_big(int32_t x, int32_t base, int32_t em, const char *s, uint16_t c)
{
    int32_t x0 = x;
    for (; *s; s++) {
        uint32_t g = *s >= '0' && *s <= '9' ? (uint32_t)(*s - '0') : *s == '#' ? (uint32_t)GL_SHARP : *s >= 'c' && *s <= 'g' ? (uint32_t)(GL_C + *s - 'c') :
                     *s == 'a' ? (uint32_t)GL_A : (uint32_t)GL_B;
        int32_t w = GL_BOX[g][0] * em / 1000, h = GL_BOX[g][1] * em / 1000, dn = *s == 'g' ? h - 555 * em / 1000 : 0;
        mol_pen_t p = {(x + w / 2) * 16, (base + dn - h / 2) * 16, 594, c};   /* (units: px) */
        if (cv_w) mp_char(&p, g, 0, 0, w, h);
        x += w + em / 60;
    }
    return x - x0;
}
static const int16_t MOL_ARM[5][4][2] = {              /* the drawing's five arms, run on into the middle */
        {{-150, -594}, {144, -594}, {144, 40}, {-150, 40}}, {{501, -293}, {589, -41}, {-20, 146}, {-70, -108}},
        {{459, 412}, {242, 569}, {-120, 78}, {120, -72}}, {{-238, 569}, {-462, 412}, {-120, -72}, {120, 78}},
        {{-588, -41}, {-504, -293}, {70, -108}, {20, 146}}};
static void mol_asterisk(int32_t x, int32_t y, int32_t r, uint16_t c, uint16_t ground, const mol_face_t *f)
{
    int32_t q[4][2], e, i, wob = f->f == FC_SLEEP ? bv_sin(f->t) * 14 / 1024 : 0;
    int32_t rr = r + r * f->kick / 130, dx = 0, o = f->open;
    mol_pen_t p;
    uint32_t k = f->f;
    x = x * 16 + 8;
    y = y * 16 + 8 - (k == FC_SLEEP ? 0 : f->kick * r / 10);           /* (a jump) */
    for (i = 0; i < 5; i++) {
        /* the arms swing: alternately with the strike, slowly asleep */
        int32_t sw = i ? ((i & 1) ? o : -o) * 4 + wob : 0;
        for (e = 0; e < 4; e++) {
            int32_t ax = MOL_ARM[i][e][0], ay = MOL_ARM[i][e][1];
            if (e < 2) ay += i == 0 ? -o * 3 : sw;
            q[e][0] = x + ax * rr * 16 / 594;
            q[e][1] = y + ay * rr * 16 / 594;
        }
        mol_poly((const int32_t (*)[2])q, 4, c);
    }
    dx = f->look == 1u ? 24 : f->look == 2u ? -24 : 0;
    if (k == FC_SLEEP) dx = 0;
    p.x = x; p.y = y; p.r = rr; p.c = ground;
    for (i = 0; i < 2; i++) {                           /* the eyes: 168 across, 98 either side, 67 up */
        int32_t sd = i ? 1 : -1, ex = sd * 98 + dx;
        if (k == FC_SLEEP || f->blink)                  /* - - */
            mp_line(&p, ex - 84, -67, ex + 84, -67, 52);
        else if (k == FC_POW) {                         /* > < */
            mp_line(&p, ex + sd * 78, -124, ex - sd * 58, -67, 54);
            mp_line(&p, ex - sd * 58, -67, ex + sd * 78, -10, 54);
            mol_disc16(p.x + (ex - sd * 58) * rr * 16 / 594, p.y - 67 * rr * 16 / 594, 27 * rr * 16 / 594, ground);
        } else
            mol_disc16(p.x + ex * rr * 16 / 594, p.y - 67 * rr * 16 / 594, 84 * rr * 16 / 594, ground);
    }
    if (k == FC_SLEEP)                                  /* . breathing */
        mol_disc16(p.x, p.y + 112 * rr * 16 / 594, (42 + bv_sin(f->t) * 8 / 1024) * rr * 16 / 594, ground);
    else {                                              /* the drawing's ! lying down, wider as it sings */
        int32_t g = o * 3, j, m[6][2];
        static const int16_t B[6][2] = {{-80, 89}, {87, 67}, {183, 67}, {183, 145}, {87, 145}, {-80, 127}};
        for (j = 0; j < 6; j++) {
            m[j][0] = x + (B[j][0] + dx / 2) * rr * 16 / 594;
            m[j][1] = y + (B[j][1] + (j < 3 ? 0 : g)) * rr * 16 / 594;
        }
        mol_poly((const int32_t (*)[2])m, 6, ground);
        mp_line(&p, -181 + dx / 2, 108 + g / 2, -110 + dx / 2, 108 + g / 2, 74 + g);
    }
    if (k == FC_SLEEP && r >= 24)                       /* zzz, as the logo's: down a stair, the other way up */
        for (i = 0; i < 3; i++) {
            int32_t s = (r / 9 + i * r / 14) * 16, ph = (f->t + i * 5) % 24, zx = x + (r * (46 + i * 24) / 100) * 16;
            int32_t zy = y - (r * (72 + i * 22) / 100) * 16 - ph * r / 12, w = s / 3 + 12;
            if (ph > 19) continue;
            mol_bar16(zx - s / 2, zy - s / 2, zx + s / 2, zy - s / 2, w, T_TEXT);
            mol_bar16(zx + s / 2 - w / 3, zy - s / 2, zx - s / 2 + w / 3, zy + s / 2, w, T_TEXT);
            mol_bar16(zx - s / 2, zy + s / 2, zx + s / 2, zy + s / 2, w, T_TEXT);
        }
}

/* a chord's feeling, as the guide's icons (bruma_view.c bv_icon) at any size: a sun joy, a drop melancholy, a bolt
 * tension, a crescent mystery, an arrow a pull onward, a heart tenderness, a ring open, a square power. Centre: px; s:
 * 1/16 px a unit, 12 units across */
static void mol_icon(uint32_t kind, int32_t x, int32_t y, int32_t s, uint16_t c, uint16_t bg)
{
    int32_t i, p[3][2];
    x = x * 16 + 8;
    y = y * 16 + 8;
#define IL(a, b, d, e, w) mol_bar16(x + (a) * s, y + (b) * s, x + (d) * s, y + (e) * s, (w) * s / 2, c)
    switch (kind) {
    case BK_JOY:
        mol_disc16(x, y, s * 7 / 2, c);
        for (i = 0; i < 8; i++)
            mol_bar16(x + bv_cos(i * 8) * s * 5 / 1024, y + bv_sin(i * 8) * s * 5 / 1024, x + bv_cos(i * 8) * s * 15 / 2048,
                      y + bv_sin(i * 8) * s * 15 / 2048, s * 3 / 2, c);
        break;
    case BK_SAD:
        mol_disc16(x, y + 2 * s, s * 4, c);
        p[0][0] = x; p[0][1] = y - 7 * s; p[1][0] = x + s * 37 / 10; p[1][1] = y + s; p[2][0] = x - s * 37 / 10; p[2][1] = y + s;
        mol_poly((const int32_t (*)[2])p, 3, c);
        break;
    case BK_TENSE: IL(3, -7, -3, 1, 4); IL(-3, 0, 3, 0, 4); IL(3, -1, -3, 7, 4); break;
    case BK_MYST: mol_disc16(x, y, s * 6, c); mol_disc16(x + 3 * s, y - 2 * s, s * 5, bg); break;
    case BK_PULL: IL(-6, 0, 5, 0, 4); IL(0, -5, 6, 1, 4); IL(6, -1, 0, 5, 4); break;
    case BK_TENDER:
        mol_disc16(x - s * 3, y - 2 * s, s * 7 / 2, c);
        mol_disc16(x + s * 3, y - 2 * s, s * 7 / 2, c);
        p[0][0] = x - s * 6; p[0][1] = y - s; p[1][0] = x + s * 6; p[1][1] = y - s; p[2][0] = x; p[2][1] = y + s * 6;
        mol_poly((const int32_t (*)[2])p, 3, c);
        break;
    case BK_OPEN: mol_disc16(x, y, s * 6, c); mol_disc16(x, y, s * 7 / 2, bg); break;
    default: IL(-5, 0, 5, 0, 20); break;
    }
#undef IL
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
static struct { uint8_t go, hot, grow, page, full, row; uint32_t touch, set; } mol;
static mol_face_t mol_face;                             /* this frame's (mol_view, the graph's signature) */
/* a point of the leaning keyboard (px x 16 from its top left) on the canvas: 7 degrees, turned round (120, 108) */
static void mol_lean(int32_t x, int32_t y, int32_t *q)
{
    x -= 120 * 16;
    y -= 108 * 16;
    q[0] = 120 * 16 + (x * 1016 + y * 125) / 1024;
    q[1] = 108 * 16 + (y * 1016 - x * 125) / 1024;
}
static void mol_key(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* 1/16 px */
{
    int32_t q[4][2];
    mol_lean(x, y, q[0]);
    mol_lean(x + w, y, q[1]);
    mol_lean(x + w, y + h, q[2]);
    mol_lean(x, y + h, q[3]);
    mol_poly((const int32_t (*)[2])q, 4, c);
}
/* the notes n (as they sound) on a leaning piano, the hand's STRUM: from the C or F under the lowest, as many white keys
 * as they need (ten at least), a disc on each, the root's the first colour; an arp: its note's disc whole, the others
 * small; a strike swells them */
#define MOL_WHITES(n) (((n) / 12) * 7 + WH_OF[(n) % 12])               /* white keys under note n */
static void mol_piano(const track_t *t, const uint8_t *note, uint32_t n, uint32_t root)
{
    static const uint8_t WH_OF[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6}, BLK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0},
                         SEMI[7] = {0, 2, 4, 5, 7, 9, 11};
    uint16_t bed = ux.light ? T_TEXT : T_BG, wk = ux.mono ? T_TEXT : 0xFFFFu, bk = ux.light ? T_TEXT : ux_mix(T_BG, T_TEXT, 17);
    uint32_t i, lo = note[0], hi = note[0], first, nw, arp = t->arp_note && t->p[P_AMODE];
    int32_t ww, x, r;
    const int32_t y0 = 58 * 16, hw = 100 * 16, hb = 60 * 16;
    for (i = 1; i < n; i++) {
        if (note[i] < lo) lo = note[i];
        if (note[i] > hi) hi = note[i];
    }
    first = lo - lo % 12u + (lo % 12u >= 5u ? 5u : 0u);
    nw = (uint32_t)(MOL_WHITES(hi) - MOL_WHITES(first)) + 2u;
    if (nw < 10u) nw = 10u;
    ww = 234 * 16 / (int32_t)nw;
    r = ww * 45 / 100 / 16;
    if (r > 10) r = 10;
    if (r < 5) r = 5;
    mol_key(0, y0 - 32, (int32_t)(nw + 2u) * ww + 64, hw + 64, bed);
    for (i = 0; i < nw + 2u; i++) mol_key(48 + (int32_t)i * ww, y0, ww - 32, hw, wk);
    for (i = 1; i < nw + 2u; i++) {                     /* the black ones: left of white i, where there is one */
        uint32_t w = (uint32_t)MOL_WHITES(first) + i, s = w / 7u * 12u + SEMI[w % 7u] - 1u;
        if (!BLK[s % 12u]) continue;
        x = 48 + (int32_t)i * ww - 16 - ww * 31 / 100;
        mol_key(x - 32, y0 - 32, ww * 62 / 100 + 64, hb + 64, bed);
        mol_key(x, y0 - 32, ww * 62 / 100, hb + 32, bk);
    }
    for (i = 0; i < n; i++) {
        uint32_t c = note[i] % 12u == root ? 0u : 1u + (i + 2u) % 3u, w = (uint32_t)(MOL_WHITES(note[i]) - MOL_WHITES(first));
        int32_t q[2], rr = r + mol_face.kick / 8;
        uint16_t ring = ux.pal == 1u ? T_BG : ux.pal ? mol_col(c) : mol_col(0);
        uint16_t hub = ux.pal > 1u ? ring : c == 0u || c == 3u ? ring : 0xFFFFu;
        if (BLK[note[i] % 12u]) mol_lean(48 + (int32_t)w * ww - 16, y0 + hb - 13 * 16, q);
        else mol_lean(48 + (int32_t)w * ww + (ww - 32) / 2, y0 + hw - 15 * 16, q);
        if (arp && t->arp_note != note[i] && t->arp_note % 12u != note[i] % 12u) rr = rr * 6 / 10;
        rr = rr * (10 + mol.grow * 2) / 16;
        mol_disc16(q[0], q[1], (rr + 2) * 16, bed);
        mol_disc16(q[0], q[1], rr * 16, ring);
        if (rr < 5) continue;
        mol_disc16(q[0], q[1], rr * 12, bed == ring ? wk : ux.light && ux.pal != 1u ? mol_gy() : 0x0000u);
        mol_disc16(q[0], q[1], rr * 8, hub);
    }
}
/* the chords a chord (root, its tones m) leads to, along the foot: the strongest first, in the track's colour. In the
 * track's key when it has seven notes and the chord is in it; else in the key the chord makes by itself: a major one the
 * I, a minor one the vi, a dominant seventh the V, a diminished one the vii of a major key */
static uint32_t mol_triad(uint32_t mask, uint32_t pc)      /* the triad a scale of seven stacks on pc */
{
    uint32_t p, n = 0, m = 1;
    for (p = 1; p < 12u && n < 4u; p++) if ((mask >> ((pc + p) % 12u)) & 1u && !(++n & 1u)) m |= 1u << p;
    return m;
}
static void mol_next(const track_t *t, uint32_t root, uint32_t m, int sev)     /* sev: with their sevenths */
{
    uint32_t i, j, count, nx, mask = scale_mask(t), key = (uint32_t)t->p[P_ROOT];
    int32_t d = bv_degree(t, root, &count);
    if (d < 0 || count != 7u) {
        uint32_t mi = (m >> 3) & 1u && !((m >> 4) & 1u);
        d = mi && (m >> 6) & 1u && !((m >> 7) & 1u) ? 6 : mi ? 5 : (m >> 4) & 1u && (m >> 10) & 1u ? 4 : 0;
        key = (root + (d == 6 ? 1u : d == 5 ? 3u : d == 4 ? 5u : 0u)) % 12u;
        mask = 0xAB5u; count = 7;
    }
    nx = bv_next(d, count);                             /* where it wants to go: the strongest first */
    if (nx) {
        uint32_t ord[3], o = 0, fst = BV_FIRST[d];
        int32_t w[3], sum = 0, x = 20, gap;
        char nm[3][12];
        ord[o++] = fst;
        for (i = 0; i < count && o < 3u; i++) if ((nx >> i) & 1u && i != fst && (int32_t)i != d) ord[o++] = i;
        for (j = 0; j < o; j++) {
            uint32_t p, c = 0;
            for (p = 0; p < 12u; p++) if (((mask >> p) & 1u) && c++ == ord[j]) break;
            c = mol_triad(mask, p);
            if (sev) c |= (mask >> ((p + 10u) % 12u)) & 1u ? 0x400u : 0x800u;
            chord_name(nm[j], key + p, c);
            mol_chord_low(nm[j]);
            w[j] = text_w(sev ? TY_LB : TY_TX, nm[j]) + 20;
            if (w[j] < 38) w[j] = 38;
            sum += w[j];
        }
        gap = o > 1u ? (212 - sum) / (int32_t)(o - 1u) : 0;
        mol_bar(20, 191, 240, 191, 4 * 16, mol_gy());
        for (j = 0; j < o; j++, x += w[j - 1u] + gap) {
            uint16_t c = j ? T_TEXT : mol_col(0);
            mol_pill(x - 3, x + w[j] + 3, 191, 34, T_BG);
            mol_pill(x, x + w[j], 191, 30, c);
            mol_text_c(x + w[j] / 2, 191, sev ? TY_LB : TY_TX, nm[j], j ? T_BG : mol_on(c));
        }
    }
}
/* the chord of notes played one by one (the ARP's, PLAY's NOTES): pcs, the lowest one's class -> its name in b (18
 * bytes; "c", "am7", "c/e"; not a chord it knows: its notes); returns its tones over *root, 0 no chord */
static const char *chord_of(uint32_t pcs, uint32_t bass, uint32_t *root);       /* ui_graph.c */
static uint32_t mol_named(char *b, uint32_t pcs, uint32_t bass, uint32_t *root)
{
    uint32_t i, r = bass, n = 0;
    const char *q;
    for (i = 0; i < 12u; i++) n += (pcs >> i) & 1u;
    q = n > 2u ? chord_of(pcs, bass, &r) : 0;
    *root = r;
    b[0] = 0;
    if (q) {
        str_cpy(b, N_NOTE[r], 18);
        str_cpy(b + str_len(b), q, 18u - str_len(b));
        if (r != bass) { str_cpy(b + str_len(b), "/", 18u - str_len(b)); i = str_len(b); str_cpy(b + i, N_NOTE[bass], 18u - i); mol_chord_low(b + i); }
        mol_chord_low(b);
        return ((pcs >> r) | (pcs << (12u - r))) & 0xFFFu;
    }
    for (i = 0; i < 12u; i++)
        if ((pcs >> ((bass + i) % 12u)) & 1u && str_len(b) < 12u) {
            if (b[0]) str_cpy(b + str_len(b), " ", 18u - str_len(b));
            str_cpy(b + str_len(b), N_NOTE[(bass + i) % 12u], 18u - str_len(b));
        }
    mol_low(b, b, 18);
    return 0;
}
/* PLAY in NOTES: the keys as played, the last ones kept; a note let go takes none away, a new one names them again */
static struct { uint8_t n, trk, note[8]; uint32_t held[4], gen, root, mask; char name[18]; } mol_hand;
static void mol_hand_take(const track_t *t)
{
    uint32_t k = trk_index(t), i, grown = 0, pcs = 0, now[4];
    for (i = 0; i < 4u; i++) { now[i] = live_held[k][i]; grown |= now[i] & ~mol_hand.held[i]; mol_hand.held[i] = now[i]; }
    if (mol_hand.trk != k) { mol_hand.trk = (uint8_t)k; mol_hand.n = 0; mol_hand.gen++; }
    if (!grown) return;
    mol_hand.n = 0;
    for (i = 0; i < 128u; i++)
        if ((now[i >> 5] >> (i & 31u)) & 1u) {
            pcs |= 1u << (i % 12u);
            if (mol_hand.n < 8u) mol_hand.note[mol_hand.n++] = (uint8_t)i;
        }
    mol_hand.mask = mol_named(mol_hand.name, pcs, mol_hand.note[0] % 12u, &mol_hand.root);
    mol_hand.gen++;
}
static int mol_notes(const track_t *t) { return cur_page()->id[0] == G_PLAYM && !t->p[P_CHRD] && !gt_on(t); }
/* the chord: its name, its icon, its keys on the piano, the chords it leads to; nothing played yet, or asleep: the
 * asterisk with its face */
static void mol_chord(const track_t *t, int32_t h, uint16_t bg)
{
    uint32_t k = trk_index(t), notes = (uint32_t)mol_notes(t), n = notes ? mol_hand.n : chord_last[k].n;
    uint32_t root = notes ? mol_hand.root : chord_last[k].root, m = notes ? mol_hand.mask : chord_last[k].mask | 1u;
    char b[18];
    const aafont_t *f;
    if (!n || mol_face.f == FC_SLEEP || h < 200) {
        mol_asterisk(120, h < 200 ? 68 : 108, h < 200 ? 50 : 84, mol_col(0), bg, &mol_face);
        return;
    }
    mol_piano(t, notes ? mol_hand.note : chord_last[k].note, n, root % 12u);
    if (notes) str_cpy(b, mol_hand.name, sizeof b);
    else {
        chord_name(b, root, m);
        mol_chord_low(b);
    }
    f = text_w(TY_HR, b) <= 186 && text_has(TY_HR, b) ? TY_HR : TY_VL;
    cv_over = 1;
    cv_text_on(8, f == TY_HR ? -7 : 0, f, b, T_TEXT, T_BG);
    cv_over = 0;
    if (!m) return;
    mol_icon(bv_kind(m), 217, 22, 32, mol_col(0), bg);  /* what it feels like */
    mol_next(t, root, m, 0);
}

/* ----------------------------------------------------------- STRUM --- */
/* a pattern's step as a sign, round (x, y), h its half height: an arrow down or up; a cross, the strings damped; an arrow
 * against a bar, the palm on them; an arrow with a dot, cut short; picked: the six strings, the ones plucked as discs */
static void mol_sign(char c, int32_t x, int32_t y, int32_t h, uint16_t col, uint16_t bg)
{
    int32_t up = c == 'U' || c == 'u' || c == 'A' || c == 'k' ? -1 : 1, i, w = h * 5, a = h * 7 / 10;
    if (c == 'X' || c == 'x') {
        mol_bar(x - a, y - a, x + a, y + a, w, col);
        mol_bar(x - a, y + a, x + a, y - a, w, col);
        return;
    }
    if (c == 'D' || c == 'd' || up < 0 || c == 'P') {
        if (c == 'P' || c == 'k') x -= 4;
        mol_bar(x, y - h, x, y + h, w, col);
        mol_bar(x - a, y + up * (h - a), x, y + up * h, w, col);
        mol_bar(x + a, y + up * (h - a), x, y + up * h, w, col);
        if (c == 'P') mol_bar(x + a + 6, y - h, x + a + 6, y + h, w, col);
        if (c == 'k') mol_disc(x + a + 5, y + h - 2, 3, col);
        return;
    }
    {
        uint32_t on = c == 'B' ? 1u : c == 'b' ? 4u : c == '+' ? 33u : c == '&' ? 20u : c == '*' ? 57u : c == 'C' || c == 'c' ? 56u : 1u << ((uint32_t)(c - '0') % 6u);
        for (i = 0; i < 6; i++) mol_bar(x - 13 + i * 5, y - h, x - 13 + i * 5, y + h, 20, ux_mix(bg, col, 45));
        for (i = 0; i < 6; i++) if ((on >> i) & 1u) mol_disc(x - 13 + i * 5, y, h > 8 ? 5 : 4, col);
    }
}
/* the seven keys that choose the chord (guitar.c GTK_*), along the foot: before a chord is played and while one is held */
static void mol_gkeys(void)
{
    static const char *const W[4] = {"add", "7", "9", "sus"}, *const B[3] = {"bar", "min", "maj"};
    static const uint8_t WK[4] = {GTK_ADD, GTK_7, GTK_9, GTK_SUS}, BK[3] = {GTK_BAR, GTK_MIN, GTK_MAJ};
    int32_t i;
    cv_rect(0, 148, 240, 60, T_BG);
    for (i = 0; i < 4; i++) {
        int on = (chord_sel >> WK[i]) & 1u;
        uint16_t c = on ? mol_col(0) : T_TEXT;
        cv_rect(i * 60 + 2, 152, 56, 56, c);
        mol_text_c(i * 60 + 30, 196, TY_TX, W[i], on ? mol_on(c) : T_BG);
    }
    for (i = 0; i < 3; i++) {
        int on = (chord_sel >> BK[i]) & 1u;
        uint16_t c = on ? mol_col(0) : ux_mix(T_BG, T_TEXT, 17);
        cv_rect(i * 60 + 35, 148, 50, 34, T_BG);
        cv_rect(i * 60 + 38, 148, 44, 31, c);
        mol_text_c(i * 60 + 60, 163, TY_LB, B[i], on ? mol_on(c) : T_TEXT);
    }
}
static void mol_guitar(void)                           /* 240 x 208 */
{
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
        mol_bar(NX(s, -4), -4, NX(s, 172), 172, (hot ? 24 : 0) + 88 - (int32_t)s * 12,
                gt.fret[s] < 0 ? ux_mix(T_BG, gy, 30) : hot ? mol_col(s) : gy);
    }
    for (i = 0; i < 5u; i++)
        mol_bar(NX(0, fy + 32 * (int32_t)i) - 9, NY(0, fy + 32 * (int32_t)i) - 1, NX(5, fy + 32 * (int32_t)i) + 9,
                NY(5, fy + 32 * (int32_t)i) + 1, i || base > 1u ? 40 : 96, gy);
    for (s = 0; s < GT_NS; s++) {
        int32_t y = gt.fret[s] > 0 ? fy - 16 + 32 * (gt.fret[s] - (int32_t)base + 1) : 24;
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
        cv_free_text(106, fy + 6, TY_LB, b, T_MID, T_BG, 30);
    }
#undef NX
#undef NY
    {   /* the chord fretted, or the last one: its name, its icon, where it leads */
        char b[16] = "strum";
        const aafont_t *f = TY_HR;
        if (gt.mask) chord_name(b, gt.root, gt.mask), mol_chord_low(b);
        if (text_w(f, b) > 118 || !text_has(f, b)) f = ty_fit(TY_VL, b, 124);
        cv_over = 1;
        cv_text_on(6, f == TY_HR ? -7 : 6, f, b, T_TEXT, T_BG);
        cv_over = 0;
        if ((kb_csel & 127u) || !gt.mask) mol_gkeys();
        else mol_next(TSEL, gt.root, gt.mask, gtr_set[GS_COLOR] <= GQ_9);
    }
    if (!p) {                                          /* no pattern: the asterisk, what the chord feels like */
        int keys = (kb_csel & 127u) || !gt.mask;
        mol_asterisk(gt.mask ? 46 : 58, keys ? 100 : 112, keys ? 36 : 42, mol_col(0), T_BG, &mol_face);
        if (gt.mask && base < 2u) mol_icon(bv_kind(gt.mask | 1u), 106, 70, 26, mol_col(0), T_BG);
        return;
    }
    /* the bar the hand is in, a row a beat: its first eighth and the one after (6/8: two rows of three); the one now on
     * a disc, the hard ones white and larger, a rest a dot */
    n = len % 16u ? 6u : 8u;
    first = gt.run ? gt.step / (2u * n) * (2u * n) : 0u;
    for (i = 0; i < n; i++) {
        uint32_t at = first + 2u * i, now = gt.run && gt.step / 2u == at / 2u, col = n == 6u ? 3u : 2u;
        char c = p[at % len] != '.' ? p[at % len] : p[(at + 1u) % len];
        int big = c == 'D' || c == 'A' || c == 'B' || c == '+' || c == 'P' || c == 'k' || c == '*' || c == 'C';
        int32_t x = n == 6u ? 22 + (int32_t)(i % col) * 38 : 32 + (int32_t)(i % col) * 48;
        int32_t y = n == 6u ? 80 + (int32_t)(i / col) * 54 : 63 + (int32_t)(i / col) * 32;
        uint16_t bg = now ? mol_col(0) : T_BG;
        if (now) mol_disc(x, y, 17, bg);
        if (c == '.') mol_disc(x, y, 3, now ? mol_on(bg) : gy);
        else mol_sign(c, x, y, big ? 10 : 7, now ? mol_on(bg) : big ? T_TEXT : T_MID, bg);
    }
}
static uint32_t mol_guitar_sig(void)
{
    uint32_t h = gt.gen * 2654435761u + (gtr_pack() + gtr_more() * 7919u) * 40503u + gt.step * 7919u + gt.run * 31u + gt.has + chord_sel * 104729u, s;
    for (s = 0; s < GT_NS; s++) h = h * 33u + (uint32_t)(gt.snd[s] && fm1_ms - gt.pick_ms[s] < 220u);
    return h;
}

/* ------------------------------------------------- the whole view --- */
/* SCL's CHORD (CHRD on) and STRUM (on) alone have one: their menus while a knob turns; a key played brings the picture at
 * once, left alone it comes by itself; the next turn brings the menu back. The page's draw asks each frame; 1 = shown */
#define MOL_Y 32
#define MOL_H 208
#define MOL_IDLE 3000u
static int mol_view(void)
{
    static uint32_t sig, keys;
    const track_t *t = TSEL;
    int full;
    uint32_t s, chord, down = fm1_in.notes, hit = mol_life.hit;
    mol_face = mol_face_now(t);
    if (mol_notes(t)) mol_hand_take(t);
    static uint32_t panel_t;
    uint32_t panel_was = panel_t;
    panel_t = uis_t;                                    /* (a knob with no value of its own here: a list's row) */
    if (panel_t != panel_was || (ui.hot_t && (ui.hot_t > mol.hot || ui.hot_t >= 39u)) || mol.page != ui.page + 1u || mol.row != song.sel) {
        mol.page = (uint8_t)(ui.page + 1u);
        mol.row = song.sel;
        mol.touch = fm1_ms;
        mol.go = 0;
    } else if ((down & ~keys) || (mol_life.hit != hit && !t->p[P_AMODE] && !song.playing && !gt.run))
        mol.go = 1;                                     /* (a key here, or a note over MIDI; an arp's own do not count) */
    keys = down;
    mol.hot = ui.hot_t;
    full = cur_page()->graph == GR_CHORD &&
           (gt_on(t) || ((cur_page()->id[0] == P_CHRD || cur_page()->id[0] == G_PLAYM) && (t->p[P_CHRD] || mol_notes(t)) && !micro_active(t) && !chord_kit(t))) &&
           (mol.go || fm1_ms - mol.touch > MOL_IDLE);
    if (full != (int)mol.full) {
        mol.full = (uint8_t)full;
        ui.force = 1;
    }
    if (!full) return 0;
    chord = mol_notes(t) ? mol_hand.gen * 2654435761u : chord_last[song.sel].root * 4099u + chord_last[song.sel].mask;
    if (chord != mol.set) mol.set = chord, mol.grow = 0;   /* a new chord: its discs grow in */
    else if (mol.grow < 3u) mol.grow++;
    s = chord + mol.grow * 31u + ux.gen * 977u + ux.pal * 31337u + song.sel * 7u + (uint32_t)TSEL->p[P_ROOT] * 613u + scale_mask(t) * 104729u;
    for (chord = 0; chord < chord_last[song.sel].n; chord++) s = s * 33u + chord_last[song.sel].note[chord];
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
