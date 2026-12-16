/*
 * ReplicantX0X - Linux/SDL2 front-end
 * main.c : boot, audio device, settings, persistence, export worker and
 * the scripted "tour" used to produce the README GIF.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "app.h"
#include "gfx.h"
#include "../../io/rx_io.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAX_BLOCK 4096

static rx_project g_prj;
static rx_engine  g_eng;
static float*     g_delay;
static int        g_delay_frames;
static float      g_mix[MAX_BLOCK * 2];
static app_t      g_app;

static double mono_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

/* ================================================================ audio */
static void audio_cb(void* user, Uint8* stream, int len)
{
    app_t* a = (app_t*)user;
    int16_t* out = (int16_t*)stream;
    int frames = len / 4, done = 0, i;
    const double t0 = mono_now();

    midi_linux_block_start(t0 + (double)frames / a->sample_rate, a->sample_rate);

    while (done < frames) {
        const int n = frames - done > MAX_BLOCK ? MAX_BLOCK : frames - done;
        rx_engine_render(a->eng, g_mix, n);
        for (i = 0; i < n * 2; ++i) {
            float s = g_mix[i] * 32767.0f;
            if (s > 32767.0f) s = 32767.0f;
            if (s < -32768.0f) s = -32768.0f;
            out[done * 2 + i] = (int16_t)s;
        }
        done += n;
    }
    {
        const float load = (float)((mono_now() - t0) * a->sample_rate / (double)frames);
        a->cpu_load += (load - a->cpu_load) * 0.1f;
    }
}

static int audio_open(app_t* a)
{
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = a->sample_rate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = (Uint16)a->audio_buffer;
    want.callback = audio_cb;
    want.userdata = a;
    a->audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (!a->audio) {
        fprintf(stderr, "audio: %s\n", SDL_GetError());
        return 0;
    }
    a->sample_rate = have.freq;
    fprintf(stderr, "audio: %d Hz, %d frames (%s)\n", have.freq, have.samples, SDL_GetCurrentAudioDriver());
    return 1;
}

/* ================================================================ paths */
static void ensure_dir(const char* p)
{
    if (mkdir(p, 0755) != 0 && errno != EEXIST)
        fprintf(stderr, "mkdir %s: %s\n", p, strerror(errno));
}

void app_project_path(app_t* a, int slot, char* out, size_t n)
{
    if (slot < 0)
        snprintf(out, n, "%s/projects/autosave.rx0x", a->base_dir);
    else
        snprintf(out, n, "%s/projects/slot%02d.rx0x", a->base_dir, slot + 1);
}

/* ================================================================ settings */
static void settings_path(app_t* a, char* out, size_t n)
{
    snprintf(out, n, "%s/settings.cfg", a->base_dir);
}

void app_save_settings(app_t* a)
{
    char path[600];
    FILE* f;
    const rx_midi_config* m = &a->eng->midi;
    settings_path(a, path, sizeof(path));
    f = fopen(path, "w");
    if (!f)
        return;
    fprintf(f, "# ReplicantX0X settings\n");
    fprintf(f, "slot=%d\nbuffer=%d\nconfirm_south=%d\n", a->slot, a->audio_buffer, a->confirm_south);
    fprintf(f, "ch_acid1=%d\nch_acid2=%d\nch_drums=%d\n", m->ch_acid[0], m->ch_acid[1], m->ch_drum);
    fprintf(f, "route_follow=%d\nsync_ext=%d\nclock_out=%d\nnotes_out=%d\n",
            m->route_follow, m->sync_ext, m->clock_out, m->notes_out);
    fclose(f);
}

static void load_settings(app_t* a)
{
    char path[600], line[128];
    FILE* f;
    rx_midi_config* m = &a->eng->midi;
    settings_path(a, path, sizeof(path));
    f = fopen(path, "r");
    if (!f)
        return;
    while (fgets(line, sizeof(line), f)) {
        char key[64];
        int v;
        if (line[0] == '#' || sscanf(line, "%63[^=]=%d", key, &v) != 2)
            continue;
        if (!strcmp(key, "slot")) a->slot = rx_clampi(v, 0, 15);
        else if (!strcmp(key, "buffer")) a->audio_buffer = (v == 128 || v == 256 || v == 512 || v == 1024) ? v : 256;
        else if (!strcmp(key, "confirm_south")) a->confirm_south = v ? 1 : 0;
        else if (!strcmp(key, "ch_acid1")) m->ch_acid[0] = (uint8_t)rx_clampi(v, 0, 15);
        else if (!strcmp(key, "ch_acid2")) m->ch_acid[1] = (uint8_t)rx_clampi(v, 0, 15);
        else if (!strcmp(key, "ch_drums")) m->ch_drum = (uint8_t)rx_clampi(v, 0, 15);
        else if (!strcmp(key, "route_follow")) m->route_follow = v ? 1 : 0;
        else if (!strcmp(key, "sync_ext")) m->sync_ext = v ? 1 : 0;
        else if (!strcmp(key, "clock_out")) m->clock_out = v ? 1 : 0;
        else if (!strcmp(key, "notes_out")) m->notes_out = v ? 1 : 0;
    }
    fclose(f);
}

