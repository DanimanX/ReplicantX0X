/*
 * ReplicantX0X - Linux/SDL2 front-end
 * ui.c : pages, editing logic and drawing.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "app.h"
#include "gfx.h"
#include "../../core/rx_acid.h"
#include "../../core/rx_drums.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ------------------------------------------------------------ palette */
#define C_BG      0x0A0C11
#define C_PANEL   0x141820
#define C_PANEL2  0x1B212C
#define C_GRID    0x262E3B
#define C_GRID2   0x323C4C
#define C_TEXT    0xD4DAE4
#define C_DIM     0x66707F
#define C_WHITE   0xFFFFFF
#define C_RED     0xFF3B3B
#define C_CYAN    0x00E5FF
#define C_ORANGE  0xF36B21
#define C_YELLOW  0xF4B025
#define C_PURPLE  0xB066FF
#define C_GREEN   0x39FF88
#define C_BLACKKEY 0x10141B

static const gfx_color page_color[PAGE_COUNT] = { C_GREEN, C_RED, C_CYAN, C_ORANGE, C_YELLOW, C_PURPLE };
static const char* const page_name[PAGE_COUNT] = { "SONG", "ACID 1", "ACID 2", "DRUMS", "MIXER", "SETUP" };
static const char* const note_names[12] = { "C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-" };
static const char* const dist_names[RX_DIST_COUNT] = { "OFF", "RAT", "TUBE", "HARD", "FUZZ", "FOLD" };
static const char* const dly_names[RX_DLY_COUNT] = { "1/16", "1/8T", "1/8", "3/16", "1/4" };

static int last_note[RX_ACID_TRACKS] = { 36, 48 };

/* ------------------------------------------------------------ helpers */
void ui_toast(app_t* a, const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(a->toast, sizeof(a->toast), fmt, ap);
    va_end(ap);
    a->toast_until = SDL_GetTicks() + 2200;
}

static void note_str(int n, char* out)
{
    snprintf(out, 5, "%s%d", note_names[n % 12], n / 12 - 1);
}

static int is_black(int n)
{
    const int k = n % 12;
    return k == 1 || k == 3 || k == 6 || k == 8 || k == 10;
}

static void adj_u8(uint8_t* v, int delta, int lo, int hi)
{
    int x = (int)*v + delta;
    if (x < lo) x = lo;
    if (x > hi) x = hi;
    *v = (uint8_t)x;
}

static int acid_track_of_page(int page) { return page == PAGE_ACID2 ? 1 : 0; }

static rx_acid_pattern* cur_acid(app_t* a, int t)
{
    int pi = a->prj->sel_acid[t];
    if (pi == RX_PATTERN_NONE) {
        a->prj->sel_acid[t] = 0;
        pi = 0;
    }
    return &a->prj->acid_pat[t][pi];
}

static rx_drum_pattern* cur_drum(app_t* a)
{
    int pi = a->prj->sel_drum;
    if (pi == RX_PATTERN_NONE) {
        a->prj->sel_drum = 0;
        pi = 0;
    }
    return &a->prj->drum_pat[pi];
}

static int is_playing(app_t* a) { return a->eng->playing; }

static void audition_acid(app_t* a, int t, int note, int accent)
{
    if (is_playing(a))
        return;
    if (a->aud_note[t] >= 0)
        rx_engine_audition_acid(a->eng, t, a->aud_note[t], 0, 0);
    rx_engine_audition_acid(a->eng, t, note, 1, accent);
    a->aud_note[t] = note;
    a->aud_off_at[t] = SDL_GetTicks() + 180;
}

static float pan_value(uint8_t v) { return ((float)v - 64.0f) / 63.0f; }

/* ------------------------------------------------------------ acid params */
typedef struct { const char* name; int max; } param_meta;

static const param_meta acid_meta[RX_AP_COUNT] = {
    { "WAVE", 1 }, { "TUNE", 24 }, { "CUTOFF", 127 }, { "RESO", 127 }, { "ENV MOD", 127 },
    { "DECAY", 127 }, { "ACCENT", 127 }, { "DIST", RX_DIST_COUNT - 1 }, { "DRIVE", 127 },
    { "TONE", 127 }, { "D.MIX", 127 }, { "LEVEL", 127 }, { "PAN", 127 }, { "DELAY", 127 }
};

static void acid_value_str(int idx, uint8_t v, char* out, size_t n)
{
    switch (idx) {
    case RX_AP_WAVE:   snprintf(out, n, "%s", v ? "SQR" : "SAW"); break;
    case RX_AP_TUNE:   snprintf(out, n, "%+d", (int)v - 12); break;
    case RX_AP_CUTOFF: snprintf(out, n, "%dHz", (int)rx_acid_cutoff_hz(v)); break;
    case RX_AP_DECAY:  snprintf(out, n, "%.2fs", rx_acid_decay_sec(v)); break;
    case RX_AP_DIST:   snprintf(out, n, "%s", dist_names[v < RX_DIST_COUNT ? v : 0]); break;
    case RX_AP_PAN:
        if (v == 64) snprintf(out, n, "C");
        else snprintf(out, n, "%c%d", v < 64 ? 'L' : 'R', abs((int)v - 64));
        break;
    default: snprintf(out, n, "%d", (int)v); break;
    }
}

static const char* const drum_param_names[RX_DP_COUNT] = { "TUNE", "DECAY", "TONE", "ATTACK", "LEVEL", "PAN", "DELAY" };

/* which params actually do something on each voice */
static int drum_param_used(app_t* a, int voice, int p)
{
    return rx_drums_param_used(a->prj->drum_kit, voice, p);
}

static const char* drum_param_label(int kit, int voice, int p)
{
    if (voice == RX_SD && p == RX_DP_ATTACK) return "SNAPPY";
    if (voice == RX_CP && p == RX_DP_DECAY) return kit == RX_KIT_909 ? "REVERB" : "DECAY";
    return drum_param_names[p];
}

/* ------------------------------------------------------------ generators */
static uint32_t* gen_seed(app_t* a)
{
    a->gen_seed ^= SDL_GetTicks() * 2654435761u;   /* fresh entropy on every roll */
    if (!a->gen_seed) a->gen_seed = 0x1234567u;
    return &a->gen_seed;
}

static void randomize_acid(app_t* a, int t)
{
    rx_gen_acid_random(cur_acid(a, t), &a->gen_acid[t], gen_seed(a));
}

static void randomize_drums(app_t* a)
{
    rx_gen_drum_random(cur_drum(a), a->gen_style, a->gen_density, gen_seed(a));
}

/* keep a copy of the pattern in the clipboard so SELECT+Y undoes */
static void backup_pattern(app_t* a)
{
    if (a->page == PAGE_ACID1 || a->page == PAGE_ACID2) {
        a->clip_acid = *cur_acid(a, acid_track_of_page(a->page));
        a->clip_type = 1;
    } else if (a->page == PAGE_DRUMS) {
        a->clip_drum = *cur_drum(a);
        a->clip_type = 2;
    }
}

/* ================================================================ init */
void ui_init(app_t* a)
{
    int t;
    a->page = PAGE_ACID1;
    for (t = 0; t < RX_ACID_TRACKS; ++t) {
        a->acid_scroll[t] = t == 0 ? 26 : 44;
        a->aud_note[t] = -1;
        rx_gen_acid_defaults(&a->gen_acid[t], t);
    }
    a->gen_style = RX_GROOVE_TECHNO;
    a->gen_density = 50;
    a->gen_seed = (uint32_t)SDL_GetTicks() ^ 0xA5A5F00Du;
    a->follow_row = -1;
    a->eng->ui_track = 0;
}

/* ================================================================ update */
static void page_changed(app_t* a)
{
    if (a->page == PAGE_ACID1) a->eng->ui_track = 0;
    else if (a->page == PAGE_ACID2) a->eng->ui_track = 1;
    else if (a->page == PAGE_DRUMS) a->eng->ui_track = 2;
}

static int dir_delta(const input_state* in, int fine, int coarse)
{
    if (in->pressed[BTN_UP]) return fine;
    if (in->pressed[BTN_DOWN]) return -fine;
    if (in->pressed[BTN_RIGHT]) return coarse;
    if (in->pressed[BTN_LEFT]) return -coarse;
    return 0;
}

static int any_dir(const input_state* in)
{
    return in->pressed[BTN_UP] || in->pressed[BTN_DOWN] || in->pressed[BTN_LEFT] || in->pressed[BTN_RIGHT];
}

static void step_record(app_t* a, const rx_event* ev)
{
    const int note = ev->data[1], vel = ev->data[2];
    if (ev->port == 1 || ev->port == 2) {
        const int t = ev->port - 1;
        rx_acid_pattern* p = cur_acid(a, t);
        const int len = p->length;
        rx_acid_step* s = &p->step[a->acid_cursor[t] % len];
        s->note = (uint8_t)rx_clampi(note - ((int)p->transpose - 24), RX_ACID_NOTE_MIN, RX_ACID_NOTE_MAX);
        s->flags = (uint8_t)(RX_STEP_GATE | (vel >= 100 ? RX_STEP_ACCENT : 0));
        last_note[t] = s->note;
        a->acid_cursor[t] = (a->acid_cursor[t] + 1) % len;
    } else if (ev->port == 3) {
        const int v = rx_drums_note_to_voice(note);
        rx_drum_pattern* p = cur_drum(a);
        if (v >= 0) {
            p->step[v][a->drum_col % p->length] = vel > 96 ? RX_DRUM_ACCENT : RX_DRUM_ON;
            a->drum_row = v;
            a->drum_col = (a->drum_col + 1) % p->length;
        }
    }
}

static void update_acid(app_t* a, input_state* in, int t)
{
    rx_acid_pattern* p = cur_acid(a, t);
    const int amod = in->held[BTN_A];
    int c = a->acid_cursor[t];

    if (a->acid_view[t] == 0) {
        rx_acid_step* s = &p->step[c];
        if (amod && any_dir(in)) {
            a->a_used = 1;
            if (in->pressed[BTN_UP] || in->pressed[BTN_DOWN]) {
                const int d = in->pressed[BTN_UP] ? 12 : -12;
                s->note = (uint8_t)rx_clampi(s->note + d, RX_ACID_NOTE_MIN, RX_ACID_NOTE_MAX);
                s->flags |= RX_STEP_GATE;
                last_note[t] = s->note;
                audition_acid(a, t, s->note + p->transpose - 24, s->flags & RX_STEP_ACCENT);
            } else {
                adj_u8(&p->length, in->pressed[BTN_RIGHT] ? 1 : -1, 1, RX_STEPS);
                ui_toast(a, "LENGTH %d", p->length);
            }
        } else if (!amod) {
            if (in->pressed[BTN_LEFT])  c = (c + RX_STEPS - 1) % RX_STEPS;
            if (in->pressed[BTN_RIGHT]) c = (c + 1) % RX_STEPS;
            if (in->pressed[BTN_UP] || in->pressed[BTN_DOWN]) {
                if (!(s->flags & RX_STEP_GATE)) {
                    s->flags |= RX_STEP_GATE;
                    s->note = (uint8_t)last_note[t];
                } else {
                    s->note = (uint8_t)rx_clampi(s->note + (in->pressed[BTN_UP] ? 1 : -1),
                                                 RX_ACID_NOTE_MIN, RX_ACID_NOTE_MAX);
                }
                last_note[t] = s->note;
                audition_acid(a, t, s->note + p->transpose - 24, s->flags & RX_STEP_ACCENT);
            }
        }
        if (in->released[BTN_A] && !a->a_used) {
            s->flags ^= RX_STEP_GATE;
            if (s->flags & RX_STEP_GATE) {
                if (s->note < RX_ACID_NOTE_MIN) s->note = (uint8_t)last_note[t];
                audition_acid(a, t, s->note + p->transpose - 24, s->flags & RX_STEP_ACCENT);
            }
        }
        if (in->pressed[BTN_X]) s->flags ^= RX_STEP_ACCENT;
        if (in->pressed[BTN_Y]) s->flags ^= RX_STEP_SLIDE;
        if (in->pressed[BTN_B]) s->flags = 0;
        a->acid_cursor[t] = c;

        /* keep the edited note visible */
        {
            const int n = p->step[c].note;
            if (n < a->acid_scroll[t]) a->acid_scroll[t] = n;
            if (n > a->acid_scroll[t] + 23) a->acid_scroll[t] = n - 23;
            a->acid_scroll[t] = rx_clampi(a->acid_scroll[t], RX_ACID_NOTE_MIN, RX_ACID_NOTE_MAX - 23);
        }
    } else {
        int k = a->acid_knob[t];
        uint8_t* v = &a->prj->acid_patch[t].p[k];
        if (amod && any_dir(in)) {
            const int m = acid_meta[k].max;
            a->a_used = 1;
            adj_u8(v, dir_delta(in, 1, m > 24 ? 8 : 1), 0, m);
        } else if (!amod) {
            if (in->pressed[BTN_LEFT])  k = (k + RX_AP_COUNT - 1) % RX_AP_COUNT;
            if (in->pressed[BTN_RIGHT]) k = (k + 1) % RX_AP_COUNT;
            if (in->pressed[BTN_UP] || in->pressed[BTN_DOWN]) k = (k + 7) % RX_AP_COUNT;
        }
        if (in->pressed[BTN_X]) audition_acid(a, t, last_note[t], 0);
        if (in->pressed[BTN_Y]) audition_acid(a, t, last_note[t], 1);
        a->acid_knob[t] = k;
    }
}

