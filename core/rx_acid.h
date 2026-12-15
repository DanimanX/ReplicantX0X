/*
 * ReplicantX0X - portable DSP core
 * rx_acid.h : TB-303 style voice, a C99 port of the Replicant303 engine
 * (PolyBLEP saw/square VCO, 4-pole diode ladder VCF, 303 envelopes with
 * accent + capacitor slide, 5-model distortion unit).
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_ACID_H
#define RX_ACID_H

#include "rx_math.h"
#include "rx_project.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RX_ACID_STACK 8

enum {
    RX_DIST_OFF = 0,
    RX_DIST_POCORAT,
    RX_DIST_TUBE,
    RX_DIST_HARDCLIP,
    RX_DIST_GERMANIUM,
    RX_DIST_WAVEFOLDER,
    RX_DIST_COUNT
};

typedef struct {
    float sr;

    /* VCO */
    int   wave;
    float phase, phase_inc;
    float sqr_hp_state, sqr_hp_coeff;
    float tune_factor;

    /* VCF (diode ladder) */
    float s[4];
    float f_hp_state, f_hp_alpha;
    float base_cutoff, reso, k, drive;

    /* envelopes */
    float vcf_env, vca_env, acc_env;
    int   gate, has_accent;
    float c_normal, c_accent, c_hold, c_release;

    /* distortion */
    int   dist_type;
    float dist_drive, dist_mix;
    float pre_hp_state, pre_hp_alpha;
    float post_lp_state, post_lp_alpha;
    float slew_state;

    /* voice */
    float target_hz, current_hz, slide_coeff, bend_factor;
    float env_mod, accent_amt;

    uint8_t stack_note[RX_ACID_STACK];
    int     stack_n;

    /* telemetry for the UI */
    int last_note;
    int slide_led, accent_led;
} rx_acid_voice;

void  rx_acid_init(rx_acid_voice* v, float sample_rate);
void  rx_acid_reset(rx_acid_voice* v);
void  rx_acid_apply_patch(rx_acid_voice* v, const rx_acid_patch* patch);

void  rx_acid_note_on(rx_acid_voice* v, int note, int velocity);
void  rx_acid_note_off(rx_acid_voice* v, int note);
void  rx_acid_all_notes_off(rx_acid_voice* v);
void  rx_acid_pitch_bend(rx_acid_voice* v, int value14); /* 0..16383 */

/* Render one mono sample (pre level/pan). */
float rx_acid_tick(rx_acid_voice* v);

int   rx_acid_is_active(const rx_acid_voice* v);

/* Parameter mapping helpers (shared with the UI for display) */
float rx_acid_cutoff_hz(uint8_t v);
float rx_acid_decay_sec(uint8_t v);

#ifdef __cplusplus
}
#endif

#endif /* RX_ACID_H */
