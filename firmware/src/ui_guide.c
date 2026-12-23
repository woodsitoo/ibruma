/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 BRÜMA contributors */
/* SCL > LIST (BRÜMA): a pocket guide on a screen of its own, in four tabs (KNOB 1):
 *   Iconos   what each emotion icon of the chord view means (bruma_view.c bv_icon), in its colour
 *   Acordes  the chords of the track's scale and key (ROOT, SCALE): per degree its numeral, the triad, the seventh
 *            and the ninth where the scale has them, each with the chord keys to hold (the seven keys F3..B3 drawn
 *            small, those to hold lit: in CHRD SCALE the root key alone plays the triad, and the keys are SCALE's
 *            own, 7 SUS2 9 SUS4 11 4THS 13; a chord outside the scale shows the KEYS / SCALE+ ones)
 *   Jazz     progressions (ii-V-I, turnarounds, backdoor, tritone substitution, minor ii-V-i, ..)
 *   R&B      neo-soul, slow jam, royal road, gospel, minor groove ..
 * The progressions are written once, by degree, and spelt in the track's key: a major one on the tonic of a major
 * key (on the relative major in a minor one), a minor one on the tonic of a minor key (the relative minor in a major
 * one). A chord with a note outside the scale is marked + (CHRD SCALE+ or KEYS plays it). KNOB 2 / PRESETS the row:
 * the one picked a card, two rows before it and two after, fading (as SCALES). Names follow SCL > NOTES (sharps or
 * flats). The chord sounding on the track (chord_last, while a key, the arp or MIDI holds it) is lit wherever it is in
 * the guide: Acordes and Iconos jump to its row when a new one is played (the knob still scrolls), its cell is
 * filled in its colour; in a progression its chord too, and its chip in the rows. Included by ui_draw.c, after ui_graph.c (bruma_view.c: the icons, colours, numerals) */
#define GD_BODY_Y 32
#define GD_ROW 28
#define GD_CARD 92
enum { GT_ICONS, GT_CHORDS, GT_JAZZ, GT_RNB, GT_N };
static const char *const GT_NAME[GT_N] = {"Iconos", "Acordes", "Jazz", "R&B"};
static struct { uint8_t tab, row[GT_N], gen; uint32_t top, list; } gd;

/* chord shapes: bit i = i semitones above the root (a 9 as bit 2; with four notes at most the fifth goes first) */
#define GM_MAJ 0x091u
#define GM_MIN 0x089u
#define GM_DIM 0x049u
#define GM_AUG 0x111u
#define GM_5 0x081u
#define GM_SUS 0x0A1u
#define GM_MAJ7 0x891u
#define GM_MAJ9 0x815u
#define GM_DOM7 0x491u
#define GM_DOM9 0x415u
#define GM_M7 0x489u
#define GM_M9 0x40Du
#define GM_M7B5 0x449u
#define GM_M6 0x289u
#define GM_9SUS 0x425u

static const struct { const char *word, *kinds, *what; uint16_t m; } GD_ICON[] = {
    {"Alegr\xED" "a", "MAJ", "Mayor: luminoso, estable", GM_MAJ},
    {"Melancol\xED" "a", "MIN", "Menor: triste, nost\xE1lgico", GM_MIN},
    {"Tensi\xF3n", "DIM", "Disminuido: inestable", GM_DIM},
    {"Misterio", "AUG", "Aumentado: flota, extra\xF1o", GM_AUG},
    {"Empuje", "7", "Dominante: pide resolver", GM_DOM7},
    {"Ternura", "maj7 \xB7 m7", "S\xE9ptimas: suave, c\xE1lido", GM_MAJ7},
    {"Abierto", "SUS", "Suspendido: aire, espera", GM_SUS},
    {"Fuerza", "5", "Quinta: s\xF3lido, sin color", GM_5},
};

