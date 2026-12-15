/*
 * ReplicantX0X - promo demo generator
 * rx_blade : builds the original "Blade acid techno" demo project: two
 * 303-style lines (saw lead + square counter), 909 grooves, 19-bar song
 * at 135 BPM in D minor. Saves it as a .rx0x project.
 *
 *   rx_blade [out.rx0x]      (default: blade_acid.rx0x)
 *
 * Used for the promo video (tools/render_promo.py) and as an extra song.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "../core/rx_project.h"
#include "../core/rx_acid.h"
#include "../io/rx_io.h"
#include <stdio.h>
#include <string.h>

enum { FG = RX_STEP_GATE, FA = RX_STEP_ACCENT, FS = RX_STEP_SLIDE };

static void load_acid(rx_project* p, int track, int pat, const int line[16][2])
{
    rx_acid_pattern* a = &p->acid_pat[track][pat];
    int i;
    rx_acid_pattern_clear(a);
    for (i = 0; i < 16; ++i) {
        a->step[i].note = (uint8_t)line[i][0];
        a->step[i].flags = (uint8_t)line[i][1];
    }
    a->length = RX_STEPS;
    a->transpose = 24; /* none */
}

typedef struct {
    int voice;
    const char* steps; /* '.' off, 'x' on, 'X' accent, 'f' flam */
} drum_row;

static void load_drums(rx_project* p, int pat, const drum_row* rows, int n)
{
    rx_drum_pattern* d = &p->drum_pat[pat];
    int r, i;
    rx_drum_pattern_clear(d);
    for (r = 0; r < n; ++r) {
        for (i = 0; i < RX_STEPS && rows[r].steps[i]; ++i) {
            const char c = rows[r].steps[i];
            d->step[rows[r].voice][i] = c == 'x' ? RX_DRUM_ON : c == 'X' ? RX_DRUM_ACCENT
                                        : c == 'f' ? RX_DRUM_FLAM : RX_DRUM_OFF;
        }
    }
    d->length = RX_STEPS;
}

/* ---------------------------------------------------------------- acid */
/* D minor: D2=38 Eb=39 F=41 G=43 G#=44 A=45 C3=48 D3=50 F3=53 A3=57 C4=60 D4=62 F4=65 */

static const int a1_intro[16][2] = {
    { 38, FG | FA }, { 38, 0 }, { 38, FG }, { 50, FG | FS },
    { 38, FG }, { 41, 0 }, { 41, FG | FA }, { 38, FG },
    { 38, FG | FA }, { 38, 0 }, { 38, FG }, { 50, FG | FS },
    { 48, FG | FA }, { 41, 0 }, { 43, FG | FS }, { 41, FG }
};

/* main rolling 16ths with octave jumps, a flat-fifth squeal and slides */
static const int a1_main[16][2] = {
    { 38, FG | FA }, { 38, FG }, { 50, FG | FS }, { 38, FG },
    { 41, FG }, { 38, FG | FA }, { 50, FG }, { 48, FG | FS },
    { 38, FG | FA }, { 38, FG }, { 53, FG | FA | FS }, { 50, FG },
    { 38, FG }, { 44, FG | FA }, { 43, FG | FS }, { 41, FG }
};

/* drop line: the top octave screams in the second half */
static const int a1_drop[16][2] = {
    { 38, FG | FA }, { 38, FG }, { 50, FG | FS }, { 38, FG },
    { 41, FG }, { 38, FG | FA }, { 50, FG }, { 62, FG | FA | FS },
    { 38, FG | FA }, { 38, FG }, { 53, FG | FA | FS }, { 50, FG },
    { 38, FG }, { 44, FG | FA }, { 50, FG | FS }, { 41, FG }
};

/* breakdown: long-held notes and wide slides */
static const int a1_break[16][2] = {
    { 38, FG | FA }, { 38, FG }, { 38, FG }, { 50, FG | FS },
    { 48, FG }, { 48, FG }, { 48, FG }, { 41, FG | FS },
    { 43, FG }, { 44, FG | FA }, { 44, FG }, { 44, FG },
    { 50, FG | FA | FS }, { 53, FG }, { 53, FG }, { 48, FG | FS }
};

/* end fill: climbing line into the last bar */
static const int a1_fill[16][2] = {
    { 38, FG | FA }, { 38, FG }, { 50, FG | FS }, { 38, FG },
    { 41, FG }, { 38, FG | FA }, { 50, FG }, { 48, FG | FS },
    { 62, FG | FA }, { 62, FG }, { 53, FG | FA | FS }, { 50, FG },
    { 57, FG | FA }, { 57, FG }, { 65, FG | FS }, { 60, FG }
};

/* second voice: square counter line an octave above */
static const int a2_counter[16][2] = {
    { 57, FG | FA }, { 57, FG }, { 57, FG }, { 60, FG | FS },
    { 62, FG }, { 62, FG }, { 62, FG }, { 62, FG },
    { 57, FG }, { 57, FG }, { 65, FG | FA | FS }, { 64, FG },
    { 64, FG }, { 64, FG }, { 62, FG | FS }, { 60, FG }
};

