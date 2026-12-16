/*
 * ReplicantX0X - portable DSP core
 * rx_engine.h : the complete groovebox: 2 x acid voices + 909/707/808 kits,
 * x0x sequencer (pattern + song mode, swing, flam, slide/accent),
 * ping-pong delay, master limiter, MIDI in/out/clock.
 *
 * Threading contract (Linux build):
 *   - rx_engine_render() runs on the audio thread only.
 *   - midi_in  ring: produced by the MIDI thread, consumed by audio.
 *   - ui_in    ring: produced by the UI thread,   consumed by audio.
 *   - midi_out ring: produced by audio, consumed by the MIDI thread.
 *   - ui_out   ring: produced by audio, consumed by the UI thread.
 *   - The project struct is shared: single-byte edits from the UI are
 *     race-free; whole-project replacement must happen with audio paused.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_ENGINE_H
#define RX_ENGINE_H

#include "rx_math.h"
#include "rx_project.h"
#include "rx_acid.h"
#include "rx_drums.h"
#include "rx_ring.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RX_MAX_PENDING 24

typedef struct {
    uint8_t ch_acid[RX_ACID_TRACKS]; /* 0..15 */
    uint8_t ch_drum;                 /* 0..15 */
    uint8_t route_follow;            /* 1 = every channel plays the track shown in the UI */
    uint8_t sync_ext;                /* 1 = slave to incoming MIDI clock */
    uint8_t clock_out;               /* send clock + start/stop */
    uint8_t notes_out;               /* echo sequencer notes to MIDI out */
    uint8_t reserved;
} rx_midi_config;

typedef struct {
    int   voice;
    int   samples;
    float vel, acc;
} rx_pending_hit;

typedef struct {
    float       sr;
    rx_project* prj;

    rx_acid_voice acid[RX_ACID_TRACKS];
    rx_drum_kit   kit;

    /* parameter caches (detect edits from UI / CC) */
    rx_acid_patch acid_cache[RX_ACID_TRACKS];
    uint8_t       drum_cache[RX_DRUM_VOICES][RX_DP_COUNT];
    int           drum_kit_cache;
    int           params_valid;

    /* mixer state */
    float pan_l[RX_NUM_TRACKS], pan_r[RX_NUM_TRACKS];
    float send[RX_NUM_TRACKS];
    float mute_gain[RX_NUM_TRACKS];
    float acid_level[RX_ACID_TRACKS];

    /* delay */
    float* dly_buf;    /* interleaved stereo, dly_len frames (external memory) */
    int    dly_len;
    int    dly_pos;
    float  dly_time;   /* smoothed, samples */
    float  dly_lp_l, dly_lp_r;

    /* master */
    float lim_gain;

    /* transport */
    int    playing;
    double pos_ticks;      /* 24 PPQN position */
    double tick_inc;       /* ticks per sample (internal clock) */
    double next_step_tick;
    double last_step_tick;
    double next_clock;
    int    step_count;     /* steps since start */
    int    acid_step[RX_ACID_TRACKS];
    int    drum_step;
    int    play_acid[RX_ACID_TRACKS];
    int    play_drum;
    int    song_row, song_rep;
    int    cue_row;        /* UI: row to start from in song mode */
    int    last_mode;      /* play_mode seen at the last bar (detects live SONG/PATTERN switch) */

    /* acid sequencer gate */
    int    acid_note[RX_ACID_TRACKS];      /* sounding seq note or -1 */
    int    acid_held[RX_ACID_TRACKS];      /* held by slide */
    double acid_gate_off[RX_ACID_TRACKS];  /* tick, <0 = none */

    rx_pending_hit pending[RX_MAX_PENDING];
    uint16_t       drum_out_off;           /* drum MIDI notes to release next tick */
    int            acid_out_note[RX_ACID_TRACKS];

    /* external clock */
    int      ext_tick;
    double   ext_tick_samples;   /* smoothed samples per tick */
    uint64_t sample_clock;
    uint64_t last_clock_sample;
    int      ext_wait_first;     /* after Start, first F8 = tick 0 */

    /* rings */
    rx_ring midi_in;
    rx_ring ui_in;
    rx_ring midi_out;
    rx_ring ui_out;

    rx_midi_config midi;
    volatile int ui_track;      /* 0 acid1, 1 acid2, 2 drums */
    volatile int rec_armed;

    /* telemetry (read by the UI) */
    float track_peak[RX_NUM_TRACKS];
    float out_peak_l, out_peak_r;
    float ext_bpm;
    int   song_finished;
    int   midi_activity;  /* incremented on every incoming note */
    int   cur_frame;      /* frame index inside the block being rendered */
} rx_engine;

/* delay_mem must hold delay_frames * 2 floats (2 s at the sample rate is plenty). */
void rx_engine_init(rx_engine* e, float sample_rate, rx_project* prj,
                    float* delay_mem, int delay_frames);

/* Call after replacing the project content (audio must be paused). */
void rx_engine_project_changed(rx_engine* e);

/* Render interleaved stereo float. */
void rx_engine_render(rx_engine* e, float* out, int frames);

/* Transport helpers (UI thread -> engine through ui_in ring) */
void rx_engine_cmd_play(rx_engine* e);
void rx_engine_cmd_stop(rx_engine* e);
void rx_engine_cmd_panic(rx_engine* e);

/* UI audition helpers (non-recording) */
void rx_engine_audition_acid(rx_engine* e, int track, int note, int on, int accent);
void rx_engine_audition_drum(rx_engine* e, int voice, int accent);

/* Total song length in steps (for export progress). */
int  rx_engine_song_steps(const rx_project* p);

float rx_engine_delay_seconds(const rx_project* p);

#ifdef __cplusplus
}
#endif

#endif /* RX_ENGINE_H */
