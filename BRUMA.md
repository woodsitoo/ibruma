# BRÜMA

Custom firmware for the M-VAVE FM-1 by Bruma, based on [Melodee](https://github.com/keremimo/melodee)
by Kerem Kilic (Ellic Studio) and Felucca by Leo Kuroshita (Hügelton Instruments). GPL-3.0-only, like them.

What BRÜMA adds (SCL > CHORD, CHRD):

- **KEYS**: F3..B3 choose the chord (F3 6, F#3 DIM, G3 m7, G#3 MIN, A3 M7, A#3 MAJ, B3 9; MIN + MAJ sus4,
  DIM + MAJ aug, all three black keys a power chord); C4 up plays any root. No chord key: the scale's own triad.
- **SCALE**: every chord stays in the scale. The white keys from C4 are the scale's degrees (I ii iii IV V vi vii),
  a black key the degree below with its seventh from the scale. The chord keys only change the chord when the
  result stays in the scale; the ones that would not are dark.
- **The living chord view** (CHORD page, KEYS and SCALE): no words. A mist creature shaped by the chord's quality,
  coloured by its role (rest, motion, tension), moving with its tension; the scale's chords orbit it, threads
  with running sparks lead to the chords it wants to go to, a trail comes from the chord before.
- **The power-on splash**: the Bruma logo rising out of a mist, the BRÜMA wordmark, a progress bar.
- **Palettes**: BRUMA (the default: black, flat, one fixed colour per knob) and CLASSIC (white, silver header,
  glossy selection bars).

Code: `firmware/src/chord_keys.c`, `bruma_view.c`, `boot_splash.c`; tools `tools/gen_boot_logo.py`; tests
`tests/chord_test.c`, `tests/bruma_view_test.c`, `tests/boot_splash_test.c`.

Building: push to `main` and GitHub Actions (`.github/workflows/ibruma.yml`) builds `bruma.fwsc`; download it
from the run's Artifacts and install it with M-Flasher (hold REC while switching on). Locally: see BUILDING.md.
