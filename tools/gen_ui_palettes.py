#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kerem Kilic (Ellic Studio)
# Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The UI palettes (run by tools/build.py generate()).

  gen_ui_palettes.py OUT.h [--report]

Melodee's palettes: NIGHT (the default: warm ink), DAY (light) and CONTRAST (black and white). A palette is BG
(background), SURF (surface: cards, dialogs, menu rows), TEXT, ACCENT (the one active thing: hot knob, cursor,
playhead) and four track colours: the selected track's is THEME (values, curves, gauges, selection), so the screen
takes the colour of the track ALGORITHM picks (src/gfx.c palette_track). The firmware derives the rest with fixed
blends (src/gfx.c, the same integer maths as mix() here):
  MID  = mix(BG, TEXT, 70 %)    labels, units, secondary text
  DIM  = mix(BG, TEXT, 42 %)    inactive, empty steps, disabled
  LINE = mix(BG, TEXT, 18 %)    1 px dividers, the faint gauge track (NIGHT: 10 %, the design's #2E2939; LINE_PCT)
  SEL  = mix(BG, THEME, 80 %)   selection fill and gauge fill
  TINT = mix(BG, THEME, 12 %)   a faint area (the selected drum lane)
  RAISE = mix(SURF, TEXT, 12 %) a raised area on a surface: stubs, guides, slots, chips, button wells
  KEY  = mix(BG, TEXT, 78 %)    a keycap's fill
  INK  = BG: text on a selection or THEME fill
Outside the palette: REC, a fixed red; the QR code's fixed black and white; the crash screen's fixed red.
GRAY (pure grayscale, R = G = B in every colour and tint) is compiled into the host tests only (UI_TEST_PALETTE):
every screen drawn in it must stay gray, which proves the drawing takes every colour from the tokens.
Saved settings name palettes by a tagged id (PAL_TAG + index); any other id reads as the default.
--report prints the WCAG contrast of every pairing, with each track colour as THEME. The tool fails on any miss.
"""
import argparse
import sys
from pathlib import Path

# hertzzz: the colourways. name, bg, ink, the four discs (one a track, a knob, a note; as drawn). What text needs is
# derived: a disc's colour pushed toward the ink until it reads (fit), a gray disc's text the ink itself
COLOURWAYS = [                                        # (the first two: lime, black and white alone)
    ("HERTZZZ",    "000000", "FFFFFF", ("C4F000", "FFFFFF", "C4F000", "FFFFFF")),
    ("INVERTIDA",  "C4F000", "000000", ("FFFFFF", "000000", "FFFFFF", "000000")),
    ("LIMA",       "FFFFFF", "3B3842", ("9DBB12", "22A9E6", "EC1C8E", "F7E11E")),
    ("MAGENTA",    "FFFFFF", "2A2230", ("E5127D", "22A9E6", "F7D31E", "9A7FB8")),
    ("CIAN",       "F1F9FD", "10303F", ("00A6E0", "FF6A3D", "F2C230", "7F9FB0")),
    ("NARANJA",    "F0F0F1", "232226", ("FF5A00", "2F9BD6", "FFC21F", "8C8078")),
    ("VOLANTE",    "FFFFFF", "1D1B20", ("8220A6", "1FB4F0", "E5177F", "F4C21E")),
    ("MIRADA",     "E6EEFF", "0E1D5C", ("2E57FF", "D0402F", "5FC9E8", "F2B632")),
    ("IMPRENTA",   "FFFFFF", "111111", ("F0148C", "22B2EC", "FFE800", "5CC46A")),
    ("CROMO",      "D3D4DA", "17171C", ("C0261C", "F4F4F7", "8D8E99", "5B5C66")),
    ("PASTO",      "A9C814", "10150A", ("FFFFFF", "FFD23A", "5C7300", "E8F3A0")),
    ("CHICLE",     "FFB0D2", "3A0620", ("D1003F", "FFFFFF", "F0509A", "FFE36B")),
    ("TAXI",       "FFDF00", "17161A", ("0A3CFF", "FFFFFF", "E0301E", "00A37A")),
    ("SIRENA",     "0A48D8", "FFFFFF", ("FFE800", "FFFFFF", "7FE0FF", "FF9ACB")),
    ("NOCHE LIMA", "100F15", "EDEBF3", ("C4F000", "22A9E6", "EC1C8E", "FFD21E")),
    ("NOCHE AZUL", "070C2A", "DCE7FF", ("5B93FF", "FF5A48", "9FE0FF", "FFC24A")),
    ("BRASA",      "1D0609", "FFE3D6", ("FF4326", "FFB52E", "FF8FA3", "FFE3D6")),
]
DEFAULT = "HERTZZZ"


def _hex(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def _mix8(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def _wcag(a, b):
    def lu(c):
        v = [x / 255 / 12.92 if x / 255 <= 0.04045 else ((x / 255 + 0.055) / 1.055) ** 2.4 for x in c]
        return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2]
    x, y = lu(a), lu(b)
    return (max(x, y) + 0.05) / (min(x, y) + 0.05)


def _fit(c, bg, surf, ink):
    if max(c) - min(c) < 24:                          # (a gray or white disc: its words in the ink)
        return ink
    t = 0.0
    while min(_wcag(_mix8(c, ink, t), bg), _wcag(_mix8(c, ink, t), surf)) < 4.7 and t < 1:
        t += 0.02
    return _mix8(c, ink, min(t, 1.0))


def _palette(w):
    name, bg, ink, discs = w[0], _hex(w[1]), _hex(w[2]), [_hex(x) for x in w[3]]
    surf = _mix8(bg, ink, 0.05)
    return (name, bg, surf, ink, ink, tuple(_fit(c, bg, surf, ink) for c in discs))


# the molecule's parts: four hubs, four rings between disc and hub, the bonds. Not named here: hubs as the discs, rings
# and bonds a gray near the ink (light) or between ground and ink (dark)
PARTS = {"HERTZZZ": (("C4F000", "FFFFFF", "FFFFFF", "C4F000"), ("000000",) * 4, "FFFFFF"),
         "INVERTIDA": (("FFFFFF", "C4F000", "000000", "FFFFFF"), ("000000", "C4F000", "000000", "C4F000"), "000000")}


def _parts(w):
    if w[0] in PARTS:
        h, m, b = PARTS[w[0]]
        return [_hex(x) for x in h], [_hex(x) for x in m], _hex(b)
    bg, ink = _hex(w[1]), _hex(w[2])
    g = _mix8(ink, bg, 0.10) if sum(bg) > sum(ink) else _mix8(bg, ink, 0.36)
    return [_hex(x) for x in w[3]], [g] * 4, g


PALETTES = [_palette(w) for w in COLOURWAYS]
DISCS = {w[0]: [_hex(x) for x in w[3]] for w in COLOURWAYS}
FIXED_KNOBS = {w[0] for w in COLOURWAYS}              # knob k always the palette's colour k
TEST_GRAY = ("GRAY", (14, 14, 14), (36, 36, 36), (204, 204, 204), (255, 255, 255),
             ((232, 232, 232), (220, 220, 220), (208, 208, 208), (244, 244, 244)))
PAL_TAG = 160                      # stored id = PAL_TAG + index (ids below: earlier firmware, read as the default)
REC_DARK, REC_LIGHT = (255, 72, 72), (190, 24, 40)
QR_LIGHT, QR_DARK, CRASH_BG, CRASH_INK = (255, 255, 255), (0, 0, 0), (160, 0, 0), (255, 255, 255)
PCT = {"MID": 70, "DIM": 42, "LINE": 18, "SEL": 100, "TINT": 12, "KEY": 78}
RAISE_PCT = 12                     # SURF -> TEXT
LINE_PCT = {}           # a palette's own LINE (else PCT["LINE"]): NIGHT's dividers as faint as the design's


# the knobs' colours (src/gfx.c T_KNOB): each track colour turned round the hue circle in OKLCH (degrees, and a lightness
# step away from the background), so a page of the track keeps its family but each knob has a colour of its own; the
# first is the track's colour itself. GRAY keeps its gray.
SHADES = [(0, 0.0), (32, 0.03), (-32, 0.02), (64, 0.0)]


def _lin(c):
    c /= 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def _unlin(c):
    c = 12.92 * c if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055
    return max(0, min(255, round(c * 255)))


def shade(rgb, dh, dl):
    """rgb turned dh degrees round the OKLCH hue circle, its lightness dl further from the background (the chroma
    reduced until the colour is in sRGB)"""
    import math
    r, g, b = (_lin(x) for x in rgb)
    l_ = (0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b) ** (1 / 3)
    m_ = (0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b) ** (1 / 3)
    s_ = (0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b) ** (1 / 3)
    L = 0.2104542553 * l_ + 0.7936177850 * m_ - 0.0040720468 * s_
    A = 1.9779984951 * l_ - 2.4285922050 * m_ + 0.4505937099 * s_
    B = 0.0259040371 * l_ + 0.7827717662 * m_ - 0.8086757660 * s_
    C, h = math.hypot(A, B), math.atan2(B, A) + math.radians(dh)
    L += dl
    while True:
        a, bb = C * math.cos(h), C * math.sin(h)
        l3 = (L + 0.3963377774 * a + 0.2158037573 * bb) ** 3
        m3 = (L - 0.1055613458 * a - 0.0638541728 * bb) ** 3
        s3 = (L - 0.0894841775 * a - 1.2914855480 * bb) ** 3
        rgb2 = (4.0767416621 * l3 - 3.3077115913 * m3 + 0.2309699292 * s3,
                -1.2684380046 * l3 + 2.6097574011 * m3 - 0.3413193965 * s3,
                -0.0041960863 * l3 - 0.7034186147 * m3 + 1.7076147010 * s3)
        if all(-0.001 <= x <= 1.001 for x in rgb2) or C < 0.01:
            break
        C *= 0.97
    return tuple(_unlin(max(0.0, min(1.0, x))) for x in rgb2)


def shades(p):
    """[track][knob] colours of palette p"""
    name, bg, _, _, _, trk = p
    if name == "GRAY":
        return [[c] * 4 for c in trk]
    if name in FIXED_KNOBS:                            # knob k always trk[k], as the encoders' own colours
        return [list(trk) for _ in trk]
    away = -1.0 if sum(bg) > 3 * 128 else 1.0          # (a light background: darker)
    return [[shade(c, dh, away * dl) for dh, dl in SHADES] for c in trk]


def to565(c):
    r, g, b = c
    if r == g == b:                     # a gray stays on the RGB565 gray axis (G = 2 R)
        return ((r >> 3) << 11) | ((r >> 3) << 6) | (r >> 3)
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def from565(v):
    return ((v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)


def cdiv(a, b):
    return a // b if a >= 0 else -((-a) // b)


def mix(a, b, pct, mono=False):
    """src/gfx.c ux_mix: a + (b - a) * pct / 100 per channel, rounded; MONO on the 5-bit red channel"""
    if mono:
        x, y = a >> 11, b >> 11
        d = (y - x) * pct
        v = x + cdiv(d + (50 if d >= 0 else -50), 100)
        return (v << 11) | (v << 6) | v
    out = 0
    for sh, mask in ((11, 31), (5, 63), (0, 31)):
        x, y = (a >> sh) & mask, (b >> sh) & mask
        d = (y - x) * pct
        out |= (x + cdiv(d + (50 if d >= 0 else -50), 100)) << sh
    return out


def luma(c):
    """src/gfx.c ux_luma: 0..255, integer"""
    r, g, b = c >> 11, (c >> 5) & 63, c & 31
    return (r * 255 // 31 * 54 + g * 255 // 63 * 183 + b * 255 // 31 * 19) >> 8


def lum(c565):
    r, g, b = from565(c565)
    return 0.2126 * _lin(r) + 0.7152 * _lin(g) + 0.0722 * _lin(b)


def contrast(a, b):
    la, lb = lum(a), lum(b)
    return (max(la, lb) + 0.05) / (min(la, lb) + 0.05)


def derive(p, t):
    """the derived colours of palette p with track t's colour as THEME"""
    name, bg, surf, text, accent, trk = p
    bg, surf, text, accent, theme = to565(bg), to565(surf), to565(text), to565(accent), to565(trk[t])
    mono = name == "GRAY"
    d = dict(bg=bg, surf=surf, text=text, theme=theme, accent=accent,
             mid=mix(bg, text, PCT["MID"], mono), dim=mix(bg, text, PCT["DIM"], mono),
             line=mix(bg, text, LINE_PCT.get(name, PCT["LINE"]), mono), sel=mix(bg, theme, PCT["SEL"], mono),
             tint=mix(bg, theme, PCT["TINT"], mono), raise_=mix(surf, text, RAISE_PCT, mono),
             key=mix(bg, text, PCT["KEY"], mono))
    d["ink"] = bg
    d["light"] = luma(bg) > 128
    d["rec"] = accent if mono else to565(REC_LIGHT if d["light"] else REC_DARK)
    for k, c in enumerate(shades(p)[t]):
        d[f"k{k}"] = to565(c)
    return f"{name}/T{t + 1}", d


# (foreground, background, minimum contrast, why)
CHECKS = [("text", "bg", 12.0, "body text"), ("text", "surf", 9.0, "body text on a surface"),
          ("mid", "bg", 5.0, "labels"), ("mid", "surf", 4.0, "labels on a surface"),
          ("dim", "bg", 2.2, "inactive (not read)"), ("line", "bg", 1.25, "1 px dividers"),
          ("theme", "bg", 4.5, "values, curves"), ("theme", "surf", 4.5, "values on a surface"),
          ("accent", "bg", 4.5, "hot value, cursor, playhead"), ("accent", "surf", 4.5, "hot on a surface"),
          ("ink", "sel", 4.5, "text on a selection"), ("ink", "theme", 4.5, "text on a THEME fill"),
          ("sel", "bg", 1.8, "gauge fill vs track"), ("rec", "bg", 3.0, "REC (graphic)"),
          ("text", "raise_", 7.0, "text on a RAISE chip or button"), ("ink", "rec", 2.0, "text on the REC chip"),
          ("ink", "key", 4.5, "a keycap's label"), ("key", "bg", 3.0, "a keycap on the background"),
          ("key", "surf", 2.5, "a keycap on a surface"), ("ink", "dim", 1.8, "an unavailable keycap's label"),
          ("ink", "accent", 4.5, "text on the ARM badge")] + \
         [(f"k{k}", b, 4.5, f"knob {k + 1}'s colour: labels, curves") for k in range(4) for b in ("bg", "surf")]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?")
    ap.add_argument("--report", action="store_true")
    a = ap.parse_args()
    fails = []
    assert len(PALETTES) <= 31
    rows = [derive(p, t) for p in PALETTES + [TEST_GRAY] for t in range(4)]
    for name, d in rows:
        if name.startswith("GRAY"):
            for k, v in d.items():
                if k == "light":
                    continue
                if not (v >> 11 == v & 31 and ((v >> 5) & 63) == (v >> 11) << 1):
                    fails.append(f"GRAY is not grayscale: {k} = {v:#06x}")
        for f, b, lim, why in CHECKS:
            c, ct = contrast(d[f], d[b]), contrast(d["text"], d["bg"])
            if ct < 12.0:                              # (a coloured ground: the whole scale is shorter)
                lim = lim * ct / 12.0 * 0.92 if lim > 2.5 else lim * 0.8
            if c < lim:
                fails.append(f"{name}: {f}/{b} {c:.2f} < {lim} ({why})")
    if a.report:
        print(f"{'palette':12s} " + " ".join(f"{f}/{b}".ljust(12) for f, b, _, _ in CHECKS))
        for name, d in rows:
            print(f"{name:12s} " + " ".join(f"{contrast(d[f], d[b]):5.1f}".ljust(12) for f, b, _, _ in CHECKS))
        print("minimum      " + " ".join(f"{lim:<12.2f}" for _, _, lim, _ in CHECKS))
    if a.out:
        names = [p[0] for p in PALETTES]

        def row(p):
            v = [to565(c) for c in p[1:5]]
            t = [to565(c) for c in p[5]]
            k = [[to565(c) for c in ks] for ks in shades(p)]
            return (f'    {{"{p[0]}", ' + ", ".join(f"0x{x:04x}" for x in v) +
                    ", {" + ", ".join(f"0x{x:04x}" for x in t) + "}, {" +
                    ", ".join("{" + ", ".join(f"0x{x:04x}" for x in ks) + "}" for ks in k) + "}},")
        out = ["/* generated by tools/gen_ui_palettes.py: the UI palettes (4 colours and 4 track colours each, the rest",
               " * derived) */", "#pragma once", "#include <stdint.h>", "",
               "/* ui_pal_t {name, bg, surf, text, accent, trk[4], knob[4][4]} (src/gfx.c); GRAY: host tests only */",
               "static const ui_pal_t UI_PALETTES[] = {"]
        out += [row(p) for p in PALETTES]
        out += ["#ifdef UI_TEST_PALETTE", row(TEST_GRAY), "#endif", "};",
                f"#define UI_NPALETTES {len(PALETTES)}u", f"#define UI_DEFAULT_INDEX {[q[0] for q in PALETTES].index(DEFAULT)}u", "#define UI_CLASSIC_INDEX 255u",
                f"#define UI_GRAY_INDEX {len(PALETTES)}u      /* (UI_TEST_PALETTE only) */",
                f"#define UI_PAL_TAG {PAL_TAG}u          /* stored id = UI_PAL_TAG + index */"]
        out += [f"#define UI_{k}_PCT {v}" for k, v in PCT.items()] + [f"#define UI_RAISE_PCT {RAISE_PCT}   /* SURF -> TEXT */"]
        out += ["/* each palette's LINE (BG -> TEXT %), in UI_PALETTES' order */",
                "static const uint8_t UI_LINE_PCTS[] = {" +
                ", ".join(str(LINE_PCT.get(p[0], PCT["LINE"])) for p in PALETTES) + ",",
                "#ifdef UI_TEST_PALETTE", f"    {LINE_PCT.get(TEST_GRAY[0], PCT['LINE'])},", "#endif", "};"]
        hx = lambda cs: "{" + ", ".join(f"0x{to565(c):04x}" for c in cs) + "}"
        mol = lambda n, d, pt: f"    {{{hx(d)}, {hx(pt[0])}, {hx(pt[1])}, 0x{to565(pt[2]):04x}}},  /* {n} */"
        gray = TEST_GRAY[5]
        out += ["/* the molecule's colours as drawn (firmware/src/mol.c), in UI_PALETTES' order */",
                "typedef struct { uint16_t disc[4], hub[4], mid[4], bond; } ui_mol_t;",
                "static const ui_mol_t UI_MOL[] = {"] + [mol(w[0], DISCS[w[0]], _parts(w)) for w in COLOURWAYS] + \
               ["#ifdef UI_TEST_PALETTE", mol("GRAY", gray, (gray, [TEST_GRAY[1]] * 4, TEST_GRAY[3])), "#endif", "};"]
        out += [f"#define UI_REC_DARK 0x{to565(REC_DARK):04x}u", f"#define UI_REC_LIGHT 0x{to565(REC_LIGHT):04x}u",
                f"#define UI_QR_LIGHT 0x{to565(QR_LIGHT):04x}u", f"#define UI_QR_DARK 0x{to565(QR_DARK):04x}u",
                f"#define UI_CRASH_BG 0x{to565(CRASH_BG):04x}u", f"#define UI_CRASH_INK 0x{to565(CRASH_INK):04x}u", ""]
        # (white as white: on the gray axis it is 0xFFDF, which a panel shows pinkish; GRAY, for the tests, stays on it)
        Path(a.out).write_text("\n".join(x if "GRAY" in x else x.replace("0xffdf", "0xffff") for x in out))
    for f in fails:
        print("FAIL", f)
    if fails:
        sys.exit(1)


if __name__ == "__main__":
    main()
