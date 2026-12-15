/*
 * ReplicantX0X - portable DSP core
 * rx_project.c : defaults, factory demo content and validation.
 *
 * The eight acid lines are the factory patterns of Replicant303.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "rx_project.h"
#include "rx_acid.h"
#include <string.h>

void rx_acid_pattern_clear(rx_acid_pattern* pat)
{
    int i;
    for (i = 0; i < RX_STEPS; ++i) {
        pat->step[i].note = 36;
        pat->step[i].flags = 0;
    }
    pat->length = RX_STEPS;
    pat->transpose = 24;
}

void rx_drum_pattern_clear(rx_drum_pattern* pat)
{
    memset(pat->step, 0, sizeof(pat->step));
    pat->length = RX_STEPS;
    pat->reserved = 0;
}

static void default_acid_patch(rx_acid_patch* a, int track)
{
    uint8_t* p = a->p;
    p[RX_AP_WAVE]   = 0;
    p[RX_AP_TUNE]   = 12;
    p[RX_AP_CUTOFF] = 68;
    p[RX_AP_RESO]   = 83;
    p[RX_AP_ENVMOD] = 76;
    p[RX_AP_DECAY]  = 56;
    p[RX_AP_ACCENT] = 89;
    p[RX_AP_DIST]   = RX_DIST_POCORAT;
    p[RX_AP_DRIVE]  = 64;
    p[RX_AP_TONE]   = 76;
    p[RX_AP_DMIX]   = 108;
    p[RX_AP_LEVEL]  = 100;
    p[RX_AP_PAN]    = 64;
    p[RX_AP_DELAY]  = 0;
    if (track == 1) {
        p[RX_AP_WAVE]   = 1;
        p[RX_AP_CUTOFF] = 80;
        p[RX_AP_RESO]   = 70;
        p[RX_AP_DECAY]  = 40;
        p[RX_AP_DIST]   = RX_DIST_TUBE;
        p[RX_AP_DRIVE]  = 40;
        p[RX_AP_DMIX]   = 70;
        p[RX_AP_LEVEL]  = 82;
        p[RX_AP_PAN]    = 80;
        p[RX_AP_DELAY]  = 56;
    }
}

void rx_project_init(rx_project* p)
{
    int t, i, v;

    memset(p, 0, sizeof(*p));
    p->magic[0] = RX_PROJECT_MAGIC0;
    p->magic[1] = RX_PROJECT_MAGIC1;
    p->magic[2] = RX_PROJECT_MAGIC2;
    p->magic[3] = RX_PROJECT_MAGIC3;
    p->version = RX_PROJECT_VERSION;
    memcpy(p->name, "UNTITLED", 8);

    rx_project_set_bpm(p, 130.0f);
    p->swing = 0;
    p->master_vol = 100;
    p->delay_div = RX_DLY_3_16;
    p->delay_fb = 50;
    p->delay_level = 70;
    p->total_accent = 90;
    p->play_mode = RX_PLAY_PATTERN;
    p->flam_ms = 20;
    p->drum_kit = RX_KIT_909;

    for (t = 0; t < RX_ACID_TRACKS; ++t) {
        default_acid_patch(&p->acid_patch[t], t);
        for (i = 0; i < RX_PATTERNS; ++i)
            rx_acid_pattern_clear(&p->acid_pat[t][i]);
    }
    for (i = 0; i < RX_PATTERNS; ++i)
        rx_drum_pattern_clear(&p->drum_pat[i]);

    for (v = 0; v < RX_DRUM_VOICES; ++v) {
        p->drum_param[v][RX_DP_TUNE]   = 64;
        p->drum_param[v][RX_DP_DECAY]  = 64;
        p->drum_param[v][RX_DP_TONE]   = 64;
        p->drum_param[v][RX_DP_ATTACK] = 64;
        p->drum_param[v][RX_DP_LEVEL]  = 100;
        p->drum_param[v][RX_DP_PAN]    = 64;
        p->drum_param[v][RX_DP_DELAY]  = 0;
    }
    p->drum_param[RX_CH][RX_DP_PAN] = 74;
    p->drum_param[RX_OH][RX_DP_PAN] = 74;
    p->drum_param[RX_RC][RX_DP_PAN] = 50;
    p->drum_param[RX_LT][RX_DP_PAN] = 44;
    p->drum_param[RX_HT][RX_DP_PAN] = 84;

    p->song_len = 1;
    p->song_loop = 1;
    for (i = 0; i < RX_SONG_ROWS; ++i) {
        p->song[i].acid[0] = 0;
        p->song[i].acid[1] = RX_PATTERN_NONE;
        p->song[i].drum = 0;
        p->song[i].repeat = 1;
    }
}

/* ------------------------------------------------------------ demo */
typedef struct {
    int notes[16];
    const char* acc;   /* 'x' = accent  */
    const char* sld;   /* 'x' = slide   */
    const char* gate;  /* '.' = rest    */
} acid_line;

