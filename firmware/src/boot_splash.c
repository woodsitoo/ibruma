/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* hertzzz's power-on splash (included by main.c after lcd.c; tests/boot_splash_test.c includes it with a host LCD):
 * a black screen, the logo in white, its asterisk lime. "hertz" is wiped in from the left, the two last z's drop down their stair one after
 * the other, the asterisk lands and then blinks lime and white while "by bruma" and the Bruma logo
 * fade in under it and a bar follows the start-up
 * (boot_progress). Fixed colours, whatever palette is saved. The mask: build/gen/boot_logo.h (tools/gen_boot_logo.py).
 * About a second: SPLASH_FRAMES frames of SPLASH_MS ms. */
#include "boot_logo.h"
#include "boot_by.h"

#define SPLASH_LOGO_X ((240u - BOOT_LOGO_W) / 2u)
#define SPLASH_LOGO_Y 62u
#define SPLASH_WIPE 11u                       /* frames of "hertz" */
#define SPLASH_Z2 13u                         /* the frame each piece starts to drop */
#define SPLASH_Z3 17u
#define SPLASH_STAR 21u
#define SPLASH_FRAMES 26u
#define SPLASH_MS 40u
#define SPLASH_BAR_W 212u
#define SPLASH_BAR_X 14u
#define SPLASH_BAR_Y 210u
#define SPLASH_BY_X ((240u - BOOT_BY_W) / 2u)
#define SPLASH_BY_Y 154u
#define SPLASH_INK 0xFFFFu
#define SPLASH_LIME 0xC780u
#define SPLASH_TRACK 0x2945u

static uint32_t splash_mask(uint32_t x, uint32_t y)
{
    uint32_t i = y * BOOT_LOGO_W + x;
    return (boot_logo[i >> 1] >> ((i & 1u) ? 0 : 4)) & 15u;
}
/* the logo's piece at (x, y): 0 hertz, 1 and 2 the stair's z's, 3 the asterisk */
static uint32_t splash_piece(uint32_t x, uint32_t y)
{
    uint32_t u = x * 1000u / BOOT_LOGO_W, v = y * 1000u / BOOT_LOGO_H;
    if (u >= 853u && v < 510u) return 3;
    if (u >= 748u || (u >= 744u && v > 895u)) return 2;
    if (u >= 626u || (u >= 611u && v > 766u)) return 1;
    return 0;
}
/* the alpha (0..15) of the logo's pixel in frame f */
static uint32_t splash_px(uint32_t x, uint32_t y, uint32_t f, uint32_t *star)
{
    static const uint8_t DROP[4] = {14, 6, 2, 0};     /* (a piece lands in four frames) */
    static const uint8_t START[4] = {0, SPLASH_Z2, SPLASH_Z3, SPLASH_STAR};
    uint32_t p, k;
    for (k = 1; k < 4u; k++) {                        /* a dropping piece: read from where it lands */
        uint32_t d;
        if (f < START[k]) continue;
        d = f - START[k] < 4u ? DROP[f - START[k]] : 0u;
        if (y + d < BOOT_LOGO_H && splash_piece(x, y + d) == k) {
            uint32_t a = splash_mask(x, y + d);
            if (a) { *star = k == 3u; return a; }
        }
    }
    p = splash_piece(x, y);
    *star = 0;
    return !p && x * SPLASH_WIPE < (f + 1u) * BOOT_LOGO_W * 63u / 100u ? splash_mask(x, y) : 0u;
}
static uint16_t splash_mix(uint16_t c, uint32_t a)    /* c on black, a of 15 */
{
    uint32_t r = (c >> 11) * a / 15u, g = ((c >> 5) & 63u) * a / 15u, b = (c & 31u) * a / 15u;
    return (uint16_t)(r << 11 | g << 5 | b);
}
/* the box x0 .. x0 + w of the logo, row by row through two buffers (on the stack: start-up only) */
static void splash_box(uint32_t x0, uint32_t y0, uint32_t w, uint32_t h, uint32_t f, uint16_t tint)
{
    uint16_t row[2][BOOT_LOGO_W];
    uint32_t r, c, b = 0;
    lcd_window(SPLASH_LOGO_X + x0, SPLASH_LOGO_Y + y0, SPLASH_LOGO_X + x0 + w - 1u, SPLASH_LOGO_Y + y0 + h - 1u);
    for (r = 0; r < h; r++, b ^= 1u) {
        for (c = 0; c < w; c++) {
            uint32_t star, a = splash_px(x0 + c, y0 + r, f, &star);
            uint16_t px = splash_mix(star ? tint : SPLASH_INK, a);
            row[b][c] = (uint16_t)((px >> 8) | (px << 8));   /* the panel takes big-endian */
        }
        lcd_data(row[b], w * 2u);                     /* (waits for the other buffer's transfer first) */
    }
    lcd_sync();                                       /* (before the buffers leave the stack) */
}
static void boot_splash_frame(uint32_t f) { splash_box(0, 0, BOOT_LOGO_W, BOOT_LOGO_H, f, SPLASH_LIME); }

/* its signature under it, "by bruma" and the Bruma logo, lit to lv of 15 */
static void splash_by(uint32_t lv)
{
    uint16_t row[2][BOOT_BY_W];
    uint32_t r, c;
    lcd_window(SPLASH_BY_X, SPLASH_BY_Y, SPLASH_BY_X + BOOT_BY_W - 1u, SPLASH_BY_Y + BOOT_BY_H - 1u);
    for (r = 0; r < BOOT_BY_H; r++) {
        for (c = 0; c < BOOT_BY_W; c++) {
            uint32_t i = r * BOOT_BY_W + c;
            uint16_t px = splash_mix(SPLASH_INK, ((boot_by[i >> 1] >> ((i & 1u) ? 0 : 4)) & 15u) * lv / 15u);
            row[r & 1u][c] = (uint16_t)((px >> 8) | (px << 8));
        }
        lcd_data(row[r & 1u], BOOT_BY_W * 2u);
    }
    lcd_sync();
}

/* the start-up's progress under the logo: pct 0..100; the asterisk blinks */
static void boot_progress(uint32_t pct)
{
    uint32_t fill = SPLASH_BAR_W * (pct > 100u ? 100u : pct) / 100u, x = BOOT_LOGO_W * 850u / 1000u;
    if (fill) lcd_fill(SPLASH_BAR_X, SPLASH_BAR_Y, fill, 4, SPLASH_LIME);
    if (fill < SPLASH_BAR_W) lcd_fill(SPLASH_BAR_X + fill, SPLASH_BAR_Y, SPLASH_BAR_W - fill, 4, SPLASH_TRACK);
    splash_box(x, 0, BOOT_LOGO_W - x, BOOT_LOGO_H / 2u, SPLASH_FRAMES, pct < 100u && (pct / 13u) & 1u ? SPLASH_INK : SPLASH_LIME);
    lcd_sync();
}
static void boot_splash(void)
{
    uint32_t f;
    lcd_fill(0, 0, 240, 240, 0);
    for (f = 0; f < SPLASH_FRAMES; f++) {
        boot_splash_frame(f);
        if (f >= SPLASH_Z3) splash_by((f - SPLASH_Z3 + 1u) * 15u / (SPLASH_FRAMES - SPLASH_Z3));
        fm1_delay_ms(SPLASH_MS);
    }
    boot_progress(0);
}
