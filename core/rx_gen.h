/*
 * ReplicantX0X - portable DSP core
 * rx_gen.h : pattern library and generators.
 *   - factory acid line presets (Replicant303 lines + extra)
 *   - factory drum groove presets (909-style programming)
 *   - random acid line generator (scale / key / density / accent / slide)
 *   - random drum groove generator (style + density)
 * No heap, no libc rand(): a tiny xorshift RNG keeps results reproducible
 * for a given seed (useful for tests and for the FPGA port).
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_GEN_H
#define RX_GEN_H

#include <stdint.h>
#include "rx_project.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    RX_SCALE_MINOR = 0,
    RX_SCALE_PHRYGIAN,
    RX_SCALE_DORIAN,
    RX_SCALE_MINOR_PENTA,
    RX_SCALE_BLUES,
    RX_SCALE_HARMONIC,
    RX_SCALE_OCTAVES,     /* root / octave / fifth only: classic pedal lines */
    RX_SCALE_COUNT
};

enum {
    RX_GROOVE_TECHNO = 0,
    RX_GROOVE_HOUSE,
    RX_GROOVE_ACID,
    RX_GROOVE_BREAKS,
    RX_GROOVE_ELECTRO,
    RX_GROOVE_MINIMAL,
    RX_GROOVE_HARD,
    RX_GROOVE_COUNT
};

typedef struct {
    int key;        /* 0..11, 0 = C */
    int scale;      /* RX_SCALE_* */
    int base;       /* MIDI note of the lowest root (e.g. 36 = C2) */
    int density;    /* 0..100: % of steps with a note */
    int accent;     /* 0..100 */
    int slide;      /* 0..100 */
    int octave;     /* 0..100: chance of octave jumps */
} rx_acid_gen;

/* xorshift32; *state must be non-zero (0 is replaced by a constant) */
uint32_t rx_gen_rand(uint32_t* state);

int         rx_gen_acid_preset_count(void);
const char* rx_gen_acid_preset_name(int i);
/* Load preset i into pat, shifted by key semitones (0..11). Length 16, no transpose. */
void        rx_gen_acid_preset(rx_acid_pattern* pat, int i, int key);

int         rx_gen_drum_preset_count(void);
const char* rx_gen_drum_preset_name(int i);
void        rx_gen_drum_preset(rx_drum_pattern* pat, int i);

const char* rx_gen_scale_name(int scale);
const char* rx_gen_groove_name(int style);

void rx_gen_acid_defaults(rx_acid_gen* g, int track);
/* Writes a random acid line. Keeps pat->length and pat->transpose. */
void rx_gen_acid_random(rx_acid_pattern* pat, const rx_acid_gen* g, uint32_t* seed);
/* Writes a random groove in the given style; density 0..100. Keeps length. */
void rx_gen_drum_random(rx_drum_pattern* pat, int style, int density, uint32_t* seed);

#ifdef __cplusplus
}
#endif

#endif /* RX_GEN_H */
