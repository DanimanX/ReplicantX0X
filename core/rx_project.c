/*
 * ReplicantX0X - portable DSP core
 * rx_project.c : defaults, factory demo content and validation.
 *
 * The factory acid lines and grooves live in rx_gen.c.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "rx_project.h"
#include "rx_acid.h"
#include "rx_gen.h"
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
void rx_project_load_demo(rx_project* p)
{
    int i;

    rx_project_init(p);
    memcpy(p->name, "REPLICANT DEMO\0\0", RX_NAME_LEN);

    /* acid presets 0..7 = ACID 1 lines, 8..11 = ACID 2 counter lines,
     * drum presets 0..7 = demo grooves (see rx_gen.c) */
    for (i = 0; i < 8; ++i)
        rx_gen_acid_preset(&p->acid_pat[0][i], i, 0);
    for (i = 0; i < 4; ++i)
        rx_gen_acid_preset(&p->acid_pat[1][i], 8 + i, 0);
    for (i = 0; i < 8; ++i)
        rx_gen_drum_preset(&p->drum_pat[i], i);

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