typedef struct { int8_t off; uint16_t m; } gch_t;           /* semitones above the progression's tonic, its shape */
typedef struct { const char *name; uint8_t minor, n; gch_t c[5]; } gprog_t;
static const gprog_t GD_JAZZ[] = {
    {"ii-V-I", 0, 3, {{2, GM_M9}, {7, GM_DOM9}, {0, GM_MAJ9}}},
    {"Turnaround", 0, 4, {{0, GM_MAJ7}, {9, GM_M7}, {2, GM_M7}, {7, GM_DOM7}}},
    {"C\xEDrculo", 0, 5, {{4, GM_M7}, {9, GM_DOM7}, {2, GM_M7}, {7, GM_DOM7}, {0, GM_MAJ7}}},
    {"Bossa", 0, 4, {{0, GM_MAJ7}, {2, GM_DOM7}, {2, GM_M7}, {7, GM_DOM7}}},
    {"Backdoor", 0, 3, {{5, GM_M7}, {10, GM_DOM7}, {0, GM_MAJ7}}},
    {"Tritono sub", 0, 3, {{2, GM_M9}, {1, GM_DOM7}, {0, GM_MAJ9}}},
    {"ii-V-i menor", 1, 3, {{2, GM_M7B5}, {7, GM_DOM7}, {0, GM_M9}}},
};
static const gprog_t GD_RNB[] = {
    {"Neo-soul", 0, 4, {{0, GM_MAJ9}, {9, GM_M9}, {2, GM_M9}, {7, GM_9SUS}}},
    {"Slow jam", 0, 4, {{5, GM_MAJ7}, {4, GM_M7}, {2, GM_M7}, {0, GM_MAJ7}}},
    {"Royal road", 0, 4, {{5, GM_MAJ7}, {7, GM_DOM7}, {4, GM_M7}, {9, GM_M7}}},
    {"Vamp", 0, 2, {{0, GM_MAJ9}, {5, GM_MAJ9}}},
    {"Soul", 0, 4, {{5, GM_MAJ7}, {4, GM_DOM7}, {9, GM_M7}, {0, GM_DOM7}}},
    {"Gospel", 0, 3, {{5, GM_MAJ7}, {5, GM_M6}, {0, GM_MAJ7}}},
    {"Groove menor", 1, 4, {{0, GM_M9}, {5, GM_M9}, {10, GM_DOM9}, {3, GM_MAJ7}}},
};

static uint32_t gd_mask(const track_t *t)                    /* the scale's notes (CHR: major, as DIA) */
{
    uint32_t m = scale_mask(t);
    return m == 0xFFFu || !m ? SCALE_MASK[1] : m;
}
static int gd_minor_key(const track_t *t)
{
    uint32_t m = gd_mask(t);
    return ((m >> 3) & 1u) && !((m >> 4) & 1u);
}
static uint32_t gd_count(const track_t *t)
{
    uint32_t m = gd_mask(t), n = 0;
    for (; m; m &= m - 1u) n++;
    return n;
}
static uint32_t gd_rows(uint32_t tab)
{
    return tab == GT_ICONS ? NELEM(GD_ICON) : tab == GT_CHORDS ? gd_count(TSEL) : tab == GT_JAZZ ? NELEM(GD_JAZZ)
                                                                                                  : NELEM(GD_RNB);
}
/* every note of shape m on pitch class root (0..11) is in the scale */
static int gd_in_scale(const track_t *t, uint32_t root, uint32_t m)
{
    uint32_t sm = gd_mask(t), i, pc;
    for (i = 0; i < 12u; i++)
        if ((m >> i) & 1u) {
            pc = (root + i + 1200u - (uint32_t)t->p[P_ROOT]) % 12u;
            if (!((sm >> pc) & 1u)) return 0;
        }
    return 1;
}
/* the chord keys (bit: CSEL_*, chord_keys.c) that play shape m on root (a MIDI note) in CHRD SCALE: the type keys
 * only where the scale's own triad there is another (or root is outside it), then the extensions */
