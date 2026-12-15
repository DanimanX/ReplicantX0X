/*
 * ReplicantX0X - portable DSP core
 * rx_project.h : the complete song/project data model.
 *
 * Every field is uint8_t/char so the struct has no padding and no
 * endianness issues: it is saved to disk as-is, can be sent over a link
 * byte by byte and mapped 1:1 into a block RAM on the Replicant Card.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_PROJECT_H
#define RX_PROJECT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RX_PROJECT_MAGIC0 'R'
#define RX_PROJECT_MAGIC1 'X'
#define RX_PROJECT_MAGIC2 '0'
#define RX_PROJECT_MAGIC3 'X'
#define RX_PROJECT_VERSION 1

#define RX_STEPS        16
#define RX_ACID_TRACKS  2
#define RX_DRUM_VOICES  11
#define RX_PATTERNS     16
#define RX_SONG_ROWS    64
#define RX_NAME_LEN     16
#define RX_PATTERN_NONE 0xFF

#define RX_ACID_NOTE_MIN 12   /* C0 */
#define RX_ACID_NOTE_MAX 96   /* C7 */

/* Tracks, used by mixer / mutes / MIDI routing */
enum {
    RX_TRACK_ACID1 = 0,
    RX_TRACK_ACID2,
    RX_TRACK_BD, RX_TRACK_SD, RX_TRACK_LT, RX_TRACK_MT, RX_TRACK_HT,
    RX_TRACK_RS, RX_TRACK_CP, RX_TRACK_CH, RX_TRACK_OH, RX_TRACK_CC, RX_TRACK_RC,
    RX_NUM_TRACKS
};

/* Drum voice ids (same order as Replicant909::InstrumentId) */
enum {
    RX_BD = 0, RX_SD, RX_LT, RX_MT, RX_HT, RX_RS, RX_CP, RX_CH, RX_OH, RX_CC, RX_RC
};

/* Selectable drum kits (stored in rx_project.drum_kit) */
enum {
    RX_KIT_909 = 0,
    RX_KIT_707,
    RX_KIT_808,
    RX_KIT_COUNT
};

/* ---------------------------------------------------------------- acid */
enum {
    RX_STEP_GATE   = 1 << 0,
    RX_STEP_ACCENT = 1 << 1,
    RX_STEP_SLIDE  = 1 << 2
};

typedef struct {
    uint8_t note;   /* MIDI note */
    uint8_t flags;  /* RX_STEP_* */
} rx_acid_step;

typedef struct {
    rx_acid_step step[RX_STEPS];
    uint8_t length;     /* 1..16 */
    uint8_t transpose;  /* 0..48, 24 = none */
} rx_acid_pattern;

/* Acid patch parameters (index into rx_acid_patch.p[]) */
enum {
    RX_AP_WAVE = 0,   /* 0 saw, 1 square */
    RX_AP_TUNE,       /* 0..24 -> -12..+12 semitones */
    RX_AP_CUTOFF,     /* 0..127 -> 25..4500 Hz (skew 0.35, as in Replicant303) */
    RX_AP_RESO,       /* 0..127 */
    RX_AP_ENVMOD,     /* 0..127 */
    RX_AP_DECAY,      /* 0..127 -> 0.2..2.5 s (skew 0.5) */
    RX_AP_ACCENT,     /* 0..127 */
    RX_AP_DIST,       /* 0 off, 1 PocoRat, 2 Tube, 3 HardClip, 4 Germanium, 5 Wavefolder */
    RX_AP_DRIVE,      /* 0..127 */
    RX_AP_TONE,       /* 0..127 */
    RX_AP_DMIX,       /* 0..127 */
    RX_AP_LEVEL,      /* 0..127, 100 = unity */
    RX_AP_PAN,        /* 0..127, 64 = centre */
    RX_AP_DELAY,      /* delay send 0..127 */
    RX_AP_COUNT
};

typedef struct { uint8_t p[RX_AP_COUNT]; } rx_acid_patch;

/* ---------------------------------------------------------------- drums */
enum {
    RX_DRUM_OFF = 0,
    RX_DRUM_ON,
    RX_DRUM_ACCENT,
    RX_DRUM_FLAM
};