/* ================================================================ projects */
void app_replace_project(app_t* a, const rx_project* p)
{
    rx_engine_cmd_panic(a->eng);
    SDL_Delay(30);
    if (a->audio) SDL_LockAudioDevice(a->audio);
    *a->prj = *p;
    a->eng->playing = 0;
    rx_engine_project_changed(a->eng);
    if (a->audio) SDL_UnlockAudioDevice(a->audio);
}

int app_save_slot(app_t* a, int slot)
{
    char path[600];
    rx_project snap;
    app_project_path(a, slot, path, sizeof(path));
    snap = *a->prj;
    return rx_io_save_project(&snap, path);
}

int app_load_slot(app_t* a, int slot)
{
    static rx_project tmp;
    char path[600];
    app_project_path(a, slot, path, sizeof(path));
    if (!rx_io_load_project(&tmp, path))
        return 0;
    app_replace_project(a, &tmp);
    return 1;
}

void app_scan_slots(app_t* a)
{
    static rx_project tmp;
    char path[600];
    int i;
    for (i = 0; i < RX_SLOTS; ++i) {
        slot_info* s = &a->slots[i];
        struct stat st;
        memset(s, 0, sizeof(*s));
        app_project_path(a, i, path, sizeof(path));
        if (!rx_io_load_project(&tmp, path))
            continue;
        s->used = 1;
        memcpy(s->name, tmp.name, RX_NAME_LEN);
        s->name[RX_NAME_LEN - 1] = 0;
        s->bpm = rx_project_bpm(&tmp);
        if (stat(path, &st) == 0)
            s->mtime = (long)st.st_mtime;
    }
}

/* ================================================================ export */
static rx_project g_export_prj;
static int        g_export_midi;

static int export_progress(float p, void* user)
{
    ((app_t*)user)->export_progress = p;
    return 0;
}

static int export_thread(void* user)
{
    app_t* a = (app_t*)user;
    if (g_export_midi)
        a->export_ok = rx_io_export_midi(&g_export_prj, a->export_path);
    else
        a->export_ok = rx_io_render_wav(&g_export_prj, a->export_path, a->sample_rate, export_progress, a);
    a->export_progress = 1.0f;
    a->export_busy = 0;
    return 0;
}

void app_start_export(app_t* a, int midi)
{
    char name[RX_NAME_LEN + 1];
    int i;
    if (a->export_busy)
        return;
    memcpy(name, a->prj->name, RX_NAME_LEN);
    name[RX_NAME_LEN] = 0;
    for (i = 0; name[i]; ++i)
        if (!((name[i] >= 'A' && name[i] <= 'Z') || (name[i] >= '0' && name[i] <= '9') || name[i] == '-' || name[i] == '_'))
            name[i] = '_';
    if (!name[0])
        snprintf(name, sizeof(name), "UNTITLED");
    snprintf(a->export_path, sizeof(a->export_path), "%s/exports/%s.%s", a->base_dir, name, midi ? "mid" : "wav");
    g_export_prj = *a->prj;
    g_export_midi = midi;
    a->export_progress = 0.0f;
    a->export_busy = 1;
    a->export_ok = 0;
    a->dialog = DLG_EXPORT;
    a->export_thread = SDL_CreateThread(export_thread, "rx_export", a);
    if (!a->export_thread) {
        a->export_busy = 0;
        a->dialog = DLG_NONE;
        ui_toast(a, "EXPORT FAILED");
    }
}

/* ================================================================ tour */
typedef struct { int ms, btn, down; } tour_ev;