/* CHRD SCALE's keys for shape m (chord_keys.c BRÜMA 2: 7 SUS2 9 SUS4 11 4THS 13; the scale gives the third) */
static uint32_t gd_keys_scale(uint32_t m)
{
    uint32_t k = 0, has3 = (m >> 3 | m >> 4) & 1u, sev = (m >> 10 | m >> 11) & 1u;
    if (sev) k |= 1u << CSS_7;
    if ((m >> 9) & 1u && !((m >> 6) & 1u && (m >> 3) & 1u)) k |= 1u << CSS_13;
    if (has3) {
        if ((m >> 2) & 1u) k |= 1u << CSS_9;
        if ((m >> 5) & 1u || ((m >> 6) & 1u && (m >> 7) & 1u)) k |= 1u << CSS_11;
    } else if ((m >> 5) & 1u && sev && (m >> 2) & 1u) {
        k |= 1u << CSS_9 | 1u << CSS_11;                 /* (G11: 7 9 11, no third) */
    } else {
        if ((m >> 5) & 1u) k |= 1u << CSS_SUS4;
        if ((m >> 2) & 1u) k |= 1u << CSS_SUS2;
    }
    return k;
}
static uint32_t gd_keys(const track_t *t, int32_t root, uint32_t m)
{
    if (gt_on(t)) {                                      /* STRUM's own (guitar.c): the fewest that make it */
        uint32_t s, best = 0, few = 9, c, i;
        for (s = 0; s < 128u; s++) {
            int32_t q = root < 0 ? 60 : root, iv[CHORD_MAX + 1u];
            uint32_t have = 0, n;
            if ((s >> GTK_BAR) & 1u) continue;
            for (c = 0, i = 0; i < 7u; i++) c += (s >> i) & 1u;
            if (c >= few || (root < 0 && !((s >> GTK_MIN | s >> GTK_MAJ) & 1u) && (m & 0x018u))) continue;
            n = gt_tones(t, s, &q, iv);
            for (i = 0; i < n; i++) have |= 1u << ((uint32_t)iv[i] % 12u);
            if (have == m && q == (root < 0 ? 60 : root)) best = s, few = c;
        }
        return best;
    }
    if (t->p[P_CHRD] == CH_SCALE && (root < 0 || gd_in_scale(t, (uint32_t)root % 12u, m)))
        return gd_keys_scale(m);                         /* (outside the scale: SCALE+ / KEYS, below) */
    {
    uint32_t k = 0, type, has3 = (m >> 3) & 1u, has4 = (m >> 4) & 1u, b5 = (m >> 6) & 1u, s5 = (m >> 8) & 1u;
    uint32_t mf = m & 0x1C0u, dm = 0, n, i;
    int32_t q = root, iv[CHORD_MAX + 1u];
    if (has4 && s5 && !((m >> 7) & 1u)) type = 1u << CSEL_DIM | 1u << CSEL_MAJ;   /* aug */
    else if (has3 && b5 && !((m >> 7) & 1u)) type = 1u << CSEL_DIM;
    else if (has3) type = 1u << CSEL_MIN;
    else if (has4) type = 1u << CSEL_MAJ;
    else if ((m >> 5) & 1u) type = 1u << CSEL_MIN | 1u << CSEL_MAJ;            /* sus4 */
    else type = 1u << CSEL_DIM | 1u << CSEL_MIN | 1u << CSEL_MAJ;              /* power */
    k = type;
    if (root >= 0 && (has3 || has4)) {                  /* the scale's own triad there: the root key alone */
        n = chord_dia_tones(t, CH_DIA3, &q, iv);
        for (i = 0; i < n; i++) dm |= 1u << ((uint32_t)iv[i] % 12u);
        if (!mf) mf = 0x080u;                           /* (a ninth chord drops its fifth: a perfect one) */
        if (q == root && (dm & 0x018u) == (m & 0x018u) && (dm & 0x1C0u) == mf) k = 0;
    }
    if ((m >> 10) & 1u) k |= 1u << CSEL_M7;
    if ((m >> 11) & 1u) k |= 1u << CSEL_MAJ7;
    if ((m >> 2) & 1u) k |= 1u << CSEL_9;
    if ((m >> 9) & 1u) k |= 1u << CSEL_6;               /* (dim7: DIM + 6) */
    return k;
    }
}
/* the seven chord keys F3..B3 drawn small at (x, y) (28 x 14), the keys in k lit in colour c */
static int32_t gd_minikeys(int32_t x, int32_t y, uint32_t k, uint16_t c, uint16_t bg)
{
    static const uint8_t WHITE[4] = {CSEL_6, CSEL_M7, CSEL_MAJ7, CSEL_9}, BLACK[3] = {CSEL_DIM, CSEL_MIN, CSEL_MAJ};
    uint16_t off = ux_mix(bg, T_TEXT, 30), line = ux_mix(bg, T_TEXT, 12);
    uint32_t i;
    for (i = 0; i < 4u; i++)
        cv_rect(x + (int32_t)i * 7, y, 6, 14, (k >> WHITE[i]) & 1u ? c : off);
    for (i = 0; i < 3u; i++) {
        cv_rect(x + 4 + (int32_t)i * 7, y - 1, 5, 9, bg);
        cv_rect(x + 5 + (int32_t)i * 7, y, 3, 8, (k >> BLACK[i]) & 1u ? c : line);
    }
    return x + 28;
}
/* a progression's tonic (a pitch class) in the track's key */
static uint32_t gd_tonic(const track_t *t, const gprog_t *p)
{
    int mk = gd_minor_key(t);
    uint32_t r = (uint32_t)((t->p[P_ROOT] % 12 + 12) % 12);
    return (r + (mk == (int)p->minor ? 0u : mk ? 3u : 9u)) % 12u;
}
static const gprog_t *gd_prog(uint32_t tab, uint32_t i)
{
    return tab == GT_JAZZ ? &GD_JAZZ[i % NELEM(GD_JAZZ)] : &GD_RNB[i % NELEM(GD_RNB)];
}
/* degree d's chords: the triad, the seventh, the ninth (0: none in the scale) -> their root (MIDI, octave 4) */
static int32_t gd_degree(const track_t *t, uint32_t d, uint32_t *m3, uint32_t *m7, uint32_t *m9)
{
    uint32_t sm = gd_mask(t), pc, c = 0, n, i;
    int32_t q, iv[CHORD_MAX + 1u], root;
    for (pc = 0; pc < 12u; pc++) if (((sm >> pc) & 1u) && c++ == d) break;
    root = 60 + t->p[P_ROOT] % 12 + (int32_t)pc;
    q = root; n = chord_dia_tones(t, CH_DIA3, &q, iv);
    for (*m3 = 0, i = 0; i < n; i++) *m3 |= 1u << ((uint32_t)iv[i] % 12u);
    q = root; n = chord_dia_tones(t, CH_DIA7, &q, iv);
    for (*m7 = 0, i = 0; i < n; i++) *m7 |= 1u << ((uint32_t)iv[i] % 12u);
    if (n < 4u || (*m7 & 0x0FFu) == *m3) *m7 = n < 4u ? 0u : *m7;
    *m9 = 0;
    if (*m7 && gd_in_scale(t, (uint32_t)root, 0x004u) && ((*m3 >> 3) & 1u || (*m3 >> 4) & 1u)) {
        *m9 = (*m7 | 0x004u) & ~0x080u;                                   /* (four notes: the fifth goes) */
        if ((*m9 >> 6) & 1u) *m9 = 0;                                     /* (m9b5: not one to suggest) */
    }
    return root;
}