typedef struct {
    uint8_t step[RX_DRUM_VOICES][RX_STEPS]; /* RX_DRUM_* */
    uint8_t length;                          /* 1..16 */
    uint8_t reserved;
} rx_drum_pattern;

/* Drum voice parameters (index into drum_param[voice][]) */
enum {
    RX_DP_TUNE = 0,   /* 0..127 */
    RX_DP_DECAY,      /* 0..127 */
    RX_DP_TONE,       /* 0..127 */
    RX_DP_ATTACK,     /* 0..127 (BD attack click, SD snappy) */
    RX_DP_LEVEL,      /* 0..127, 100 = unity */
    RX_DP_PAN,        /* 0..127 */
    RX_DP_DELAY,      /* delay send */
    RX_DP_COUNT
};

/* ---------------------------------------------------------------- song */
typedef struct {
    uint8_t acid[RX_ACID_TRACKS]; /* pattern index or RX_PATTERN_NONE */
    uint8_t drum;                 /* pattern index or RX_PATTERN_NONE */
    uint8_t repeat;               /* bars, 1..16 */
} rx_song_row;

enum { RX_PLAY_PATTERN = 0, RX_PLAY_SONG = 1 };

/* Delay divisions */
enum {
    RX_DLY_1_16 = 0, RX_DLY_1_8T, RX_DLY_1_8, RX_DLY_3_16, RX_DLY_1_4, RX_DLY_COUNT
};

typedef struct {
    char    magic[4];
    uint8_t version;
    uint8_t drum_kit;         /* RX_KIT_* */
    uint8_t reserved0[2];
    char    name[RX_NAME_LEN];

    /* transport / master */
    uint8_t bpm_hi, bpm_lo;   /* bpm * 10, big endian (e.g. 1300 = 130.0) */
    uint8_t swing;            /* 0..127 */
    uint8_t master_vol;       /* 0..127 */
    uint8_t delay_div;        /* RX_DLY_* */
    uint8_t delay_fb;         /* 0..127 */
    uint8_t delay_level;      /* 0..127 */
    uint8_t total_accent;     /* 909 total accent 0..127 */
    uint8_t play_mode;        /* RX_PLAY_* */
    uint8_t flam_ms;          /* 5..45 */
    uint8_t reserved1[6];

    uint8_t mute[RX_NUM_TRACKS];

    /* pattern selection for pattern mode */
    uint8_t sel_acid[RX_ACID_TRACKS];
    uint8_t sel_drum;
    uint8_t reserved2;

    rx_acid_patch   acid_patch[RX_ACID_TRACKS];
    uint8_t         drum_param[RX_DRUM_VOICES][RX_DP_COUNT];

    rx_acid_pattern acid_pat[RX_ACID_TRACKS][RX_PATTERNS];
    rx_drum_pattern drum_pat[RX_PATTERNS];

    uint8_t     song_len;     /* 1..64 */
    uint8_t     song_loop;    /* 1 = loop song at end */
    uint8_t     reserved3[2];
    rx_song_row song[RX_SONG_ROWS];
} rx_project;

/* Initialise an empty project with sensible default sounds. */
void rx_project_init(rx_project* p);

/* Fill the project with the factory demo content (acid lines from
 * Replicant303 + 909 grooves + a demo song; drum_kit = RX_KIT_909). */
void rx_project_load_demo(rx_project* p);

/* Validate / clamp everything after loading from an untrusted source.
 * Returns 0 if the header is invalid. */
int rx_project_sanitise(rx_project* p);

static inline float rx_project_bpm(const rx_project* p)
{
    return (float)((p->bpm_hi << 8) | p->bpm_lo) * 0.1f;
}

static inline void rx_project_set_bpm(rx_project* p, float bpm)
{
    int v = (int)(bpm * 10.0f + 0.5f);
    if (v < 300) v = 300;
    if (v > 3000) v = 3000;
    p->bpm_hi = (uint8_t)(v >> 8);
    p->bpm_lo = (uint8_t)(v & 0xFF);
}

void rx_acid_pattern_clear(rx_acid_pattern* pat);
void rx_drum_pattern_clear(rx_drum_pattern* pat);

#ifdef __cplusplus
}
#endif

#endif /* RX_PROJECT_H */