static void update_drums(app_t* a, input_state* in)
{
    rx_drum_pattern* p = cur_drum(a);
    const int amod = in->held[BTN_A];

    if (a->drum_view == 0) {
        uint8_t* s = &p->step[a->drum_row][a->drum_col];
        if (amod && any_dir(in)) {
            a->a_used = 1;
            if (in->pressed[BTN_LEFT] || in->pressed[BTN_RIGHT]) {
                adj_u8(&p->length, in->pressed[BTN_RIGHT] ? 1 : -1, 1, RX_STEPS);
                ui_toast(a, "LENGTH %d", p->length);
            }
        } else if (!amod) {
            if (in->pressed[BTN_LEFT])  a->drum_col = (a->drum_col + RX_STEPS - 1) % RX_STEPS;
            if (in->pressed[BTN_RIGHT]) a->drum_col = (a->drum_col + 1) % RX_STEPS;
            if (in->pressed[BTN_UP])    a->drum_row = (a->drum_row + RX_DRUM_VOICES - 1) % RX_DRUM_VOICES;
            if (in->pressed[BTN_DOWN])  a->drum_row = (a->drum_row + 1) % RX_DRUM_VOICES;
        }
        s = &p->step[a->drum_row][a->drum_col];
        if (in->released[BTN_A] && !a->a_used) {
            *s = *s ? RX_DRUM_OFF : RX_DRUM_ON;
            if (*s && !is_playing(a)) rx_engine_audition_drum(a->eng, a->drum_row, 0);
        }
        if (in->pressed[BTN_X]) {
            *s = *s == RX_DRUM_ACCENT ? RX_DRUM_ON : RX_DRUM_ACCENT;
            if (!is_playing(a)) rx_engine_audition_drum(a->eng, a->drum_row, 1);
        }
        if (in->pressed[BTN_Y]) *s = *s == RX_DRUM_FLAM ? RX_DRUM_ON : RX_DRUM_FLAM;
        if (in->pressed[BTN_B]) *s = RX_DRUM_OFF;
    } else {
        if (amod && any_dir(in)) {
            a->a_used = 1;
            adj_u8(&a->prj->drum_param[a->drum_prow][a->drum_pcol], dir_delta(in, 1, 8), 0, 127);
        } else if (!amod) {
            if (in->pressed[BTN_LEFT])  a->drum_pcol = (a->drum_pcol + RX_DP_COUNT - 1) % RX_DP_COUNT;
            if (in->pressed[BTN_RIGHT]) a->drum_pcol = (a->drum_pcol + 1) % RX_DP_COUNT;
            if (in->pressed[BTN_UP])    a->drum_prow = (a->drum_prow + RX_DRUM_VOICES - 1) % RX_DRUM_VOICES;
            if (in->pressed[BTN_DOWN])  a->drum_prow = (a->drum_prow + 1) % RX_DRUM_VOICES;
        }
        if (in->released[BTN_A] && !a->a_used) rx_engine_audition_drum(a->eng, a->drum_prow, 0);
        if (in->pressed[BTN_X]) rx_engine_audition_drum(a->eng, a->drum_prow, 1);
        a->drum_row = a->drum_prow;
    }
}

static void song_cell_adjust(app_t* a, int delta)
{
    rx_song_row* r = &a->prj->song[a->song_row];
    uint8_t* v = NULL;
    if (a->song_row >= a->prj->song_len)
        a->prj->song_len = (uint8_t)(a->song_row + 1);
    switch (a->song_col) {
    case 0: v = &r->acid[0]; break;
    case 1: v = &r->acid[1]; break;
    case 2: v = &r->drum; break;
    default:
        adj_u8(&r->repeat, delta, 1, 16);
        return;
    }
    {
        /* cycle: -- , 01 .. 16 */
        int x = (*v == RX_PATTERN_NONE) ? -1 : *v;
        x += delta;
        if (x < -1) x = -1;
        if (x > RX_PATTERNS - 1) x = RX_PATTERNS - 1;
        *v = x < 0 ? RX_PATTERN_NONE : (uint8_t)x;
    }
}

static void update_song(app_t* a, input_state* in)
{
    rx_project* p = a->prj;
    const int amod = in->held[BTN_A];
    if (amod && any_dir(in)) {
        a->a_used = 1;
        song_cell_adjust(a, dir_delta(in, 1, 4));
    } else if (!amod) {
        if (in->pressed[BTN_UP])    a->song_row = rx_clampi(a->song_row - 1, 0, RX_SONG_ROWS - 1);
        if (in->pressed[BTN_DOWN])  a->song_row = rx_clampi(a->song_row + 1, 0, RX_SONG_ROWS - 1);
        if (in->pressed[BTN_LEFT])  a->song_col = (a->song_col + 3) % 4;
        if (in->pressed[BTN_RIGHT]) a->song_col = (a->song_col + 1) % 4;
    }
    if (in->pressed[BTN_L2]) a->song_row = rx_clampi(a->song_row - 8, 0, RX_SONG_ROWS - 1);
    if (in->pressed[BTN_R2]) a->song_row = rx_clampi(a->song_row + 8, 0, RX_SONG_ROWS - 1);

    if (in->released[BTN_A] && !a->a_used && a->song_row >= p->song_len) {
        /* extend the song up to the cursor, copying the last row */
        int i;
        for (i = p->song_len; i <= a->song_row; ++i)
            p->song[i] = p->song[p->song_len - 1];
        p->song_len = (uint8_t)(a->song_row + 1);
        ui_toast(a, "SONG LENGTH %d", p->song_len);
    }
    if (in->pressed[BTN_B] && a->song_row < p->song_len) {
        if (a->song_col < 3) song_cell_adjust(a, -100);
        else p->song[a->song_row].repeat = 1;
    }
    if (in->pressed[BTN_X] && p->song_len < RX_SONG_ROWS && a->song_row < p->song_len) {
        memmove(&p->song[a->song_row + 1], &p->song[a->song_row],
                sizeof(rx_song_row) * (size_t)(p->song_len - a->song_row));
        p->song_len++;
        ui_toast(a, "ROW INSERTED");
    }
    if (in->pressed[BTN_Y] && p->song_len > 1 && a->song_row < p->song_len) {
        memmove(&p->song[a->song_row], &p->song[a->song_row + 1],
                sizeof(rx_song_row) * (size_t)(p->song_len - a->song_row - 1));
        p->song_len--;
        if (a->song_row >= p->song_len) a->song_row = p->song_len - 1;
        ui_toast(a, "ROW DELETED");
    }
    if (a->song_row < a->song_scroll) a->song_scroll = a->song_row;
    if (a->song_row > a->song_scroll + 13) a->song_scroll = a->song_row - 13;
}

#define MIX_TRACKS RX_NUM_TRACKS
#define MASTER_ITEMS 8

static uint8_t* mix_param(app_t* a, int track, int row, int* maxv)
{
    *maxv = 127;
    if (track < RX_ACID_TRACKS) {
        uint8_t* p = a->prj->acid_patch[track].p;
        return row == 0 ? &p[RX_AP_LEVEL] : row == 1 ? &p[RX_AP_PAN] : &p[RX_AP_DELAY];
    } else {
        uint8_t* p = a->prj->drum_param[track - RX_ACID_TRACKS];
        return row == 0 ? &p[RX_DP_LEVEL] : row == 1 ? &p[RX_DP_PAN] : &p[RX_DP_DELAY];
    }
}

static void master_adjust(app_t* a, int item, int delta, int coarse)
{
    rx_project* p = a->prj;
    switch (item) {
    case 0: rx_project_set_bpm(p, rx_project_bpm(p) + (float)(coarse ? delta * 10 : delta)); break;
    case 1: adj_u8(&p->swing, coarse ? delta * 8 : delta, 0, 127); break;
    case 2: adj_u8(&p->master_vol, coarse ? delta * 8 : delta, 0, 127); break;
    case 3: adj_u8(&p->delay_div, delta, 0, RX_DLY_COUNT - 1); break;
    case 4: adj_u8(&p->delay_fb, coarse ? delta * 8 : delta, 0, 127); break;
    case 5: adj_u8(&p->delay_level, coarse ? delta * 8 : delta, 0, 127); break;
    case 6: adj_u8(&p->total_accent, coarse ? delta * 8 : delta, 0, 127); break;
    case 7: adj_u8(&p->flam_ms, coarse ? delta * 5 : delta, 5, 45); break;
    default: break;
    }
}

static void update_mixer(app_t* a, input_state* in)
{
    const int amod = in->held[BTN_A];
    if (amod && any_dir(in)) {
        a->a_used = 1;
        if (a->mix_row == 4) {
            if (in->pressed[BTN_UP] || in->pressed[BTN_DOWN])
                master_adjust(a, a->master_item, in->pressed[BTN_UP] ? 1 : -1, 0);
            else
                master_adjust(a, a->master_item, in->pressed[BTN_RIGHT] ? 1 : -1, 1);
        } else if (a->mix_row < 3) {
            int maxv;
            uint8_t* v = mix_param(a, a->mix_col, a->mix_row, &maxv);
            adj_u8(v, dir_delta(in, 1, 8), 0, maxv);
        }
    } else if (!amod) {
        if (in->pressed[BTN_UP])   a->mix_row = (a->mix_row + 4) % 5;
        if (in->pressed[BTN_DOWN]) a->mix_row = (a->mix_row + 1) % 5;
        if (a->mix_row == 4) {
            if (in->pressed[BTN_LEFT])  a->master_item = (a->master_item + MASTER_ITEMS - 1) % MASTER_ITEMS;
            if (in->pressed[BTN_RIGHT]) a->master_item = (a->master_item + 1) % MASTER_ITEMS;
        } else {
            if (in->pressed[BTN_LEFT])  a->mix_col = (a->mix_col + MIX_TRACKS - 1) % MIX_TRACKS;
            if (in->pressed[BTN_RIGHT]) a->mix_col = (a->mix_col + 1) % MIX_TRACKS;
        }
    }
    if ((in->released[BTN_A] && !a->a_used && a->mix_row == 3) || (in->pressed[BTN_B] && a->mix_row < 4))
        a->prj->mute[a->mix_col] ^= 1;
    if (in->pressed[BTN_X] && a->mix_col >= RX_ACID_TRACKS && a->mix_row < 4)
        rx_engine_audition_drum(a->eng, a->mix_col - RX_ACID_TRACKS, 0);
}

/* ------------------------------------------------------------ name keyboard */
#define KB_ROWS 5
#define KB_COLS 10
static const char* const kb_chars[KB_ROWS - 1] = { "ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ-_.!", "0123456789" };
static const char* const kb_actions[3] = { "SPACE", "DEL", "OK" };

static void open_keyboard(app_t* a, int purpose)
{
    memset(a->kb_buf, 0, sizeof(a->kb_buf));
    memcpy(a->kb_buf, a->prj->name, RX_NAME_LEN - 1);
    a->kb_purpose = purpose;
    a->kb_row = 0;
    a->kb_col = 0;
    a->dialog = DLG_NAME;
}

static void kb_type(app_t* a, char c)
{
    const int len = (int)strlen(a->kb_buf);
    if (len < RX_NAME_LEN - 1) {
        a->kb_buf[len] = c;
        a->kb_buf[len + 1] = 0;
    }
}

static void kb_backspace(app_t* a)
{
    const int len = (int)strlen(a->kb_buf);
    if (len > 0) a->kb_buf[len - 1] = 0;
}

static void kb_commit(app_t* a)
{
    int len = (int)strlen(a->kb_buf);
    while (len > 0 && a->kb_buf[len - 1] == ' ') a->kb_buf[--len] = 0;
    {
        int lead = 0;
        while (a->kb_buf[lead] == ' ') lead++;
        if (lead) memmove(a->kb_buf, a->kb_buf + lead, strlen(a->kb_buf + lead) + 1);
    }
    if (!a->kb_buf[0]) snprintf(a->kb_buf, sizeof(a->kb_buf), "UNTITLED");
    memset(a->prj->name, 0, RX_NAME_LEN);
    memcpy(a->prj->name, a->kb_buf, RX_NAME_LEN - 1);
    a->dialog = DLG_NONE;
    if (a->kb_purpose == 1) {
        const int slot = a->slot_cursor;
        if (app_save_slot(a, slot)) {
            a->slot = slot;
            app_save_settings(a);
            ui_toast(a, "SAVED \"%s\" TO SLOT %02d", a->prj->name, slot + 1);
        } else {
            ui_toast(a, "SAVE FAILED (SLOT %02d)", slot + 1);
        }
    } else {
        ui_toast(a, "PROJECT NAME: %s", a->prj->name);
    }
}

