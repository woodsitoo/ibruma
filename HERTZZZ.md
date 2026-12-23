# hertzzz

## A chord controller first (December 2026)

- **Sounds**: FM6, CZ-1, Prophet and SID are retired (`HZ_SYNTHS 0`, core.h; 1 brings them back). The kits keep what
  they use of them. A stored project keeps its records whole; a track that asks for one of those synths plays its
  track's own power-on sound (`ui.c hz_sound`). GRAIN has the botánica sounds and twelve of hertzzz's own (TINE ROOM ..
  SUB PLUCK, `eng_grain.c` SRC 8..13): they start with the attack as grown, then hold in grains in phase. Its source is
  8 bit mu-law (~27 KB a part, three parts at once); eight voices a part.
- **MIDI out**: what the keys play, the strum, the arp, and what a pattern or a take plays by itself on tracks 1..4
  (`seq.c play_midi_on`) go out over USB, each track on its channel.
- **Pictures** (`ui_vis.c`): a page left alone (3 to 5 s), or played, shows what it does as a thing: ARP a kalimba as a
  DNA helix, the drum grid playing the kit from above, TEMPO a metronome, MIXER four speakers, FX the device of the
  effect picked, PRESETS a record, LFO a pendulum, GRAIN its cloud. A knob or a button brings the page back. The FX layer,
  held or locked, has one for each of its 27 effects, the keys as a strip under it. A picture takes at most half of the
  main loop's time (`vis_draw`).
- **One face**: Inter Tight. The pixel face and its setting are gone, and the type, the icons and the sounds live in the
  app itself (the four synths' factory data made the room), so an install is whole at once: no "Factory sounds missing".
- **UI SOUNDS** (SETTINGS, on by default; `click.c uis_render`): a tick a detent, a knock a button, at the DAC only (not in
  the USB audio), following MASTER (`tests/hertzzz_uisound_test.c`).
- **Pages** (`ui_hz.c`, `mol.c`): lists with the row picked a band; NOTES a metro line, the drum grid towers; ENV, LFO,
  the filter as curves; MIXER, MOD, FX, TEMPO, PATTERN in discs and bars; PATTERNS, SONG, the sound browser, PROJECT,
  USER, NAME, NEW SONG, MOTION, the questions, the notices, SETTINGS (COLOR as tiles while it turns) and About.


Custom firmware for the M-VAVE FM-1 (BRÜMA until 2026-12), based on [Melodee](https://github.com/keremimo/melodee)
by Kerem Kilic (Ellic Studio) and Felucca by Leo Kuroshita (Hügelton Instruments). GPL-3.0-only, like them.

What hertzzz adds (SCL > PLAY, CHORD):

- **The buttons' menus** (December 2026): a tap opens, the next tap the next page; held, the button's quick action.
  SCL how the keys play (PLAY, SCL, LIST); ENV; LFO movement (MOTION too, once there is any); EDIT the sound (PRESETS,
  EDIT 1, EDIT 2, VOICE); GLO the mix (MIXER, TEMPO); SAVE (PROJECT, USER); ARP, held ARP on / off; SEQ (NOTES, PATTERN,
  PATTERNS, SONG); PLAY held, the metronome on / off. GLOBAL, SYSTEM and WEIGHTS are in HOME's menu.
- **SCL > PLAY**: KNOB 1 NOTES, CHORD or STRUM, and under it that one's settings alone. SCL held: KNOB 3 the same.
- `tools/web`: the firmware in a web page (`build.sh`, zig), its buttons, knobs, screen and sound, with guides.
- **Power-on is a plain MIDI keyboard**: a key a note, inside and over MIDI, until CHORD or STRUM is turned on
  (`keys_plain`: CHORD, STRUM and HOLD start OFF whatever the settings, the BOOT project or the template hold).
- **The chord keys choose in every mode** of CHORD but AUTO (`chord_mode_sel`): none held, DIA3 .. POW play their own
  chord; a type held replaces it, a seventh its seventh, 6 and 9 add.
- **CHORD or STRUM, one at a time** (`gt_one`): turning one on turns the other off.
- **STRUM for R&B**: COLOR, what a root alone plays (7TH, the default, 9TH, ADD9, SUS2, TRIAD), and eight patterns of
  our own, SILK DUSK VELVET HAZE GLASS LOWLITE AMBER (6/8) TIDE: the thumb and the fingers pinched together, slaps on two
  and four, room between. Picking one sets SHAPE SPEED STROKE DAMP COLOR to its hand (`GT_HAND`); the knobs still change
  them, and leaving these patterns brings back what was set before.
- **STRUM's own chord keys** (`gt_tones`; CHORD keeps its own): the black ones what the chord is, F#3 BAR (a barre while
  held), G#3 MIN, A#3 MAJ, both DIM; the white ones what it has, F3 ADD (add9), G3 7, A3 9, B3 SUS (sus4; with ADD
  sus2). None held: the scale's triad. 7 and 9 take the scale's seventh; with MIN or MAJ, the minor one (MAJ + 7 a
  dominant). The view shows the seven along its foot while one is held and before the first chord.