static const acid_line acid1_lines[8] = {
    /* Replicant303 factory lines (Amber Line .. Last Replicant) */
    { { 36,36,48,36,39,36,43,36,36,48,36,39,36,43,36,36 },
      ".x....x...x.....", "....x...x.......", "xxx.xxxxxxx.xxxx" },
    { { 24,24,36,24,27,24,31,24,24,36,24,27,31,24,24,24 },
      ".x...x...x...x..", "..x.......x.....", "xxxxxxx.xxxxxxx." },
    { { 36,48,36,43,36,48,39,36,36,43,48,36,39,36,43,36 },
      ".x.x.x.x.x.x.x.x", "..x...x...x...x.", "xxxxxxxxxxxxxxxx" },
    { { 24,36,24,31,24,36,27,24,31,36,24,27,24,31,36,24 },
      "x...x...x...x...", ".x...x...x...x..", "xxxxxx.xxxxxxx.x" },
    { { 36,36,39,36,43,36,46,43,36,36,39,43,36,36,31,36 },
      "...x...x...x...x", "....x.......x...", "x.xxxxxxx.xxxxxx" },
    { { 48,36,48,39,48,43,48,36,46,36,46,39,43,39,36,36 },
      "x.x...x.x...x.x.", "..x...x...x...x.", "xxxx.xxxxxxx.xxx" },
    { { 24,27,24,36,24,31,27,24,36,24,27,31,24,27,24,24 },
      ".x...x...x...x..", "...x...x...x...x", "xx.xxxxxxx.xxxxx" },
    { { 36,31,36,43,36,31,39,36,36,31,36,43,46,43,39,36 },
      "x..x..x..x..x..x", ".x...x...x...x..", "xxxxxxx.xxxxxx.x" },
};

static const acid_line acid2_lines[4] = {
    { { 60,67,72,67,63,67,70,67,60,67,72,67,63,67,75,67 },
      "x.......x.......", "........x.......", "x.xx.xx.x.xx.xx." },
    { { 72,72,70,67,63,63,67,70,72,72,75,72,70,67,63,60 },
      "x...x...x...x...", ".x.x...x.x.x...x", "xx.xxx.xxx.xxxxx" },
    { { 48,60,48,58,48,55,48,51,48,60,48,58,48,55,51,53 },
      "x..x..x..x..x..x", "........x.......", "xxxxxxxxxxxxxxxx" },
    { { 67,67,67,70,72,72,70,67,63,63,63,67,70,70,72,75 },
      "x.......x.......", "..x.x.x...x.x.x.", "x.xxxxxxx.xxxxxx" },
};

static void load_acid_line(rx_acid_pattern* pat, const acid_line* l)
{
    int i;
    rx_acid_pattern_clear(pat);
    for (i = 0; i < 16; ++i) {
        uint8_t f = 0;
        if (l->gate[i] != '.') f |= RX_STEP_GATE;
        if (l->acc[i] == 'x')  f |= RX_STEP_ACCENT;
        if (l->sld[i] == 'x')  f |= RX_STEP_SLIDE;
        pat->step[i].note = (uint8_t)l->notes[i];
        pat->step[i].flags = f;
    }
}

typedef struct {
    int voice;
    const char* steps; /* '.' off, 'x' on, 'X' accent, 'f' flam */
} drum_row;

static void load_drum_rows(rx_drum_pattern* pat, const drum_row* rows, int n)
{
    int r, i;
    rx_drum_pattern_clear(pat);
    for (r = 0; r < n; ++r) {
        for (i = 0; i < 16 && rows[r].steps[i]; ++i) {
            const char c = rows[r].steps[i];
            pat->step[rows[r].voice][i] = c == 'x' ? RX_DRUM_ON : c == 'X' ? RX_DRUM_ACCENT
                                        : c == 'f' ? RX_DRUM_FLAM : RX_DRUM_OFF;
        }
    }
}

