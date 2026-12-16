/*
 * ReplicantX0X - portable DSP core
 * rx_gen.c : pattern library and generators (see rx_gen.h).
 *
 * Acid presets 0..7 are the factory lines of Replicant303, 8..11 the
 * high counter-lines used by ACID 2 in the demo song.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "rx_gen.h"
#include <string.h>

/* ================================================================ rng */
uint32_t rx_gen_rand(uint32_t* s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static int rnd(uint32_t* s, int n) { return (int)(rx_gen_rand(s) % (uint32_t)n); }
static int chance(uint32_t* s, int pct) { return rnd(s, 100) < pct; }

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* ================================================================ acid presets */
typedef struct {
    const char* name;
    int notes[16];
    const char* acc;   /* 'x' = accent  */
    const char* sld;   /* 'x' = slide   */
    const char* gate;  /* '.' = rest    */
} acid_line;

static const acid_line acid_lines[] = {
    /* Replicant303 factory lines */
    { "AMBER LINE", { 36,36,48,36,39,36,43,36,36,48,36,39,36,43,36,36 },
      ".x....x...x.....", "....x...x.......", "xxx.xxxxxxx.xxxx" },
    { "LOW PUMP", { 24,24,36,24,27,24,31,24,24,36,24,27,31,24,24,24 },
      ".x...x...x...x..", "..x.......x.....", "xxxxxxx.xxxxxxx." },
    { "OCTAVE BOUNCE", { 36,48,36,43,36,48,39,36,36,43,48,36,39,36,43,36 },
      ".x.x.x.x.x.x.x.x", "..x...x...x...x.", "xxxxxxxxxxxxxxxx" },
    { "SUB ROLL", { 24,36,24,31,24,36,27,24,31,36,24,27,24,31,36,24 },
      "x...x...x...x...", ".x...x...x...x..", "xxxxxx.xxxxxxx.x" },
    { "MINOR WALK", { 36,36,39,36,43,36,46,43,36,36,39,43,36,36,31,36 },
      "...x...x...x...x", "....x.......x...", "x.xxxxxxx.xxxxxx" },
    { "HIGH SQUELCH", { 48,36,48,39,48,43,48,36,46,36,46,39,43,39,36,36 },
      "x.x...x.x...x.x.", "..x...x...x...x.", "xxxx.xxxxxxx.xxx" },
    { "DEEP STAB", { 24,27,24,36,24,31,27,24,36,24,27,31,24,27,24,24 },
      ".x...x...x...x..", "...x...x...x...x", "xx.xxxxxxx.xxxxx" },
    { "LAST REPLICANT", { 36,31,36,43,36,31,39,36,36,31,36,43,46,43,39,36 },
      "x..x..x..x..x..x", ".x...x...x...x..", "xxxxxxx.xxxxxx.x" },
    /* counter lines (ACID 2 in the demo) */
    { "HI ARP", { 60,67,72,67,63,67,70,67,60,67,72,67,63,67,75,67 },
      "x.......x.......", "........x.......", "x.xx.xx.x.xx.xx." },
    { "DESCENT", { 72,72,70,67,63,63,67,70,72,72,75,72,70,67,63,60 },
      "x...x...x...x...", ".x.x...x.x.x...x", "xx.xxx.xxx.xxxxx" },
    { "MID PULSE", { 48,60,48,58,48,55,48,51,48,60,48,58,48,55,51,53 },
      "x..x..x..x..x..x", "........x.......", "xxxxxxxxxxxxxxxx" },
    { "RISER", { 67,67,67,70,72,72,70,67,63,63,63,67,70,70,72,75 },
      "x.......x.......", "..x.x.x...x.x.x.", "x.xxxxxxx.xxxxxx" },
    /* extra */
    { "PHRYGIAN RUN", { 36,37,36,39,36,37,43,36,36,37,48,36,39,37,36,31 },
      "x...x..x....x..x", ".x.....x...x....", "xxxxxxxxx.xxxxxx" },
    { "SLIDE CHAIN", { 36,39,43,46,48,46,43,39,36,39,43,48,51,48,43,36 },
      "x.......x.......", "xxx.xxx.xxx.xxx.", "xxxxxxxxxxxxxxxx" },
    { "OFFBEAT ROLL", { 36,36,36,48,36,36,36,46,36,36,36,48,36,36,43,39 },
      "..x...x...x...x.", "...x.......x....", ".xxx.xxx.xxx.xxx" },
    { "QUESTION", { 36,36,48,36,46,36,39,41,36,36,48,36,46,43,41,39 },
      "x.....x.x.....x.", "......x.......xx", "x.xxx.xxx.xxx.xx" },
};

#define N_ACID ((int)(sizeof(acid_lines) / sizeof(acid_lines[0])))

int rx_gen_acid_preset_count(void) { return N_ACID; }

const char* rx_gen_acid_preset_name(int i)
{
    return acid_lines[clampi(i, 0, N_ACID - 1)].name;
}

void rx_gen_acid_preset(rx_acid_pattern* pat, int i, int key)
{
    const acid_line* l = &acid_lines[clampi(i, 0, N_ACID - 1)];
    int s;
    key = clampi(key, 0, 11);
    rx_acid_pattern_clear(pat);
    for (s = 0; s < 16; ++s) {
        uint8_t f = 0;
        if (l->gate[s] != '.') f |= RX_STEP_GATE;
        if (l->acc[s] == 'x')  f |= RX_STEP_ACCENT;
        if (l->sld[s] == 'x')  f |= RX_STEP_SLIDE;
        pat->step[s].note = (uint8_t)clampi(l->notes[s] + key, RX_ACID_NOTE_MIN, RX_ACID_NOTE_MAX);
        pat->step[s].flags = f;
    }
}

/* ================================================================ drum presets */
typedef struct {
    int voice;
    const char* steps; /* '.' off, 'x' on, 'X' accent, 'f' flam */
} drum_row;

typedef struct {
    const char* name;
    drum_row rows[8];
} drum_groove;

static const drum_groove grooves[] = {
    /* 0..7: demo song grooves */
    { "FOUR FLOOR", {
        { RX_BD, "X...x...X...x..." }, { RX_CH, "..x...x...x...x." }, { RX_CP, "....X.......X..." } } },
    { "CLASSIC HOUSE", {
        { RX_BD, "X...x...X...x..." }, { RX_CP, "....X.......X..." }, { RX_OH, "..X...X...X...X." },
        { RX_CH, "xx.xxx.xxx.xxx.x" }, { RX_RS, "...x.......x...." } } },
    { "DETROIT", {
        { RX_BD, "X...X...X...X..." }, { RX_SD, "....x.......x..x" }, { RX_CH, "x.x.x.x.x.x.x.x." },
        { RX_OH, "..x...x...x...x." }, { RX_RC, "x...x...x...x..." } } },
    { "HARD TECHNO", {
        { RX_BD, "X...X...X...X..x" }, { RX_CH, "xXx.xXx.xXx.xXx." }, { RX_OH, "..X...X...X...X." },
        { RX_CP, "....X.......X..." }, { RX_LT, "......x.......x." }, { RX_RS, ".x.....x.x......" } } },
    { "ACID JACK", {
        { RX_BD, "X...x..xX...x..." }, { RX_SD, "....x..f....x..." }, { RX_CH, "XxXxXxXxXxXxXxXx" },
        { RX_CP, "....X.......X..." } } },
    { "BREAKS", {
        { RX_BD, "X.x.......X.x..." }, { RX_SD, "....X..x.x..X..." }, { RX_CH, "x.x.x.x.x.x.x.x." },
        { RX_OH, "..............X." } } },
    { "ELECTRO", {
        { RX_BD, "X......X..X....." }, { RX_SD, "....X.......X..." }, { RX_CH, "xxXxxxXxxxXxxxXx" },
        { RX_CP, "............X..." }, { RX_CC, "X..............." } } },
    { "FILL", {
        { RX_BD, "X...X...X...X.XX" }, { RX_SD, "....x...x.x.fXXX" }, { RX_LT, "........x...x..." },
        { RX_MT, "......x...x....." }, { RX_HT, ".....x...x......" }, { RX_CH, "x.x.x.x.x.x....." } } },
    /* 8..: extra library */
    { "MINIMAL", {
        { RX_BD, "X...X...X...X..." }, { RX_RS, "......x.....x..x" }, { RX_CH, "..x...x...x...x." },
        { RX_CP, "............X..." } } },
    { "ROLLING TECHNO", {
        { RX_BD, "X...X...X...X..." }, { RX_LT, "..x.x..x..x.x..x" }, { RX_CH, "xxXxxxXxxxXxxxXx" },
        { RX_OH, "..X...X...X...X." }, { RX_RC, "x.x.x.x.x.x.x.x." } } },
    { "TRANCE", {
        { RX_BD, "X...X...X...X..." }, { RX_OH, "..X...X...X...X." }, { RX_CP, "....X.......X..." },
        { RX_CH, "x.x.x.x.x.x.x.x." }, { RX_RC, "....x.......x..." } } },
    { "DUB TECHNO", {
        { RX_BD, "X...X...X...X..." }, { RX_RS, "...x..x....x..x." }, { RX_CH, "x.xxx.xxx.xxx.xx" },
        { RX_OH, "..x.......x....." } } },
    { "TRIBAL", {
        { RX_BD, "X...X...X...X..." }, { RX_LT, "x..x..x...x..x.." }, { RX_MT, "..x....x..x....x" },
        { RX_HT, ".x...x.....x.x.." }, { RX_RS, "....x.......x..." }, { RX_CH, "x.x.x.x.x.x.x.x." } } },
    { "INDUSTRIAL", {
        { RX_BD, "X..xX..xX..xX.xx" }, { RX_SD, "....X.......X..." }, { RX_CP, "....X..x....X..x" },
        { RX_CH, "XxxXxxXxXxxXxxXx" }, { RX_CC, "X..............." } } },
    { "EBM", {
        { RX_BD, "X.x.X.x.X.x.X.x." }, { RX_SD, "....X.......X..." }, { RX_CH, "..x...x...x...x." },
        { RX_CP, "....X.......X..." } } },
    { "GARAGE 2STEP", {
        { RX_BD, "X.....x...x....." }, { RX_SD, "....X.......X..." }, { RX_CH, "x.xxx.x.x.xxx.x." },
        { RX_RS, "...x......x..x.." }, { RX_OH, "..............x." } } },
    { "DISCO", {
        { RX_BD, "X...x...X...x..." }, { RX_SD, "....X.......X..." }, { RX_OH, "..X...X...X...X." },
        { RX_CH, "x.x.x.x.x.x.x.x." }, { RX_CP, "....x.......x..." } } },
    { "HIP HOP", {
        { RX_BD, "X......x..X....." }, { RX_SD, "....X.......X..." }, { RX_CH, "x.x.x.x.x.x.x.x." },
        { RX_OH, "..............x." } } },
    { "MIAMI BASS", {
        { RX_BD, "X......X..X...X." }, { RX_CP, "....X.......X..." }, { RX_CH, "xxxxxxxxxxxxxxxx" },
        { RX_RS, "..x.......x....." } } },
    { "JUNGLE", {
        { RX_BD, "X.........X....." }, { RX_SD, "....X..x.x..X..x" }, { RX_CH, "x.xxx.xxx.xxx.xx" },
        { RX_RC, "x.......x......." }, { RX_OH, "......x........." } } },
    { "SHUFFLE", {
        { RX_BD, "X..xX...X..xX..." }, { RX_CP, "....X.......X..." }, { RX_CH, "x.xxx.xxx.xxx.xx" },
        { RX_OH, "..X.......X....." }, { RX_RS, ".......x.......x" } } },
    { "HALFTIME", {
        { RX_BD, "X.......x.x....." }, { RX_SD, "........X......." }, { RX_CH, "x.x.x.x.x.x.x.x." },
        { RX_OH, "......x.......x." } } },
    { "TOM GROOVE", {
        { RX_BD, "X...X...X...X..." }, { RX_LT, "..x.....x.x....." }, { RX_MT, "....x.......x..." },
        { RX_HT, "......x.......x." }, { RX_CH, "x.x.x.x.x.x.x.x." } } },
    { "CRASH INTRO", {
        { RX_BD, "X...X...X...X..." }, { RX_CC, "X..............." }, { RX_SD, "............xxXX" },
        { RX_CH, "..x...x...x....." } } },
};

#define N_DRUM ((int)(sizeof(grooves) / sizeof(grooves[0])))

int rx_gen_drum_preset_count(void) { return N_DRUM; }

const char* rx_gen_drum_preset_name(int i)
{
    return grooves[clampi(i, 0, N_DRUM - 1)].name;
}

static uint8_t drum_char(char c)
{
    return c == 'x' ? RX_DRUM_ON : c == 'X' ? RX_DRUM_ACCENT : c == 'f' ? RX_DRUM_FLAM : RX_DRUM_OFF;
}

void rx_gen_drum_preset(rx_drum_pattern* pat, int i)
{
    const drum_groove* g = &grooves[clampi(i, 0, N_DRUM - 1)];
    int r, s;
    rx_drum_pattern_clear(pat);
    for (r = 0; r < 8 && g->rows[r].steps; ++r)
        for (s = 0; s < 16 && g->rows[r].steps[s]; ++s)
            pat->step[g->rows[r].voice][s] = drum_char(g->rows[r].steps[s]);
}

/* ================================================================ random acid */
static const char* const scale_names[RX_SCALE_COUNT] = {
    "MINOR", "PHRYGIAN", "DORIAN", "MIN PENTA", "BLUES", "HARMONIC", "OCTAVES"
};

/* scale degrees over two octaves; first entry is always the root */
static const int scale_tab[RX_SCALE_COUNT][8] = {
    { 0, 2, 3, 5, 7, 8, 10, 12 },
    { 0, 1, 3, 5, 7, 8, 10, 12 },
    { 0, 2, 3, 5, 7, 9, 10, 12 },
    { 0, 3, 5, 7, 10, 12, 15, 19 },
    { 0, 3, 5, 6, 7, 10, 12, 15 },
    { 0, 2, 3, 5, 7, 8, 11, 12 },
    { 0, 12, 7, 0, 12, 19, 24, 7 },
};

const char* rx_gen_scale_name(int scale)
{
    return scale_names[clampi(scale, 0, RX_SCALE_COUNT - 1)];
}

void rx_gen_acid_defaults(rx_acid_gen* g, int track)
{
    g->key = 0;
    g->scale = RX_SCALE_MINOR;
    g->base = track == 0 ? 36 : 48;
    g->density = 75;
    g->accent = 30;
    g->slide = 20;
    g->octave = 25;
}

/* Pick a degree with a strong bias to the root, then the fifth / octave:
 * that pedal-note bias is what makes a random line sound like acid. */
static int pick_interval(uint32_t* s, int scale)
{
    const int* sc = scale_tab[clampi(scale, 0, RX_SCALE_COUNT - 1)];
    const int r = rnd(s, 100);
    if (r < 38) return 0;
    if (r < 50) return 12;
    if (r < 60) return 7;
    return sc[1 + rnd(s, 7)];
}

void rx_gen_acid_random(rx_acid_pattern* pat, const rx_acid_gen* g, uint32_t* seed)
{
    int motif[8], mflags[8];
    const int mlen = chance(seed, 50) ? 4 : 8;
    const int root = clampi(g->base + clampi(g->key, 0, 11), RX_ACID_NOTE_MIN, RX_ACID_NOTE_MAX - 24);
    int i;

    /* 1) a short motif ... */
    for (i = 0; i < mlen; ++i) {
        int n = pick_interval(seed, g->scale);
        int f = 0;
        if (chance(seed, g->octave)) n += chance(seed, 65) ? 12 : -12;
        if (i == 0 || chance(seed, g->density)) f |= RX_STEP_GATE;
        if (chance(seed, g->accent)) f |= RX_STEP_ACCENT;
        if (chance(seed, g->slide)) f |= RX_STEP_SLIDE;
        motif[i] = n;
        mflags[i] = f;
    }
    /* 2) ... repeated over 16 steps with mutations in the second half */
    for (i = 0; i < RX_STEPS; ++i) {
        int n = motif[i % mlen];
        int f = mflags[i % mlen];
        if (i >= 8 && chance(seed, 30)) {
            n = pick_interval(seed, g->scale);
            if (chance(seed, g->octave)) n += 12;
        }
        if (i >= 8 && chance(seed, 15)) f ^= RX_STEP_GATE;
        if (i >= 4 && chance(seed, 12)) f ^= RX_STEP_ACCENT;
        pat->step[i].note = (uint8_t)clampi(root + n, RX_ACID_NOTE_MIN, RX_ACID_NOTE_MAX);
        pat->step[i].flags = (uint8_t)f;
    }
    pat->step[0].flags |= RX_STEP_GATE;
    pat->step[0].note = (uint8_t)root;
    /* a slide into a rest just becomes a long note: keep slides meaningful */
    for (i = 0; i < RX_STEPS; ++i) {
        const int nx = (i + 1) % RX_STEPS;
        if ((pat->step[i].flags & RX_STEP_SLIDE) && !(pat->step[nx].flags & RX_STEP_GATE))
            pat->step[i].flags &= (uint8_t)~RX_STEP_SLIDE;
    }
}

/* ================================================================ random drums */
static const char* const groove_names[RX_GROOVE_COUNT] = {
    "TECHNO", "HOUSE", "ACID", "BREAKS", "ELECTRO", "MINIMAL", "HARD"
};

const char* rx_gen_groove_name(int style)
{
    return groove_names[clampi(style, 0, RX_GROOVE_COUNT - 1)];
}

/* Per-step probability maps: '.' never, '1'..'9' = 10..90 % (scaled by
 * density), 'x' always, 'X' always accented. */
typedef struct { int voice; const char* map; } prob_row;
typedef struct { prob_row rows[7]; } groove_style;

static const groove_style styles[RX_GROOVE_COUNT] = {
    { { /* TECHNO */
        { RX_BD, "X...x...X...x..2" }, { RX_CH, "3.x.3.x.3.x.3.x." }, { RX_OH, "..5...5...5...5." },
        { RX_CP, "....6.......6..." }, { RX_RS, ".2..2..3.2..2..3" }, { RX_LT, "......2.......3." },
        { RX_RC, "3...3...3...3..." } } },
    { { /* HOUSE */
        { RX_BD, "X...x...X...x..." }, { RX_CP, "....X.......X..." }, { RX_OH, "..X...X...X...X." },
        { RX_CH, "5.5.5.5.5.5.5.5." }, { RX_RS, "...4..2....4..3." }, { RX_SD, "..............3." },
        { RX_CC, "1..............." } } },
    { { /* ACID */
        { RX_BD, "X...x..3X...x..3" }, { RX_CH, "x7x7x7x7x7x7x7x7" }, { RX_SD, "....6..3....6..4" },
        { RX_CP, "....7.......7..." }, { RX_OH, "..3...3...3...3." }, { RX_RS, "3..3..3..3..3..." },
        { RX_MT, "..........2...3." } } },
    { { /* BREAKS */
        { RX_BD, "X.6.....3.X.4..." }, { RX_SD, "....X..3.4..X..3" }, { RX_CH, "x.7.x.7.x.7.x.7." },
        { RX_OH, "......3.......5." }, { RX_RS, ".2...2...2...2.." }, { RX_LT, ".........3....3." },
        { RX_RC, "2.......2......." } } },
    { { /* ELECTRO */
        { RX_BD, "X......5..x...3." }, { RX_SD, "....X.......X..." }, { RX_CH, "7787778777877787" },
        { RX_CP, "............6..." }, { RX_CC, "2..............." }, { RX_HT, "..........3..3.." },
        { RX_RS, "..3.....3......." } } },
    { { /* MINIMAL */
        { RX_BD, "X...x...X...x..." }, { RX_RS, "..3..4.3..3..4.3" }, { RX_CH, "..6...6...6...6." },
        { RX_CP, "............5..." }, { RX_LT, "...2.......2...." }, { RX_OH, "......2.......2." },
        { RX_SD, "...............2" } } },
    { { /* HARD */
        { RX_BD, "X...X...X...X..4" }, { RX_CH, "x8x8x8x8x8x8x8x8" }, { RX_OH, "..X...X...X...X." },
        { RX_CP, "....X..3....X..3" }, { RX_SD, "....4..2....4.35" }, { RX_LT, "..2...4...2...4." },
        { RX_RS, ".3.3.3.3.3.3.3.3" } } },
};

void rx_gen_drum_random(rx_drum_pattern* pat, int style, int density, uint32_t* seed)
{
    const groove_style* gs = &styles[clampi(style, 0, RX_GROOVE_COUNT - 1)];
    const uint8_t len = pat->length;
    const int dens = clampi(density, 0, 100);
    int r, s;

    memset(pat->step, 0, sizeof(pat->step));
    for (r = 0; r < 7; ++r) {
        const int v = gs->rows[r].voice;
        const char* m = gs->rows[r].map;
        for (s = 0; s < RX_STEPS && m[s]; ++s) {
            const char c = m[s];
            if (c == 'x' || c == 'X') {
                /* anchors survive, but low density thins the hats a bit */
                if (v >= RX_CH && c == 'x' && dens < 40 && chance(seed, 40 - dens))
                    continue;
                pat->step[v][s] = c == 'X' ? RX_DRUM_ACCENT : RX_DRUM_ON;
            } else if (c >= '1' && c <= '9') {
                /* density 50 = table value, 0 = a quarter, 100 = double */
                const int pct = (c - '0') * 10 * (25 + dens * 3 / 2) / 100;
                if (chance(seed, pct)) {
                    const int k = rnd(seed, 100);
                    pat->step[v][s] = k < 18 ? RX_DRUM_ACCENT : (k < 23 && v <= RX_CP) ? RX_DRUM_FLAM : RX_DRUM_ON;
                }
            }
        }
    }
    /* open hat chokes the closed hat on the same step */
    for (s = 0; s < RX_STEPS; ++s)
        if (pat->step[RX_OH][s])
            pat->step[RX_CH][s] = RX_DRUM_OFF;
    pat->length = len ? len : RX_STEPS;
}
