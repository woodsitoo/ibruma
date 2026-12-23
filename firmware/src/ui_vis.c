/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* hertzzz's pictures: what a page does, drawn as the thing that does it, leaning and running off the screen as CHORD's
 * piano and STRUM's neck (mol.c) do. ARP: a kalimba as a helix, the chord's notes its rungs; the drum grid while it
 * plays: the kit from above; TEMPO a metronome; MIXER four speakers; the FX rack the device of the effect
 * picked; the sound browser a record; LFO a pendulum; GRAIN's pages its cloud. They come when the page is left alone, or
 * at once when it is played (vis_page); a knob or a button brings the page back. The FX layer (held or locked) has one
 * for each of its 27 effects (vis_punch).
 * Coordinates: the screen's px (0 .. 240 both ways), through vg (a turn about 120, 130, a scale, a shift); the canvas
 * starts under the header. Floats: drawn by the main loop only. */
static struct { float c, s, k, x, y; } vg;
static struct {
    uint32_t t0, next, touch, arp_ms, hit_ms[8];
    float t, b;                                         /* seconds since it came; beats */
    uint8_t on, kind, page, sel, arp, notes[5], n, step, seq;
    uint16_t pcs;                                       /* the arp's held notes, as classes */
    uint32_t keys;
} vis;
#define VQ hz_c()
#define VW T_TEXT
#define VK T_BG
static uint16_t v_gy(void) { return ux_mix(T_BG, T_TEXT, 38); }
static uint16_t v_dk(void) { return ux_mix(T_BG, T_TEXT, 24); }
static float vsn(float turns)                           /* sin(2 pi turns) */
{
    float f = turns - (float)(int32_t)turns;
    return (float)sine_i((uint32_t)(int32_t)(f * 1073741824.0f) << 2) * (1.0f / 32768.0f);
}
static float vcs(float turns) { return vsn(turns + 0.25f); }
static float vfr(float x) { return x - (float)(int32_t)x; }
static float vdec(float x) { return x <= 0.0f ? 1.0f : x >= 1.0f ? 0.0f : (1.0f - x) * (1.0f - x) * (1.0f - x); }   /* 1 -> 0 */
static void vset(float deg, float k, float x, float y)
{
    vg.c = vcs(deg / 360.0f + 1.0f); vg.s = vsn(deg / 360.0f + 1.0f); vg.k = k; vg.x = x; vg.y = y;
}
static void vq(float x, float y, int32_t *o)
{
    float dx = (x - 120.0f) * vg.k, dy = (y - 130.0f) * vg.k;
    o[0] = (int32_t)((120.0f + vg.x + dx * vg.c - dy * vg.s) * 16.0f);
    o[1] = (int32_t)((130.0f - (float)H_HEAD + vg.y + dx * vg.s + dy * vg.c) * 16.0f);
}
static void vD(float x, float y, float r, uint16_t c)
{
    int32_t o[2];
    vq(x, y, o);
    if (r > 0.3f) mol_disc16(o[0], o[1], (int32_t)(r * vg.k * 16.0f), c);
}
static void vO(float x, float y, float r, float w, uint16_t c) { vD(x, y, r, c); vD(x, y, r - w, VK); }   /* a ring, black inside */
static void vL(float x0, float y0, float x1, float y1, float w, uint16_t c)        /* round ends */
{
    int32_t a[2], b[2], wi = (int32_t)(w * vg.k * 16.0f);
    vq(x0, y0, a); vq(x1, y1, b);
    mol_bar16(a[0], a[1], b[0], b[1], wi, c);
    if (w > 3.5f) { mol_disc16(a[0], a[1], wi / 2, c); mol_disc16(b[0], b[1], wi / 2, c); }
}
static void vPn(const float (*p)[2], uint32_t n, uint16_t c)                       /* convex */
{
    int32_t q[24][2];
    uint32_t i;
    for (i = 0; i < n && i < 24u; i++) vq(p[i][0], p[i][1], q[i]);
    mol_poly((const int32_t (*)[2])q, i, c);
}
static void vP4(float a, float b, float c, float d, float e, float f, float g, float h, uint16_t col)
{
    const float p[4][2] = {{a, b}, {c, d}, {e, f}, {g, h}};
    vPn(p, 4, col);
}
static void vB(float x, float y, float w, float h, float r, uint16_t c)            /* a box with round corners */
{
    float p[12][2];
    uint32_t i, k;
    static const float A[3] = {0.0f, 0.707f, 1.0f};
    if (r > w * 0.5f) r = w * 0.5f;
    if (r > h * 0.5f) r = h * 0.5f;
    for (i = 0; i < 4u; i++)
        for (k = 0; k < 3u; k++) {
            float u = A[k], v = A[2u - k], dx, dy;
            dx = i == 0u ? -v : i == 1u ? u : i == 2u ? v : -u;
            dy = i == 0u ? -u : i == 1u ? -v : i == 2u ? u : v;
            p[i * 3u + k][0] = (i == 1u || i == 2u ? x + w - r : x + r) + r * dx;
            p[i * 3u + k][1] = (i >= 2u ? y + h - r : y + r) + r * dy;
        }
    vPn((const float (*)[2])p, 12, c);
}
static void vBo(float x, float y, float w, float h, float r, float sw, uint16_t c, uint16_t in)   /* .. outlined */
{
    vB(x - sw * 0.5f, y - sw * 0.5f, w + sw, h + sw, r + sw * 0.5f, c);
    vB(x + sw * 0.5f, y + sw * 0.5f, w - sw, h - sw, r - sw * 0.4f, in);
}
static void vE(float x, float y, float rx, float ry, uint16_t c)                   /* an ellipse */
{
    float p[20][2];
    for (uint32_t i = 0; i < 20u; i++) p[i][0] = x + rx * vcs((float)i * 0.05f), p[i][1] = y + ry * vsn((float)i * 0.05f);
    vPn((const float (*)[2])p, 20, c);
}
static void vTg(float x, float y, float r, uint32_t i)                             /* a target, number i's colours */
{
    vD(x, y, r + 2.5f, VK); vD(x, y, r, i & 1u ? VW : VQ); vD(x, y, r * 0.74f, VK); vD(x, y, r * 0.46f, i % 3u ? VW : VQ);
}
static void vHub(float x, float y, float r, float turn)                            /* a reel's: three lime spokes */
{
    uint32_t i;
    vD(x, y, r, VK);
    for (i = 0; i < 3u; i++) vL(x, y, x + r * 0.78f * vsn(turn + (float)i / 3.0f + 4.0f), y - r * 0.78f * vcs(turn + (float)i / 3.0f + 4.0f), r * 0.32f, VQ);
    vD(x, y, r * 0.3f, VQ);
}
static void vReel(float x, float y, float r, float turn) { vD(x, y, r, VW); vHub(x, y, r * 0.5f, turn); }
static void vVinyl(float x, float y, float r, float turn)
{
    float a = turn * 360.0f;
    uint32_t i;
    (void)a;
    vD(x, y, r, VW);
    for (i = 0; i < 5u; i++) { float q = r - 5.0f - (float)i * r * 0.115f; if (i) vD(x, y, q + 2.0f, v_dk()); vD(x, y, q, VK); }
    for (i = 0; i < 2u; i++) {                          /* the light on it, turning */
        float t = turn + (float)i * 0.5f + 4.0f;
        vL(x + r * 0.45f * vcs(t), y + r * 0.45f * vsn(t), x + r * 0.86f * vcs(t), y + r * 0.86f * vsn(t), r * 0.09f, v_gy());
    }
    vD(x, y, r * 0.38f, VQ);
    vL(x + r * 0.16f * vcs(turn + 4.1f), y + r * 0.16f * vsn(turn + 4.1f), x + r * 0.29f * vcs(turn + 4.1f), y + r * 0.29f * vsn(turn + 4.1f), 6.0f, mol_on(VQ));
    vD(x, y, 4.0f, mol_on(VQ));
}
static void vArm(float turn)                            /* the arm over it, from its pivot at 214, 54 */
{
    float c = vcs(turn + 4.0f), s = vsn(turn + 4.0f), x1 = 214.0f - 14.0f * c - 55.0f * s, y1 = 54.0f - 14.0f * s + 55.0f * c,
          x2 = 214.0f - 42.0f * c - 92.0f * s, y2 = 54.0f - 42.0f * s + 92.0f * c;
    vL(214, 54, x1, y1, 15, VK); vL(x1, y1, x2, y2, 15, VK);
    vL(214, 54, x1, y1, 8, VW); vL(x1, y1, x2, y2, 8, VW);
    vD(214, 54, 14, VW); vD(214, 54, 5, VK);
}
static void vSpk(float x, float y, float r, float v, uint16_t c)                   /* a loudspeaker, v how far its cone is out */
{
    uint32_t i;
    vO(x, y, r, r * 0.14f, c);
    for (i = 0; i < 3u; i++) { float q = r * (0.74f - 0.15f * (float)i + 0.06f * v); vD(x, y, q, v_gy()); vD(x, y, q - 2.4f, VK); }
    vD(x, y, r * (0.22f + 0.2f * v), v > 0.35f ? VQ : c);
}
static void vCass(float a, float b, float r1, float r2, float wob)                 /* a cassette, its tape waving */
{
    uint32_t i;
    float px = 26, py = 176;
    vBo(4, 48, 236, 150, 16, 7, VW, VK);
    vReel(68, 112, r1, a); vReel(178, 112, r2, b);
    vL(69 - r1, 122, 26, 176, 5, VQ);
    for (i = 1; i <= 23u; i++) {
        float x = 26.0f + (float)i * 8.0f, y = 177.0f + wob * vsn(x * 0.0255f + vis.t * 2.9f);
        vL(px, py, x, y, 5, VQ);
        px = x; py = y;
    }
    vL(px, py, 177 + r2, 120, 5, VQ);
}
static float vkick(void) { return vdec(vfr(vis.b) * 1.6f); }