/* the chord sounding on the track: 1 and its root (MIDI) and shape, 0 when nothing sounds (as the chord view) */
static int gd_now(const track_t *t, int32_t *root, uint32_t *m)
{
    uint32_t k = trk_index(t), i, on = 0;
    for (i = 0; i < NVOICE; i++) on |= t->v[i].active && t->v[i].gate;
    for (i = 0; i < 4u; i++) on |= live_held[k][i] != 0u;
    on |= t->nheld != 0u || t->arp_note != 0u;
    if (!on || !chord_last[k].n) return 0;
    *root = chord_last[k].root;
    *m = chord_last[k].mask;
    return 1;
}
static int gd_is_now(const track_t *t, int32_t root, uint32_t m)   /* that chord is the one sounding */
{
    int32_t r;
    uint32_t mm;
    return gd_now(t, &r, &mm) && (r - root + 1200) % 12 == 0 && mm == m;
}

/* a chord cell: its name in its emotion's colour, its numeral, the keys to hold (x the cell's left, w its width) */
static void gd_cell(const track_t *t, int32_t x, int32_t y, int32_t w, int32_t root, uint32_t m, uint16_t bg, int marks)
{
    char nm[12], rn[10];
    uint32_t count, pc = (uint32_t)(root + 1200 - t->p[P_ROOT]) % 12u;
    int32_t d = bv_degree(t, (uint32_t)root, &count), out = !gd_in_scale(t, (uint32_t)root % 12u, m);
    uint16_t c = bv_emotion(m);
    const aafont_t *lf = TY_LB;
    if (gd_is_now(t, root, m)) {                        /* sounding now: the cell filled in its colour */
        uint16_t fill = ux_mix(bg, c, 26);
        cv_rrect(x - 5, y - 12, w - 1, marks ? 52 : 34, 6, fill, bg);
        bg = fill;
    }
    chord_name(nm, (uint32_t)root, m);
    if (out && marks) str_cpy(nm + str_len(nm), "+", 2);
    cv_free_text(x, ty_y(y, lf), lf, nm, c, bg, w);
    if (marks) {
        bv_roman(rn, d, m, pc);
        cv_free_text(x, ty_y(y + 18, lf), lf, rn, ux_mix(bg, T_TEXT, 55), bg, w - 2);
    }
    gd_minikeys(x, y + (marks ? 30 : 13), gd_keys(t, root, m), c, bg);
}

