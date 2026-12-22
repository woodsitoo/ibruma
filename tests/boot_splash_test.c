/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* The power-on splash (firmware/src/boot_splash.c) on a host LCD: every pixel written lands in a 240 x 240
 * frame buffer; checks the boxes stay on the screen, the first frame is black, the last shows the whole logo
 * lit, the progress bar fills; with an argument, writes each frame as DIR/splash_NN.ppm.
 * Run: cc -Ibuild/gen -Ifirmware/src tests/boot_splash_test.c && ./a.out [DIR] */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint16_t fb[240 * 240];
static uint32_t wx0, wy0, wx1, wy1, wpos, bad_px, delays;
static void lcd_window(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
    wx0 = x0; wy0 = y0; wx1 = x1; wy1 = y1; wpos = 0;
    if (x1 >= 240u || y1 >= 240u || x0 > x1 || y0 > y1) bad_px++;
}
static void lcd_data(const void *p, uint32_t n)
{
    const uint16_t *s = p;
    uint32_t w = wx1 - wx0 + 1u, i;
    for (i = 0; i < n / 2u; i++, wpos++) {
        uint32_t x = wx0 + wpos % w, y = wy0 + wpos / w;
        if (y > wy1) { bad_px++; continue; }
        fb[y * 240u + x] = (uint16_t)((s[i] >> 8) | (s[i] << 8));
    }
}
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    for (uint32_t j = y; j < y + h && j < 240u; j++)
        for (uint32_t i = x; i < x + w && i < 240u; i++) fb[j * 240u + i] = c;
}
static const char *dir;
static uint32_t frame_no;
static void dump(void)
{
    char name[512];
    FILE *f;
    if (!dir) return;
    snprintf(name, sizeof name, "%s/splash_%02u.ppm", dir, frame_no);
    if (!(f = fopen(name, "wb"))) return;
    fprintf(f, "P6 240 240 255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint16_t c = fb[i];
        uint8_t rgb[3] = {(uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static void fm1_delay_ms(uint32_t ms) { (void)ms; delays++; dump(); frame_no++; }

#include "boot_splash.c"

static uint32_t lit(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    uint32_t n = 0;
    for (uint32_t j = y; j < y + h; j++)
        for (uint32_t i = x; i < x + w; i++) n += fb[j * 240u + i] != 0;
    return n;
}
static int check(const char *what, int ok) { printf("splash: %-60s %s\n", what, ok ? "ok" : "FAIL"); return !ok; }

int main(int argc, char **argv)
{
    int bad = 0;
    uint32_t full = 0, first;
    dir = argc > 1 ? argv[1] : 0;
    for (uint32_t i = 0; i < BOOT_LOGO_W * BOOT_LOGO_H; i++)
        full += splash_mask(i % BOOT_LOGO_W, i / BOOT_LOGO_W) != 0;
    lcd_fill(0, 0, 240, 240, 0);
    boot_splash_frame(0);
    first = lit(0, 0, 240, 240);
    bad += check("frame 0: at most a sliver of the logo", first < full / 8u);
    memset(fb, 0xFF, sizeof fb);
    frame_no = 0;
    boot_splash();
    bad += check("every box inside the screen", !bad_px);
    bad += check("about a second of frames", delays == SPLASH_FRAMES && SPLASH_FRAMES * SPLASH_MS >= 900u &&
                 SPLASH_FRAMES * SPLASH_MS <= 1500u);
    bad += check("the last frame: the whole logo lit", lit(SPLASH_LOGO_X, SPLASH_LOGO_Y, BOOT_LOGO_W, BOOT_LOGO_H) == full);
    {
        uint32_t lime = 0;
        for (uint32_t i = 0; i < 240u * 240u; i++) lime += i % 240u > 190u && i / 240u < 115u && fb[i] == SPLASH_LIME;
        bad += check("  its asterisk lime", lime > 60u);
    }
    (void)0;
    bad += check("  by bruma and its logo under it", lit(SPLASH_BY_X, SPLASH_BY_Y, BOOT_BY_W, BOOT_BY_H) > 500u);
    bad += check("  black everywhere else (above the logo)", !lit(0, 0, 240, SPLASH_LOGO_Y));
    bad += check("  the progress bar's track, empty", fb[SPLASH_BAR_Y * 240u + 60u] == SPLASH_TRACK);
    boot_progress(50);
    bad += check("progress 50%: half the bar lime", fb[SPLASH_BAR_Y * 240u + 61u] == SPLASH_LIME &&
                 fb[SPLASH_BAR_Y * 240u + 179u] == SPLASH_TRACK);
    boot_progress(100);
    if (dir) { frame_no = 99; dump(); }
    bad += check("progress 100%: all lime", fb[SPLASH_BAR_Y * 240u + 179u] == SPLASH_LIME);
    printf("%s\n", bad ? "BOOT SPLASH TEST FAILED" : "boot splash test passed");
    return bad != 0;
}