/* Scripted walk-through, also an end-to-end UI smoke test. */
static const tour_ev tour[] = {
    { 300, BTN_START, 1 }, { 360, BTN_START, 0 },
    /* ACID 1 notes */
    { 1500, BTN_RIGHT, 1 }, { 1560, BTN_RIGHT, 0 },
    { 1700, BTN_RIGHT, 1 }, { 1760, BTN_RIGHT, 0 },
    { 1900, BTN_UP, 1 }, { 1960, BTN_UP, 0 },
    { 2100, BTN_UP, 1 }, { 2160, BTN_UP, 0 },
    { 2300, BTN_X, 1 }, { 2360, BTN_X, 0 },
    { 2500, BTN_Y, 1 }, { 2560, BTN_Y, 0 },
    /* ACID 1 sound */
    { 3200, BTN_SELECT, 1 }, { 3260, BTN_SELECT, 0 },
    { 3500, BTN_RIGHT, 1 }, { 3560, BTN_RIGHT, 0 },
    { 3700, BTN_RIGHT, 1 }, { 3760, BTN_RIGHT, 0 },
    { 3900, BTN_A, 1 }, { 4000, BTN_UP, 1 }, { 4060, BTN_UP, 0 }, { 4160, BTN_UP, 1 }, { 4220, BTN_UP, 0 },
    { 4320, BTN_UP, 1 }, { 4380, BTN_UP, 0 }, { 4480, BTN_UP, 1 }, { 4540, BTN_UP, 0 }, { 4600, BTN_A, 0 },
    /* ACID 2 notes */
    { 5600, BTN_R1, 1 }, { 5660, BTN_R1, 0 },
    /* DRUMS grid, 909 */
    { 7200, BTN_R1, 1 }, { 7260, BTN_R1, 0 },
    { 7600, BTN_DOWN, 1 }, { 7660, BTN_DOWN, 0 },
    { 7800, BTN_RIGHT, 1 }, { 7860, BTN_RIGHT, 0 },
    { 8000, BTN_A, 1 }, { 8060, BTN_A, 0 },
    { 8300, BTN_RIGHT, 1 }, { 8360, BTN_RIGHT, 0 },
    { 8500, BTN_X, 1 }, { 8560, BTN_X, 0 },
    /* DRUMS grid: cycle kits 909 -> 707 -> 808 -> 909 (SELECT + R1) */
    { 9000, BTN_SELECT, 1 }, { 9050, BTN_R1, 1 }, { 9120, BTN_R1, 0 }, { 9180, BTN_SELECT, 0 },
    { 11800, BTN_SELECT, 1 }, { 11850, BTN_R1, 1 }, { 11920, BTN_R1, 0 }, { 11980, BTN_SELECT, 0 },
    { 14600, BTN_SELECT, 1 }, { 14650, BTN_R1, 1 }, { 14720, BTN_R1, 0 }, { 14780, BTN_SELECT, 0 },
    /* DRUMS sound view, 909 */
    { 17000, BTN_SELECT, 1 }, { 17060, BTN_SELECT, 0 },
    /* DRUMS sound: 707, 808, back to 909 */
    { 21000, BTN_SELECT, 1 }, { 21050, BTN_R1, 1 }, { 21120, BTN_R1, 0 }, { 21180, BTN_SELECT, 0 },
    { 24200, BTN_SELECT, 1 }, { 24250, BTN_R1, 1 }, { 24320, BTN_R1, 0 }, { 24380, BTN_SELECT, 0 },
    { 27400, BTN_SELECT, 1 }, { 27450, BTN_R1, 1 }, { 27520, BTN_R1, 0 }, { 27580, BTN_SELECT, 0 },
    /* MIXER */
    { 30200, BTN_R1, 1 }, { 30260, BTN_R1, 0 },
    { 30600, BTN_DOWN, 1 }, { 30660, BTN_DOWN, 0 },
    { 30800, BTN_RIGHT, 1 }, { 30860, BTN_RIGHT, 0 },
    { 31000, BTN_A, 1 }, { 31060, BTN_A, 0 },
    { 31300, BTN_RIGHT, 1 }, { 31360, BTN_RIGHT, 0 },
    { 31500, BTN_X, 1 }, { 31560, BTN_X, 0 },
    /* SONG, then SETUP */
    { 34000, BTN_L1, 1 }, { 34060, BTN_L1, 0 },
    { 34160, BTN_L1, 1 }, { 34220, BTN_L1, 0 },
    { 34320, BTN_L1, 1 }, { 34380, BTN_L1, 0 },
    { 34480, BTN_L1, 1 }, { 34540, BTN_L1, 0 },
    { 35600, BTN_L1, 1 }, { 35660, BTN_L1, 0 },
    { 37400, -1, 0 }
};

