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
    { 1500, BTN_RIGHT, 1 }, { 1560, BTN_RIGHT, 0 },
    { 1700, BTN_RIGHT, 1 }, { 1760, BTN_RIGHT, 0 },
    { 1900, BTN_UP, 1 }, { 1960, BTN_UP, 0 },
    { 2100, BTN_UP, 1 }, { 2160, BTN_UP, 0 },
    { 2300, BTN_X, 1 }, { 2360, BTN_X, 0 },
    { 2500, BTN_Y, 1 }, { 2560, BTN_Y, 0 },
    { 3200, BTN_SELECT, 1 }, { 3260, BTN_SELECT, 0 },
    { 3500, BTN_RIGHT, 1 }, { 3560, BTN_RIGHT, 0 },
    { 3700, BTN_RIGHT, 1 }, { 3760, BTN_RIGHT, 0 },
    { 3900, BTN_A, 1 }, { 4000, BTN_UP, 1 }, { 4060, BTN_UP, 0 }, { 4160, BTN_UP, 1 }, { 4220, BTN_UP, 0 },
    { 4320, BTN_UP, 1 }, { 4380, BTN_UP, 0 }, { 4480, BTN_UP, 1 }, { 4540, BTN_UP, 0 }, { 4600, BTN_A, 0 },
    { 5600, BTN_R1, 1 }, { 5660, BTN_R1, 0 },
    { 7200, BTN_R1, 1 }, { 7260, BTN_R1, 0 },
    { 7600, BTN_DOWN, 1 }, { 7660, BTN_DOWN, 0 },
    { 7800, BTN_RIGHT, 1 }, { 7860, BTN_RIGHT, 0 },
    { 8000, BTN_A, 1 }, { 8060, BTN_A, 0 },
    { 8300, BTN_RIGHT, 1 }, { 8360, BTN_RIGHT, 0 },
    { 8500, BTN_X, 1 }, { 8560, BTN_X, 0 },
    { 9400, BTN_SELECT, 1 }, { 9460, BTN_SELECT, 0 },
    { 10600, BTN_R1, 1 }, { 10660, BTN_R1, 0 },
    { 12200, BTN_L1, 1 }, { 12260, BTN_L1, 0 },
    { 12360, BTN_L1, 1 }, { 12420, BTN_L1, 0 },
    { 12520, BTN_L1, 1 }, { 12580, BTN_L1, 0 },
    { 12680, BTN_L1, 1 }, { 12740, BTN_L1, 0 },
    { 14200, BTN_L1, 1 }, { 14260, BTN_L1, 0 },
    { 15600, -1, 0 }
};

/* ================================================================ main */
static void usage(const char* exe)
{
    fprintf(stderr,
            "ReplicantX0X " RX_VERSION " - acid + 909 groovebox for Linux handhelds\n"
            "usage: %s [--windowed|--fullscreen] [--scale N] [--rate HZ] [--home DIR]\n"
            "          [--tour FRAMES_DIR]  (scripted UI tour, writes BMP frames)\n", exe);
}

int main(int argc, char** argv)
{
    app_t* a = &g_app;
    input_state in;
    int fullscreen = -1, scale = 1, i;
    const char* tour_dir = NULL;
    const char* home = getenv("RX_HOME");
    Uint32 start_ms, tour_frame = 0;
    int tour_idx = 0;

    memset(a, 0, sizeof(*a));
    memset(&in, 0, sizeof(in));
    a->sample_rate = 48000;
    a->audio_buffer = 256;

    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--windowed")) fullscreen = 0;
        else if (!strcmp(argv[i], "--fullscreen")) fullscreen = 1;
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--rate") && i + 1 < argc) a->sample_rate = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--home") && i + 1 < argc) home = argv[++i];
        else if (!strcmp(argv[i], "--tour") && i + 1 < argc) tour_dir = argv[++i];
        else { usage(argv[0]); return 1; }
    }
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
    if (!tour_dir)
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
        if (tour_dir || !rx_io_load_project(&g_prj, path))
            rx_project_load_demo(&g_prj);
    }
    rx_engine_init(&g_eng, (float)a->sample_rate, &g_prj, g_delay, g_delay_frames);
    if (!tour_dir)
        load_settings(a);
    a->audio_buffer = a->audio_buffer ? a->audio_buffer : 256;

    if (!gfx_init(fullscreen, scale)) {
        SDL_Quit();
        return 1;
    }
    input_init(a->confirm_south);
    ui_init(a);
    if (tour_dir)
        g_eng.midi.clock_out = 0;   /* never talk to real gear during the tour */
    else
        midi_linux_start(&g_eng);
    SDL_PauseAudioDevice(a->audio, 0);

    if (!tour_dir)
        ui_toast(a, "REPLICANTX0X " RX_VERSION " - PRESS START");

    start_ms = SDL_GetTicks();
    while (!a->quit) {
        const Uint32 frame_start = SDL_GetTicks();

        if (tour_dir) {
            const Uint32 t = SDL_GetTicks() - start_ms;
            while (tour[tour_idx].ms <= (int)t) {
                if (tour[tour_idx].btn < 0) { a->quit = 1; break; }
                input_inject(tour[tour_idx].btn, tour[tour_idx].down);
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
        }

        {
            const Uint32 el = SDL_GetTicks() - frame_start;
            if (el < 25) SDL_Delay(25 - el); /* ~40 fps UI, keeps the A53/A55 cool */
        }
    }

    /* shutdown */
    SDL_PauseAudioDevice(a->audio, 1);
    if (a->export_thread) SDL_WaitThread(a->export_thread, NULL);
    midi_linux_stop();
    if (!tour_dir) {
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