static void update_keyboard(app_t* a, input_state* in)
{
    if (in->pressed[BTN_MENU] || in->pressed[BTN_SELECT]) {
        a->dialog = a->kb_purpose == 1 ? DLG_SLOTS : DLG_NONE;
        return;
    }
    if (in->pressed[BTN_UP] || in->pressed[BTN_DOWN]) {
        const int from = a->kb_row;
        const int to = (from + (in->pressed[BTN_DOWN] ? 1 : KB_ROWS - 1)) % KB_ROWS;
        if (to == KB_ROWS - 1) a->kb_col = a->kb_col * 3 / KB_COLS;
        else if (from == KB_ROWS - 1) a->kb_col = rx_clampi(a->kb_col * KB_COLS / 3 + 1, 0, KB_COLS - 1);
        a->kb_row = to;
    }
    if (in->pressed[BTN_LEFT] || in->pressed[BTN_RIGHT]) {
        const int n = a->kb_row == KB_ROWS - 1 ? 3 : KB_COLS;
        a->kb_col = (a->kb_col + (in->pressed[BTN_RIGHT] ? 1 : n - 1)) % n;
    }
    if (in->pressed[BTN_B]) kb_backspace(a);
    if (in->pressed[BTN_X]) kb_type(a, ' ');
    if (in->pressed[BTN_START]) { kb_commit(a); a->a_used = 1; return; }
    if (in->pressed[BTN_A]) {
        if (a->kb_row < KB_ROWS - 1) {
            kb_type(a, kb_chars[a->kb_row][a->kb_col]);
        } else if (a->kb_col == 0) {
            kb_type(a, ' ');
        } else if (a->kb_col == 1) {
            kb_backspace(a);
        } else {
            kb_commit(a);
            a->a_used = 1;
        }
    }
}

/* ------------------------------------------------------------ slot browser */
static void update_slots(app_t* a, input_state* in)
{
    if (in->pressed[BTN_B] || in->pressed[BTN_MENU]) { a->dialog = DLG_NONE; return; }
    if (in->pressed[BTN_UP])   a->slot_cursor = (a->slot_cursor + RX_SLOTS - 1) % RX_SLOTS;
    if (in->pressed[BTN_DOWN]) a->slot_cursor = (a->slot_cursor + 1) % RX_SLOTS;
    if (in->pressed[BTN_L2] || in->pressed[BTN_LEFT])  a->slot_cursor = 0;
    if (in->pressed[BTN_R2] || in->pressed[BTN_RIGHT]) a->slot_cursor = RX_SLOTS - 1;
    if (!in->pressed[BTN_A])
        return;
    if (a->slot_mode == 0) {
        if (!a->slots[a->slot_cursor].used) {
            ui_toast(a, "SLOT %02d IS EMPTY", a->slot_cursor + 1);
            return;
        }
        a->dialog = DLG_LOAD;
    } else if (a->slots[a->slot_cursor].used) {
        a->dialog = DLG_OVERWRITE;
    } else {
        open_keyboard(a, 1);
    }
}

/* ------------------------------------------------------------ pattern generator */
enum { GA_PRESET = 0, GA_KEY, GA_SCALE, GA_DENSITY, GA_ACCENT, GA_SLIDE, GA_OCTAVE, GA_COUNT };
enum { GD_PRESET = 0, GD_STYLE, GD_DENSITY, GD_COUNT };

static const char* const ga_labels[GA_COUNT] = { "PRESET", "KEY", "SCALE", "DENSITY", "ACCENTS", "SLIDES", "OCTAVE JUMPS" };
static const char* const gd_labels[GD_COUNT] = { "PRESET", "RANDOM STYLE", "DENSITY" };

static int gen_is_acid(app_t* a) { return a->page == PAGE_ACID1 || a->page == PAGE_ACID2; }

static void gen_value_str(app_t* a, int row, char* out, size_t n)
{
    if (gen_is_acid(a)) {
        const rx_acid_gen* g = &a->gen_acid[acid_track_of_page(a->page)];
        switch (row) {
        case GA_PRESET:  snprintf(out, n, "%02d %s", a->gen_acid_preset + 1, rx_gen_acid_preset_name(a->gen_acid_preset)); break;
        case GA_KEY:     snprintf(out, n, "%s", note_names[g->key]); if (out[1] == '-') out[1] = 0; break;
        case GA_SCALE:   snprintf(out, n, "%s", rx_gen_scale_name(g->scale)); break;
        case GA_DENSITY: snprintf(out, n, "%d%%", g->density); break;
        case GA_ACCENT:  snprintf(out, n, "%d%%", g->accent); break;
        case GA_SLIDE:   snprintf(out, n, "%d%%", g->slide); break;
        default:         snprintf(out, n, "%d%%", g->octave); break;
        }
    } else {
        switch (row) {
        case GD_PRESET: snprintf(out, n, "%02d %s", a->gen_drum_preset + 1, rx_gen_drum_preset_name(a->gen_drum_preset)); break;
        case GD_STYLE:  snprintf(out, n, "%s", rx_gen_groove_name(a->gen_style)); break;
        default:        snprintf(out, n, "%d%%", a->gen_density); break;
        }
    }
}

static void gen_change(app_t* a, int d)
{
    if (gen_is_acid(a)) {
        rx_acid_gen* g = &a->gen_acid[acid_track_of_page(a->page)];
        const int np = rx_gen_acid_preset_count();
        switch (a->gen_row) {
        case GA_PRESET:  a->gen_acid_preset = (a->gen_acid_preset + d + np) % np; break;
        case GA_KEY:     g->key = (g->key + d + 12) % 12; break;
        case GA_SCALE:   g->scale = (g->scale + d + RX_SCALE_COUNT) % RX_SCALE_COUNT; break;
        case GA_DENSITY: g->density = rx_clampi(g->density + d * 5, 10, 100); break;
        case GA_ACCENT:  g->accent = rx_clampi(g->accent + d * 5, 0, 100); break;
        case GA_SLIDE:   g->slide = rx_clampi(g->slide + d * 5, 0, 100); break;
        default:         g->octave = rx_clampi(g->octave + d * 5, 0, 100); break;
        }
    } else {
        const int np = rx_gen_drum_preset_count();
        switch (a->gen_row) {
        case GD_PRESET: a->gen_drum_preset = (a->gen_drum_preset + d + np) % np; break;
        case GD_STYLE:  a->gen_style = (a->gen_style + d + RX_GROOVE_COUNT) % RX_GROOVE_COUNT; break;
        default:        a->gen_density = rx_clampi(a->gen_density + d * 5, 0, 100); break;
        }
    }
}

static void gen_apply(app_t* a, int random)
{
    if (gen_is_acid(a)) {
        const int t = acid_track_of_page(a->page);
        if (random) {
            randomize_acid(a, t);
            ui_toast(a, "RANDOM %s LINE", rx_gen_scale_name(a->gen_acid[t].scale));
        } else {
            rx_acid_pattern* p = cur_acid(a, t);
            const uint8_t len = p->length, tr = p->transpose;
            rx_gen_acid_preset(p, a->gen_acid_preset, a->gen_acid[t].key);
            p->length = len;
            p->transpose = tr;
            ui_toast(a, "PRESET %s", rx_gen_acid_preset_name(a->gen_acid_preset));
        }
    } else {
        if (random) {
            randomize_drums(a);
            ui_toast(a, "RANDOM %s GROOVE", rx_gen_groove_name(a->gen_style));
        } else {
            rx_drum_pattern* p = cur_drum(a);
            const uint8_t len = p->length;
            rx_gen_drum_preset(p, a->gen_drum_preset);
            p->length = len;
            ui_toast(a, "PRESET %s", rx_gen_drum_preset_name(a->gen_drum_preset));
        }
    }
}

static void toggle_play(app_t* a)
{
    if (a->eng->midi.sync_ext) {
        ui_toast(a, "SYNC IS EXTERNAL - START FROM YOUR MIDI MASTER");
    } else if (a->eng->playing) {
        rx_engine_cmd_stop(a->eng);
    } else {
        a->eng->cue_row = (a->page == PAGE_SONG && a->song_row < a->prj->song_len) ? a->song_row : 0;
        rx_engine_cmd_play(a->eng);
    }
}

static void update_pattern_gen(app_t* a, input_state* in)
{
    const int rows = gen_is_acid(a) ? GA_COUNT : GD_COUNT;
    if (in->pressed[BTN_B] || in->pressed[BTN_MENU] || in->pressed[BTN_SELECT]) {
        a->dialog = DLG_NONE;
        a->sel_used = 1;
        return;
    }
    if (in->pressed[BTN_UP])    a->gen_row = (a->gen_row + rows - 1) % rows;
    if (in->pressed[BTN_DOWN])  a->gen_row = (a->gen_row + 1) % rows;
    if (in->pressed[BTN_LEFT])  gen_change(a, -1);
    if (in->pressed[BTN_RIGHT]) gen_change(a, 1);
    if (in->pressed[BTN_A])     gen_apply(a, a->gen_row != 0);
    if (in->pressed[BTN_X])     gen_apply(a, 1);
    if (in->pressed[BTN_Y]) {
        if (gen_is_acid(a) && a->clip_type == 1) *cur_acid(a, acid_track_of_page(a->page)) = a->clip_acid;
        else if (!gen_is_acid(a) && a->clip_type == 2) *cur_drum(a) = a->clip_drum;
        ui_toast(a, "UNDONE");
    }
    if (in->pressed[BTN_L2] || in->pressed[BTN_R2]) {
        /* step through patterns without leaving the generator */
        uint8_t* sel = gen_is_acid(a) ? &a->prj->sel_acid[acid_track_of_page(a->page)] : &a->prj->sel_drum;
        const int pi = (*sel == RX_PATTERN_NONE ? 0 : *sel);
        *sel = (uint8_t)((pi + (in->pressed[BTN_R2] ? 1 : RX_PATTERNS - 1)) % RX_PATTERNS);
        backup_pattern(a);
    }
    if (in->pressed[BTN_START]) toggle_play(a);
}

/* ------------------------------------------------------------ setup */
enum {
    SI_LOAD = 0, SI_SAVE, SI_NAME, SI_NEW, SI_DEMO, SI_EXPORT_WAV, SI_EXPORT_MID,
    SI_ROUTE, SI_CH_A1, SI_CH_A2, SI_CH_DR, SI_SYNC, SI_CLOCK_OUT, SI_NOTES_OUT,
    SI_SONG_LOOP, SI_BUFFER, SI_CONFIRM, SI_QUIT, SI_COUNT
};

static const char* const setup_labels[SI_COUNT] = {
    "LOAD PROJECT...", "SAVE PROJECT...", "PROJECT NAME", "NEW PROJECT", "LOAD DEMO SONG",
    "EXPORT SONG TO WAV", "EXPORT SONG TO MIDI", "MIDI IN ROUTING", "ACID 1 CHANNEL", "ACID 2 CHANNEL",
    "DRUMS CHANNEL", "SYNC SOURCE", "MIDI CLOCK OUT", "MIDI NOTES OUT", "SONG LOOP", "AUDIO BUFFER",
    "CONFIRM BUTTON", "QUIT"
};

static void setup_value(app_t* a, int item, char* out, size_t n)
{
    const rx_midi_config* m = &a->eng->midi;
    out[0] = 0;
    switch (item) {
    case SI_LOAD:
    case SI_SAVE: snprintf(out, n, "SLOT %02d", a->slot + 1); break;
    case SI_NAME: snprintf(out, n, "%.*s", RX_NAME_LEN - 1, a->prj->name[0] ? a->prj->name : "(UNTITLED)"); break;
    case SI_ROUTE: snprintf(out, n, "%s", m->route_follow ? "FOLLOW PAGE" : "BY CHANNEL"); break;
    case SI_CH_A1: snprintf(out, n, "%d", m->ch_acid[0] + 1); break;
    case SI_CH_A2: snprintf(out, n, "%d", m->ch_acid[1] + 1); break;
    case SI_CH_DR: snprintf(out, n, "%d", m->ch_drum + 1); break;
    case SI_SYNC: snprintf(out, n, "%s", m->sync_ext ? "EXTERNAL" : "INTERNAL"); break;
    case SI_CLOCK_OUT: snprintf(out, n, "%s", m->clock_out ? "ON" : "OFF"); break;
    case SI_NOTES_OUT: snprintf(out, n, "%s", m->notes_out ? "ON" : "OFF"); break;
    case SI_SONG_LOOP: snprintf(out, n, "%s", a->prj->song_loop ? "ON" : "OFF"); break;
    case SI_BUFFER: snprintf(out, n, "%d (%.1fms)", a->audio_buffer, 1000.0 * a->audio_buffer / a->sample_rate); break;
    case SI_CONFIRM: snprintf(out, n, "%s", a->confirm_south ? "SOUTH (B)" : "EAST (A)"); break;
    default: break;
    }
}