/* Scripted "Blade acid techno" promo: plays the blade project from the top
 * and performs live edits (pages, knob sweeps) while the video is captured.
 * Times in ms from capture start; START at 0.30 s and bar = 1777.8 ms at
 * 135 BPM: bars 1-2 intro, 3-4 four-on-floor, 5-6 acid 2, 7-8 drop line,
 * 9-10 both voices, 11-12 breakdown, 13-15 drop, 16 fill, 17-18 drop,
 * 19 end fill. */
static const tour_ev promo[] = {
    { 300, BTN_START, 1 }, { 360, BTN_START, 0 },
    /* bar 1: ACID 1 notes, walk the cursor */
    { 1200, BTN_RIGHT, 1 }, { 1250, BTN_RIGHT, 0 },
    { 1400, BTN_RIGHT, 1 }, { 1450, BTN_RIGHT, 0 },
    { 1600, BTN_RIGHT, 1 }, { 1650, BTN_RIGHT, 0 },
    /* bar 3: DRUMS grid, live kit cycle 909 -> 707 -> 808 -> 909 */
    { 3700, BTN_R1, 1 }, { 3760, BTN_R1, 0 },   /* ACID 2 */
    { 3850, BTN_R1, 1 }, { 3910, BTN_R1, 0 },   /* DRUMS */
    { 4300, BTN_SELECT, 1 }, { 4350, BTN_R1, 1 }, { 4400, BTN_R1, 0 }, { 4450, BTN_SELECT, 0 },
    { 5300, BTN_SELECT, 1 }, { 5350, BTN_R1, 1 }, { 5400, BTN_R1, 0 }, { 5450, BTN_SELECT, 0 },
    { 6300, BTN_SELECT, 1 }, { 6350, BTN_R1, 1 }, { 6400, BTN_R1, 0 }, { 6450, BTN_SELECT, 0 },
    /* bar 5: MIXER */
    { 7250, BTN_R1, 1 }, { 7310, BTN_R1, 0 },
    /* bar 7: ACID 1 sound view, sweep CUTOFF fully open then closed */
    { 10650, BTN_L1, 1 }, { 10710, BTN_L1, 0 }, /* MIXER -> DRUMS */
    { 10800, BTN_L1, 1 }, { 10860, BTN_L1, 0 }, /* -> ACID 2 */
    { 10950, BTN_L1, 1 }, { 11010, BTN_L1, 0 }, /* -> ACID 1 */
    { 11100, BTN_SELECT, 1 }, { 11160, BTN_SELECT, 0 }, /* sound view */
    { 11250, BTN_RIGHT, 1 }, { 11300, BTN_RIGHT, 0 },
    { 11390, BTN_RIGHT, 1 }, { 11440, BTN_RIGHT, 0 },   /* CUTOFF */
    { 11600, BTN_A, 1 },
    { 11700, BTN_RIGHT, 1 }, { 12600, BTN_RIGHT, 0 },   /* open to max */
    { 12850, BTN_LEFT, 1 }, { 13750, BTN_LEFT, 0 },     /* close to min */
    { 14000, BTN_A, 0 },
    /* bar 9: ACID 2 sound view, sweep CUTOFF open then closed */
    { 14500, BTN_R1, 1 }, { 14560, BTN_R1, 0 }, /* ACID 2 */
    { 14800, BTN_SELECT, 1 }, { 14860, BTN_SELECT, 0 },
    { 14950, BTN_RIGHT, 1 }, { 15000, BTN_RIGHT, 0 },
    { 15090, BTN_RIGHT, 1 }, { 15140, BTN_RIGHT, 0 },   /* CUTOFF */
    { 15300, BTN_A, 1 },
    { 15400, BTN_RIGHT, 1 }, { 16300, BTN_RIGHT, 0 },   /* open */
    { 16550, BTN_LEFT, 1 }, { 17450, BTN_LEFT, 0 },     /* close */
    { 17700, BTN_A, 0 },
    /* bar 11: SONG page through the breakdown */
    { 18150, BTN_L1, 1 }, { 18210, BTN_L1, 0 }, /* ACID 1 */
    { 18300, BTN_L1, 1 }, { 18360, BTN_L1, 0 }, /* SONG */
    { 18800, BTN_DOWN, 1 }, { 18860, BTN_DOWN, 0 },
    { 19000, BTN_DOWN, 1 }, { 19060, BTN_DOWN, 0 },
    { 19200, BTN_DOWN, 1 }, { 19260, BTN_DOWN, 0 },
    /* bar 13: the drop, ACID 1 notes view */
    { 21650, BTN_R1, 1 }, { 21710, BTN_R1, 0 }, /* ACID 1 */
    { 21850, BTN_SELECT, 1 }, { 21910, BTN_SELECT, 0 }, /* notes view */
    { 22300, BTN_RIGHT, 1 }, { 22350, BTN_RIGHT, 0 },
    { 22500, BTN_RIGHT, 1 }, { 22550, BTN_RIGHT, 0 },
    { 22700, BTN_RIGHT, 1 }, { 22750, BTN_RIGHT, 0 },
    /* bar 16: fill, DRUMS grid */
    { 26900, BTN_R1, 1 }, { 26960, BTN_R1, 0 }, /* ACID 2 */
    { 27050, BTN_R1, 1 }, { 27110, BTN_R1, 0 }, /* DRUMS */
    /* bar 17: MIXER for the final drop */
    { 28700, BTN_R1, 1 }, { 28760, BTN_R1, 0 },
    { 35500, -1, 0 }
};