static const int a2_drop[16][2] = {
    { 57, FG | FA }, { 57, FG }, { 69, FG | FS }, { 57, FG },
    { 60, FG }, { 57, FG | FA }, { 69, FG }, { 67, FG | FS },
    { 57, FG | FA }, { 57, FG }, { 72, FG | FA | FS }, { 69, FG },
    { 57, FG }, { 63, FG | FA }, { 62, FG | FS }, { 60, FG }
};

static const int a2_break[16][2] = {
    { 57, FG | FA }, { 57, FG }, { 57, FG }, { 60, FG | FS },
    { 60, FG }, { 60, FG }, { 57, FG | FS }, { 57, FG },
    { 62, FG | FA }, { 62, FG }, { 62, FG }, { 62, FG },
    { 65, FG | FA | FS }, { 65, FG }, { 65, FG }, { 60, FG | FS }
};

/* ---------------------------------------------------------------- drums */
static const drum_row d_intro[] = { /* hats only */
    { RX_CH, "..x...x...x...x." }
};

static const drum_row d_floor[] = { /* four on the floor */
    { RX_BD, "X...X...X...X..." }, { RX_CP, "....X.......X..." },
    { RX_OH, "..x...x...x...x." }, { RX_CH, "x.x.x.x.x.x.x.x." }
};

static const drum_row d_hard[] = { /* hard techno */
    { RX_BD, "X...X...X...X..x" }, { RX_CH, "xXx.xXx.xXx.xXx." },
    { RX_OH, "..X...X...X...X." }, { RX_CP, "....X.......X..." },
    { RX_RS, ".x.....x.x......" }, { RX_LT, "......x.......x." }
};

static const drum_row d_drop[] = { /* drop: kick, snare, clap, ride */
    { RX_BD, "X...X...X...X..." }, { RX_SD, "....X.......X..." },
    { RX_CP, "....X.......X..." }, { RX_OH, "..X...X...X...X." },
    { RX_CH, "x.x.x.x.x.x.x.x." }, { RX_RC, "x...x...x...x..." }
};

static const drum_row d_ride[] = {
    { RX_BD, "X...X...X...X..." }, { RX_SD, "....x.......X..." },
    { RX_OH, "..X...X...X...X." }, { RX_CH, "x.x.x.x.x.x.x.x." },
    { RX_RC, "x...x...x...x..." }
};

static const drum_row d_fill[] = {
    { RX_BD, "X...X...X...X.XX" }, { RX_SD, "....x...x.x.fXXX" },
    { RX_LT, "........x...x..." }, { RX_MT, "......x...x....." },
    { RX_HT, ".....x...x......" }, { RX_CH, "x.x.x.x.x.x....." }
};

static void set_patch(rx_acid_patch* a, int wave, int tune, int cutoff, int reso,
                      int envmod, int decay, int accent, int dist, int drive,
                      int tone, int dmix, int level, int pan, int delay)
{
    uint8_t* p = a->p;
    p[RX_AP_WAVE]   = (uint8_t)wave;
    p[RX_AP_TUNE]   = (uint8_t)tune;
    p[RX_AP_CUTOFF] = (uint8_t)cutoff;
    p[RX_AP_RESO]   = (uint8_t)reso;
    p[RX_AP_ENVMOD] = (uint8_t)envmod;
    p[RX_AP_DECAY]  = (uint8_t)decay;
    p[RX_AP_ACCENT] = (uint8_t)accent;
    p[RX_AP_DIST]   = (uint8_t)dist;
    p[RX_AP_DRIVE]  = (uint8_t)drive;
    p[RX_AP_TONE]   = (uint8_t)tone;
    p[RX_AP_DMIX]   = (uint8_t)dmix;
    p[RX_AP_LEVEL]  = (uint8_t)level;
    p[RX_AP_PAN]    = (uint8_t)pan;
    p[RX_AP_DELAY]  = (uint8_t)delay;
}