/* ---- the FX layer's 27 (punch.c PX_*), and the rack's */
static void vloop_at(float u, float *x, float *y)
{
    const float R = 38.0f, H = 119.4f;
    if (u < 150.0f) { *x = 45.0f + u; *y = 74.0f; return; }
    u -= 150.0f;
    if (u < H) { *x = 195.0f + R * vsn(u / (R * 6.2832f)); *y = 112.0f - R * vcs(u / (R * 6.2832f)); return; }
    u -= H;
    if (u < 150.0f) { *x = 195.0f - u; *y = 150.0f; return; }
    u -= 150.0f;
    *x = 45.0f - R * vsn(u / (R * 6.2832f)); *y = 112.0f + R * vcs(u / (R * 6.2832f));
}
static void vloop(uint32_t n)                           /* a tape loop on two rollers: the white piece is what goes round */
{
    const float L0 = 538.8f;
    float x, y, px, py, k = vfr(vis.b * (float)n * 0.25f), e = L0 / (float)n;
    uint32_t i;
    char b[8] = "1/";
    vloop_at(0, &px, &py);
    for (i = 1; i <= 44u; i++) { vloop_at((float)i * (L0 / 44.02f), &x, &y); vL(px, py, x, y, 15, v_dk()); px = x; py = y; }
    for (i = 0; i < n; i++) { vloop_at((float)i * e, &x, &y); vD(x, y, 3, VK); }
    vloop_at(6, &px, &py);
    for (i = 1; i <= 4u && e > 16.0f; i++) { vloop_at(6.0f + (e - 12.0f) * (float)i * 0.25f, &x, &y); vL(px, py, x, y, 15, VW); px = x; py = y; }
    vReel(45, 112, 24, vis.t * 0.6f); vReel(195, 112, 24, vis.t * 0.6f);
    vloop_at(k * e, &x, &y);
    vD(x, y, 14, VK); vD(x, y, 11, VQ);
    if (n == 12u) str_cpy(b + 2, "8t", 4); else fmt_int(b + 2, (int32_t)n);
    {
        int32_t o[2];
        vq(120, 112, o);
        hz_text(o[0] / 16, o[1] / 16, TY_VL, b, VW, 2);
    }
}
static void vknob(int lo)                               /* a filter: one knob, what passes lit round it */
{
    float v = 0.5f + (lo ? 0.42f : -0.42f) * vsn(vis.t * 0.25f), a = -0.375f + 0.75f * v;
    uint32_t q;
    for (q = 0; q < 15u; q++) {
        float d = -0.375f + 0.75f * (float)q / 14.0f, s = vsn(d + 4.0f), c = vcs(d + 4.0f);
        vL(112.0f + 88.0f * s, 124.0f - 88.0f * c, 112.0f + 98.0f * s, 124.0f - 98.0f * c, 8, (lo ? d <= a : d >= a) ? VQ : v_dk());
    }
    vO(112, 124, 74, 9, VW);
    vL(112.0f + 28.0f * vsn(a + 4.0f), 124.0f - 28.0f * vcs(a + 4.0f), 112.0f + 54.0f * vsn(a + 4.0f), 124.0f - 54.0f * vcs(a + 4.0f), 13, VQ);
}
static void vphone(void)
{
    float j = vfr(vis.t) < 0.55f ? 3.0f * vsn(vis.t * 8.0f) : 0.0f;
    uint32_t q;
    vP4(38 + j, 92, 204 + j, 92, 226 + j, 200, 14 + j, 200, VW);
    vP4(45 + j, 99, 197 + j, 99, 217 + j, 193, 23 + j, 193, VK);
    vO(120 + j, 144, 40, 8, VW);
    for (q = 0; q < 10u; q++) { float a = (float)q / 12.0f + vis.t * 0.1f; vD(120.0f + j + 23.0f * vcs(a), 144.0f + 23.0f * vsn(a), 4.6f, VQ); }
    vD(120 + j, 144, 9, VW);
    vL(34 + j, 78, 72 + j, 54, 40, VK); vL(72 + j, 54, 168 + j, 54, 40, VK); vL(168 + j, 54, 206 + j, 78, 40, VK);   /* the handset */
    vL(38 + j, 74, 74 + j, 52, 24, VW); vL(74 + j, 52, 166 + j, 52, 24, VW); vL(166 + j, 52, 202 + j, 74, 24, VW);
    vB(12 + j, 74, 54, 30, 9, VW); vB(174 + j, 74, 54, 30, 9, VW);
}
static const uint8_t V_PIX[7] = {0x18, 0x18, 0xFF, 0xDB, 0x3C, 0x66, 0x42};        /* the asterisk, in few pixels */
static void vhand(void)                                 /* a hand game */
{
    uint32_t x, y, f = (uint32_t)(vis.t * 4.0f) & 1u;
    float dx = (float)((uint32_t)(vis.t * 2.0f) & 3u) * 8.0f - 8.0f;
    vBo(40, 38, 168, 200, 16, 7, VW, VK); vB(60, 56, 128, 86, 6, VW);
    for (y = 0; y < 7u; y++)
        for (x = 0; x < 8u; x++)
            if ((V_PIX[y] >> (7u - x)) & 1u) { float a = 88.0f + dx + (float)x * 8.0f, b = 70.0f + (float)y * 8.0f - (f ? 4.0f : 0.0f); vP4(a, b, a + 8.2f, b, a + 8.2f, b + 8.2f, a, b + 8.2f, VK); }
    vB(58, 164, 40, 13, 3, VW); vB(71.5f, 150, 13, 40, 3, VW);
    vD(144, 178, f ? 14 : 12, f ? VQ : VW); vD(176, 164, f ? 12 : 14, f ? VW : VQ);
}
static void vtv(void)                                   /* a television, its picture torn */
{
    uint32_t q, n = (uint32_t)(vis.t * 9.0f);
    vL(96, 50, 70, 14, 6, VW); vL(128, 50, 160, 10, 6, VW);
    vBo(18, 50, 206, 146, 20, 7, VW, VK); vB(36, 66, 140, 114, 10, ux_mix(T_BG, T_TEXT, 10));
    for (q = 0; q < 14u; q++) {
        float d = (float)((int32_t)((q * 7u + n * 5u) % 5u) - 2) * 7.0f, a = q < 7u ? 6.5f - (float)q : (float)q - 6.5f, y = 71.0f + (float)q * 8.0f;
        vL(68.0f + d + a * 3.0f, y, 68.0f + d + a * 3.0f + (84.0f - a * 6.0f > 6.0f ? 84.0f - a * 6.0f : 6.0f), y, 5, q % 3u ? VQ : VW);
    }
    vD(200, 90, 10, VW); vD(200, 122, 10, VW);
    for (q = 0; q < 4u; q++) vL(191, 150 + (float)q * 9.0f, 209, 150 + (float)q * 9.0f, 3, v_gy());
}
static void vshut(void)                                 /* a shutter */
{
    float h = vfr(vis.b * 2.0f) < 0.5f ? 20.0f : 128.0f, y;
    vBo(18, 40, 204, 170, 6, 7, VW, VQ);
    vD(120, 128, h < 60.0f ? 38 : 30, VK); vD(120, 128, 12, VQ);
    vB(25, 46, 190, h, 2, VW);
    for (y = 60; y < 44.0f + h; y += 14.0f) vL(26, y, 214, y, 3, VK);
    vB(18, 44 + h, 204, 13, 5, VK); vB(20, 46 + h, 200, 9, 4, VW);
}
static void vecho(void)                                 /* a tape echo: one head writes, three play it back */
{
    uint32_t q;
    vL(-8, 104, 30, 156, 6, VQ); vL(30, 156, 210, 156, 6, VQ); vL(210, 156, 246, 100, 6, VQ);
    vReel(34, 92, 44, vis.t * 0.5f); vReel(214, 92, 34, vis.t * 0.62f);
    for (q = 0; q < 4u; q++) {
        float x = 52.0f + (float)q * 46.0f, k = vfr(vfr(vis.b * 0.5f) - (float)q * 0.22f + 1.0f), v = vdec(k * 2.6f), z = 1.0f - (float)q * 0.18f;
        uint16_t c = !q ? VQ : v > 0.2f ? VW : v_gy();
        vD(x, 178, 18, VK); vD(x, 178, 15, c); vP4(x - 15, 178, x + 15, 178, x + 15, 206, x - 15, 206, c);
        vD(x, 132, 4.0f + 14.0f * v * z, q ? VW : VQ);
    }
}
static void vwarp(void)                                 /* a record left in the sun */
{
    uint32_t g, i;
    static const float R[5] = {104, 97, 86, 72, 58};
    for (g = 0; g < 5u; g++) {
        float p[24][2];
        for (i = 0; i < 24u; i++) {
            float a = (float)i / 24.0f, r = R[g];
            p[i][0] = 118.0f + r * vcs(a);
            p[i][1] = 118.0f + r * 0.62f * vsn(a) + 5.0f * (r / 104.0f) * vsn(a * 4.0f + vis.t * 1.1f);
        }
        vPn((const float (*)[2])p, 24, g ? VK : VW);
        if (g > 1u) {                                   /* (a groove: its line round) */
            for (i = 0; i < 24u; i++) vL(p[i][0], p[i][1], p[(i + 1u) % 24u][0], p[(i + 1u) % 24u][1], 2.5f, v_dk());
        }
    }
    vE(118, 118.0f + 4.0f * vsn(vis.t * 1.1f), 36, 22, VQ); vE(118, 118.0f + 4.0f * vsn(vis.t * 1.1f), 5, 3.4f, mol_on(VQ));
}
static void veq(uint32_t dead)                          /* three faders, the one killed down */
{
    uint32_t q;
    vBo(30, 38, 182, 190, 14, 7, VW, VK);
    for (q = 0; q < 3u; q++) {
        float x = 66.0f + (float)q * 55.0f, y = q == dead ? 184.0f - 74.0f * vdec(vis.t * 1.4f) : 184.0f - 124.0f * (0.62f + 0.18f * vsn(vis.t * 0.9f + (float)q * 0.32f));
        vL(x, 60, x, 186, 7, v_dk());
        if (q != dead) vL(x, y, x, 186, 7, VW);
        vB(x - 23, y - 13, 46, 27, 8, VK); vB(x - 20, y - 10, 40, 21, 6, q == dead ? VQ : VW);
        vL(x - 12, y, x + 12, y, 3, VK);
    }
}
static void vtfork(float x, float y, float h, float w, uint16_t c, float f)          /* a tuning fork */
{
    float d = 3.0f * vsn(vis.t * f) * (0.4f + 0.6f * vkick()), t = c == VQ ? 11.0f : 15.0f;
    uint32_t m;
    vL(x - w * 0.5f - d, y, x - w * 0.5f, y + h - w * 0.4f, t, c); vL(x + w * 0.5f + d, y, x + w * 0.5f, y + h - w * 0.4f, t, c);
    vL(x - w * 0.5f, y + h - w * 0.4f, x - w * 0.2f, y + h, t, c); vL(x + w * 0.5f, y + h - w * 0.4f, x + w * 0.2f, y + h, t, c);
    vL(x - w * 0.2f, y + h, x + w * 0.2f, y + h, t, c); vL(x, y + h, x, y + h + 54, t, c);
    for (m = 1; m < 3u; m++) {
        float o = w * 0.5f + 10.0f + (float)m * 8.0f;
        vL(x - o, y + 6, x - o - 4, y + 22, 3.5f, m == 2u ? v_gy() : c); vL(x - o - 4, y + 22, x - o, y + 38, 3.5f, m == 2u ? v_gy() : c);
        vL(x + o, y + 6, x + o + 4, y + 22, 3.5f, m == 2u ? v_gy() : c); vL(x + o + 4, y + 22, x + o, y + 38, 3.5f, m == 2u ? v_gy() : c);
    }
}
static void vring(float x, float y, float r, float w, uint16_t c)                   /* a ring what is under it shows through */
{
    float px = x + r, py = y;
    for (uint32_t i = 1; i <= 32u; i++) { float a = (float)i / 32.0f, u = x + r * vcs(a), v = y + r * vsn(a); vL(px, py, u, v, w, c); px = u; py = v; }
}
static void vflange(void)                               /* two reels of the same, one held back */
{
    float d = 22.0f * vsn(vis.t * 0.25f);
    vReel(104.0f - d * 0.4f, 114, 74, vis.t * 0.4f);
    vring(140 + d, 126, 66, 9, VQ); vring(140 + d, 126, 54, 3.4f, VQ); vring(140 + d, 126, 44, 3.4f, VQ);
    vD(140 + d, 126, 9, VQ);
}
static void vpan(void)                                  /* a lamp swinging between two speakers */
{
    float p = vsn(vis.b * 0.5f), c = vcs(-p * 0.105f + 4.0f), s = vsn(-p * 0.105f + 4.0f);
    float x = 120.0f - 66.0f * s, y = 20.0f + 66.0f * c;
    vSpk(34, 140, 58, p < 0.0f ? -p : 0.0f, VW); vSpk(206, 140, 58, p > 0.0f ? p : 0.0f, VW);
    vL(120, 10, x, y, 11, VK); vL(120, 10, x, y, 6, VW);
    for (uint32_t m = 0; m < 2u; m++) {                 /* the shade: half a disc, turned with the rod */
        float q[9][2], r = m ? 23.0f : 27.0f, u, v;
        for (uint32_t i = 0; i < 9u; i++) {
            u = r * vcs(0.5f + (float)i / 16.0f); v = r * vsn(0.5f + (float)i / 16.0f) + (m ? 14.0f : 17.0f);
            q[i][0] = x + u * c - v * s; q[i][1] = y + u * s + v * c;
        }
        vPn((const float (*)[2])q, 9, m ? VW : VK);
    }
    vD(x - 18.0f * s, y + 18.0f * c, 10, VQ);
}
static void vice(void)                                  /* the cassette in a block of ice */
{
    static const float E[10][4] = {{20, 62, 62, 30}, {62, 30, 224, 38}, {224, 38, 230, 170}, {230, 170, 196, 206}, {196, 206, 16, 196},
        {16, 196, 20, 62}, {20, 62, 190, 70}, {190, 70, 224, 38}, {190, 70, 196, 206}, {38, 86, 66, 80}};
    static const float G[6][2] = {{20, 62}, {62, 30}, {224, 38}, {230, 170}, {196, 206}, {16, 196}};
    float k = vfr(vis.t / 1.4f), sk = vg.k;
    uint32_t i;
    vPn(G, 6, ux_mix(T_BG, VQ, 22));
    vg.k *= 0.72f;
    vReel(56, 116, 42, 0.05f + 0.003f * vsn(vis.t * 5.0f)); vReel(170, 116, 34, 0.13f);
    vL(14, 126, 24, 176, 5, VW); vL(24, 176, 204, 176, 5, VW); vL(204, 176, 204, 122, 5, VW);
    vg.k = sk;
    for (i = 0; i < 10u; i++) vL(E[i][0], E[i][1], E[i][2], E[i][3], i < 6u ? 7 : i == 9u ? 5 : 4, i == 9u ? VW : VQ);
    vD(120, 206 + k * 26, 7.0f * (1.0f - k * 0.4f), VQ);
}
static void vradio(void)
{
    float n = 184.0f + 12.0f * vsn(vis.t * 0.3f);
    vL(66, 48, 30, 4, 6, VW); vD(30, 4, 6, VQ);
    vBo(14, 48, 212, 158, 20, 7, VW, VK);
    vSpk(88, 128, 58, vkick(), VW);
    vB(160, 72, 48, 26, 5, VW); vL(n, 74, n, 96, 4, VQ);
    vD(184, 134, 18, VW); vL(184, 132, 184, 121, 4, VK); vD(184, 178, 10, VQ);
}
static void vfade(void)
{
    float k = vis.t * 0.6f, y;
    uint32_t q;
    if (k > 1.0f) k = 1.0f;
    y = 58.0f + 124.0f * k;
    vBo(52, 34, 86, 190, 12, 7, VW, VK);
    vL(95, 54, 95, 204, 9, v_dk()); vL(95, y, 95, 204, 9, VQ);
    vB(59, y - 18, 72, 37, 10, VK); vB(62, y - 15, 66, 31, 8, VW); vL(72, y, 118, y, 5, VQ);
    for (q = 0; q < 10u; q++) {
        uint16_t c = (float)q >= k * 10.0f ? q < 3u ? VQ : VW : v_dk();
        vB(158, 44 + (float)q * 17.0f, 26, 11, 3, c); vB(190, 44 + (float)q * 17.0f, 26, 11, 3, c);
    }
}
static void vamp(void)                                  /* a cabinet: the tweeter, the woofer */
{
    float v = vkick();
    vBo(52, 24, 150, 230, 14, 7, VW, VK);
    vO(127, 68, 26 + 3 * v, 7, VW); vD(127, 68, 10, VQ);
    vSpk(127, 158, 60, v, VW);
}
static void vroom(void)                                 /* a room, seen to its end; the sound going to the wall and back */
{
    uint32_t i;
    float k = vfr(vis.b * 0.5f), z = k < 0.5f ? k * 2.0f : 2.0f - k * 2.0f, h;
    static const float C[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (i = 0; i < 4u; i++) {
        h = i == 0u ? 1.0f : i == 1u ? 0.62f : i == 2u ? 0.38f : 0.24f;
        for (uint32_t q = 0; q < 4u; q++) vL(120 + 130 * h * C[q][0], 118 + 92 * h * C[q][1], 120 + 130 * h * C[(q + 1u) & 3u][0], 118 + 92 * h * C[(q + 1u) & 3u][1], i == 3u ? 6 : 4, i == 3u ? VW : i ? v_gy() : VW);
    }
    for (i = 0; i < 4u; i++) vL(120 + 130 * C[i][0], 118 + 92 * C[i][1], 120 + 31 * C[i][0], 118 + 22 * C[i][1], 4, VW);
    h = 1.0f - 0.8f * z;
    vTg(120, 118 + 50 * h - 6 * z, 9 + 24 * h, 0);
}
static void vfx(uint32_t fx)
{
    static const uint8_t LN[4] = {4, 8, 16, 32};
    float t = vis.t, k;
    if (fx < 4u) { vloop(LN[fx]); return; }
    switch (fx) {
    case PX_LOOP8T: vloop(12); break;
    case PX_STUT:
        k = vfr(vis.b * 4.0f);
        vVinyl(106, 126, 92, -0.04f + 0.07f * k); vArm(((uint32_t)(vis.b * 4.0f) & 1u) ? -0.008f : 0.008f);
        vL(150, 66, 160, 84, 5, VQ); vL(160, 84, 148, 92, 5, VQ); vL(148, 92, 162, 112, 5, VQ);
        break;
    case PX_REV:
        vCass(-t * 0.47f, -t * 0.64f, 38, 44, 0);
        for (uint32_t q = 0; q < 3u; q++) { float x = 137.0f - (float)q * 15.0f; vP4(x, 57, x, 79, x - 13, 68, x - 13, 68, ((uint32_t)(t * 8.0f) % 3u) >= q ? VQ : v_dk()); }
        break;
    case PX_STOP:
        k = t / 1.3f; if (k > 1.0f) k = 1.0f;
        vVinyl(106, 126, 92, 0.83f * (1.0f - (1.0f - k) * (1.0f - k))); vArm(k > 0.7f ? -0.067f * (k - 0.7f) / 0.3f : 0.0f);
        break;
    case PX_HALF:
        vL(150, 86, 176, 66, 5, VQ); vL(96, 200, 172, 178, 5, VQ); vL(172, 178, 236, 110, 5, VQ);
        vReel(76, 120, 82, t * 0.14f); vReel(202, 96, 36, t * 0.28f);
        break;
    case PX_LPF: vknob(1); break;
    case PX_HPF: vknob(0); break;
    case PX_TEL: vphone(); break;
    case PX_CRUSH: vhand(); break;
    case PX_DOWN: vtv(); break;
    case PX_GATE: vshut(); break;
    case PX_ECHO: vecho(); break;
    case PX_WOBBLE: vwarp(); break;
    case PX_KLOW: veq(0); break;
    case PX_KMID: veq(1); break;
    case PX_KHIGH: veq(2); break;
    case PX_RWD:                                        /* wound back with a pencil */
        vCass(-t * 1.17f, -t * 1.5f, 40, 42, 0);
        k = 9.0f * vsn(t * 2.2f);
        vL(68, 112, 128 + k, -30, 26, VK); vL(70, 106, 130 + k, -40, 17, VQ); vL(68, 112, 74, 96, 9, VW);
        break;
    case PX_OCT: vtfork(78, 60, 104, 46, VW, 7.0f); vtfork(178, 72, 58, 30, VQ, 14.0f); break;
    case PX_FLANGE: vflange(); break;
    case PX_PAN: vpan(); break;
    case PX_FREEZE: vice(); break;
    case PX_MONO: vradio(); break;
    default: vfade(); break;
    }
}
/* the rack's: the device of effect type */
static void vrack(int32_t type)
{
    switch (type) {
    case FX_TAPE: vCass(vis.t * 0.42f, vis.t * 0.56f, 47, 35, 4); break;
    case FX_SPIT: vfx(PX_STUT); break;
    case FX_FORMANT: vphone(); break;
    case FX_WIDTH: vpan(); break;
    case FX_ROOM: case FX_REVERB: vroom(); break;
    case FX_CRUSH: vhand(); break;
    case FX_ECHO: case FX_MIDIVERB: case FX_MIDIDELAY: vecho(); break;
    case FX_SOFT: case FX_HARD: case FX_FOLD: case FX_FUZZ: vamp(); break;
    default: vflange(); break;                          /* (phasers, choruses, the flanger) */
    }
}
static void vlock(int32_t x, int32_t y, uint16_t c)     /* a padlock, canvas px */
{
    mol_disc(x, y - 6, 8, c); mol_disc(x, y - 6, 4, T_BG); cv_rect(x - 4, y - 5, 9, 8, T_BG);
    cv_rect(x - 8, y - 6, 4, 7, c); cv_rect(x + 5, y - 6, 4, 7, c);
    cv_rrect(x - 10, y, 21, 14, 4, c, T_BG);
}
static struct { int32_t fx, held; uint32_t dry; } vpx;
static void vis_punch_paint(int32_t h)
{
    int32_t foot = h - 34;
    uint32_t k;
    char l[20];
    vset(-7, h > 200 ? 0.86f : 0.62f, h > 200 ? 0 : 50, h > 200 ? -12 : -34);
    vfx((uint32_t)vpx.fx);
    cv_rect(0, foot - 2, 240, 36, T_BG);
    mol_low(l, PUNCH_NAME[vpx.fx], sizeof l);
    hz_text(8, foot + 7, TY_VL, l, vpx.dry ? T_DIM : vpx.held >= 0 ? hz_ct() : T_TEXT, 0);
    if (ui.lock) vlock(222, foot + 4, vpx.held >= 0 ? VQ : T_TEXT);
    for (k = 0; k < 27u; k++) {                         /* the keys, the effect's lit: black ones over the white */
        int blk = key_black(k), on = (int32_t)punch_fx_of_key(k) == vpx.fx;
        int32_t x = blk ? (int32_t)(key_place(k - 1u) + 1u) * 15 - 5 : (int32_t)key_place(k) * 15 + 1;
        cv_rrect(x, blk ? h - 13 : h - 6, blk ? 10 : 13, 5, 2, on ? (vpx.held >= 0 ? VQ : T_TEXT) : blk ? v_dk() : v_gy(), T_BG);
    }
}
/* a picture takes at most half of the main loop's time: the next one waits as long as the last took, 33 ms at least */
static int vis_due(void) { return ui.force || (int32_t)(fm1_ms - vis.next) >= 0; }
static void vis_draw(int32_t h, void (*fn)(int32_t h))
{
    uint32_t t = fm1_ms;
    hz_paint(H_HEAD, h, fn);
    t = fm1_ms - t;
    vis.next = fm1_ms + (t < 33u ? 33u - t : t > 80u ? 80u : t);
}
/* the FX layer (and SONG's effects, in height h): fx the one shown, held (-1: none) */
static void vis_punch(int32_t fx, int32_t held, uint32_t nomem, uint32_t h)
{
    static int32_t was = -1;
    if (fx != was || held != vpx.held) { was = fx; vis.t0 = fm1_ms; }
    vpx.fx = fx; vpx.held = held; vpx.dry = nomem && punch_needs_ring(fx) && held >= 0;
    vis.t = (float)(fm1_ms - vis.t0) * 0.001f;
    vis.b = song.playing ? (float)beat_n + (float)beat_pos / (float)MIDI_BEAT_UNITS : vis.t * (float)song.g[G_BPM] / 60.0f;
    vis_draw((int32_t)h, vis_punch_paint);
}

/* ---- ARP */
static float varp_f(void) { return vis.arp ? (float)(fm1_ms - vis.arp_ms) * 0.0035f : 9.0f; }
static uint32_t varp_i(void)                            /* which of the notes held sounds (9: none) */
{
    for (uint32_t i = 0; i < vis.n; i++) if (vis.arp && vis.notes[i] % 12u == vis.arp % 12u) return i;
    return 9u;
}
static void vnote(char *b, uint32_t n) { mol_low(b, N_NOTE[n % 12u], 4); }
static float vbend(int on) { float f = varp_f(); return on && f < 1.6f ? 8.0f * vdec(f * 0.62f) * vcs(f * 5.0f) : 0.0f; }
static void vchain(void)                                /* the notes at the left, as STRUM's strokes; the one sounding large */
{
    uint32_t i, n = vis.n > 4u ? 4u : vis.n, at = varp_i();
    float f = varp_f();
    char b[4];
    cv_rect(0, 0, 66, 210, T_BG);
    if (vis.pcs) {                                      /* the chord they make (mol.c) */
        char nm[18];
        uint32_t root;
        const aafont_t *f = TY_HR;
        mol_named(nm, vis.pcs, vis.notes[0] % 12u, &root);
        if (text_w(f, nm) > 116 || !text_has(f, nm)) f = ty_fit(TY_VL, nm, 124);
        cv_over = 1;
        cv_text_on(6, f == TY_HR ? -7 : 6, f, nm, T_TEXT, T_BG);
        cv_over = 0;
    }
    vset(0, 1, 0, 0);
    for (i = 0; i + 1u < n; i++) vL(i & 1u ? 22 : 30, 88 + (float)(n - 1u - i) * 33.0f, i & 1u ? 30 : 22, 88 + (float)(n - 2u - i) * 33.0f, 5, VW);
    for (i = 0; i < n; i++) {
        int on = i == at;
        float x = i & 1u ? 22 : 30, y = 88 + (float)(n - 1u - i) * 33.0f;
        vTg(x, y, on ? 18.0f + 3.0f * vdec(f) : 12.0f, i);
        vnote(b, vis.notes[i]);
        hz_text((int32_t)x + (on ? 23 : 17), (int32_t)y - H_HEAD, on ? TY_VL : TY_TX, b, on ? hz_ct() : T_TEXT, 0);
    }
}
static void vhelix(void)                                /* the kalimba as a helix: the notes its rungs, turning a step a note */
{
    static float ph;
    float want = (float)vis.step * 0.147f, x1, x2, y, z;
    int32_t q;
    uint32_t n = vis.n ? vis.n : 1u, at = varp_i();
    if (want < ph) ph = want;
    if (cv_top == 0u) ph += (want - ph) * 0.35f;        /* (once a frame: every band the same turn) */
    vset(9, 1, 34, 0);
    for (q = 0; q < 13; q++) {
        int on = (uint32_t)q % n == at;
        float a = (float)q * 0.083f - ph * 0.5f + (float)((int32_t)(ph * 0.5f) + 8), d = vbend(on);
        y = 30.0f + (float)q * 17.6f; x1 = 146.0f + 58.0f * vsn(a); x2 = 146.0f - 58.0f * vsn(a);
        vL(x1, y, 146, y + d, on ? 8 : 3.4f, on ? VQ : v_gy());     /* (the rung that sounds bends, as a tine) */
        vL(146, y + d, x2, y, on ? 8 : 3.4f, on ? VQ : v_gy());
    }
    for (uint32_t o = 0; o < 2u; o++) {
        float px = 0, py = 0, tw = (float)((int32_t)(ph * 0.5f) + 8) - ph * 0.5f + (o ? 0.5f : 0.0f);
        for (q = 0; q < 26; q++) {
            float a = (float)q * 0.0415f + tw;
            x1 = 146.0f + 58.0f * vsn(a); y = 30.0f + (float)q * 8.8f; z = vcs(a);
            if (q) vL(px, py, x1, y, 7.0f + 3.0f * z, o ? VQ : VW);
            px = x1; py = y;
        }
        for (q = 0; q < 13; q++) {
            int on = (uint32_t)q % n == at;
            float a = (float)q * 0.083f + tw, r = (on ? 10.0f : 6.0f) * (1.0f + 0.25f * vcs(a));
            x1 = 146.0f + 58.0f * vsn(a); y = 30.0f + (float)q * 17.6f;
            vD(x1, y, r + 2.0f, VK); vD(x1, y, r, on == (int)o ? VW : VQ);
        }
    }
    vchain();
}

/* ---- the drums: lanes KICK SNARE CLAP HATCL HATOP TOM RIM BELL */
static float vhit(uint32_t l) { return vdec((float)(fm1_ms - vis.hit_ms[l & 7u]) * 0.0036f); }
static void vsteps(int32_t y)                           /* the bar's sixteen, the one playing a target (canvas y) */
{
    const step_t *st = seq_steps(TSEL);
    uint32_t q, len = (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP), at = TSEL->seq_idx % len, first = at / 16u * 16u;
    cv_rect(0, y - 14, 240, 230 - y, T_BG);
    mol_bar(12, y, 228, y, 40, v_gy());
    for (q = 0; q < 16u && first + q < len; q++) {
        int32_t x = 12 + (int32_t)(q * 144u / 10u);
        uint32_t h = st[first + q].hit;
        if (first + q == at) { mol_disc(x, y, 11, T_BG); mol_disc(x, y, 9, VQ); mol_disc(x, y, 6, T_BG); mol_disc(x, y, 4, VQ); }
        else mol_disc(x, y, h & 3u ? 5 : 3, h & 1u ? VQ : h ? T_TEXT : v_gy());
    }
}
static void vtop(float x, float y, float r, uint32_t l, uint32_t i)                 /* a drum from above */
{
    float v = vhit(l);
    uint16_t c = v > 0.35f ? VQ : VW;
    r *= 1.0f + 0.1f * v;
    vD(x, y, r + 3, VK); vO(x, y, r, r * 0.16f, c); vD(x, y, r * 0.6f * (1.0f + 0.1f * v), v > 0.35f || !i ? VQ : VW);
}
static void vcyt(float x, float y, float r, uint32_t l)                             /* a cymbal from above, shaking */
{
    float v = vhit(l), q;
    uint16_t c = v > 0.35f ? VQ : VW;
    x += 3.0f * v * vsn((float)(fm1_ms - vis.hit_ms[l & 7u]) * 0.008f);
    vD(x, y, r + 3, VK); vD(x, y, r, c);
    for (q = 0.8f; q > 0.3f; q -= 0.2f) { vD(x, y, r * q, VK); vD(x, y, r * q - 1.8f, c); }
    vD(x, y, r * 0.17f, VK);
}
static void vabove(void)                                /* the kit from above, leaning, off the screen */
{
    vset(-9, 1, 0, -8);
    vtop(124, 152, 60, 0, 0); vtop(48, 176, 42, 1, 1); vtop(86, 86, 31, 5, 1); vtop(152, 80, 31, 6, 0); vtop(214, 150, 43, 2, 1);
    vcyt(20, 96, 40, 3); vcyt(218, 62, 46, 4);
}

/* ---- the others */
static void vmetro(void)
{
    float b = song.playing ? (float)beat_n + (float)beat_pos / (float)MIDI_BEAT_UNITS : vis.b, a = 0.094f * vsn(b * 0.5f + 0.25f), c = vcs(a + 4.0f), s = vsn(a + 4.0f);
    uint32_t q, m = sig_beats(), k = song.playing ? sig_beat() : (uint32_t)(b * (float)SIG[sig_i()].d * 0.25f) % m;
    float dy = m > 4u ? 176.0f / (float)(m - 1u) : 44.0f, r = m > 7u ? 7.0f : m > 5u ? 12.0f : 15.0f;
    char v[8];
    vset(0, 1, 0, 0);
    vP4(106, 42, 148, 42, 186, 240, 68, 240, VW); vP4(112, 50, 142, 50, 176, 240, 78, 240, VK);
    for (q = 0; q < 7u; q++) vL(119, 66 + (float)q * 17.0f, 135, 66 + (float)q * 17.0f, 3, v_gy());
    vL(127, 206, 127 + 166 * s, 206 - 166 * c, 14, VK); vL(127, 206, 127 + 166 * s, 206 - 166 * c, 7, VQ);
    vP4(127 + 122 * s - 15 * c, 206 - 122 * c - 15 * s, 127 + 122 * s + 15 * c, 206 - 122 * c + 15 * s, 127 + 98 * s + 10 * c, 206 - 98 * c + 10 * s, 127 + 98 * s - 10 * c, 206 - 98 * c - 10 * s, VK);
    vP4(127 + 120 * s - 13 * c, 206 - 120 * c - 13 * s, 127 + 120 * s + 13 * c, 206 - 120 * c + 13 * s, 127 + 99 * s + 8 * c, 206 - 99 * c + 8 * s, 127 + 99 * s - 8 * c, 206 - 99 * c - 8 * s, VQ);
    vP4(64, 200, 190, 200, 190, 240, 64, 240, VW); vD(127, 206, 8, VK);
    for (q = 0; q < m; q++) vTg(24, (m > 4u ? 50.0f : 62.0f) + (float)q * dy, q == k ? r : r * 0.6f, q == k ? 0 : 1);   /* the bar's beats */
    hz_text(236, 164, TY_TX, N_SIG[sig_i()], hz_ct(), 1);
    fmt_int(v, song.g[G_BPM]);
    hz_text(236, 194, TY_TX, v, T_TEXT, 1);
}
static void vmixer(void)                                /* each track a speaker, out as far as it sounds */
{
    uint32_t q, g = trk_group();
    static uint8_t lv[NPART];
    vset(0, 1, 0, 0);
    for (q = 0; q < NPART; q++) {
        track_t *t = &trk[g + q];
        float x = 64.0f + (float)(q & 1u) * 112.0f, y = 70.0f + (float)(q >> 1) * 101.0f;
        char tag[6], nm[16], w[20], l[20];
        uint32_t src, k;
        if (cv_top == 0u) {                             /* (once a frame, not a band) */
            int32_t m = g + q < trk_n() && !t->p[P_MUTE] && g < NPART ? meter_px(t->peak) : 0;
            t->peak = 0;
            lv[q] = (uint8_t)(m > lv[q] ? m : lv[q] > 1u ? lv[q] - 2u : 0u);
        }
        vSpk(x, y, 37, (float)lv[q] / (float)TS_MH, t->p[P_MUTE] || g + q >= trk_n() ? v_dk() : q & 1u ? VW : VQ);
        if (g + q >= trk_n()) continue;
        cur_entry_of(t, &src, &k);
        entry_label(src, k, tag, nm);
        menu_words(w, nm[0] ? nm : tag, sizeof w);
        mol_low(l, w, sizeof l);
        for (k = 0; l[k]; k++) if (l[k] == ' ' && k > 2u) l[k] = 0;
        hz_text((int32_t)x, (int32_t)y + 20, TY_TX, l, g + q == song.sel ? hz_ct() : T_TEXT, 2);
    }
}
static void vrecord(void)                               /* the sound loaded, a record */
{
    uint32_t src, k, i, n;
    char tag[6], nm[16], w[20], b[20], l[2][20];
    vset(0, 1, 0, 0);
    vVinyl(150, 158, 112, vis.t * 0.55f);
    vL(226, 52, 204, 96, 15, VK); vL(204, 96, 178, 113, 15, VK); vL(226, 52, 204, 96, 8, VW); vL(204, 96, 178, 113 + vsn(vis.t * 1.4f), 8, VW);
    vD(226, 52, 13, VW);
    cur_entry(&src, &k);
    entry_label(src, k, tag, nm);
    menu_words(w, nm[0] ? nm : tag, sizeof w);
    mol_low(b, w, sizeof b);
    l[0][0] = l[1][0] = 0;
    for (i = 0; b[i] && b[i] != ' '; i++) {}
    str_cpy(l[1], b[i] ? b + i + 1u : "", sizeof l[1]);
    b[i] = 0;
    str_cpy(l[0], b, sizeof l[0]);
    for (n = 0; n < 2u; n++) {
        const aafont_t *f = text_w(TY_VL, l[n]) <= 150 ? TY_VL : TY_TX;
        if (!l[n][0]) continue;
        cv_rrect(4, 6 + (int32_t)n * 34, text_w(f, l[n]) + 10, 34, 6, T_BG, T_BG);
        hz_text(8, 23 + (int32_t)n * 34, f, l[n], T_TEXT, 0);
    }
}
static void vpend(void)                                 /* the LFO: a pendulum drawing its wave */
{
    float r = 0.35f + (float)TSEL->p[P_LRATE] * 0.012f, px = 0, py = 0, x = 120, y = 154;
    int32_t q;
    vset(0, 1, 0, 0);
    for (q = 26; q >= 0; q--) {
        float a = 0.1f * vsn((vis.t + 8.0f) * r - (float)q * 0.075f);
        x = 120.0f + 150.0f * vsn(a + 4.0f); y = q ? 164.0f + (float)q * 3.2f : 30.0f + 124.0f * vcs(a + 4.0f);
        if (q < 26) vL(px, py, x, y, 7, VQ);
        px = x; py = y;
    }
    vL(120, 30, x, y, 6, VW); vTg(x, y, 27, 0);
}
static void vcloud(void)                                /* GRAIN: the piece of the source it reads, and its grains */
{
    const track_t *t = TSEL;
    gb_part_t *p = resource[RES_ENGINE0 + song.sel % NPART].size == sizeof(gb_part_t) ? gb_part_of(t) : 0;
    float pos = 14.0f + (float)t->p[P_E1] * (212.0f / 127.0f), w = 14.0f + (float)t->p[P_E5] * 0.4f;
    uint32_t q, i;
    vset(0, 1, 0, 0);
    for (q = 0; q < 18u; q++) {
        float x = 17.0f + (float)q * 12.4f;
        int32_t m = 0;
        for (i = 0; p && i < 24u; i++) { int32_t v = GB_DEC[p->src[(q * (GB_LEN / 18u) + i * 37u) % GB_LEN]]; v = v < 0 ? -v : v; if (v > m) m = v; }
        vL(x, 194.0f - 3.0f - (float)m * 0.001f, x, 194.0f + 3.0f + (float)m * 0.001f, 7, x > pos - w && x < pos + w ? VW : v_gy());
    }
    for (i = 0; i < 2u; i++) { float u = i ? pos + w : pos - w; vL(u, 154, u, 234, 4, VQ); }
    vL(pos - w, 154, pos + w, 154, 4, VQ); vL(pos - w, 234, pos + w, 234, 4, VQ);
    for (q = 0; q < GB_NG; q++) {                       /* its grains: where in their life, their pitch how large */
        float h, u, r;
        if (p && p->g[q].owner) h = (float)(p->g[q].wph >> 16) * (1.0f / 65536.0f), r = 5.0f + (float)(p->g[q].step >> 12) * 0.35f;
        else if (!p || q < 10u) h = vfr(vis.t * 0.3f + (float)q * 0.1f), r = 3.0f + (float)(q % 4u);
        else continue;
        u = pos + ((float)(gb_hash(q * 77u + 5u) & 1023u) * (1.0f / 512.0f) - 1.0f) * 100.0f * h;
        if (u < 10.0f || u > 230.0f) continue;
        r = r * vsn(h * 0.5f); if (r > 17.0f) r = 17.0f;
        vD(u, 148.0f - 104.0f * h, r + 2, VK); vD(u, 148.0f - 104.0f * h, r, q % 3u ? VQ : VW);
    }
}

/* ---- when */
enum { VI_NONE, VI_ARP, VI_DRUM, VI_TEMPO, VI_MIX, VI_FX, VI_SOUND, VI_LFO, VI_GRAIN };
static int32_t vis_fx_type(void) { return fx_rack_row[0] < FX_SLOTS ? TSEL->p[P_FXTYPE + fx_rack_row[0] * FX_PARAMS] : song.g[G_MFXTYPE]; }
static void vis_paint(int32_t h)
{
    (void)h;
    switch (vis.kind) {
    case VI_ARP: vhelix(); break;
    case VI_DRUM: vabove(); vsteps(196); break;
    case VI_TEMPO: vmetro(); break;
    case VI_MIX: vmixer(); break;
    case VI_FX: {
        char b[16], l[16];
        int32_t ty = vis_fx_type(), mix = fx_rack_row[0] < FX_SLOTS ? TSEL->p[P_FXMIX + fx_rack_row[0] * FX_PARAMS] : song.g[G_MFXMIX];
        vset(-7, 0.94f, 0, -8);
        vrack(ty);
        cv_rect(0, 176, 240, 34, T_BG);
        list_words(b, N_FX[(uint32_t)ty % NELEM(N_FX)], sizeof b);
        mol_low(l, b, sizeof l);
        hz_text(8, 192, TY_VL, l, hz_ct(), 0);
        fmt_int(b, mix * 100 / 127);
        str_cpy(b + str_len(b), "%", 2);
        hz_text(232, 192, TY_VL, b, T_TEXT, 1);
        break;
    }
    case VI_SOUND: vrecord(); break;
    case VI_LFO: vpend(); break;
    default: vcloud(); break;
    }
}
static uint32_t vis_page(void)                          /* the page's picture, 0 none */
{
    const page_t *pg = cur_page();
    if (ui.home) return VI_NONE;
    if (pg->fam == FAM_ARP) return TSEL->p[P_AMODE] && !drum_track(TSEL) ? VI_ARP : VI_NONE;
    if (grid_on()) return song.playing && !(song.rec & (1u << song.sel)) ? VI_DRUM : VI_NONE;
    if (pg->scope == SC_GLOBAL && pg->id[0] == G_BPM) return VI_TEMPO;
    if (pg->graph == GR_TRK) return VI_MIX;
    if (pg->graph == GR_FXRACK && pg->scope == SC_TRACK) return vis_fx_type() != FX_OFF ? VI_FX : VI_NONE;
    if (pg->graph == GR_BROWSE) return !browse_pending() && !song_picker.active ? VI_SOUND : VI_NONE;
    if (pg->graph == GR_LFO) return VI_LFO;
    if (pg->scope == SC_ENGINE && TSEL->eng_req == 8u) return VI_GRAIN;
    return VI_NONE;
}
static void vis_state(void)                             /* what sounds, for the arp's and the drums' */
{
    track_t *t = TSEL;
    uint32_t i, j, a = t->arp_note, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), at = t->seq_idx % len;
    if (a && (a != vis.arp || t->arp_idx != vis.seq)) { vis.arp_ms = fm1_ms; vis.step++; }
    if (a || fm1_ms - vis.arp_ms > 400u) vis.arp = (uint8_t)a;
    vis.seq = (uint8_t)t->arp_idx;
    if (t->nheld) {                                     /* the notes held, low to high, one an octave's name */
        uint8_t v[16];
        uint32_t n = t->nheld > 16u ? 16u : t->nheld, m = 0;
        memcpy(v, (const void *)t->held, sizeof v);
        for (i = 1; i < n; i++) for (j = i; j && v[j] < v[j - 1u]; j--) { uint8_t q = v[j]; v[j] = v[j - 1u]; v[j - 1u] = q; }
        for (i = 0; i < n && m < 5u; i++) {
            for (j = 0; j < m && vis.notes[j] % 12u != v[i] % 12u; j++) {}
            if (j == m) vis.notes[m++] = v[i];
        }
        vis.n = (uint8_t)m;
        for (i = 0, vis.pcs = 0; i < n; i++) vis.pcs |= (uint16_t)(1u << (v[i] % 12u));
    } else if (!vis.n) {
        static const uint8_t D[4] = {60, 64, 67, 71};
        memcpy(vis.notes, D, 4); vis.n = 4;
    }
    {   /* the drums: the step that begins, the keys and pads played */
        static uint32_t was = ~0u, keys;
        uint32_t now = song.playing ? at + (t->pattern << 8) + (song.sel << 16) : ~0u, h = 0;
        if (now != was && now != ~0u) h = seq_steps(t)[at].hit;
        was = now;
        if (!grid_on()) for (i = 0; i < 27u; i++) if (((fm1_in.notes & ~keys) >> i) & 1u) h |= 1u << (drum_lane(kb_note[i]) & 7u);
        keys = fm1_in.notes;
        for (i = 0; i < 8u; i++) if ((h >> i) & 1u) vis.hit_ms[i] = fm1_ms;
    }
}
/* each frame, before the page is drawn: 1 = the picture was, in its place */
static int vis_view(void)
{
    uint32_t k = vis_page(), idle, wait, down = fm1_in.notes;
    int go = 0;
    if (!vis.hit_ms[0]) for (idle = 0; idle < 8u; idle++) vis.hit_ms[idle] = fm1_ms - 9000u;
    if (vis.page != ui.page || vis.sel != song.sel || ui.home) { vis.page = ui.page; vis.sel = song.sel; vis.touch = fm1_ms; }
    if ((int32_t)(uis_t - vis.touch) > 0) vis.touch = uis_t;
    if (pop.on || (k == VI_DRUM && down)) vis.touch = fm1_ms;
    if (k) vis_state();
    idle = fm1_ms - vis.touch;
    wait = k == VI_SOUND ? 5000u : k == VI_FX || k == VI_MIX ? 4000u : 3000u;
    if (k == VI_ARP) go = vis.arp && idle > 500u;       /* played: soon after the hand leaves the knobs */
    else if (k == VI_GRAIN) go = down && idle > 500u;
    go = k && !pop.on && (go || idle > wait || (vis.on && vis.kind == k && idle > 500u));
    if (go != (int)vis.on || (go && vis.kind != k)) {
        vis.on = (uint8_t)go; vis.kind = (uint8_t)k; vis.t0 = fm1_ms;
        ui.force = 1;
        if (!go) brv.top = brv.list = 0;
    }
    if (!go) return 0;
    draw_head();
    if (!vis_due()) return 1;
    vis.t = (float)(fm1_ms - vis.t0) * 0.001f;
    vis.b = song.playing ? (float)beat_n + (float)beat_pos / (float)MIDI_BEAT_UNITS : vis.t * (float)song.g[G_BPM] * (1.0f / 60.0f);
    vis_draw(240 - H_HEAD, vis_paint);
    return 1;
}
