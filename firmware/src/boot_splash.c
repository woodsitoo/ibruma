/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* BRÜMA's power-on splash (included by main.c after lcd.c; tests/boot_splash_test.c includes it with a host LCD).
 * As a classic music player starts: a black screen, the logo in white. The Bruma logo rises out of a mist
 * (a soft, rippling edge climbing from below), the wordmark fades in under it, then a thin progress bar
 * follows the start-up (boot_progress). Fixed black and white, as the crash screen, so it reads the same
 * whatever palette is saved. Masks: build/gen/boot_logo.h (tools/gen_boot_logo.py), 4-bit alpha.
 * About 1.1 s: SPLASH_FRAMES frames of SPLASH_MS ms; each frame draws only the logo and wordmark boxes. */
#include "boot_logo.h"

#define SPLASH_LOGO_X ((240u - BOOT_LOGO_W) / 2u)
#define SPLASH_LOGO_Y 34u
#define SPLASH_WORD_X ((240u - BOOT_WORD_W) / 2u)
#define SPLASH_WORD_Y 166u
#define SPLASH_RISE 22u                       /* frames of the logo rising out of the mist */
#define SPLASH_WFADE 10u                      /* frames of the wordmark's fade, starting SPLASH_WSTART */
#define SPLASH_WSTART (SPLASH_RISE - 4u)
#define SPLASH_FRAMES (SPLASH_WSTART + SPLASH_WFADE + 1u)
#define SPLASH_MS 33u
#define SPLASH_SOFT 28                        /* the mist's depth, rows */
#define SPLASH_BAR_W 120u
#define SPLASH_BAR_Y 214u

static const int8_t SPLASH_WAVE[16] = {0, 3, 5, 6, 6, 5, 3, 1, 0, -2, -4, -5, -5, -4, -3, -1};

static uint32_t splash_mask(const uint8_t *m, uint32_t w, uint32_t x, uint32_t y)
{
    uint8_t b = m[y * ((w + 1u) / 2u) + x / 2u];
    return x & 1u ? b & 15u : b >> 4;
}

static uint16_t splash_gray(uint32_t g)        /* 0..255 -> RGB565 gray */
{
    return (uint16_t)(((g >> 3) << 11) | ((g >> 2) << 5) | (g >> 3));
}

/* the logo's pixel (lx, ly) in frame f: 0..255 */
static uint32_t splash_logo(uint32_t lx, uint32_t ly, uint32_t f)
{
    uint32_t a = splash_mask(boot_logo, BOOT_LOGO_W, lx, ly);
    int32_t t, edge, v;
    if (!a) return 0;
    if (f >= SPLASH_RISE) return a * 17u;
    t = (int32_t)(f * 256u / (SPLASH_RISE - 1u));                     /* 0..256 */
    edge = (int32_t)BOOT_LOGO_H + SPLASH_SOFT - t * ((int32_t)BOOT_LOGO_H + 2 * SPLASH_SOFT) / 256;
    {                                                                 /* the mist's ripple, smooth */
        uint32_t ph = lx * 256u / 7u + f * 256u, i = (ph >> 8) & 15u, fr = ph & 255u;
        edge -= (SPLASH_WAVE[i] * (int32_t)(256u - fr) + SPLASH_WAVE[(i + 1u) & 15u] * (int32_t)fr) / 256;
    }
    v = ((int32_t)ly - edge) * 256 / SPLASH_SOFT;                     /* below the edge: shown */
    if (v <= 0) return 0;
    if (v > 256) v = 256;
    return a * 17u * (uint32_t)v / 256u;
}

static uint32_t splash_word(uint32_t wx, uint32_t wy, uint32_t f)
{
    uint32_t a = splash_mask(boot_word, BOOT_WORD_W, wx, wy);
    if (!a || f < SPLASH_WSTART) return 0;
    if (f >= SPLASH_WSTART + SPLASH_WFADE) return a * 17u;
    return a * 17u * (f - SPLASH_WSTART) / SPLASH_WFADE;
}

#define SPLASH_ROW_W (BOOT_LOGO_W > BOOT_WORD_W ? BOOT_LOGO_W : BOOT_WORD_W)

/* a box of the frame, row by row: two row buffers (on the stack: start-up only, no RAM kept), one filling while
 * the other goes out */
static void splash_box(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t f, int logo)
{
    uint16_t splash_row[2][SPLASH_ROW_W];
    uint32_t r, c, b = 0;
    lcd_window(x, y, x + w - 1u, y + h - 1u);
    for (r = 0; r < h; r++, b ^= 1u) {
        for (c = 0; c < w; c++) {
            uint16_t px = splash_gray(logo ? splash_logo(c, r, f) : splash_word(c, r, f));
            splash_row[b][c] = (uint16_t)((px >> 8) | (px << 8));   /* the panel takes big-endian */
        }
        lcd_data(splash_row[b], w * 2u);       /* (waits for the other buffer's transfer first) */
    }
    lcd_sync();                                /* (before the buffers leave the stack) */
}

static void boot_splash_frame(uint32_t f)
{
    splash_box(SPLASH_LOGO_X, SPLASH_LOGO_Y, BOOT_LOGO_W, BOOT_LOGO_H, f, 1);
    if (f >= SPLASH_WSTART)
        splash_box(SPLASH_WORD_X, SPLASH_WORD_Y, BOOT_WORD_W, BOOT_WORD_H, f, 0);
}

/* the start-up's progress under the wordmark: pct 0..100 (a thin bar, light track, white fill) */
static void boot_progress(uint32_t pct)
{
    uint32_t x = (240u - SPLASH_BAR_W) / 2u, fill = SPLASH_BAR_W * (pct > 100u ? 100u : pct) / 100u;
    if (fill) lcd_fill(x, SPLASH_BAR_Y, fill, 3, 0xFFFFu);
    if (fill < SPLASH_BAR_W) lcd_fill(x + fill, SPLASH_BAR_Y, SPLASH_BAR_W - fill, 3, splash_gray(64));
    lcd_sync();
}

static void boot_splash(void)
{
    uint32_t f;
    lcd_fill(0, 0, 240, 240, 0);
    for (f = 0; f < SPLASH_FRAMES; f++) {
        boot_splash_frame(f);
        fm1_delay_ms(SPLASH_MS);
    }
    boot_progress(0);
}
