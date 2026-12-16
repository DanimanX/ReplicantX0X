/*
 * ReplicantX0X - Linux/SDL2 front-end
 * app.h : application state shared by main.c and ui.c
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_APP_H
#define RX_APP_H

#include <SDL.h>
#include "../../core/rx_engine.h"
#include "../../core/rx_gen.h"
#include "midi_linux.h"
#include "input.h"

#define RX_VERSION "0.0.4"

enum { PAGE_SONG = 0, PAGE_ACID1, PAGE_ACID2, PAGE_DRUMS, PAGE_MIXER, PAGE_SETUP, PAGE_COUNT };

enum { DLG_NONE = 0, DLG_QUIT, DLG_NEW, DLG_LOAD_DEMO, DLG_EXPORT, DLG_LOAD,
       DLG_SLOTS, DLG_NAME, DLG_OVERWRITE, DLG_PATTERN };

#define RX_SLOTS 16

/* what a project slot on disk holds (for the load / save browser) */
typedef struct {
    int   used;
    char  name[RX_NAME_LEN];
    float bpm;
    long  mtime;
} slot_info;

typedef struct {
    rx_engine*  eng;
    rx_project* prj;
    SDL_AudioDeviceID audio;
    int   sample_rate;
    int   audio_buffer;
    int   request_audio_restart;
    volatile float cpu_load;

    /* settings */
    int   slot;
    int   confirm_south;
    char  base_dir[512];

    /* ui */
    int   page;
    int   acid_view[RX_ACID_TRACKS];   /* 0 notes, 1 sound */
    int   acid_cursor[RX_ACID_TRACKS];
    int   acid_knob[RX_ACID_TRACKS];
    int   acid_scroll[RX_ACID_TRACKS]; /* lowest visible note */
    int   drum_view;
    int   drum_row, drum_col;
    int   drum_prow, drum_pcol;
    int   song_row, song_col, song_scroll;
    int   mix_col, mix_row, master_item;
    int   setup_item, setup_scroll;

    int   a_used, sel_used;

    int   clip_type; /* 0 none, 1 acid, 2 drum */
    rx_acid_pattern clip_acid;
    rx_drum_pattern clip_drum;

    /* load / save browser + name keyboard */
    slot_info slots[RX_SLOTS];
    int    slot_mode;      /* 0 load, 1 save */
    int    slot_cursor;
    int    kb_row, kb_col;
    int    kb_purpose;     /* 0 rename only, 1 rename + save to slot_cursor */
    char   kb_buf[RX_NAME_LEN];

    /* pattern generator dialog */
    int    gen_row;
    int    gen_acid_preset, gen_drum_preset;
    int    gen_style, gen_density;
    rx_acid_gen gen_acid[RX_ACID_TRACKS];
    uint32_t gen_seed;
    int    follow_row;     /* song mode: last song row the editors followed */

    char   toast[96];
    Uint32 toast_until;
    int    dialog;

    int    aud_note[RX_ACID_TRACKS];
    Uint32 aud_off_at[RX_ACID_TRACKS];

    float  meter[RX_NUM_TRACKS];
    float  out_meter[2];

    rx_midi_port_info ports[RX_MIDI_MAX_PORTS];
    int    nports;
    Uint32 ports_at;
    int    last_activity;
    Uint32 activity_until;

    /* export worker */
    SDL_Thread*    export_thread;
    volatile float export_progress;
    volatile int   export_busy;
    volatile int   export_ok;
    char           export_path[700];

    int quit;
    unsigned frame;
} app_t;

void ui_init(app_t* a);
void ui_update(app_t* a, input_state* in);
void ui_draw(app_t* a);
void ui_toast(app_t* a, const char* fmt, ...);

/* main.c services used by the UI */
int  app_save_slot(app_t* a, int slot);
int  app_load_slot(app_t* a, int slot);
void app_replace_project(app_t* a, const rx_project* p);
void app_save_settings(app_t* a);
void app_start_export(app_t* a, int midi);
void app_project_path(app_t* a, int slot, char* out, size_t n);
void app_scan_slots(app_t* a);

#endif