static void gd_row(const track_t *t, uint32_t tab, uint32_t i, int32_t y, int32_t h, int card, uint32_t fade)
{
    const aafont_t *tf = TY_TX, *lf = TY_LB;
    uint16_t bg = card ? ux_mix(T_BG, T_THEME, 14) : T_BG, ink = card ? T_TEXT : ux_mix(T_BG, T_TEXT, fade);
    char b[40];
    int32_t cy = y + (card ? 16 : h / 2);
    if (card) cv_rrect(BOX_X, y, BOX_W, h - 2, 8, bg, T_BG);
    if (tab == GT_ICONS) {
        uint32_t m = GD_ICON[i].m;
        uint16_t c = card ? bv_emotion(m) : ux_mix(T_BG, bv_emotion(m), fade);
        bv_icon(bv_kind(m), 22, cy, c, bg);
        cv_free_text(42, ty_y(cy, tf), tf, GD_ICON[i].word, ink, bg, 120);
        cv_text_r(230, ty_y(cy, lf), lf, GD_ICON[i].kinds, card ? c : ux_mix(T_BG, T_TEXT, fade * 2 / 3), bg);
        if (card) {
            cv_free_text(12, ty_y(y + 44, lf), lf, GD_ICON[i].what, ux_mix(bg, T_TEXT, 75), bg, 218);
            /* the shape's own keys: what to hold for it (on the root) */
            cv_free_text(12, ty_y(y + 70, lf), lf, "teclas", ux_mix(bg, T_TEXT, 50), bg, 60);
            gd_minikeys(70, y + 63, gd_keys(t, -1, m), c, bg);
        }
        return;
    }
    if (tab == GT_CHORDS) {
        uint32_t m3, m7, m9, count, show;
        int32_t root = gd_degree(t, i, &m3, &m7, &m9), d = bv_degree(t, (uint32_t)root, &count);
        char rn[10];
        show = m9 ? m9 : m7 ? m7 : m3;
        bv_roman(rn, d, m7 ? m7 : m3, (uint32_t)(root + 1200 - t->p[P_ROOT]) % 12u);
        if (!card) {
            uint16_t c = ux_mix(T_BG, bv_emotion(show), fade);
            {
                int32_t r;
                uint32_t mm;
                if (gd_now(t, &r, &mm) && (r - root + 1200) % 12 == 0) cv_disc(6, cy, 6, bv_emotion(mm), 0);
            }
            cv_free_text(12, ty_y(cy, lf), lf, rn, ux_mix(T_BG, T_TEXT, fade * 2 / 3), T_BG, 44);
            bv_icon(bv_kind(m7 ? m7 : m3), 66, cy, c, T_BG);
            chord_name(b, (uint32_t)root, m3);
            cv_free_text(84, ty_y(cy, tf), tf, b, ink, T_BG, 64);
            if (m7) { chord_name(b, (uint32_t)root, m7); cv_free_text(150, ty_y(cy, lf), lf, b, c, T_BG, 80); }
            return;
        }
        cv_free_text(12, ty_y(cy, tf), tf, rn, T_TEXT, bg, 60);
        bv_icon(bv_kind(m7 ? m7 : m3), 76, cy, bv_emotion(m7 ? m7 : m3), bg);
        cv_text_r(230, ty_y(cy, lf), lf, d == 0 ? "t\xF3nica" : "", ux_mix(bg, T_TEXT, 55), bg);
        gd_cell(t, 12, y + 42, 72, root, m3, bg, 0);
        if (m7) gd_cell(t, 86, y + 42, 72, root, m7, bg, 0);
        if (m9) gd_cell(t, 160, y + 42, 72, root, m9, bg, 0);
        return;
    }
    {
        const gprog_t *p = gd_prog(tab, i);
        uint32_t tonic = gd_tonic(t, p), k, out = 0;
        int32_t w = 218 / (int32_t)p->n, x;
        if (!card) {
            int32_t at = 12;
            cv_free_text(12, ty_y(cy, tf), tf, p->name, ink, T_BG, 126);
            for (k = 0, at = 146; k < p->n && at < 226; k++) {          /* the chords' colours: the arc, in short */
                int32_t rt = 60 + (int32_t)((tonic + (uint32_t)p->c[k].off) % 12u), now = gd_is_now(t, rt, p->c[k].m);
                cv_rrect(at, cy - (now ? 6 : 4), 14, now ? 12 : 8, 3, now ? bv_emotion(p->c[k].m) :
                         ux_mix(T_BG, bv_emotion(p->c[k].m), fade), T_BG);
                at += 18;
            }
            return;
        }
        cv_free_text(12, ty_y(cy, tf), tf, p->name, T_TEXT, bg, 150);
        for (k = 0; k < p->n; k++)
            out |= (uint32_t)!gd_in_scale(t, (tonic + (uint32_t)p->c[k].off) % 12u, p->c[k].m);
        if (out) cv_text_r(230, ty_y(cy, lf), lf, "+ SCALE+", T_ACCENT, bg);
        else cv_text_r(230, ty_y(cy, lf), lf, p->minor ? "menor" : "mayor", ux_mix(bg, T_TEXT, 55), bg);
        {   /* the columns as wide as their names (the mini keys at least), the room left shared out */
            int32_t ws[5], total = 0, spare;
            for (k = 0; k < p->n; k++) {
                int32_t root = 60 + (int32_t)((tonic + (uint32_t)p->c[k].off) % 12u);
                char nm[14];
                chord_name(nm, (uint32_t)root, p->c[k].m);
                if (!gd_in_scale(t, (uint32_t)root % 12u, p->c[k].m)) str_cpy(nm + str_len(nm), "+", 2);
                ws[k] = text_w(lf, nm) + 2;
                if (ws[k] < 30) ws[k] = 30;
                total += ws[k];
            }
            spare = (224 - total) / (int32_t)p->n;
            for (k = 0, x = 10; k < p->n; k++) {
                int32_t root = 60 + (int32_t)((tonic + (uint32_t)p->c[k].off) % 12u), cw = spare >= 0 ? ws[k] + spare : w;
                gd_cell(t, x, y + 38, cw, root, p->c[k].m, bg, 1);
                x += cw;
            }
        }
    }
}

