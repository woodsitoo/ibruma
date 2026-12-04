#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kerem Kilic (Ellic Studio)
# Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""FM6 factory patches (src/eng_fm6.c) -> a C header of packed 128-byte voices.

  tools/gen_fm6_patches.py OUT.h

Melodee's own patches, made for it (no factory ROM data of any instrument): written here as readable
operator settings, packed in the generic 128-byte 6-operator voice layout (the 32-voice bank's record).
Operators are listed as OP1..OP6; the packed record starts with OP6, as the format does.
"""
import sys
from pathlib import Path


def op(r=(99, 99, 99, 99), l=(99, 99, 99, 0), ol=0, fc=1, ff=0, det=7, mode=0, kvs=0, ams=0, rs=0,
       bp=39, ld=0, rd=0, lc=0, rc=0):
    return dict(r=r, l=l, ol=ol, fc=fc, ff=ff, det=det, mode=mode, kvs=kvs, ams=ams, rs=rs, bp=bp, ld=ld, rd=rd,
                lc=lc, rc=rc)


def voice(name, alg, ops, fb=0, oks=1, pr=(99, 99, 99, 99), pl=(50, 50, 50, 50), lfs=35, lfd=0, lpmd=0, lamd=0,
          lks=1, lfw=0, lpms=3, trnsp=24):
    """the 155-byte single-voice layout (OP6 first); alg 1..32"""
    assert len(ops) == 6 and 1 <= alg <= 32 and len(name) <= 10
    v = []
    for o in reversed(ops):                        # OP6 .. OP1
        v += list(o["r"]) + list(o["l"]) + [o["bp"], o["ld"], o["rd"], o["lc"], o["rc"], o["rs"], o["ams"],
                                            o["kvs"], o["ol"], o["mode"], o["fc"], o["ff"], o["det"]]
    v += list(pr) + list(pl) + [alg - 1, fb, oks, lfs, lfd, lpmd, lamd, lks, lfw, lpms, trnsp]
    v += [ord(c) for c in name.ljust(10)]
    assert len(v) == 155
    return v


def pack(v):
    """155 -> the 128-byte record (the C side: eng_fm6.c fm6_pack)"""
    b = []
    for k in range(6):
        o = v[k * 21:k * 21 + 21]
        b += o[0:11]
        b += [(o[11] & 3) | (o[12] & 3) << 2, (o[13] & 7) | (o[20] & 15) << 3, (o[14] & 3) | (o[15] & 7) << 2,
              o[16], (o[17] & 1) | (o[18] & 31) << 1, o[19]]
    b += v[126:135]
    b += [(v[135] & 7) | (v[136] & 1) << 3]
    b += v[137:141]
    b += [(v[141] & 1) | (v[142] & 7) << 1 | (v[143] & 7) << 4, v[144]]
    b += v[145:155]
    assert len(b) == 128 and all(0 <= x < 128 for x in b)
    return b


INIT = voice("INIT VOICE", 1, [op(ol=99)] + [op() for _ in range(5)], lpms=3)

# OP1..OP6. Algorithm 5 = three pairs (1<-2, 3<-4, 5<-6 with the feedback), 32 = six carriers.
PATCHES = [
    ("TINE EP", voice("TINE EP", 5, [
        op(r=(96, 25, 25, 67), l=(99, 75, 0, 0), ol=98, kvs=2, rs=3),
        op(r=(95, 50, 35, 78), l=(99, 75, 0, 0), ol=58, kvs=7, rs=3),
        op(r=(95, 20, 20, 50), l=(99, 95, 0, 0), ol=90, kvs=2, det=8, rs=2),
        op(r=(97, 62, 40, 60), l=(99, 60, 0, 0), ol=68, fc=14, kvs=6, rs=3),
        op(r=(95, 30, 20, 60), l=(99, 90, 0, 0), ol=78, det=6, kvs=1),
        op(r=(95, 40, 30, 60), l=(99, 80, 0, 0), ol=52, kvs=3)],
        fb=3, lfs=34, lfd=33, lfw=4, lpms=2)),
    ("BELL", voice("GLASS BELL", 5, [
        op(r=(99, 40, 25, 35), l=(99, 80, 0, 0), ol=96, kvs=1),
        op(r=(99, 35, 25, 35), l=(99, 70, 0, 0), ol=78, fc=3, ff=50, kvs=3),
        op(r=(99, 45, 30, 40), l=(99, 70, 0, 0), ol=84, fc=2, ff=38, det=9, kvs=1),
        op(r=(99, 50, 30, 40), l=(99, 60, 0, 0), ol=70, fc=5, kvs=3),
        op(r=(99, 60, 40, 45), l=(99, 50, 0, 0), ol=78, fc=5, ff=40, det=5),
        op(r=(99, 60, 40, 45), l=(99, 50, 0, 0), ol=60)],
        fb=0, lpms=0)),
    ("FM BASS", voice("ROUND BASS", 5, [
        op(r=(99, 40, 30, 75), l=(99, 85, 70, 0), ol=99, kvs=2),
        op(r=(99, 60, 40, 75), l=(99, 72, 55, 0), ol=80, kvs=5),
        op(r=(99, 55, 40, 75), l=(99, 70, 50, 0), ol=80, det=8, kvs=1),
        op(r=(99, 72, 50, 75), l=(99, 65, 40, 0), ol=78, fc=2, kvs=6),
        op(ol=0),
        op(ol=0)],
        fb=0, lpms=0)),
    ("BRASS", voice("BRASS SECT", 5, [
        op(r=(65, 50, 40, 60), l=(99, 92, 90, 0), ol=98, kvs=1),
        op(r=(55, 50, 40, 60), l=(99, 88, 85, 0), ol=80, kvs=3),
        op(r=(62, 50, 40, 60), l=(99, 92, 90, 0), ol=92, det=9, kvs=1),
        op(r=(50, 50, 40, 60), l=(99, 88, 85, 0), ol=78, kvs=3),
        op(r=(62, 50, 40, 60), l=(99, 92, 90, 0), ol=88, det=5, kvs=1),
        op(r=(52, 50, 40, 60), l=(99, 85, 82, 0), ol=72, kvs=2)],
        fb=5, pr=(80, 60, 99, 60), pl=(46, 50, 50, 50), lfs=33, lfd=50, lpmd=6, lfw=4, lpms=3)),
    ("PAD", voice("SOFT PAD", 5, [
        op(r=(40, 30, 40, 40), l=(99, 95, 90, 0), ol=92, det=5),
        op(r=(35, 30, 40, 40), l=(85, 90, 80, 0), ol=60, kvs=1),
        op(r=(40, 30, 40, 40), l=(99, 95, 90, 0), ol=92, det=10),
        op(r=(30, 25, 40, 40), l=(80, 90, 85, 0), ol=55, fc=2, kvs=1),
        op(r=(38, 30, 40, 40), l=(99, 95, 90, 0), ol=80, fc=2),
        op(r=(35, 30, 40, 40), l=(85, 90, 85, 0), ol=50)],
        fb=2, lfs=30, lfd=60, lpmd=4, lfw=4, lpms=2)),
    ("MARIMBA", voice("WOOD BARS", 5, [
        op(r=(99, 52, 40, 55), l=(99, 0, 0, 0), ol=99, kvs=2, rs=2),
        op(r=(99, 75, 50, 60), l=(99, 0, 0, 0), ol=70, fc=4, kvs=5, rs=3),
        op(r=(99, 70, 50, 60), l=(99, 0, 0, 0), ol=72, fc=4, kvs=3, rs=3),
        op(r=(99, 80, 50, 60), l=(99, 0, 0, 0), ol=45, kvs=3, rs=3),
        op(ol=0),
        op(ol=0)],
        fb=0, lpms=0)),
    ("ORGAN", voice("DRAWBARS", 32, [
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=90),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=84, fc=0),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=86, fc=2),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=76, fc=3),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=78, fc=4),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=72, fc=1, ff=50)],
        fb=0, lfs=60, lpmd=3, lfw=4, lpms=3)),
    ("PLUCK", voice("NYLON PICK", 5, [
        op(r=(99, 45, 30, 60), l=(99, 60, 0, 0), ol=98, kvs=2, rs=2),
        op(r=(99, 70, 40, 60), l=(99, 40, 0, 0), ol=76, fc=3, kvs=4, rs=2),
        op(r=(99, 60, 40, 60), l=(99, 30, 0, 0), ol=74, fc=2, det=8, kvs=2, rs=2),
        op(r=(99, 75, 40, 60), l=(99, 30, 0, 0), ol=68, kvs=3, rs=2),
        op(ol=0),
        op(ol=0)],
        fb=0, lpms=0)),
]

# BRÜMA's own patches (appended after F24 so the factory's numbers stay): after Rusowsky's lo-fi bedroom pop (a
# warbling electric piano, a tape flute, jazzy DX chords, a round bass, a glassy pluck, a toy bell) and ambient
# (slow pads, air, bells, a drone, an octave shimmer, dusty keys). Their DTUN macro (eng_fm6.c FM6_PRESETS) adds
# the carriers' chorus. LFO wave 4 = sine, 0 = triangle.
BRUMA = [
    ("DAISY EP", voice("DAISY EP", 5, [
        op(r=(90, 30, 22, 58), l=(99, 80, 0, 0), ol=97, kvs=3, rs=2),
        op(r=(92, 45, 30, 70), l=(99, 70, 0, 0), ol=52, kvs=6, rs=2),
        op(r=(90, 24, 20, 50), l=(99, 90, 0, 0), ol=86, det=9, kvs=2, rs=2),
        op(r=(95, 60, 38, 60), l=(99, 55, 0, 0), ol=58, fc=14, kvs=6, rs=3),
        op(r=(90, 28, 20, 55), l=(99, 88, 0, 0), ol=74, det=5, kvs=1),
        op(r=(92, 40, 30, 60), l=(99, 75, 0, 0), ol=40, kvs=3)],
        fb=2, lfs=27, lfd=0, lpmd=7, lfw=4, lpms=3)),
    ("TAPE FLUTE", voice("TAPE FLUTE", 5, [
        op(r=(62, 40, 30, 46), l=(99, 94, 90, 0), ol=96, kvs=1),
        op(r=(70, 40, 30, 46), l=(90, 80, 75, 0), ol=42, kvs=3),
        op(r=(60, 40, 30, 46), l=(99, 92, 88, 0), ol=82, det=10, kvs=1),
        op(r=(70, 40, 30, 46), l=(85, 70, 65, 0), ol=30, fc=2, kvs=2),
        op(r=(66, 50, 30, 46), l=(99, 70, 60, 0), ol=50, fc=1),
        op(r=(80, 60, 40, 50), l=(99, 60, 50, 0), ol=44, fc=7)],
        fb=7, lfs=33, lfd=45, lpmd=10, lfw=4, lpms=4)),
    ("JAZZ DX", voice("JAZZ DX", 5, [
        op(r=(95, 35, 25, 60), l=(99, 82, 0, 0), ol=96, kvs=2, rs=2),
        op(r=(95, 50, 30, 66), l=(99, 70, 0, 0), ol=62, kvs=5, rs=2),
        op(r=(95, 35, 25, 60), l=(99, 82, 0, 0), ol=90, det=3, kvs=2, rs=2),
        op(r=(96, 55, 35, 66), l=(99, 60, 0, 0), ol=52, fc=3, kvs=5, rs=3),
        op(r=(95, 35, 25, 60), l=(99, 82, 0, 0), ol=84, det=11, kvs=2),
        op(r=(96, 50, 30, 66), l=(99, 60, 0, 0), ol=48, fc=1, kvs=4)],
        fb=3, lfs=40, lfd=0, lpmd=4, lfw=4, lpms=2)),
    ("BEDROOM BS", voice("BEDROOM BS", 5, [
        op(r=(99, 38, 30, 70), l=(99, 88, 74, 0), ol=99, kvs=2),
        op(r=(99, 55, 35, 70), l=(99, 70, 48, 0), ol=72, kvs=5),
        op(r=(99, 40, 30, 70), l=(99, 86, 70, 0), ol=88, fc=0, kvs=1),
        op(r=(99, 60, 40, 70), l=(99, 55, 30, 0), ol=56, fc=1, kvs=4),
        op(ol=0),
        op(ol=0)],
        fb=0, lpms=0)),
    ("HYPER PLK", voice("HYPER PLK", 5, [
        op(r=(99, 55, 35, 58), l=(99, 50, 0, 0), ol=96, kvs=3, rs=3),
        op(r=(99, 72, 45, 60), l=(99, 30, 0, 0), ol=70, fc=4, kvs=5, rs=3),
        op(r=(99, 58, 35, 58), l=(99, 50, 0, 0), ol=90, fc=2, det=10, kvs=3, rs=3),
        op(r=(99, 75, 45, 60), l=(99, 25, 0, 0), ol=64, fc=7, kvs=5, rs=3),
        op(r=(99, 55, 35, 58), l=(99, 45, 0, 0), ol=84, det=4, kvs=2),
        op(r=(99, 70, 45, 60), l=(99, 30, 0, 0), ol=60, fc=3, kvs=4)],
        fb=4, lpms=0)),
    ("TOY BELL", voice("TOY BELL", 5, [
        op(r=(99, 48, 30, 40), l=(99, 50, 0, 0), ol=94, kvs=2, rs=2),
        op(r=(99, 62, 40, 45), l=(99, 40, 0, 0), ol=72, fc=3, ff=50, kvs=4, rs=2),
        op(r=(99, 52, 30, 40), l=(99, 45, 0, 0), ol=80, fc=4, kvs=2, rs=2),
        op(r=(99, 70, 45, 45), l=(99, 30, 0, 0), ol=58, fc=7, kvs=4, rs=3),
        op(ol=0),
        op(ol=0)],
        fb=0, lfs=45, lpmd=2, lfw=4, lpms=1)),
    ("MIST PAD", voice("MIST PAD", 5, [
        op(r=(24, 20, 30, 18), l=(99, 94, 90, 0), ol=92, det=5),
        op(r=(20, 18, 25, 18), l=(80, 85, 75, 0), ol=48, kvs=1),
        op(r=(22, 20, 30, 18), l=(99, 94, 90, 0), ol=90, det=10),
        op(r=(18, 16, 25, 18), l=(75, 85, 80, 0), ol=44, fc=2, kvs=1),
        op(r=(26, 20, 30, 18), l=(99, 92, 88, 0), ol=78, fc=2, det=7),
        op(r=(20, 18, 25, 18), l=(70, 80, 75, 0), ol=36, fc=1)],
        fb=2, lfs=14, lfd=0, lpmd=5, lfw=4, lpms=2)),
    ("GLASS AIR", voice("GLASS AIR", 5, [
        op(r=(30, 25, 30, 20), l=(99, 92, 88, 0), ol=88, fc=2, det=6),
        op(r=(26, 22, 30, 20), l=(80, 75, 70, 0), ol=34, fc=5, kvs=1),
        op(r=(32, 25, 30, 20), l=(99, 92, 88, 0), ol=80, fc=4, det=9),
        op(r=(26, 22, 30, 20), l=(75, 70, 65, 0), ol=30, fc=7, kvs=1),
        op(r=(28, 25, 30, 20), l=(99, 90, 86, 0), ol=82, fc=1, det=7),
        op(r=(30, 25, 30, 20), l=(85, 80, 70, 0), ol=40, fc=13)],
        fb=6, lfs=18, lpmd=4, lamd=6, lfw=4, lpms=2)),
    ("SLOW BELLS", voice("SLOW BELLS", 5, [
        op(r=(80, 22, 18, 24), l=(99, 70, 0, 0), ol=94, kvs=1),
        op(r=(80, 26, 20, 26), l=(99, 60, 0, 0), ol=70, fc=3, ff=50, kvs=2),
        op(r=(78, 20, 16, 22), l=(99, 72, 0, 0), ol=86, fc=2, det=9, kvs=1),
        op(r=(80, 28, 20, 26), l=(99, 55, 0, 0), ol=64, fc=5, ff=40, kvs=2),
        op(r=(76, 20, 16, 22), l=(99, 70, 0, 0), ol=80, det=5),
        op(r=(80, 30, 22, 26), l=(99, 50, 0, 0), ol=56, fc=7)],
        fb=0, lfs=20, lpmd=3, lfw=4, lpms=2)),
    ("DRONE", voice("DRONE", 32, [
        op(r=(18, 99, 99, 16), l=(99, 99, 99, 0), ol=88, det=6, ams=1),
        op(r=(16, 99, 99, 16), l=(99, 99, 99, 0), ol=84, det=8, ams=1),
        op(r=(18, 99, 99, 16), l=(99, 99, 99, 0), ol=78, fc=2, det=7),
        op(r=(14, 99, 99, 16), l=(99, 99, 99, 0), ol=72, fc=3, det=5, ams=2),
        op(r=(16, 99, 99, 16), l=(99, 99, 99, 0), ol=70, fc=0, det=9),
        op(r=(18, 99, 99, 16), l=(99, 99, 99, 0), ol=60, fc=4, det=7, ams=2)],
        fb=0, lfs=8, lamd=18, lpmd=2, lfw=0, lpms=1)),
    ("SHIMMER", voice("SHIMMER", 5, [
        op(r=(34, 24, 30, 20), l=(99, 92, 88, 0), ol=90, det=6),
        op(r=(30, 22, 30, 20), l=(80, 75, 70, 0), ol=40, fc=1),
        op(r=(36, 24, 30, 20), l=(99, 90, 86, 0), ol=82, fc=2, det=9),
        op(r=(30, 22, 30, 20), l=(80, 70, 65, 0), ol=36, fc=2),
        op(r=(38, 24, 30, 20), l=(99, 88, 84, 0), ol=72, fc=4, det=5),
        op(r=(30, 22, 30, 20), l=(80, 70, 65, 0), ol=30, fc=4)],
        fb=3, lfs=22, lpmd=5, lfw=4, lpms=2)),
    ("DUST KEYS", voice("DUST KEYS", 5, [
        op(r=(88, 28, 20, 40), l=(99, 78, 0, 0), ol=96, kvs=3, rs=2),
        op(r=(90, 40, 28, 50), l=(99, 65, 0, 0), ol=48, kvs=6, rs=2),
        op(r=(88, 24, 18, 40), l=(99, 85, 0, 0), ol=86, det=11, kvs=2, rs=2),
        op(r=(92, 55, 35, 50), l=(99, 50, 0, 0), ol=52, fc=14, kvs=6, rs=3),
        op(r=(88, 26, 18, 40), l=(99, 85, 0, 0), ol=72, det=3, kvs=1),
        op(r=(90, 40, 28, 50), l=(99, 70, 0, 0), ol=36, kvs=3)],
        fb=2, lfs=22, lfd=0, lpmd=13, lfw=0, lpms=4)),
    # BRÜMA's main sound: a soft felt piano. A warm body (carrier 1 under a gentle modulator, brighter the harder the
    # key), a detuned twin for width, an octave above fading early, a short hammer tick; decays like a struck string,
    # shorter up the keyboard (rate scaling)
    ("SOFT PIANO", voice("SOFT PIANO", 5, [
        op(r=(94, 32, 22, 48), l=(99, 78, 0, 0), ol=99, kvs=2, rs=3),
        op(r=(95, 42, 26, 52), l=(99, 62, 0, 0), ol=54, kvs=6, rs=3),
        op(r=(94, 30, 21, 48), l=(99, 80, 0, 0), ol=84, det=9, kvs=2, rs=3),
        op(r=(95, 45, 28, 52), l=(99, 55, 0, 0), ol=42, kvs=5, rs=3),
        op(r=(96, 44, 30, 50), l=(99, 50, 0, 0), ol=62, fc=2, kvs=3, rs=4),
        op(r=(99, 80, 60, 60), l=(99, 0, 0, 0), ol=56, fc=5, kvs=7, rs=4)],
        fb=1, lpms=0)),
]
# their presets' DTUN (the carriers' chorus, eng_fm6.c) and MONO, in BRUMA's order
BRUMA_DTUN = [26, 20, 18, 0, 10, 0, 44, 36, 14, 30, 34, 30, 8]
BRUMA_MONO = [0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0]
assert len(BRUMA_DTUN) == len(BRUMA_MONO) == len(BRUMA) and all(len(n) <= 10 for n, _ in BRUMA)


def c_rows(b):
    return ",\n".join("     " + ", ".join(f"{x:3d}" for x in b[i:i + 16]) for i in range(0, len(b), 16))


def main(path):
    L = ["/* generated by tools/gen_fm6_patches.py: FM6's own factory patches, packed (128 bytes) */",
         "#pragma once", "#include <stdint.h>", f"#define FM6_NFACTORY {len(PATCHES)}",
         "static const uint8_t FM6_INIT[128] = {", c_rows(pack(INIT)), "};",
         "#ifndef MELODEE_RES", "#define MELODEE_RES  /* melodee.c: the resource region (res.c) */", "#endif",
         f"static const uint8_t FM6_FACTORY[{len(PATCHES)}][128] MELODEE_RES = {{"]
    for name, v in PATCHES:
        L += [f"    {{/* {name} */", c_rows(pack(v)) + "},"]
    L += ["};"]
    L += [f"#define FM6_NBRUMA {len(BRUMA)}", f"static const uint8_t FM6_BRUMA[{len(BRUMA)}][128] MELODEE_RES = {{"]
    for name, v in BRUMA:
        L += [f"    {{/* {name} */", c_rows(pack(v)) + "},"]
    L += ["};", "#define FM6_BRUMA_PRESETS \\"]
    L += [f'    {{"{name}", {{0, 0, 0, 0, 0, 0, {dt}, 0}}, {{0, 0, 127, 0}}, 0, {mo}}}, \\'
          for (name, _), dt, mo in zip(BRUMA, BRUMA_DTUN, BRUMA_MONO)]
    L += [""]
    Path(path).write_text("\n".join(L) + "\n")
    print(f"fm6 patches: {len(PATCHES)} + BRUMA {len(BRUMA)} -> {path}")


def js():
    """the same patches as the web editor's mock device holds them (web/editor.html FM6 INIT_PK, FACTORY_PK)"""
    a = lambda b: "[" + ",".join(str(x) for x in b) + "]"
    print("  const INIT_PK = " + a(pack(INIT)) + ";")
    print("  const FACTORY_PK = [")
    for name, v in PATCHES:
        print("    " + a(pack(v)) + ",   /* " + name + " */")
    print("  ];")


if __name__ == "__main__":
    js() if sys.argv[1] == "--js" else main(sys.argv[1])