int main(int argc, char** argv)
{
    static rx_project prj;
    const char* out = argc > 1 ? argv[1] : "blade_acid.rx0x";
    rx_project* p = &prj;
    int i;

    rx_project_init(p);
    memcpy(p->name, "BLOOD RAVE ACID", 15);

    rx_project_set_bpm(p, 135.0f);
    p->swing = 0;
    p->master_vol = 104;
    p->delay_div = RX_DLY_3_16;
    p->delay_fb = 58;
    p->delay_level = 64;
    p->total_accent = 95;
    p->flam_ms = 18;
    p->play_mode = RX_PLAY_SONG;
    p->song_loop = 0;

    /* acid 1: saw, screaming resonance, RAT drive */
    set_patch(&p->acid_patch[0], 0, 12, 58, 104, 88, 46, 110,
              RX_DIST_POCORAT, 82, 78, 112, 104, 62, 40);
    /* acid 2: square counter line, tube drive, dotted delay send */
    set_patch(&p->acid_patch[1], 1, 12, 84, 76, 70, 38, 100,
              RX_DIST_TUBE, 48, 76, 80, 88, 82, 64);

    /* 909: punch kick, snappy snare, sizzling hats, clap + rim on the delay */
    p->drum_param[RX_BD][RX_DP_TUNE]   = 66;
    p->drum_param[RX_BD][RX_DP_DECAY]  = 72;
    p->drum_param[RX_BD][RX_DP_TONE]   = 64;
    p->drum_param[RX_BD][RX_DP_ATTACK] = 84;
    p->drum_param[RX_BD][RX_DP_LEVEL]  = 120;
    p->drum_param[RX_SD][RX_DP_DECAY]  = 58;
    p->drum_param[RX_SD][RX_DP_ATTACK] = 82;
    p->drum_param[RX_SD][RX_DP_LEVEL]  = 112;
    p->drum_param[RX_CP][RX_DP_DECAY]  = 54;
    p->drum_param[RX_CP][RX_DP_TONE]   = 74;
    p->drum_param[RX_CP][RX_DP_LEVEL]  = 104;
    p->drum_param[RX_CP][RX_DP_DELAY]  = 30;
    p->drum_param[RX_CH][RX_DP_DECAY]  = 58;
    p->drum_param[RX_CH][RX_DP_LEVEL]  = 96;
    p->drum_param[RX_OH][RX_DP_DECAY]  = 70;
    p->drum_param[RX_OH][RX_DP_LEVEL]  = 96;
    p->drum_param[RX_RC][RX_DP_DECAY]  = 78;
    p->drum_param[RX_RC][RX_DP_LEVEL]  = 82;
    p->drum_param[RX_RC][RX_DP_PAN]    = 52;
    p->drum_param[RX_RC][RX_DP_DELAY]  = 20;
    p->drum_param[RX_RS][RX_DP_LEVEL]  = 100;
    p->drum_param[RX_RS][RX_DP_DELAY]  = 40;

    load_acid(p, 0, 0, a1_intro);
    load_acid(p, 0, 1, a1_main);
    load_acid(p, 0, 2, a1_drop);
    load_acid(p, 0, 3, a1_break);
    load_acid(p, 0, 4, a1_fill);
    load_acid(p, 1, 0, a2_counter);
    load_acid(p, 1, 1, a2_drop);
    load_acid(p, 1, 2, a2_break);

    load_drums(p, 0, d_intro, (int)(sizeof(d_intro) / sizeof(d_intro[0])));
    load_drums(p, 1, d_floor, (int)(sizeof(d_floor) / sizeof(d_floor[0])));
    load_drums(p, 2, d_hard,  (int)(sizeof(d_hard)  / sizeof(d_hard[0])));
    load_drums(p, 3, d_drop,  (int)(sizeof(d_drop)  / sizeof(d_drop[0])));
    load_drums(p, 4, d_fill,  (int)(sizeof(d_fill)  / sizeof(d_fill[0])));
    load_drums(p, 5, d_ride,  (int)(sizeof(d_ride)  / sizeof(d_ride[0])));

    /* song: acid1, acid2, drums, repeat */
    {
        static const uint8_t song[][4] = {
            { 0, RX_PATTERN_NONE, RX_PATTERN_NONE,  1 }, /* bar 01: acid alone        */
            { 0, RX_PATTERN_NONE, 0,                1 }, /* bar 02: + hats            */
            { 1, RX_PATTERN_NONE, 1,                2 }, /* bars 03-04: four on floor */
            { 1, 0,               2,                2 }, /* bars 05-06: acid 2 enters */
            { 2, 0,               3,                2 }, /* bars 07-08: drop line     */
            { 2, 1,               5,                2 }, /* bars 09-10: both voices   */
            { 3, 2,               0,                2 }, /* bars 11-12: breakdown     */
            { 2, 1,               3,                3 }, /* bars 13-15: the drop      */
            { 4, 1,               4,                1 }, /* bar 16: fill              */
            { 2, 1,               5,                2 }, /* bars 17-18: drop again    */
            { 4, 1,               4,                1 }  /* bar 19: end fill          */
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
    p->sel_acid[0] = 0;
    p->sel_acid[1] = 0;
    p->sel_drum = 0;

    rx_project_sanitise(p);
    if (!rx_io_save_project(p, out)) {
        fprintf(stderr, "rx_blade: cannot write %s\n", out);
        return 1;
    }
    {
        static rx_project check;
        if (!rx_io_load_project(&check, out)) {
            fprintf(stderr, "rx_blade: %s failed validation\n", out);
            return 1;
        }
    }
    printf("wrote %s: \"%.*s\" %.1f BPM, %d song rows, %d bars, %d bytes\n",
           out, RX_NAME_LEN, p->name, rx_project_bpm(p), (int)p->song_len,
           rx_io_export_bars(p), (int)sizeof(*p));
    return 0;
}