/* ================================================================ main */
static void usage(const char* exe)
{
    fprintf(stderr,
            "ReplicantX0X " RX_VERSION " - acid + 909/707/808 groovebox for Linux handhelds\n"
            "usage: %s [--windowed|--fullscreen] [--scale N] [--width 640..864] [--rate HZ] [--home DIR]\n"
            "          [--tour FRAMES_DIR]  (scripted UI tour, writes BMP frames)\n"
            "          [--promo FRAMES_DIR] [--project FILE]  (Blade promo capture at 30 fps)\n", exe);
}

int main(int argc, char** argv)
{
    app_t* a = &g_app;
    input_state in;
    int fullscreen = -1, scale = 1, width = 0, i;
    const char* tour_dir = NULL;
    const char* promo_dir = NULL;
    const char* project = NULL;
    const char* home = getenv("RX_HOME");
    Uint32 start_ms, tour_frame = 0;
    int tour_idx = 0;
    const tour_ev* script = NULL;
    const char* capture_dir = NULL;

    memset(a, 0, sizeof(*a));
    memset(&in, 0, sizeof(in));
    a->sample_rate = 48000;
    a->audio_buffer = 256;

    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--windowed")) fullscreen = 0;
        else if (!strcmp(argv[i], "--fullscreen")) fullscreen = 1;
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--width") && i + 1 < argc) width = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--rate") && i + 1 < argc) a->sample_rate = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--home") && i + 1 < argc) home = argv[++i];
        else if (!strcmp(argv[i], "--tour") && i + 1 < argc) tour_dir = argv[++i];
        else if (!strcmp(argv[i], "--promo") && i + 1 < argc) promo_dir = argv[++i];
        else if (!strcmp(argv[i], "--project") && i + 1 < argc) project = argv[++i];
        else { usage(argv[0]); return 1; }
    }
    if (tour_dir) { script = tour; capture_dir = tour_dir; }
    if (promo_dir) { script = promo; capture_dir = promo_dir; }
    if (fullscreen < 0)
        fullscreen = !(getenv("DISPLAY") || getenv("WAYLAND_DISPLAY"));

    if (home) snprintf(a->base_dir, sizeof(a->base_dir), "%s", home);
    else if (!getcwd(a->base_dir, sizeof(a->base_dir))) snprintf(a->base_dir, sizeof(a->base_dir), ".");
    {
        char p[600];
        ensure_dir(a->base_dir);
        snprintf(p, sizeof(p), "%s/projects", a->base_dir); ensure_dir(p);
        snprintf(p, sizeof(p), "%s/exports", a->base_dir);  ensure_dir(p);
    }

    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    {
        /* PortMaster / firmware controller DBs */
        const char* db = getenv("SDL_GAMECONTROLLERCONFIG_FILE");
        if (db) SDL_GameControllerAddMappingsFromFile(db);
        SDL_GameControllerAddMappingsFromFile("gamecontrollerdb.txt");
    }
    SDL_DisableScreenSaver();

    a->eng = &g_eng;
    a->prj = &g_prj;

    /* engine needs the final sample rate: probe audio first */
    if (!script)
        load_settings(a);        /* audio buffer size; MIDI part is reloaded after engine init */
    if (!audio_open(a)) {
        SDL_Quit();
        return 1;
    }

    g_delay_frames = a->sample_rate * 2 + 64;
    g_delay = (float*)calloc((size_t)g_delay_frames * 2, sizeof(float));
    if (!g_delay) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }

    {
        char path[600];
        app_project_path(a, -1, path, sizeof(path));
        if (project) {
            if (!rx_io_load_project(&g_prj, project))
                fprintf(stderr, "promo: cannot load %s, using demo\n", project);
            if (g_prj.play_mode == RX_PLAY_PATTERN)
                rx_project_load_demo(&g_prj);
        } else if (script || !rx_io_load_project(&g_prj, path)) {
            rx_project_load_demo(&g_prj);
        }
    }
    rx_engine_init(&g_eng, (float)a->sample_rate, &g_prj, g_delay, g_delay_frames);
    if (!script)
        load_settings(a);
    a->audio_buffer = a->audio_buffer ? a->audio_buffer : 256;

    if (!width && getenv("RX_WIDTH"))
        width = atoi(getenv("RX_WIDTH"));
    if (!gfx_init(fullscreen, scale, width)) {
        SDL_Quit();
        return 1;
    }
    input_init(a->confirm_south);
    ui_init(a);
    if (script) {
        g_eng.midi.clock_out = 0;   /* never talk to real gear during scripted runs */
        if (capture_dir && project) {
            /* promo: start from the top of the song, no loop, no external sync */
            g_prj.song_loop = 0;
        }
    } else {
        midi_linux_start(&g_eng);
    }
    SDL_PauseAudioDevice(a->audio, 0);

    if (!script)
        ui_toast(a, "REPLICANTX0X " RX_VERSION " - PRESS START");

    start_ms = SDL_GetTicks();
    while (!a->quit) {
        const Uint32 frame_start = SDL_GetTicks();

        if (script) {
            const Uint32 t = SDL_GetTicks() - start_ms;
            while (script[tour_idx].ms <= (int)t) {
                if (script[tour_idx].btn < 0) { a->quit = 1; break; }
                input_inject(script[tour_idx].btn, script[tour_idx].down);
                tour_idx++;
            }
        }

        input_update(&in);
        ui_update(a, &in);

        if (a->request_audio_restart) {
            a->request_audio_restart = 0;
            SDL_CloseAudioDevice(a->audio);
            if (!audio_open(a)) {
                a->audio_buffer = 256;
                audio_open(a);
            }
            SDL_PauseAudioDevice(a->audio, 0);
        }

        ui_draw(a);

        if (tour_dir) {
            const Uint32 t = SDL_GetTicks() - start_ms;
            if (t >= tour_frame * 100) {   /* 10 fps capture */
                char p[700];
                snprintf(p, sizeof(p), "%s/frame_%04u.bmp", tour_dir, tour_frame);
                gfx_screenshot(p);
                tour_frame++;
            }
        } else if (promo_dir) {
            char p[700];
            FILE* tf;
            snprintf(p, sizeof(p), "%s/frame_%04u.bmp", promo_dir, tour_frame);
            gfx_screenshot(p);
            snprintf(p, sizeof(p), "%s/frames.txt", promo_dir);
            tf = fopen(p, tour_frame ? "a" : "w");
            if (tf) {
                fprintf(tf, "%u %u\n", tour_frame, (unsigned)(SDL_GetTicks() - start_ms));
                fclose(tf);
            }
            tour_frame++;
        }

        {
            const Uint32 el = SDL_GetTicks() - frame_start;
            const Uint32 target = promo_dir ? 33 : 25; /* promo: 30 fps, UI otherwise ~40 fps */
            if (el < target) SDL_Delay(target - el);
        }
    }

    /* shutdown */
    SDL_PauseAudioDevice(a->audio, 1);
    if (a->export_thread) SDL_WaitThread(a->export_thread, NULL);
    midi_linux_stop();
    if (!script) {
        app_save_slot(a, -1);   /* autosave */
        app_save_settings(a);
    }
    SDL_CloseAudioDevice(a->audio);
    input_shutdown();
    gfx_shutdown();
    SDL_Quit();
    free(g_delay);
    return 0;
}