static void guide_edit(uint32_t slot, int32_t steps)       /* KNOB 1 the tab, KNOB 2 (and PRESETS) the row */
{
    if (slot == 0u) {
        gd.tab = (uint8_t)clamp((int32_t)gd.tab + (steps > 0 ? 1 : -1), 0, GT_N - 1);
    } else if (slot == 1u) {
        int32_t n = (int32_t)gd_rows(gd.tab);
        gd.row[gd.tab] = (uint8_t)clamp((int32_t)gd.row[gd.tab] + steps, 0, n > 0 ? n - 1 : 0);
    }
}

static void guide_draw(void)
{
    const track_t *t = TSEL;
    uint32_t tab = gd.tab % GT_N, n = gd_rows(tab), row = gd.row[tab], sig, i;
    int message = ui.msg_t && !head_toast(BPM_X + BPM_W + 6);
    const aafont_t *tf = TY_TX, *lf = TY_LB;
    char b[32];
    {   /* a new chord played: Acordes to its degree, Iconos to its kind */
        int32_t r;
        uint32_t mm, cnt;
        if (gd_now(t, &r, &mm) && chord_last[trk_index(t)].gen != gd.gen) {
            int32_t d = bv_degree(t, (uint32_t)r, &cnt);
            gd.gen = chord_last[trk_index(t)].gen;
            if (tab == GT_CHORDS && d >= 0 && gd_mask(t) == scale_mask(t)) gd.row[tab] = (uint8_t)d;
            if (tab == GT_ICONS) gd.row[tab] = (uint8_t)bv_kind(mm);
            row = gd.row[tab];
        }
    }
    if (row >= n) row = gd.row[tab] = (uint8_t)(n ? n - 1u : 0u);
    if (ui.force) {
        lcd_fill(0, 0, 240, 240, T_BG);
        gd.top = gd.list = 0;
    }
    sig = tab * 7u + (uint32_t)t->p[P_ROOT] * 31u + (uint32_t)t->p[P_SCALE] * 1031u + song.sel * 131u + ux.gen * 977u +
          ux.pal * 31u + (uint32_t)note_flats() * 7919u + 1u + (message ? str_hash(3u, ui.msg) : 0u);
    if (head_shared_status()) {
        draw_head();
    } else if (sig != gd.top) {                         /* the numeral, the tab, the key; the tabs as dots */
        char d[2] = {(char)('1' + song.sel % NTRK), 0};
        int32_t cy = H_HEAD / 2, x;
        gd.top = sig;
        cv_begin(240, H_HEAD, T_BG);
        cv_rrect(4, cy - 11, 22, 22, 6, T_THEME, T_BG);
        cv_text_c(15, ty_y(cy, lf), lf, d, T_INK, T_THEME);
        x = cv_text_on(34, ty_y(cy, tf), tf, message ? ui.msg : GT_NAME[tab], message ? T_ACCENT : T_THEME, T_BG);
        if (!message) {
            for (i = 0; i < GT_N; i++)
                cv_disc(x + 10 + (int32_t)i * 9, cy, 5, i == tab ? T_THEME : T_DIM, 0);
            if (tab != GT_ICONS) {
                str_cpy(b, N_NOTE[(t->p[P_ROOT] % 12 + 12) % 12], 4);
                str_cpy(b + str_len(b), gd_minor_key(t) ? " menor" : " mayor", 8);
                cv_text_r(236, ty_y(cy, lf), lf, b, T_MID, T_BG);
            }
        }
        cv_blit(0, 0);
    }
    sig = tab * 7u + row * 3001u + n * 40503u + (uint32_t)t->p[P_ROOT] * 31u + (uint32_t)t->p[P_SCALE] * 1031u +
          ux.gen * 977u + ux.pal * 31u + (uint32_t)note_flats() * 7919u;
    {
        int32_t r;
        uint32_t mm;
        if (gd_now(t, &r, &mm)) sig += (uint32_t)r * 2654435761u + mm * 40503u + 7u;   /* (what sounds) */
    }
    if (sig != gd.list) {                               /* two rows, the card, two rows */
        int32_t top, h = 240 - GD_BODY_Y - 2;
        gd.list = sig;
        for (top = 0; top < h; top += 124) {            /* (in two slices: a canvas holds 124 rows) */
            int32_t sh = h - top < 124 ? h - top : 124;
            for (uint32_t band = 0; band < (uint32_t)sh; band += CV_MAX / 240u) {
                int32_t dd;
                cv_begin_band(240, (uint32_t)sh, T_BG, band);
                cv_oy = -top;
                for (dd = -2; dd <= 2; dd++) {
                    int32_t at = (int32_t)row + dd, y;
                    if (at < 0 || at >= (int32_t)n) continue;
                    y = dd < 0 ? (dd + 2) * GD_ROW : dd == 0 ? 2 * GD_ROW : 2 * GD_ROW + GD_CARD + (dd - 1) * GD_ROW;
                    gd_row(t, tab, (uint32_t)at, y, dd ? GD_ROW : GD_CARD, !dd, dd == 1 || dd == -1 ? 78u : 42u);
                }
                if (n > 1u) {                               /* where it is */
                    int32_t th = 24, ty = (int32_t)row * (h - th) / (int32_t)(n - 1u);
                    cv_rect(238, 0, 2, h, T_LINE);
                    cv_rect(238, ty, 2, th, T_THEME);
                }
                cv_oy = 0;
                cv_blit_band(0, (uint32_t)(GD_BODY_Y + top));
            }
        }
    }
}