- **Time signature** (GLO > TEMPO KNOB 4, TIME; `meter.c`): 2/4 to 7/4, 5/8, 6/8, 7/8, 9/8, 12/8. The metronome, the
  count-in, STRUM's patterns, CAPTURE and the song's bars follow it, and patterns of whole bars change length with it.
  Saved with the project. MIDI clock carries no signature: a DAW keeps its own.
- **KEYS**: F3..B3 choose the chord (F3 6, F#3 DIM, G3 m7, G#3 MIN, A3 M7, A#3 MAJ, B3 9; MIN + MAJ sus4,
  DIM + MAJ aug, all three black keys a power chord); C4 up plays any root. No chord key: the scale's own triad.
- **SCALE**: every chord stays in the scale. The keys from C4 keep their notes; only those in the scale play and
  light. The chord keys only change the chord when the result stays in the scale; the ones that would not are dark.
- **SCALE+**: the scale by default, borrowing on request: the chord keys work freely on the scale's keys (MIN on F
  in C major: F minor, the iv), and the dark keys outside play chords borrowed from the parallel key (Db bII, Eb bIII,
  F#dim, Ab bVI, Bb bVII in C major).
- **VOIC LEAD**: voice leading, each chord in the inversion and octave nearest the one before.
- The suggested next chord's root keys shine brightest: press one to play it.
- A chord key pressed or let go while a root is held changes the chord at once (only the differing notes).
- **The molecule** (`mol.c`): the whole look. HOME: each track a disc in a chain, its name's underscore a bar carrying
  its steps. A knob turned: the four knobs as discs, each as big as its value. CHORD: the asterisk, an arm a note, and
  the chords it leads to, the strongest first; STRUM: the pattern's strokes as a chain beside the neck. Those
  two show their settings while a knob turns, and the molecule when left alone.
- **The asterisk** (`mol.c` mol_asterisk): hertzzz's character, its own face always, alive: it blinks, looks about, jumps
  and sings on each strike; a power chord makes it squint (> <), and it sleeps (zzz) after twelve quiet seconds. In CHORD
  it loses its face and becomes the chord: an arm a note (the root up, then third, fifth, seventh, extension), an arp
  lighting them one by one; its face comes back when it is left alone. Small, it listens in HOME's band; it stands by the neck in STRUM without a pattern.
- **Emotion icons** (`mol_icon`): beside the chord's name, and on the chords it leads to: sun joy, drop melancholy, bolt
  tension, crescent mystery, arrow a pull onward, heart tenderness, ring open, square power (SCL > LIST explains them).
- **17 colourways** (`tools/gen_ui_palettes.py`): HERTZZZ (lime, black, white: the default), INVERTIDA, and fifteen more.
- **ARP patterns** (after ChoralRoot's PERF): ARP MODE ALBRT (Alberti), WALTZ, BROKN, CSCD (cascade), GALOP, SKIP,
  LADDR, DRIVE, SYNC (syncopated), BALLD (ballad) over the held chord, with accents; HARP runs three octaves. The
  chord view shows the sounding arp note as a spark on the creature's rim. On a MIDI Track (5..8) the arp goes out
  over USB MIDI, to play an instrument on a computer (`tests/bruma_arp_test.c`).
- **Eight more drum kits** (DRUM > KIT 9..16, `drum_kits.c`): 505, 606, 707, FAIRFAX, INDIE, DEAD, CORVAIRE,
  GARAGE. All synthesized (no samples), each the way its original made sound: the 606 as its circuits (60/130 Hz
  bridged-T kick, the six-square "metal" at 245..619 Hz for hats and cymbal); the 707 and 505 as their PCM chain
  (an acoustic drum modelled, held at 25 kHz, cut to 8 bits, the 707's cymbals 6; hats and cymbals enveloped after
  the DAC); the played kits by physical modelling (membrane modes with pitch glide, beater click, snare wires,
  metal and noise cymbals) and a per-kit room of early reflections: FAIRFAX (60s kit, big live room), INDIE (dark,
  mid room), DEAD (damped, dry), CORVAIRE (vintage, long toms), GARAGE (cheap kit, small hard room).
- **SCL > PLAY, STRUM** (`guitar.c`, its neck `guitar_view.c`; a device setting, `gtr_set`): the keys as a guitar, on any
  track that is not a kit. F3..B3 choose the chord's type (as CHRD KEYS, or the track's SCALE keys), C4..B4 its root
  (pressed: fretted and struck, or the pattern starts), C5..F5 the six strings alone (low E to high E). The chord is
  fretted as a hand would on a real neck: the tuning and the capo, the bass on the root, four frets and four
  fingers (or a barre), open strings in the first position (C x32010, G7 320001, Cmaj7 x32000, F 133211); each
  string one voice; a new chord stops only the strings whose fret moved; a type changed under a held root sounds
  as a hammer-on. A downstroke sweeps up from the bass, an upstroke down over the top strings. STRUM: ON, TUNE (STD
  DROP D DADGAD OPEN G OPEN D OPEN E -1/2), CAPO 0..9, SHAPE (OPEN BARRE POWER TOP 4 JAZZ); STRUM 2: PATRN (OFF 1/4
  8THS POP FOLK ROCK FUNK REGGAE BALLAD TRAVIS ARPEG, and LOTO / LOTO 2 in 6/8: a right hand on the clock's 16ths, going on across
  chord changes; the transport running, a 4/4 one keeps the bar's place), SPEED (HUMAN: every stroke its own; TIGHT .. HARP), STROKE (DOWN UP ALT), DAMP (LIFT RING PALM). HOLD
  (CHORD 2) keeps the chord fretted and the pattern going. The view: the neck, the chord's name large, the pattern's strokes as signs (arrows, a cross, the strings picked; a row a beat), the chords it leads to along the foot (the last chord stays shown once let go). PLAY names the chord in NOTES too, and the ARP's picture the one held; outside a seven-note scale the next chords are those of the chord's own key. Each string goes out over MIDI. One list (SCL), the
  neck under it, and on the CHORD page while STRUM is on.
- **CHORD 2 > HOLD** (SCL until CHORD 2; `P_CHOLD`, the old slot 45): as on MiniLab 3, the notes last played
  together keep sounding once let go, until new notes replace them (no stacking) or HOLD goes off. A held chord keeps
  the colour its chord keys gave it, whichever is let go first; the arp goes on over it; drum tracks ignore it. Saved
  with the track, kept when a sound loads; in old files only a 1 reads as ON.
- **GRAIN** (engine 8, after FM6; `eng_grain.c`): a granular engine in the botánica / petalcore spirit. No
  samples in flash: SRC picks a recipe (PETAL soft piano, AHH vowel, BIRDS, DROPS, GLASS, WIND, SEEDS kalimba,
  HALO a pad on C in octaves) and the part synthesizes its 1.2 s source into its own RAM (~53 KB from the pool), 48 samples a
  block (whole in ~0.4 s). Grains: Felucca's GRAIN core (Hann window, shared pool) with POS SIZE DENS PTCH SPRD RAND
  TONE, 4 voices (a chord), 24 grains a part. 12 presets (PETAL CLOUD, PETAL KEYS, BLOOM, AHH CHOIR, VOX CHOPS,
  BIRDSONG, RAINDROPS, GLASS DUST, WIND, SEED BOX, HALO PAD, FROZEN), in the library beside SOFT PIANO and the kits.
  `tests/bruma_grain_demo.c` checks and renders them.
- **No Bluetooth MIDI**: the hertzzz build sets `MELODEE_BLE=0` (the workflow): USB MIDI only; that freed ~46 KB of
  flash (GRAIN needed room: the app body was ~0.5 KB from full).
- **SCALE's own chord keys** (hertzzz 2): in CHRD SCALE the scale already makes each chord major or minor, so the
  seven keys F3..B3 colour it instead, every tone from the scale: **F3 7, F#3 SUS2, G3 9, G#3 SUS4, A3 11, A#3 4THS,
  B3 13**. White keys stack thirds left to right (7 + 9 a ninth chord, 7 + 9 + 11 an eleventh, 7 + 13 a
  thirteenth; alone: add9, add11, the 6); black keys reshape (sus2, sus4, both; 4THS the stacked-fourths voicing).
  A b9 or b13 is left out (its key dark), a natural 11 over a major third and a 7th drops the third (G11 = G F A C).
  Four notes at most, chosen as a player would: root, top extension, 7th, third, the rest, the fifth last. KEYS and
  SCALE+ keep the 6 DIM m7 MIN M7 MAJ 9 layout. Names: m11, 13, maj13, M7#11, m(11), (#11), 13sus ...
- **STRUM HUMAN** (SCL > PLAY, CHORD, STRUM's last value): the chord rolled as a hand plays it, never twice the same:
  most strokes over 14..42 ms, one in four nearly together; uneven gaps; DOWN now and then an upstroke; each press
  its own loudness, each string its own, the first struck and the top voice a little louder. No RAM: a one-byte seed
  per press in the strum's padding, the rest hashed from it (`chord.c`). Velocities go out over MIDI too.
- **MIDI out with the ARP on tracks 1..4**: the arp's notes, one at a time on the track's channel (as MIDI Tracks
  5..8 always did), no longer the chord held; with the ARP off the chord goes out whole.
- **LIST follows what you play**: the chord sounding is filled in its colour wherever it is (Acordes and Iconos jump
  to it; a progression's chord and its chip light).
- **SCL > LIST** (SCL pressed until LIST; `ui_guide.c`): a pocket guide in four tabs (KNOB 1; KNOB 2 or PRESETS
  the row). *Iconos*: what each emotion icon means. *Acordes*: the chords of the track's scale and key, per degree
  the triad, seventh and ninth with the chord keys to hold drawn small (F3..B3, the ones to hold lit). *Jazz* and
  *R&B*: progressions (ii-V-I, turnaround, círculo, bossa, backdoor, tritone sub, minor ii-V-i; neo-soul, slow jam,
  royal road, vamp, soul, gospel, minor groove) spelt in the track's key; a chord outside the scale is marked +
  (play it with CHRD SCALE+ or KEYS).
- **SCL > Notes**: AUTO, # or b. AUTO spells as the key does (flats in F Bb Eb Ab Db major, D G C F Bb Eb minor).
  A device setting (saved with the LIGHTS word). The fonts gained á é í ó ú ñ.
- **The library**: the sound browser lists the drum kits and SOFT PIANO only (`browse.c bruma_lib`; more join by a
  line); power-on tracks 1..3 play SOFT PIANO, track 4 a kit. The other sounds stay in the firmware, hidden, so
  projects and the editor still load them. Build with `-DBRUMA_LIB=0` for Melodee's library and sounds
  (`tests/ui_test.c` runs both ways).
- **FM6 presets F25..F37** (hidden but SOFT PIANO for now): lo-fi bedroom pop (DAISY EP, TAPE FLUTE, JAZZ DX, BEDROOM BS, HYPER PLK, TOY BELL)
  and ambient (MIST PAD, GLASS AIR, SLOW BELLS, DRONE, SHIMMER, DUST KEYS), SOFT PIANO, the main sound; `tests/bruma_presets_demo.c` plays them.
- **The power-on splash**: the Bruma logo rising out of a mist, the hertzzz wordmark, a progress bar.
- **Palettes**: BRUMA (the default: black, flat, one fixed colour per knob) and CLASSIC (white, silver header,
  glossy selection bars).

Code: `firmware/src/chord_keys.c`, `bruma_view.c`, `boot_splash.c`; tools `tools/gen_boot_logo.py`; tests
`tests/chord_test.c`, `tests/hertzzz_view_test.c`, `tests/boot_splash_test.c`.

Building: push to `main` and GitHub Actions (`.github/workflows/ibruma.yml`) builds `bruma.fwsc`; download it
from the run's Artifacts and install it with M-Flasher (hold REC while switching on). Locally: see BUILDING.md.