static void setup_change(app_t* a, int item, int d)
{
    rx_midi_config* m = &a->eng->midi;
    switch (item) {
    case SI_ROUTE: m->route_follow ^= 1; break;
    case SI_CH_A1: m->ch_acid[0] = (uint8_t)((m->ch_acid[0] + d + 16) % 16); break;
    case SI_CH_A2: m->ch_acid[1] = (uint8_t)((m->ch_acid[1] + d + 16) % 16); break;
    case SI_CH_DR: m->ch_drum = (uint8_t)((m->ch_drum + d + 16) % 16); break;
    case SI_SYNC:
        if (a->eng->playing) rx_engine_cmd_stop(a->eng);
        m->sync_ext ^= 1;
        break;
    case SI_CLOCK_OUT: m->clock_out ^= 1; break;
    case SI_NOTES_OUT: m->notes_out ^= 1; break;
    case SI_SONG_LOOP: a->prj->song_loop ^= 1; break;
    case SI_BUFFER: {
        static const int sizes[4] = { 128, 256, 512, 1024 };
        int i, cur = 1;
        for (i = 0; i < 4; ++i) if (sizes[i] == a->audio_buffer) cur = i;
        cur = rx_clampi(cur + d, 0, 3);
        if (sizes[cur] != a->audio_buffer) {
            a->audio_buffer = sizes[cur];
            a->request_audio_restart = 1;
        }
        break;
    }
    case SI_CONFIRM:
        a->confirm_south ^= 1;
        input_set_confirm_south(a->confirm_south);
        break;
    default: return;
    }
    app_save_settings(a);
}

static void setup_action(app_t* a, int item)
{
    switch (item) {
    case SI_LOAD:
    case SI_SAVE:
        app_scan_slots(a);
        a->slot_mode = item == SI_SAVE;
        a->slot_cursor = a->slot;
        a->dialog = DLG_SLOTS;
        break;
    case SI_NAME: open_keyboard(a, 0); break;
    case SI_NEW: a->dialog = DLG_NEW; break;
    case SI_DEMO: a->dialog = DLG_LOAD_DEMO; break;
    case SI_EXPORT_WAV: app_start_export(a, 0); break;
    case SI_EXPORT_MID: app_start_export(a, 1); break;
    case SI_QUIT: a->dialog = DLG_QUIT; break;
    default: setup_change(a, item, 1); break;
    }
}

static void update_setup(app_t* a, input_state* in)
{
    const int amod = in->held[BTN_A];
    if (in->pressed[BTN_LEFT])  setup_change(a, a->setup_item, -1);
    if (in->pressed[BTN_RIGHT]) setup_change(a, a->setup_item, 1);
    if (!amod) {
        if (in->pressed[BTN_UP])   a->setup_item = (a->setup_item + SI_COUNT - 1) % SI_COUNT;
        if (in->pressed[BTN_DOWN]) a->setup_item = (a->setup_item + 1) % SI_COUNT;
    }
    if (in->released[BTN_A] && !a->a_used)
        setup_action(a, a->setup_item);
    if (a->setup_item < a->setup_scroll) a->setup_scroll = a->setup_item;
    if (a->setup_item > a->setup_scroll + 18) a->setup_scroll = a->setup_item - 18;
}

/* ------------------------------------------------------------ dialogs */
static void update_dialog(app_t* a, input_state* in)
{
    if (a->dialog == DLG_EXPORT) {
        if (!a->export_busy) {
            if (a->export_thread) {
                SDL_WaitThread(a->export_thread, NULL);
                a->export_thread = NULL;
                ui_toast(a, a->export_ok ? "EXPORTED %s" : "EXPORT FAILED", a->export_path);
            }
            a->dialog = DLG_NONE;
        }
        return;
    }
    if (a->dialog == DLG_SLOTS)   { update_slots(a, in); return; }
    if (a->dialog == DLG_NAME)    { update_keyboard(a, in); return; }
    if (a->dialog == DLG_PATTERN) { update_pattern_gen(a, in); return; }
    if (in->pressed[BTN_B] || in->pressed[BTN_MENU]) {
        a->dialog = (a->dialog == DLG_LOAD || a->dialog == DLG_OVERWRITE) ? DLG_SLOTS : DLG_NONE;
        return;
    }
    if (!in->pressed[BTN_A] && !(a->dialog == DLG_QUIT && in->pressed[BTN_START]))
        return;
    switch (a->dialog) {
    case DLG_QUIT:
        a->quit = 1;
        break;
    case DLG_NEW: {
        static rx_project np;
        rx_project_init(&np);
        app_replace_project(a, &np);
        ui_toast(a, "NEW PROJECT");
        break;
    }
    case DLG_LOAD_DEMO: {
        static rx_project np;
        rx_project_load_demo(&np);
        app_replace_project(a, &np);
        ui_toast(a, "DEMO SONG LOADED - PRESS START");
        break;
    }
    case DLG_LOAD:
        if (app_load_slot(a, a->slot_cursor)) {
            a->slot = a->slot_cursor;
            app_save_settings(a);
            ui_toast(a, "LOADED \"%s\" (SLOT %02d)", a->prj->name, a->slot + 1);
        } else {
            ui_toast(a, "CANNOT LOAD SLOT %02d", a->slot_cursor + 1);
        }
        break;
    case DLG_OVERWRITE:
        open_keyboard(a, 1);
        a->a_used = 1;
        return;
    default:
        break;
    }
    a->dialog = DLG_NONE;
    a->a_used = 1; /* swallow the release */
}

/* ------------------------------------------------------------ global */
void ui_update(app_t* a, input_state* in)
{
    const int sel = in->held[BTN_SELECT];
    const int t = acid_track_of_page(a->page);
    rx_event ev;
    int i;

    a->frame++;

    /* note notifications from the engine: step recording while stopped */
    while (rx_ring_pop(&a->eng->ui_out, &ev)) {
        a->activity_until = SDL_GetTicks() + 120;
        if (a->eng->rec_armed && !a->eng->playing)
            step_record(a, &ev);
    }

    /* release audition notes */
    for (i = 0; i < RX_ACID_TRACKS; ++i) {
        if (a->aud_note[i] >= 0 && (Sint32)(SDL_GetTicks() - a->aud_off_at[i]) >= 0) {
            rx_engine_audition_acid(a->eng, i, a->aud_note[i], 0, 0);
            a->aud_note[i] = -1;
        }
    }

    if (in->pressed[BTN_A]) a->a_used = 0;
    if (in->pressed[BTN_SELECT]) a->sel_used = 0;

    /* song mode: the pattern editors follow the song row that is playing */
    if (a->prj->play_mode == RX_PLAY_SONG && a->eng->playing) {
        const int row = a->eng->song_row;
        if (row != a->follow_row && row >= 0 && row < a->prj->song_len) {
            const rx_song_row* r = &a->prj->song[row];
            for (i = 0; i < RX_ACID_TRACKS; ++i)
                if (r->acid[i] != RX_PATTERN_NONE) a->prj->sel_acid[i] = r->acid[i];
            if (r->drum != RX_PATTERN_NONE) a->prj->sel_drum = r->drum;
            a->follow_row = row;
        }
    } else {
        a->follow_row = -1;
    }

    if (a->dialog != DLG_NONE) {
        update_dialog(a, in);
        return;
    }

    if (in->pressed[BTN_MENU] || in->quit) {
        if (in->quit) a->quit = 1;
        else a->dialog = DLG_QUIT;
        in->quit = 0;
        return;
    }

    /* ---- SELECT combos */
    if (sel) {
        int used = 1;
        if (in->pressed[BTN_START]) {
            a->prj->play_mode ^= 1;
            ui_toast(a, a->prj->play_mode == RX_PLAY_SONG ? "SONG MODE" : "PATTERN MODE");
        } else if (in->pressed[BTN_A]) {
            a->eng->rec_armed ^= 1;
            a->a_used = 1;
            ui_toast(a, a->eng->rec_armed ? "RECORD ARMED" : "RECORD OFF");
        } else if (in->pressed[BTN_UP] || in->pressed[BTN_DOWN]) {
            rx_project_set_bpm(a->prj, rx_project_bpm(a->prj) + (in->pressed[BTN_UP] ? 1.0f : -1.0f));
        } else if ((in->pressed[BTN_LEFT] || in->pressed[BTN_RIGHT]) && (a->page == PAGE_ACID1 || a->page == PAGE_ACID2)) {
            rx_acid_pattern* p = cur_acid(a, t);
            adj_u8(&p->transpose, in->pressed[BTN_RIGHT] ? 1 : -1, 0, 48);
            ui_toast(a, "TRANSPOSE %+d", (int)p->transpose - 24);
        } else if ((in->pressed[BTN_L1] || in->pressed[BTN_R1]) && a->page == PAGE_DRUMS) {
            const int d = in->pressed[BTN_R1] ? 1 : RX_KIT_COUNT - 1;
            a->prj->drum_kit = (uint8_t)((a->prj->drum_kit + d) % RX_KIT_COUNT);
            ui_toast(a, "DRUM KIT %s", rx_drums_kit_name(a->prj->drum_kit));
        } else if (in->pressed[BTN_X]) {
            if (a->page == PAGE_ACID1 || a->page == PAGE_ACID2) { a->clip_acid = *cur_acid(a, t); a->clip_type = 1; ui_toast(a, "PATTERN COPIED"); }
            else if (a->page == PAGE_DRUMS) { a->clip_drum = *cur_drum(a); a->clip_type = 2; ui_toast(a, "PATTERN COPIED"); }
        } else if (in->pressed[BTN_Y]) {
            if ((a->page == PAGE_ACID1 || a->page == PAGE_ACID2) && a->clip_type == 1) { *cur_acid(a, t) = a->clip_acid; ui_toast(a, "PATTERN PASTED"); }
            else if (a->page == PAGE_DRUMS && a->clip_type == 2) { *cur_drum(a) = a->clip_drum; ui_toast(a, "PATTERN PASTED"); }
            else ui_toast(a, "CLIPBOARD EMPTY");
        } else if (in->pressed[BTN_B]) {
            if (a->page == PAGE_ACID1 || a->page == PAGE_ACID2) {
                a->clip_acid = *cur_acid(a, t); a->clip_type = 1;
                rx_acid_pattern_clear(cur_acid(a, t));
                ui_toast(a, "CLEARED (UNDO: SELECT+Y)");
            } else if (a->page == PAGE_DRUMS) {
                a->clip_drum = *cur_drum(a); a->clip_type = 2;
                rx_drum_pattern_clear(cur_drum(a));
                ui_toast(a, "CLEARED (UNDO: SELECT+Y)");
            }
        } else if (in->pressed[BTN_R2]) {
            if (a->page == PAGE_ACID1 || a->page == PAGE_ACID2) {
                backup_pattern(a);
                randomize_acid(a, t);
                ui_toast(a, "RANDOM %s LINE (UNDO: SELECT+Y)", rx_gen_scale_name(a->gen_acid[t].scale));
            } else if (a->page == PAGE_DRUMS) {
                backup_pattern(a);
                randomize_drums(a);
                ui_toast(a, "RANDOM %s GROOVE (UNDO: SELECT+Y)", rx_gen_groove_name(a->gen_style));
            }
        } else if (in->pressed[BTN_L2]) {
            if (a->page == PAGE_ACID1 || a->page == PAGE_ACID2 || a->page == PAGE_DRUMS) {
                backup_pattern(a);
                a->gen_row = 0;
                a->dialog = DLG_PATTERN;
            }
        } else {
            used = 0;
        }
        if (used) a->sel_used = 1;
        return;
    }

    if (in->released[BTN_SELECT] && !a->sel_used) {
        if (a->page == PAGE_ACID1 || a->page == PAGE_ACID2) a->acid_view[t] ^= 1;
        else if (a->page == PAGE_DRUMS) {
            a->drum_view ^= 1;
            if (a->drum_view) a->drum_prow = a->drum_row;
        }
    }

    /* ---- transport */
    if (in->pressed[BTN_START])
        toggle_play(a);

    /* ---- pages */
    if (in->pressed[BTN_L1]) { a->page = (a->page + PAGE_COUNT - 1) % PAGE_COUNT; page_changed(a); }
    if (in->pressed[BTN_R1]) { a->page = (a->page + 1) % PAGE_COUNT; page_changed(a); }

    /* ---- pattern select
     * PATTERN mode: choose the pattern that plays (switches at the bar).
     * SONG mode while playing: the song row decides what plays, so L2/R2
     * reassigns the pattern of the row that is playing now (takes effect
     * at the next bar) instead of being silently ignored. */
    if ((a->page == PAGE_ACID1 || a->page == PAGE_ACID2 || a->page == PAGE_DRUMS) &&
        (in->pressed[BTN_L2] || in->pressed[BTN_R2])) {
        const int drums = a->page == PAGE_DRUMS;
        uint8_t* sel = drums ? &a->prj->sel_drum : &a->prj->sel_acid[t];
        int pi = *sel == RX_PATTERN_NONE ? 0 : *sel;
        pi = (pi + (in->pressed[BTN_R2] ? 1 : RX_PATTERNS - 1)) % RX_PATTERNS;
        *sel = (uint8_t)pi;
        if (a->prj->play_mode == RX_PLAY_SONG && a->eng->playing) {
            const int row = rx_clampi(a->eng->song_row, 0, a->prj->song_len - 1);
            if (drums) a->prj->song[row].drum = (uint8_t)pi;
            else a->prj->song[row].acid[t] = (uint8_t)pi;
            a->follow_row = row;
            ui_toast(a, "SONG ROW %02d -> PATTERN %02d (NEXT BAR)", row + 1, pi + 1);
        }
    }

    switch (a->page) {
    case PAGE_SONG:  update_song(a, in); break;
    case PAGE_ACID1:
    case PAGE_ACID2: update_acid(a, in, t); break;
    case PAGE_DRUMS: update_drums(a, in); break;
    case PAGE_MIXER: update_mixer(a, in); break;
    case PAGE_SETUP: update_setup(a, in); break;
    default: break;
    }
}

