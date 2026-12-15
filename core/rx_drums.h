/*
 * ReplicantX0X - portable DSP core
 * rx_drums.h : drum kits (TR-909 port of the Replicant909 voices, plus
 * selectable TR-707 and TR-808 models). All kits share the 11-voice layout
 * (BD, SD, LT, MT, HT, RS, CP analog models + 6-bit PCM CH/OH/CC/RC with
 * OH choke). Envelopes were rewritten as one-multiply recursions so the
 * per-sample cost has no exp()/pow() calls (cheap on Cortex-A53 and easy
 * to move to a soft-core or fixed-point datapath).
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_DRUMS_H
#define RX_DRUMS_H

#include "rx_math.h"
#include "rx_project.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RX_ROM_RATE      32000
#define RX_ROM_CH_LEN    4096
#define RX_ROM_OH_LEN    16384
#define RX_ROM_CC_LEN    32768
#define RX_ROM_RC_LEN    32768

typedef struct {
    int   id;
    int   kit;           /* RX_KIT_* this voice was triggered with */
    int   active;
    float sr;

    /* cached knob values 0..1 */
    float tune, decay, tone, attack, level;

    /* per hit */
    float gain;          /* velocity * accent boost * level * voice makeup */
    float accent;
    float t;             /* seconds since trigger (clap bursts) */
    float dt;

    float ph1, ph2, ph3;
    float f1, f2, f3;    /* base frequencies in cycles/sample */
    float e1, e2, e3, e4, e5; /* envelopes */
    float c1, c2, c3, c4, c5; /* envelope coefficients */
    float k1, k2, k3;    /* misc per-hit constants */

    rx_svf   svf;
    rx_noise noise;

    /* PCM */
    float playhead, pstep;
    int   choking;
    float choke_gain, choke_c;

    float peak;          /* UI meter, decayed by the UI */
} rx_drum_voice;

typedef struct {
    rx_drum_voice v[RX_DRUM_VOICES];
    int   kit;           /* RX_KIT_* currently selected */
    float sr;
} rx_drum_kit;

/* Build the 6-bit cymbal ROMs (deterministic). Called by rx_drums_init. */
void rx_drums_build_rom(void);

/* Read-only access to the ROMs (for exporting them as FPGA .hex/.mif). */
const int8_t* rx_drums_rom(int which, int* length); /* which: RX_CH, RX_OH, RX_CC, RX_RC */

void  rx_drums_init(rx_drum_kit* kit, float sample_rate);
void  rx_drums_reset(rx_drum_kit* kit);
/* Select the drum kit (RX_KIT_909 / RX_KIT_707 / RX_KIT_808). Resets voices. */
void  rx_drums_set_kit(rx_drum_kit* kit, int kit_id);

/* params: drum_param[voice][RX_DP_*] from the project */
void  rx_drums_apply_params(rx_drum_kit* kit, const uint8_t params[RX_DRUM_VOICES][RX_DP_COUNT]);

/* velocity 0..1, accent 0..1 (total accent amount when accented, else 0) */
void  rx_drums_trigger(rx_drum_kit* kit, int voice, float velocity, float accent);

float rx_drum_voice_tick(rx_drum_voice* v);

/* General MIDI / TR-909 note mapping (same table as Replicant909) */
int   rx_drums_note_to_voice(int note);
int   rx_drums_voice_to_note(int voice);

extern const char* const rx_drum_short_names[RX_DRUM_VOICES];

/* Kit-aware names and parameter metadata (for the UI). */
const char* rx_drums_kit_name(int kit);
const char* rx_drums_voice_name(int kit, int voice);
const char* rx_drums_voice_short(int kit, int voice);
int         rx_drums_param_used(int kit, int voice, int param);

#ifdef __cplusplus
}
#endif

#endif /* RX_DRUMS_H */