void rx_project_load_demo(rx_project* p)
{
    static const drum_row g0[] = {   /* Four Floor */
        { RX_BD, "X...x...X...x..." }, { RX_CH, "..x...x...x...x." }, { RX_CP, "....X.......X..." } };
    static const drum_row g1[] = {   /* Classic House (Replicant909 preset 1) */
        { RX_BD, "X...x...X...x..." }, { RX_CP, "....X.......X..." }, { RX_OH, "..X...X...X...X." },
        { RX_CH, "xx.xxx.xxx.xxx.x" }, { RX_RS, "...x.......x...." } };
    static const drum_row g2[] = {   /* Detroit */
        { RX_BD, "X...X...X...X..." }, { RX_SD, "....x.......x..x" }, { RX_CH, "x.x.x.x.x.x.x.x." },
        { RX_OH, "..x...x...x...x." }, { RX_RC, "x...x...x...x..." } };
    static const drum_row g3[] = {   /* Hard Techno */
        { RX_BD, "X...X...X...X..x" }, { RX_CH, "xXx.xXx.xXx.xXx." }, { RX_OH, "..X...X...X...X." },
        { RX_CP, "....X.......X..." }, { RX_LT, "......x.......x." }, { RX_RS, ".x.....x.x......" } };
    static const drum_row g4[] = {   /* Acid Jack */
        { RX_BD, "X...x..xX...x..." }, { RX_SD, "....x..f....x..." }, { RX_CH, "XxXxXxXxXxXxXxXx" },
        { RX_CP, "....X.......X..." } };
    static const drum_row g5[] = {   /* Breaks */
        { RX_BD, "X.x.......X.x..." }, { RX_SD, "....X..x.x..X..." }, { RX_CH, "x.x.x.x.x.x.x.x." },
        { RX_OH, "..............X." } };
    static const drum_row g6[] = {   /* Electro */
        { RX_BD, "X......X..X....." }, { RX_SD, "....X.......X..." }, { RX_CH, "xxXxxxXxxxXxxxXx" },
        { RX_CP, "............X..." }, { RX_CC, "X..............." } };
    static const drum_row g7[] = {   /* Fill */
        { RX_BD, "X...X...X...X.XX" }, { RX_SD, "....x...x.x.fXXX" }, { RX_LT, "........x...x..." },
        { RX_MT, "......x...x....." }, { RX_HT, ".....x...x......" }, { RX_CH, "x.x.x.x.x.x....." } };
    int i;

    rx_project_init(p);
    memcpy(p->name, "REPLICANT DEMO\0\0", RX_NAME_LEN);

    for (i = 0; i < 8; ++i)
        load_acid_line(&p->acid_pat[0][i], &acid1_lines[i]);
    for (i = 0; i < 4; ++i)
        load_acid_line(&p->acid_pat[1][i], &acid2_lines[i]);

    load_drum_rows(&p->drum_pat[0], g0, 3);
    load_drum_rows(&p->drum_pat[1], g1, 5);
    load_drum_rows(&p->drum_pat[2], g2, 5);
    load_drum_rows(&p->drum_pat[3], g3, 6);
    load_drum_rows(&p->drum_pat[4], g4, 4);
    load_drum_rows(&p->drum_pat[5], g5, 4);
    load_drum_rows(&p->drum_pat[6], g6, 5);
    load_drum_rows(&p->drum_pat[7], g7, 6);

    p->drum_param[RX_CP][RX_DP_DELAY] = 30;
    p->drum_param[RX_RS][RX_DP_DELAY] = 40;

    {
        static const uint8_t song[][4] = {
            /* acid1, acid2, drum, repeat */
            { 0, RX_PATTERN_NONE, 0, 2 },
            { 0, RX_PATTERN_NONE, 1, 2 },
            { 2, 0,               3, 4 },
            { 3, 2,               4, 2 },
            { 6, 1,               7, 1 },
            { 7, 3,               3, 4 },
            { 5, 2,               6, 2 },
            { 0, RX_PATTERN_NONE, 2, 2 },
        };
        const int n = (int)(sizeof(song) / sizeof(song[0]));
        for (i = 0; i < n; ++i) {
            p->song[i].acid[0] = song[i][0];
            p->song[i].acid[1] = song[i][1];
            p->song[i].drum    = song[i][2];
            p->song[i].repeat  = song[i][3];
        }
        p->song_len = (uint8_t)n;
    }
    p->play_mode = RX_PLAY_SONG;
    p->sel_acid[0] = 0;
    p->sel_acid[1] = RX_PATTERN_NONE;
    p->sel_drum = 0;
}