/* ================================================================ draw */
static void draw_bar_v(int x, int y, int w, int h, float v, gfx_color c)
{
    const int f = (int)(rx_clampf(v, 0.0f, 1.0f) * (float)(h - 2));
    gfx_fill(x, y, w, h, C_BG);
    gfx_rect(x, y, w, h, C_GRID2);
    gfx_fill(x + 1, y + h - 1 - f, w - 2, f, c);
}

static void draw_bar_h(int x, int y, int w, int h, float v, gfx_color c)
{
    const int f = (int)(rx_clampf(v, 0.0f, 1.0f) * (float)(w - 2));
    gfx_fill(x, y, w, h, C_BG);
    gfx_rect(x, y, w, h, C_GRID2);
    gfx_fill(x + 1, y + 1, f, h - 2, c);
}

static void draw_pan(int x, int y, int w, int h, uint8_t v, gfx_color c)
{
    const float p = pan_value(v);
    const int cx = x + w / 2;
    const int px = cx + (int)(p * (float)(w / 2 - 2));
    gfx_fill(x, y, w, h, C_BG);
    gfx_rect(x, y, w, h, C_GRID2);
    gfx_vline(cx, y + 1, h - 2, C_GRID2);
    if (px >= cx) gfx_fill(cx, y + 2, px - cx + 1, h - 4, c);
    else gfx_fill(px, y + 2, cx - px, h - 4, c);
}

static void draw_header(app_t* a)
{
    rx_engine* e = a->eng;
    rx_project* p = a->prj;
    char buf[64];
    int i, x;
    const Uint32 now = SDL_GetTicks();
    const int dx = GFX_W - GFX_W_MIN;   /* extra width on wide panels: transport block moves right */
    const int tw = (GFX_W - 4) / PAGE_COUNT, sw = (GFX_W - 4) / RX_STEPS;

    gfx_fill(0, 0, GFX_W, 26, C_PANEL);
    x = 6;
    x += gfx_text(x, 5, FONT_BIG, C_RED, "REPLICANT");
    x += gfx_text(x, 5, FONT_BIG, C_TEXT, "X0X");

    /* transport block, right aligned */
    if (e->midi.sync_ext)
        snprintf(buf, sizeof(buf), "EXT %5.1f", e->ext_bpm);
    else
        snprintf(buf, sizeof(buf), "BPM %5.1f", rx_project_bpm(p));
    gfx_text(176 + dx, 5, FONT_BIG, C_YELLOW, buf);

    gfx_fill(262 + dx, 4, 46, 18, p->play_mode == RX_PLAY_SONG ? 0x123322 : 0x2A2410);
    gfx_text(269 + dx, 7, FONT_SMALL, p->play_mode == RX_PLAY_SONG ? C_GREEN : C_YELLOW,
             p->play_mode == RX_PLAY_SONG ? "SONG" : "PATT");

    if (e->playing) {
        /* play triangle */
        for (i = 0; i < 7; ++i)
            gfx_vline(318 + dx + i, 7 + i / 2, 13 - (i / 2) * 2, C_GREEN);
    } else {
        gfx_fill(318 + dx, 8, 10, 10, C_DIM);
    }

    if (e->rec_armed) {
        const gfx_color rc = ((now / 300) & 1) || !e->playing ? C_RED : 0x701010;
        gfx_fill(336 + dx, 8, 10, 10, rc);
        gfx_text(350 + dx, 7, FONT_SMALL, C_RED, "REC");
    }

    if (p->play_mode == RX_PLAY_SONG && e->playing)
        snprintf(buf, sizeof(buf), "%02d.%02d", e->song_row + 1, e->song_rep + 1);
    else
        snprintf(buf, sizeof(buf), "--.--");
    gfx_text(382 + dx, 7, FONT_SMALL, C_DIM, buf);

    /* MIDI indicator */
    {
        const int act = (Sint32)(a->activity_until - now) > 0;
        gfx_fill(424 + dx, 6, 8, 14, act ? C_CYAN : (a->nports ? 0x0C4A55 : C_GRID));
        snprintf(buf, sizeof(buf), "MIDI %d", a->nports);
        gfx_text(436 + dx, 7, FONT_SMALL, a->nports ? C_CYAN : C_DIM, buf);
    }

    snprintf(buf, sizeof(buf), "CPU %2d%%", (int)(a->cpu_load * 100.0f));
    gfx_text(490 + dx, 7, FONT_SMALL, a->cpu_load > 0.7f ? C_RED : C_DIM, buf);

    /* output meter */
    draw_bar_h(548 + dx, 6, 86, 6, a->out_meter[0], a->out_meter[0] > 0.9f ? C_RED : C_GREEN);
    draw_bar_h(548 + dx, 14, 86, 6, a->out_meter[1], a->out_meter[1] > 0.9f ? C_RED : C_GREEN);

    /* tabs */
    for (i = 0; i < PAGE_COUNT; ++i) {
        const int tx = 2 + i * tw;
        const int active = i == a->page;
        gfx_fill(tx, 28, tw - 2, 20, active ? page_color[i] : C_PANEL2);
        gfx_text_center(tx + (tw - 2) / 2, 30, FONT_BIG, active ? C_BG : C_DIM, page_name[i]);
    }

    /* step position strip */
    {
        const int cur = e->playing ? (e->step_count - 1) % RX_STEPS : -1;
        for (i = 0; i < RX_STEPS; ++i) {
            const gfx_color c = i == cur ? C_WHITE : (i % 4 == 0 ? C_GRID2 : C_GRID);
            gfx_fill(2 + i * sw, 50, sw - 2, 3, c);
        }
    }
}

static void draw_footer(app_t* a, const char* hint)
{
    gfx_fill(0, 458, GFX_W, 22, C_PANEL);
    if ((Sint32)(a->toast_until - SDL_GetTicks()) > 0) {
        gfx_fill(0, 458, GFX_W, 22, 0x2A2410);
        gfx_text(8, 461, FONT_BIG, C_YELLOW, a->toast);
    } else {
        gfx_text(6, 463, FONT_SMALL, C_DIM, hint);
    }
}

/* ------------------------------------------------------------ acid */
static void draw_acid(app_t* a, int t)
{
    const rx_project* p = a->prj;
    const rx_acid_pattern* pat = &p->acid_pat[t][p->sel_acid[t] == RX_PATTERN_NONE ? 0 : p->sel_acid[t]];
    const gfx_color col = t == 0 ? C_RED : C_CYAN;
    const rx_engine* e = a->eng;
    const int playing_this = e->playing && e->play_acid[t] == (p->sel_acid[t] == RX_PATTERN_NONE ? 0 : p->sel_acid[t]);
    const int play_step = playing_this ? (e->acid_step[t] - 1 + RX_STEPS) % rx_clampi(pat->length, 1, RX_STEPS) : -1;
    char buf[96], nb[8];
    int s, r;

    snprintf(buf, sizeof(buf), "PATTERN %02d", (p->sel_acid[t] == RX_PATTERN_NONE ? 0 : p->sel_acid[t]) + 1);
    gfx_text(8, 58, FONT_BIG, col, buf);
    snprintf(buf, sizeof(buf), "LEN %2d  TRANSP %+d", pat->length, (int)pat->transpose - 24);
    gfx_text(112, 58, FONT_BIG, C_TEXT, buf);
    if (e->play_acid[t] == RX_PATTERN_NONE)
        snprintf(buf, sizeof(buf), "PLAYING --");
    else
        snprintf(buf, sizeof(buf), "PLAYING %02d", e->play_acid[t] + 1);
    gfx_text(292, 60, FONT_SMALL, C_DIM, buf);
    if (p->mute[t]) gfx_text(372, 58, FONT_BIG, C_RED, "MUTED");
    gfx_text(GFX_W - 200, 60, FONT_SMALL, C_DIM, a->acid_view[t] ? "[SOUND]  SELECT:NOTES" : "[NOTES]  SELECT:SOUND");

    if (a->acid_view[t] == 0) {
        const int x0 = 44, y0 = 78, cw = (GFX_W - 48) / RX_STEPS, rh = 11, rows = 24;
        const int lo = a->acid_scroll[t];

        /* roll background */
        for (r = 0; r < rows; ++r) {
            const int n = lo + rows - 1 - r;
            const int y = y0 + r * rh;
            gfx_fill(x0, y, cw * 16, rh - 1, is_black(n) ? C_BLACKKEY : C_PANEL);
            if (n % 12 == 0) {
                note_str(n, nb);
                gfx_text(4, y - 1, FONT_SMALL, C_TEXT, nb);
                gfx_hline(x0, y + rh - 1, cw * 16, C_GRID2);
            }
        }
        for (s = 0; s <= 16; ++s)
            gfx_vline(x0 + s * cw - 1, y0, rows * rh, s % 4 == 0 ? C_GRID2 : C_GRID);

        /* cursor column */
        gfx_fill_a(x0 + a->acid_cursor[t] * cw, y0, cw - 1, rows * rh, C_WHITE, 28);
        if (play_step >= 0)
            gfx_fill(x0 + play_step * cw, y0 - 4, cw - 1, 3, C_WHITE);

        /* notes */
        for (s = 0; s < RX_STEPS; ++s) {
            const rx_acid_step* st = &pat->step[s];
            const int n = st->note;
            int y;
            gfx_color nc;
            if (!(st->flags & RX_STEP_GATE) || s >= pat->length)
                continue;
            y = y0 + (lo + rows - 1 - n) * rh;
            nc = (st->flags & RX_STEP_ACCENT) ? C_YELLOW : col;
            if (n < lo) y = y0 + rows * rh - 3;
            else if (n > lo + rows - 1) y = y0;
            gfx_fill(x0 + s * cw + 2, y + 1, (st->flags & RX_STEP_SLIDE) ? cw - 1 : cw - 6, rh - 3, nc);
        }

        /* step lanes */
        {
            const int ly = y0 + rows * rh + 6;
            gfx_text(4, ly + 2, FONT_SMALL, C_DIM, "NOTE");
            gfx_text(4, ly + 22, FONT_SMALL, C_DIM, "ACC");
            gfx_text(4, ly + 40, FONT_SMALL, C_DIM, "SLD");
            gfx_text(4, ly + 58, FONT_SMALL, C_DIM, "STEP");
            for (s = 0; s < RX_STEPS; ++s) {
                const rx_acid_step* st = &pat->step[s];
                const int x = x0 + s * cw;
                const int on = (st->flags & RX_STEP_GATE) && s < pat->length;
                const int cur = s == a->acid_cursor[t];
                gfx_fill(x, ly, cw - 2, 16, cur ? C_GRID2 : C_PANEL);
                if (on) {
                    note_str(st->note, nb);
                    gfx_text(x + 2, ly + 2, FONT_SMALL, cur ? C_WHITE : C_TEXT, nb);
                } else {
                    gfx_text(x + 8, ly + 2, FONT_SMALL, C_DIM, s < pat->length ? "--" : "  ");
                }
                gfx_fill(x + 4, ly + 22, cw - 10, 12, (st->flags & RX_STEP_ACCENT) && on ? C_YELLOW : C_GRID);
                gfx_fill(x + 4, ly + 40, cw - 10, 12, (st->flags & RX_STEP_SLIDE) && on ? C_PURPLE : C_GRID);
                snprintf(nb, sizeof(nb), "%d", s + 1);
                gfx_text(x + (cw - gfx_text_w(FONT_SMALL, nb)) / 2, ly + 58, FONT_SMALL,
                         s == play_step ? C_WHITE : (s >= pat->length ? C_GRID2 : C_DIM), nb);
                if (cur)
                    gfx_rect(x - 1, ly - 1, cw, 74, C_WHITE);
            }
        }
    } else {
        /* sound view: 2 rows x 7 knobs */
        int k;
        const uint8_t* pv = p->acid_patch[t].p;
        const int kw = (GFX_W - 10) / 7, ko = (kw - 90) / 2;   /* knob slot; content stays 84 wide */
        for (k = 0; k < RX_AP_COUNT; ++k) {
            const int cx = 8 + (k % 7) * kw + ko;
            const int cy = 82 + (k / 7) * 180;
            const int sel = k == a->acid_knob[t];
            float v = (float)pv[k] / (float)acid_meta[k].max;
            gfx_fill(cx, cy, 84, 170, sel ? C_PANEL2 : C_PANEL);
            if (sel) gfx_rect(cx, cy, 84, 170, col);
            gfx_text_center(cx + 42, cy + 6, FONT_BIG, sel ? C_WHITE : C_TEXT, acid_meta[k].name);
            if (k == RX_AP_PAN)
                draw_pan(cx + 10, cy + 80, 64, 16, pv[k], col);
            else
                draw_bar_v(cx + 30, cy + 30, 24, 100, v, sel ? col : C_GRID2 + 0x101010);
            acid_value_str(k, pv[k], buf, sizeof(buf));
            gfx_text_center(cx + 42, cy + 142, FONT_BIG, sel ? C_YELLOW : C_DIM, buf);
        }
        /* live mini display */
        {
            const rx_acid_voice* v = &a->eng->acid[t];
            note_str(v->last_note, nb);
            snprintf(buf, sizeof(buf), "LAST NOTE %s   %s %s", nb, v->slide_led ? "SLIDE" : "     ",
                     v->accent_led ? "ACCENT" : "");
            gfx_text(8, 446 - 4, FONT_SMALL, C_DIM, buf);
        }
    }
}

