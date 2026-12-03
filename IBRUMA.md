# iBrüma

Custom firmware for the M-VAVE FM-1 by Bruma, based on [Melodee](https://github.com/keremimo/melodee)
by Kerem Kilic (Ellic Studio) and Felucca by Leo Kuroshita (Hügelton Instruments). GPL-3.0-only, like them.

What iBrüma adds:

- **CHRD KEYS** (SCL > CHORD): F3..B3 choose the chord (F3 6, F#3 DIM, G3 m7, G#3 MIN, A3 M7, A#3 MAJ, B3 9;
  MIN + MAJ sus4, DIM + MAJ aug, all three black keys a power chord); C4 up plays its root. No chord key: the
  scale's own triad. `firmware/src/chord_keys.c`, tests in `tests/chord_test.c`.
- **The power-on splash**: the Bruma logo rising out of a mist, the wordmark, a progress bar
  (`firmware/src/boot_splash.c`, `tools/gen_boot_logo.py`, `tests/boot_splash_test.c`).
- **Palettes**: BRUMA (the default: black, flat, one fixed colour per knob) and CLASSIC (white, silver header,
  glossy selection bars).

Building: push to `main` and GitHub Actions (`.github/workflows/ibruma.yml`) builds `ibruma.fwsc`; download it
from the run's Artifacts and install it with M-Flasher. Locally: see BUILDING.md.