/* ------------------------------------------------------------ validate */
static uint8_t clamp_u8(uint8_t v, uint8_t lo, uint8_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static uint8_t clamp_pat(uint8_t v)
{
    return (v == RX_PATTERN_NONE || v < RX_PATTERNS) ? v : 0;
}

int rx_project_sanitise(rx_project* p)
{
    int t, i, s, v;

    if (p->magic[0] != RX_PROJECT_MAGIC0 || p->magic[1] != RX_PROJECT_MAGIC1 ||
        p->magic[2] != RX_PROJECT_MAGIC2 || p->magic[3] != RX_PROJECT_MAGIC3)
        return 0;
    if (p->version == 0 || p->version > RX_PROJECT_VERSION)
        return 0;

    p->name[RX_NAME_LEN - 1] = 0;
    rx_project_set_bpm(p, rx_project_bpm(p));
    p->swing        = clamp_u8(p->swing, 0, 127);
    p->master_vol   = clamp_u8(p->master_vol, 0, 127);
    p->delay_div    = clamp_u8(p->delay_div, 0, RX_DLY_COUNT - 1);
    p->delay_fb     = clamp_u8(p->delay_fb, 0, 127);
    p->delay_level  = clamp_u8(p->delay_level, 0, 127);
    p->total_accent = clamp_u8(p->total_accent, 0, 127);
    p->play_mode    = clamp_u8(p->play_mode, 0, 1);
    p->flam_ms      = clamp_u8(p->flam_ms, 5, 45);
    p->drum_kit     = clamp_u8(p->drum_kit, 0, RX_KIT_COUNT - 1);

    for (t = 0; t < RX_NUM_TRACKS; ++t)
        p->mute[t] = p->mute[t] ? 1 : 0;
    for (t = 0; t < RX_ACID_TRACKS; ++t)
        p->sel_acid[t] = clamp_pat(p->sel_acid[t]);
    p->sel_drum = clamp_pat(p->sel_drum);

    for (t = 0; t < RX_ACID_TRACKS; ++t) {
        uint8_t* a = p->acid_patch[t].p;
        for (i = 0; i < RX_AP_COUNT; ++i)
            a[i] = clamp_u8(a[i], 0, 127);
        a[RX_AP_WAVE] = a[RX_AP_WAVE] ? 1 : 0;
        a[RX_AP_TUNE] = clamp_u8(a[RX_AP_TUNE], 0, 24);
        a[RX_AP_DIST] = clamp_u8(a[RX_AP_DIST], 0, RX_DIST_COUNT - 1);

        for (i = 0; i < RX_PATTERNS; ++i) {
            rx_acid_pattern* pat = &p->acid_pat[t][i];
            pat->length = clamp_u8(pat->length, 1, RX_STEPS);
            pat->transpose = clamp_u8(pat->transpose, 0, 48);
            for (s = 0; s < RX_STEPS; ++s) {
                pat->step[s].note = clamp_u8(pat->step[s].note, RX_ACID_NOTE_MIN, RX_ACID_NOTE_MAX);
                pat->step[s].flags &= (RX_STEP_GATE | RX_STEP_ACCENT | RX_STEP_SLIDE);
            }
        }
    }
    for (v = 0; v < RX_DRUM_VOICES; ++v)
        for (i = 0; i < RX_DP_COUNT; ++i)
            p->drum_param[v][i] = clamp_u8(p->drum_param[v][i], 0, 127);

    for (i = 0; i < RX_PATTERNS; ++i) {
        rx_drum_pattern* dp = &p->drum_pat[i];
        dp->length = clamp_u8(dp->length, 1, RX_STEPS);
        for (v = 0; v < RX_DRUM_VOICES; ++v)
            for (s = 0; s < RX_STEPS; ++s)
                dp->step[v][s] = clamp_u8(dp->step[v][s], 0, RX_DRUM_FLAM);
    }

    p->song_len = clamp_u8(p->song_len, 1, RX_SONG_ROWS);
    p->song_loop = p->song_loop ? 1 : 0;
    for (i = 0; i < RX_SONG_ROWS; ++i) {
        p->song[i].acid[0] = clamp_pat(p->song[i].acid[0]);
        p->song[i].acid[1] = clamp_pat(p->song[i].acid[1]);
        p->song[i].drum = clamp_pat(p->song[i].drum);
        p->song[i].repeat = clamp_u8(p->song[i].repeat, 1, 16);
    }
    return 1;
}