/* ------------------------------------------------------------ drums */
static void draw_drums(app_t* a)
{
    const rx_project* p = a->prj;
    const int pi = p->sel_drum == RX_PATTERN_NONE ? 0 : p->sel_drum;
    const rx_drum_pattern* pat = &p->drum_pat[pi];
    const rx_engine* e = a->eng;
    const int play_step = (e->playing && e->play_drum == pi) ? (e->drum_step - 1 + RX_STEPS) % rx_clampi(pat->length, 1, RX_STEPS) : -1;
    char buf[96];
    int v, s;

    snprintf(buf, sizeof(buf), "PATTERN %02d", pi + 1);
    gfx_text(8, 58, FONT_BIG, C_ORANGE, buf);
    snprintf(buf, sizeof(buf), "LEN %2d  ACCENT %d  FLAM %dms", pat->length, p->total_accent, p->flam_ms);
    gfx_text(112, 58, FONT_BIG, C_TEXT, buf);
    snprintf(buf, sizeof(buf), "KIT %s", rx_drums_kit_name(p->drum_kit));
    gfx_text(GFX_W - 274, 60, FONT_SMALL, C_ORANGE, buf);
    gfx_text(GFX_W - 200, 60, FONT_SMALL, C_DIM, a->drum_view ? "[SOUND]  SELECT:GRID" : "[GRID]   SELECT:SOUND");

    if (a->drum_view == 0) {
        const int x0 = 60, y0 = 80, cw = (GFX_W - 64) / RX_STEPS, rh = 26;
        for (v = 0; v < RX_DRUM_VOICES; ++v) {
            const int y = y0 + v * rh;
            const int selr = v == a->drum_row;
            const float m = a->meter[RX_TRACK_BD + v];
            gfx_fill(4, y, 52, rh - 3, selr ? C_PANEL2 : C_PANEL);
            gfx_fill(4, y + rh - 5, (int)(52.0f * rx_clampf(m, 0.0f, 1.0f)), 2, C_ORANGE);
            gfx_text(10, y + 4, FONT_BIG, p->mute[RX_TRACK_BD + v] ? C_RED : (selr ? C_WHITE : C_TEXT),
                     rx_drums_voice_short(p->drum_kit, v));
            for (s = 0; s < RX_STEPS; ++s) {
                const int x = x0 + s * cw;
                const uint8_t st = pat->step[v][s];
                gfx_color c = (s / 4) % 2 ? C_PANEL : C_PANEL2;
                if (s >= pat->length) c = C_BG;
                gfx_fill(x, y, cw - 3, rh - 3, c);
                if (st == RX_DRUM_ON) gfx_fill(x + 3, y + 3, cw - 9, rh - 9, 0x9A4214);
                else if (st == RX_DRUM_ACCENT) gfx_fill(x + 3, y + 3, cw - 9, rh - 9, C_ORANGE);
                else if (st == RX_DRUM_FLAM) {
                    gfx_fill(x + 3, y + 3, cw - 9, rh - 9, 0x9A4214);
                    gfx_fill(x + 3, y + 3, 6, rh - 9, C_YELLOW);
                    gfx_fill(x + 12, y + 3, 6, rh - 9, C_YELLOW);
                }
                if (s == play_step)
                    gfx_fill_a(x, y, cw - 3, rh - 3, C_WHITE, 50);
            }
        }
        /* cursor */
        gfx_rect(x0 + a->drum_col * cw - 2, y0 + a->drum_row * rh - 2, cw + 1, rh + 1, C_WHITE);
        for (s = 0; s < RX_STEPS; ++s) {
            snprintf(buf, sizeof(buf), "%d", s + 1);
            gfx_text(x0 + s * cw + (cw - 3 - gfx_text_w(FONT_SMALL, buf)) / 2, y0 + RX_DRUM_VOICES * rh, FONT_SMALL,
                     s == play_step ? C_WHITE : C_DIM, buf);
        }

        /* selected voice params summary */
        {
            const int sy = 384;
            const int dv = a->drum_row;
            const int pw = 70 + (GFX_W - GFX_W_MIN) / RX_DP_COUNT;
            int k;
            gfx_text(8, sy, FONT_BIG, C_ORANGE, rx_drums_voice_name(p->drum_kit, dv));
            for (k = 0; k < RX_DP_COUNT; ++k) {
                const int x = 150 + k * pw;
                const int used = drum_param_used(a, dv, k);
                gfx_text(x, sy, FONT_SMALL, used ? C_DIM : C_GRID2, drum_param_label(p->drum_kit, dv, k));
                if (k == RX_DP_PAN)
                    draw_pan(x, sy + 16, 60, 10, p->drum_param[dv][k], C_ORANGE);
                else
                    draw_bar_h(x, sy + 16, 60, 10, (float)p->drum_param[dv][k] / 127.0f, used ? C_ORANGE : C_GRID2);
            }
            gfx_text(8, sy + 40, FONT_SMALL, C_DIM, "LEGEND:");
            gfx_fill(64, sy + 42, 14, 10, 0x9A4214);
            gfx_text(82, sy + 40, FONT_SMALL, C_DIM, "ON (A)");
            gfx_fill(140, sy + 42, 14, 10, C_ORANGE);
            gfx_text(158, sy + 40, FONT_SMALL, C_DIM, "ACCENT (X)");
            gfx_fill(240, sy + 42, 4, 10, C_YELLOW);
            gfx_fill(247, sy + 42, 4, 10, C_YELLOW);
            gfx_text(256, sy + 40, FONT_SMALL, C_DIM, "FLAM (Y)");
        }
    } else {
        const int x0 = 120, y0 = 104, cw = 72 + (GFX_W - GFX_W_MIN) / RX_DP_COUNT, rh = 30;
        int k;
        for (k = 0; k < RX_DP_COUNT; ++k)
            gfx_text_center(x0 + k * cw + cw / 2 - 4, 82, FONT_SMALL, k == a->drum_pcol ? C_WHITE : C_DIM, drum_param_names[k]);
        for (v = 0; v < RX_DRUM_VOICES; ++v) {
            const int y = y0 + v * rh;
            const int selr = v == a->drum_prow;
            gfx_fill(4, y, 110, rh - 4, selr ? C_PANEL2 : C_PANEL);
            gfx_text(8, y + 6, FONT_SMALL, selr ? C_WHITE : C_TEXT, rx_drums_voice_name(p->drum_kit, v));
            for (k = 0; k < RX_DP_COUNT; ++k) {
                const int x = x0 + k * cw;
                const int used = drum_param_used(a, v, k);
                const uint8_t val = p->drum_param[v][k];
                const int sel = selr && k == a->drum_pcol;
                gfx_fill(x, y, cw - 6, rh - 4, sel ? C_GRID2 : C_PANEL);
                if (k == RX_DP_PAN)
                    draw_pan(x + 4, y + 4, cw - 14, 8, val, used ? C_ORANGE : C_GRID2);
                else
                    draw_bar_h(x + 4, y + 4, cw - 14, 8, (float)val / 127.0f, used ? C_ORANGE : C_GRID2);
                snprintf(buf, sizeof(buf), "%d", val);
                gfx_text(x + 4, y + 13, FONT_SMALL, used ? (sel ? C_YELLOW : C_TEXT) : C_GRID2, buf);
                if (sel) gfx_rect(x - 1, y - 1, cw - 4, rh - 2, C_WHITE);
            }
        }
        snprintf(buf, sizeof(buf), "%s: %s", rx_drums_voice_name(p->drum_kit, a->drum_prow), drum_param_label(p->drum_kit, a->drum_prow, a->drum_pcol));
        gfx_text(8, 440, FONT_SMALL, C_ORANGE, buf);
    }
}

/* ------------------------------------------------------------ song */
static void pat_str(uint8_t v, char* out)
{
    if (v == RX_PATTERN_NONE) snprintf(out, 4, "--");
    else snprintf(out, 4, "%02d", v + 1);
}

static void draw_song(app_t* a)
{
    const rx_project* p = a->prj;
    const rx_engine* e = a->eng;
    static const char* const cols[4] = { "ACID 1", "ACID 2", "DRUMS", "REPEAT" };
    const int cs = 100 + (GFX_W - GFX_W_MIN) / 4;   /* column spacing */
    const int colx[4] = { 70, 70 + cs, 70 + 2 * cs, 70 + 3 * cs };
    static const gfx_color colc[4] = { C_RED, C_CYAN, C_ORANGE, C_GREEN };
    char buf[64];
    int i, c;

    gfx_text(10, 60, FONT_SMALL, C_DIM, "ROW");
    for (c = 0; c < 4; ++c)
        gfx_text(colx[c] + 6, 60, FONT_SMALL, colc[c], cols[c]);

    for (i = 0; i < 14; ++i) {
        const int r = a->song_scroll + i;
        const int y = 78 + i * 26;
        const int inside = r < p->song_len;
        const int playing = e->playing && p->play_mode == RX_PLAY_SONG && r == e->song_row;
        if (r >= RX_SONG_ROWS) break;
        gfx_fill(4, y, colx[3] + 82, 23, playing ? 0x183322 : (inside ? C_PANEL : C_BG));
        snprintf(buf, sizeof(buf), "%02d", r + 1);
        gfx_text(14, y + 4, FONT_BIG, inside ? C_TEXT : C_GRID2, buf);
        if (r == p->song_len - 1)
            gfx_text(40, y + 4, FONT_SMALL, C_DIM, "END");
        for (c = 0; c < 4; ++c) {
            const int sel = r == a->song_row && c == a->song_col;
            if (inside) {
                if (c < 3) pat_str(c == 2 ? p->song[r].drum : p->song[r].acid[c], buf);
                else snprintf(buf, sizeof(buf), "x%d", p->song[r].repeat);
                gfx_text(colx[c] + 10, y + 4, FONT_BIG, buf[0] == '-' ? C_DIM : colc[c], buf);
            } else {
                gfx_text(colx[c] + 10, y + 4, FONT_BIG, C_GRID, "..");
            }
            if (sel) gfx_rect(colx[c], y, 90, 23, C_WHITE);
        }
        if (playing)
            gfx_fill(4, y, 4, 23, C_GREEN);
    }

    /* info panel */
    {
        const int x = GFX_W - 178;
        gfx_fill(x, 58, 174, 392, C_PANEL);
        gfx_text(x + 8, 66, FONT_BIG, C_GREEN, "SONG");
        snprintf(buf, sizeof(buf), "ROWS   %d", p->song_len);
        gfx_text(x + 8, 92, FONT_SMALL, C_TEXT, buf);
        snprintf(buf, sizeof(buf), "BARS   %d", rx_engine_song_steps(p) / RX_STEPS);
        gfx_text(x + 8, 108, FONT_SMALL, C_TEXT, buf);
        {
            const float secs = (float)rx_engine_song_steps(p) * 15.0f / rx_project_bpm(p);
            snprintf(buf, sizeof(buf), "TIME   %d:%02d", (int)secs / 60, (int)secs % 60);
            gfx_text(x + 8, 124, FONT_SMALL, C_TEXT, buf);
        }
        snprintf(buf, sizeof(buf), "LOOP   %s", p->song_loop ? "ON" : "OFF");
        gfx_text(x + 8, 140, FONT_SMALL, C_TEXT, buf);
        snprintf(buf, sizeof(buf), "MODE   %s", p->play_mode == RX_PLAY_SONG ? "SONG" : "PATTERN");
        gfx_text(x + 8, 156, FONT_SMALL, p->play_mode == RX_PLAY_SONG ? C_GREEN : C_YELLOW, buf);

        gfx_text(x + 8, 190, FONT_SMALL, C_DIM, "A+UP/DN  VALUE");
        gfx_text(x + 8, 206, FONT_SMALL, C_DIM, "A+L/R    VALUE x4");
        gfx_text(x + 8, 222, FONT_SMALL, C_DIM, "A        EXTEND SONG");
        gfx_text(x + 8, 238, FONT_SMALL, C_DIM, "B        CLEAR CELL");
        gfx_text(x + 8, 254, FONT_SMALL, C_DIM, "X / Y    INS / DEL ROW");
        gfx_text(x + 8, 270, FONT_SMALL, C_DIM, "L2 / R2  PAGE UP/DOWN");
        gfx_text(x + 8, 286, FONT_SMALL, C_DIM, "START    PLAY FROM ROW");
        gfx_text(x + 8, 302, FONT_SMALL, C_DIM, "SEL+START SONG/PATT");
        gfx_text(x + 8, 334, FONT_SMALL, C_DIM, "Patterns are edited in");
        gfx_text(x + 8, 350, FONT_SMALL, C_DIM, "ACID 1 / ACID 2 / DRUMS.");
    }
}

/* ------------------------------------------------------------ mixer */
static void draw_mixer(app_t* a)
{
    const rx_project* p = a->prj;
    static const char* const names[MIX_TRACKS] = { "AC1", "AC2", "BD", "SD", "LT", "MT", "HT", "RS", "CP", "CH", "OH", "CC", "RC" };
    static const char* const master_names[MASTER_ITEMS] = { "BPM", "SWING", "MASTER", "DLY T", "DLY FB", "DLY LV", "ACCENT", "FLAM" };
    char buf[32];
    int t, k;

    const int tw = (GFX_W - 12) / MIX_TRACKS;
    const int mw = 77 + (GFX_W - GFX_W_MIN) / MASTER_ITEMS;
    for (t = 0; t < MIX_TRACKS; ++t) {
        const int x = 6 + t * tw + (tw - 48) / 2;
        const gfx_color tc = t == 0 ? C_RED : t == 1 ? C_CYAN : C_ORANGE;
        const int selc = t == a->mix_col && a->mix_row < 4;
        int maxv;
        uint8_t lvl = *mix_param(a, t, 0, &maxv);
        uint8_t pan = *mix_param(a, t, 1, &maxv);
        uint8_t dly = *mix_param(a, t, 2, &maxv);

        gfx_fill(x, 58, 44, 262, selc ? C_PANEL2 : C_PANEL);
        gfx_text_center(x + 22, 62, FONT_BIG, p->mute[t] ? C_RED : tc, names[t]);

        draw_bar_v(x + 6, 84, 16, 140, (float)lvl / 127.0f, tc);
        draw_bar_v(x + 26, 84, 8, 140, a->meter[t], a->meter[t] > 0.9f ? C_RED : C_GREEN);
        snprintf(buf, sizeof(buf), "%d", lvl);
        gfx_text_center(x + 22, 228, FONT_SMALL, C_TEXT, buf);
        if (selc && a->mix_row == 0) gfx_rect(x + 2, 82, 40, 158, C_WHITE);

        draw_pan(x + 4, 250, 36, 10, pan, tc);
        if (selc && a->mix_row == 1) gfx_rect(x + 2, 247, 40, 16, C_WHITE);

        draw_bar_h(x + 4, 274, 36, 10, (float)dly / 127.0f, C_PURPLE);
        if (selc && a->mix_row == 2) gfx_rect(x + 2, 271, 40, 16, C_WHITE);

        gfx_fill(x + 4, 296, 36, 18, p->mute[t] ? C_RED : C_GRID);
        gfx_text_center(x + 22, 299, FONT_SMALL, p->mute[t] ? C_BG : C_DIM, "MUTE");
        if (selc && a->mix_row == 3) gfx_rect(x + 2, 294, 40, 22, C_WHITE);
    }
    gfx_text(6, 322, FONT_SMALL, C_DIM, "LEVEL / PAN / DELAY SEND / MUTE    B: MUTE   X: AUDITION");

    /* master */
    gfx_fill(6, 340, GFX_W - 12, 110, C_PANEL);
    gfx_text(14, 346, FONT_BIG, C_YELLOW, "MASTER");
    for (k = 0; k < MASTER_ITEMS; ++k) {
        const int x = 14 + k * mw + (mw - 77) / 2;
        const int sel = a->mix_row == 4 && k == a->master_item;
        float v = 0.0f;
        switch (k) {
        case 0: snprintf(buf, sizeof(buf), "%.1f", rx_project_bpm(p)); v = (rx_project_bpm(p) - 30.0f) / 270.0f; break;
        case 1: snprintf(buf, sizeof(buf), "%d%%", 50 + (int)(25.0f * p->swing / 127.0f)); v = p->swing / 127.0f; break;
        case 2: snprintf(buf, sizeof(buf), "%d", p->master_vol); v = p->master_vol / 127.0f; break;
        case 3: snprintf(buf, sizeof(buf), "%s", dly_names[p->delay_div]); v = (float)p->delay_div / (RX_DLY_COUNT - 1); break;
        case 4: snprintf(buf, sizeof(buf), "%d", p->delay_fb); v = p->delay_fb / 127.0f; break;
        case 5: snprintf(buf, sizeof(buf), "%d", p->delay_level); v = p->delay_level / 127.0f; break;
        case 6: snprintf(buf, sizeof(buf), "%d", p->total_accent); v = p->total_accent / 127.0f; break;
        case 7: snprintf(buf, sizeof(buf), "%dms", p->flam_ms); v = (p->flam_ms - 5) / 40.0f; break;
        }
        gfx_fill(x, 368, 72, 76, sel ? C_GRID2 : C_PANEL2);
        gfx_text_center(x + 36, 372, FONT_SMALL, sel ? C_WHITE : C_DIM, master_names[k]);
        gfx_text_center(x + 36, 392, FONT_BIG, sel ? C_YELLOW : C_TEXT, buf);
        draw_bar_h(x + 6, 420, 60, 10, v, C_YELLOW);
        if (sel) gfx_rect(x, 368, 72, 76, C_WHITE);
    }
}

/* ------------------------------------------------------------ setup */
static void draw_setup(app_t* a)
{
    char buf[64];
    int i;

    for (i = 0; i < 19 && a->setup_scroll + i < SI_COUNT; ++i) {
        const int it = a->setup_scroll + i;
        const int y = 58 + i * 21;
        const int sel = it == a->setup_item;
        gfx_fill(4, y, GFX_W - 260, 19, sel ? C_GRID2 : (i % 2 ? C_PANEL : C_PANEL2));
        gfx_text(10, y + 2, FONT_BIG, sel ? C_WHITE : C_TEXT, setup_labels[it]);
        setup_value(a, it, buf, sizeof(buf));
        gfx_text(232, y + 2, FONT_BIG, sel ? C_YELLOW : C_PURPLE, buf);
    }

    /* right panel: MIDI + about */
    {
        const int x = GFX_W - 248;
        gfx_fill(x, 58, 244, 392, C_PANEL);
        gfx_text(x + 8, 64, FONT_BIG, C_CYAN, "USB MIDI PORTS");
        if (a->nports == 0) {
            gfx_text(x + 8, 88, FONT_SMALL, C_DIM, "No device connected.");
            gfx_text(x + 8, 104, FONT_SMALL, C_DIM, "Plug a class-compliant");
            gfx_text(x + 8, 118, FONT_SMALL, C_DIM, "USB MIDI controller in the");
            gfx_text(x + 8, 132, FONT_SMALL, C_DIM, "USB-C port (OTG adapter).");
        }
        for (i = 0; i < a->nports; ++i) {
            snprintf(buf, sizeof(buf), "%s", a->ports[i].name);
            gfx_text(x + 8, 88 + i * 30, FONT_BIG, C_TEXT, buf);
            snprintf(buf, sizeof(buf), "%s %s", a->ports[i].path + 9, a->ports[i].out_ok ? "IN/OUT" : "IN");
            gfx_text(x + 8, 104 + i * 30, FONT_SMALL, C_DIM, buf);
        }
        gfx_hline(x + 8, 300, 228, C_GRID2);
        gfx_text(x + 8, 308, FONT_BIG, C_RED, "REPLICANT");
        gfx_text(x + 80, 308, FONT_BIG, C_TEXT, "X0X v" RX_VERSION);
        gfx_text(x + 8, 328, FONT_SMALL, C_DIM, "2x acid + 909/707/808 kit");
        gfx_text(x + 8, 342, FONT_SMALL, C_DIM, "for Linux handhelds, 4:3 to 16:9");
        gfx_text(x + 8, 364, FONT_SMALL, C_TEXT, "by DanimanX");
        gfx_text(x + 8, 378, FONT_SMALL, C_DIM, "x.com/DanimanX");
        gfx_text(x + 8, 392, FONT_SMALL, C_DIM, "github.com/DanimanX");
        gfx_text(x + 8, 406, FONT_SMALL, C_DIM, "paypal.me/DanimanX");
        snprintf(buf, sizeof(buf), "%d Hz  buffer %d", a->sample_rate, a->audio_buffer);
        gfx_text(x + 8, 430, FONT_SMALL, C_DIM, buf);
    }
}

/* ------------------------------------------------------------ dialogs */
static void draw_slots(app_t* a)
{
    const int w = 500, h = 404, x = (GFX_W - w) / 2, y = 40;
    char buf[96];
    int i;
    gfx_fill(x, y, w, h, C_PANEL2);
    gfx_rect(x, y, w, h, a->slot_mode ? C_GREEN : C_CYAN);
    gfx_text(x + 12, y + 8, FONT_BIG, a->slot_mode ? C_GREEN : C_CYAN,
             a->slot_mode ? "SAVE PROJECT - CHOOSE A SLOT" : "LOAD PROJECT - CHOOSE A SLOT");
    for (i = 0; i < RX_SLOTS; ++i) {
        const slot_info* si = &a->slots[i];
        const int ry = y + 32 + i * 20;
        const int sel = i == a->slot_cursor;
        gfx_fill(x + 8, ry, w - 16, 19, sel ? C_GRID2 : (i % 2 ? C_PANEL : C_BG));
        snprintf(buf, sizeof(buf), "%02d", i + 1);
        gfx_text(x + 14, ry + 2, FONT_BIG, i == a->slot ? C_YELLOW : C_DIM, buf);
        if (si->used) {
            gfx_text(x + 48, ry + 2, FONT_BIG, sel ? C_WHITE : C_TEXT, si->name[0] ? si->name : "(UNTITLED)");
            snprintf(buf, sizeof(buf), "%5.1f BPM", si->bpm);
            gfx_text(x + 190, ry + 4, FONT_SMALL, C_DIM, buf);
            if (si->mtime) {
                const time_t tt = (time_t)si->mtime;
                struct tm tmv;
                localtime_r(&tt, &tmv);
                strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
                gfx_text(x + 290, ry + 4, FONT_SMALL, C_DIM, buf);
            }
        } else {
            gfx_text(x + 48, ry + 2, FONT_BIG, sel ? C_DIM : C_GRID2, "-- EMPTY --");
        }
        if (sel) gfx_rect(x + 8, ry, w - 16, 19, a->slot_mode ? C_GREEN : C_CYAN);
    }
    gfx_text_center(x + w / 2, y + h - 40, FONT_SMALL, C_DIM,
                    a->slot_mode ? "Then type a name for the project." : "Yellow number = slot in use now.");
    gfx_text_center(x + w / 2, y + h - 22, FONT_BIG, C_YELLOW,
                    a->slot_mode ? "A: SAVE HERE   B: BACK" : "A: LOAD   B: BACK");
}

static void draw_keyboard(app_t* a)
{
    const int w = 440, h = 300, x = (GFX_W - w) / 2, y = 90;
    const int cw = 40, chh = 30, gx = x + 20, gy = y + 92;
    char buf[96];
    int r, c;
    gfx_fill(x, y, w, h, C_PANEL2);
    gfx_rect(x, y, w, h, C_YELLOW);
    if (a->kb_purpose == 1)
        snprintf(buf, sizeof(buf), "SAVE TO SLOT %02d - PROJECT NAME", a->slot_cursor + 1);
    else
        snprintf(buf, sizeof(buf), "PROJECT NAME");
    gfx_text(x + 12, y + 8, FONT_BIG, C_YELLOW, buf);

    /* text field */
    gfx_fill(x + 20, y + 40, w - 40, 30, C_BG);
    gfx_rect(x + 20, y + 40, w - 40, 30, C_GRID2);
    {
        const int tw = gfx_text(x + 30, y + 47, FONT_BIG, C_WHITE, a->kb_buf);
        if ((a->frame / 12) % 2 == 0 && (int)strlen(a->kb_buf) < RX_NAME_LEN - 1)
            gfx_fill(x + 30 + tw, y + 61, 8, 2, C_YELLOW);
        snprintf(buf, sizeof(buf), "%d/%d", (int)strlen(a->kb_buf), RX_NAME_LEN - 1);
        gfx_text(x + w - 64, y + 50, FONT_SMALL, C_DIM, buf);
    }

    for (r = 0; r < KB_ROWS - 1; ++r) {
        for (c = 0; c < KB_COLS; ++c) {
            const int sel = r == a->kb_row && c == a->kb_col;
            const char ch[2] = { kb_chars[r][c], 0 };
            gfx_fill(gx + c * cw, gy + r * chh, cw - 4, chh - 4, sel ? C_YELLOW : C_PANEL);
            gfx_text_center(gx + c * cw + (cw - 4) / 2, gy + r * chh + 5, FONT_BIG, sel ? C_BG : C_TEXT, ch);
        }
    }
    for (c = 0; c < 3; ++c) {
        const int bw = (KB_COLS * cw) / 3;
        const int sel = a->kb_row == KB_ROWS - 1 && a->kb_col == c;
        const int by = gy + (KB_ROWS - 1) * chh;
        gfx_fill(gx + c * bw, by, bw - 4, chh - 4, sel ? C_YELLOW : (c == 2 ? 0x123322 : C_PANEL));
        gfx_text_center(gx + c * bw + (bw - 4) / 2, by + 5, FONT_BIG, sel ? C_BG : (c == 2 ? C_GREEN : C_TEXT), kb_actions[c]);
    }
    gfx_text_center(x + w / 2, y + h - 20, FONT_SMALL, C_DIM,
                    "A TYPE  B DELETE  X SPACE  START OK  SELECT/MENU CANCEL");
}

static void draw_pattern_gen(app_t* a)
{
    const int w = 420, h = 360, x = (GFX_W - w) / 2, y = 66;
    const int acid = gen_is_acid(a);
    const int t = acid_track_of_page(a->page);
    const int rows = acid ? GA_COUNT : GD_COUNT;
    const gfx_color col = acid ? (t == 0 ? C_RED : C_CYAN) : C_ORANGE;
    char buf[96];
    int i, s;
    gfx_fill(x, y, w, h, C_PANEL2);
    gfx_rect(x, y, w, h, col);
    snprintf(buf, sizeof(buf), "%s PATTERN %02d - PRESETS & RANDOM",
             acid ? (t == 0 ? "ACID 1" : "ACID 2") : "DRUMS",
             (acid ? (a->prj->sel_acid[t] == RX_PATTERN_NONE ? 0 : a->prj->sel_acid[t])
                   : (a->prj->sel_drum == RX_PATTERN_NONE ? 0 : a->prj->sel_drum)) + 1);
    gfx_text(x + 12, y + 8, FONT_BIG, col, buf);

    for (i = 0; i < rows; ++i) {
        const int ry = y + 34 + i * 22 + (i > 0 ? 16 : 0);
        const int sel = i == a->gen_row;
        if (i == 1) gfx_text(x + 16, ry - 15, FONT_SMALL, C_DIM, acid ? "RANDOM ACID LINE" : "RANDOM GROOVE");
        gfx_fill(x + 8, ry, w - 16, 20, sel ? C_GRID2 : C_PANEL);
        gfx_text(x + 16, ry + 2, FONT_BIG, sel ? C_WHITE : C_TEXT, acid ? ga_labels[i] : gd_labels[i]);
        gen_value_str(a, i, buf, sizeof(buf));
        gfx_text(x + 170, ry + 2, FONT_BIG, sel ? C_YELLOW : col, buf);
        if (sel) gfx_text(x + w - 40, ry + 2, FONT_BIG, C_DIM, "<>");
    }

    /* preview of the pattern being edited */
    {
        const int py = y + 34 + rows * 22 + 26;
        if (acid) {
            const rx_acid_pattern* p = cur_acid(a, t);
            int lo = 127, hi = 0;
            for (s = 0; s < RX_STEPS; ++s) {
                if (!(p->step[s].flags & RX_STEP_GATE)) continue;
                if (p->step[s].note < lo) lo = p->step[s].note;
                if (p->step[s].note > hi) hi = p->step[s].note;
            }
            if (hi < lo) { lo = 36; hi = 48; }
            if (hi - lo < 12) hi = lo + 12;
            for (s = 0; s < RX_STEPS; ++s) {
                const rx_acid_step* st = &p->step[s];
                const int sx = x + 16 + s * 24;
                gfx_fill(sx, py, 22, 60, s < p->length ? C_BG : C_PANEL);
                if (st->flags & RX_STEP_GATE) {
                    const int ny = py + 54 - (st->note - lo) * 50 / (hi - lo);
                    gfx_fill(sx + 2, ny, (st->flags & RX_STEP_SLIDE) ? 22 : 18, 5,
                             (st->flags & RX_STEP_ACCENT) ? C_WHITE : col);
                }
            }
        } else {
            const rx_drum_pattern* p = cur_drum(a);
            int v;
            for (v = 0; v < RX_DRUM_VOICES; ++v) {
                for (s = 0; s < RX_STEPS; ++s) {
                    const int sx = x + 16 + s * 24, sy = py + v * 6;
                    const uint8_t st = p->step[v][s];
                    gfx_fill(sx, sy, 22, 5, st == RX_DRUM_ACCENT ? C_WHITE : st ? col : (s % 4 == 0 ? C_GRID2 : C_GRID));
                }
            }
        }
    }
    gfx_text_center(x + w / 2, y + h - 38, FONT_SMALL, C_DIM,
                    "A: LOAD PRESET / ROLL RANDOM   X: ROLL AGAIN   Y: UNDO");
    gfx_text_center(x + w / 2, y + h - 22, FONT_SMALL, C_DIM,
                    "L/R VALUE  L2/R2 PATTERN  START PLAY  B CLOSE");
}

static void draw_dialog(app_t* a)
{
    const char* title = "";
    const char* line = "A: YES     B: NO";
    char buf[96];
    gfx_fill_a(0, 0, GFX_W, GFX_H, C_BG, 170);
    if (a->dialog == DLG_SLOTS)   { draw_slots(a); return; }
    if (a->dialog == DLG_NAME)    { draw_keyboard(a); return; }
    if (a->dialog == DLG_PATTERN) { draw_pattern_gen(a); return; }
    gfx_fill(GFX_W / 2 - 200, 170, 400, 130, C_PANEL2);
    gfx_rect(GFX_W / 2 - 200, 170, 400, 130, C_RED);
    switch (a->dialog) {
    case DLG_QUIT: title = "QUIT REPLICANTX0X?"; line = "A: QUIT (AUTOSAVED)   B: CANCEL"; break;
    case DLG_NEW: title = "START A NEW EMPTY PROJECT?"; break;
    case DLG_LOAD_DEMO: title = "LOAD THE DEMO SONG?"; break;
    case DLG_LOAD:
        snprintf(buf, sizeof(buf), "LOAD \"%s\" FROM SLOT %02d?",
                 a->slots[a->slot_cursor].name[0] ? a->slots[a->slot_cursor].name : "UNTITLED", a->slot_cursor + 1);
        title = buf;
        break;
    case DLG_OVERWRITE:
        snprintf(buf, sizeof(buf), "OVERWRITE \"%s\" IN SLOT %02d?",
                 a->slots[a->slot_cursor].name[0] ? a->slots[a->slot_cursor].name : "UNTITLED", a->slot_cursor + 1);
        title = buf;
        break;
    case DLG_EXPORT: {
        title = "EXPORTING...";
        line = "";
        draw_bar_h(GFX_W / 2 - 170, 250, 340, 18, a->export_progress, C_GREEN);
        break;
    }
    default: break;
    }
    gfx_text_center(GFX_W / 2, 196, FONT_BIG, C_WHITE, title);
    if (a->dialog == DLG_NEW || a->dialog == DLG_LOAD_DEMO || a->dialog == DLG_LOAD)
        gfx_text_center(GFX_W / 2, 222, FONT_SMALL, C_DIM, "Unsaved changes to the current project are lost.");
    if (a->dialog == DLG_OVERWRITE)
        gfx_text_center(GFX_W / 2, 222, FONT_SMALL, C_DIM, "The project stored in this slot is replaced.");
    gfx_text_center(GFX_W / 2, 262, FONT_BIG, C_YELLOW, line);
}

void ui_draw(app_t* a)
{
    static const char* const hints[PAGE_COUNT] = {
        "L1/R1 PAGE  START PLAY  A+DIR EDIT  X/Y INS/DEL  SEL+UP/DN BPM  MENU QUIT",
        NULL, NULL, NULL,
        "DIR SELECT  A+UP/DN FINE  A+L/R COARSE  B MUTE  X AUDITION  L1/R1 PAGE",
        "UP/DN ITEM  L/R CHANGE  A ACTION  START PLAY  L1/R1 PAGE  MENU QUIT"
    };
    int t;

    /* meters */
    for (t = 0; t < RX_NUM_TRACKS; ++t) {
        const float pk = a->eng->track_peak[t];
        a->eng->track_peak[t] = 0.0f;
        a->meter[t] = pk > a->meter[t] ? pk : a->meter[t] * 0.85f;
    }
    {
        const float l = a->eng->out_peak_l, r = a->eng->out_peak_r;
        a->eng->out_peak_l = a->eng->out_peak_r = 0.0f;
        a->out_meter[0] = l > a->out_meter[0] ? l : a->out_meter[0] * 0.85f;
        a->out_meter[1] = r > a->out_meter[1] ? r : a->out_meter[1] * 0.85f;
    }

    if ((Sint32)(SDL_GetTicks() - a->ports_at) >= 0) {
        a->nports = midi_linux_ports(a->ports, RX_MIDI_MAX_PORTS);
        a->ports_at = SDL_GetTicks() + 500;
    }

    gfx_begin(C_BG);
    draw_header(a);
    switch (a->page) {
    case PAGE_SONG:  draw_song(a); break;
    case PAGE_ACID1: draw_acid(a, 0); break;
    case PAGE_ACID2: draw_acid(a, 1); break;
    case PAGE_DRUMS: draw_drums(a); break;
    case PAGE_MIXER: draw_mixer(a); break;
    case PAGE_SETUP: draw_setup(a); break;
    default: break;
    }
    if (a->page == PAGE_ACID1 || a->page == PAGE_ACID2) {
        const int tt = acid_track_of_page(a->page);
        draw_footer(a, a->acid_view[tt] == 0
            ? "UP/DN NOTE  A GATE  X ACC  Y SLIDE  L2/R2 PAT  SEL+L2 PRESET/RANDOM  SEL VIEW"
            : "DIR SELECT  A+UP/DN FINE  A+L/R COARSE  X/Y PREVIEW  L2/R2 PATTERN  SEL VIEW");
    } else if (a->page == PAGE_DRUMS) {
        draw_footer(a, a->drum_view == 0
            ? "A ON/OFF  X ACC  Y FLAM  L2/R2 PAT  SEL+L2 PRESET/RANDOM  SEL+R2 ROLL  SEL+L1/R1 KIT"
            : "DIR SELECT  A+UP/DN FINE  A+L/R COARSE  A/X AUDITION  SEL+L1/R1 KIT  SEL VIEW");
    } else {
        draw_footer(a, hints[a->page]);
    }
    if (a->dialog != DLG_NONE)
        draw_dialog(a);
    gfx_end();
}
