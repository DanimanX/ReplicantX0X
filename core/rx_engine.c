/*
 * ReplicantX0X - portable DSP core
 * rx_engine.c : sequencer, mixer, FX and MIDI routing.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "rx_engine.h"
#include <string.h>

/* Explicit targets for UI events (rx_event.port) */
enum { RX_TGT_CHANNEL = 0, RX_TGT_ACID1 = 1, RX_TGT_ACID2 = 2, RX_TGT_DRUMS = 3 };

#define TICKS_PER_STEP 6.0

/* ================================================================ helpers */
static void out_msg(rx_engine* e, uint8_t b0, uint8_t b1, uint8_t b2, int len)
{
    rx_event ev;
    ev.len = (uint8_t)len;
    ev.src = RX_SRC_SEQ;
    ev.port = 0;
    ev.data[0] = b0;
    ev.data[1] = b1;
    ev.data[2] = b2;
    ev.reserved[0] = (uint8_t)(e->cur_frame & 0xFF);
    ev.reserved[1] = (uint8_t)((e->cur_frame >> 8) & 0xFF);
    rx_ring_push(&e->midi_out, &ev);
}

static float swing_amount(const rx_project* p)
{
    return rx_p01(p->swing);
}

/* tick position of step k (swing delays odd steps) */
static double step_tick(const rx_engine* e, int k)
{
    const double base = (double)(k / 2) * (2.0 * TICKS_PER_STEP);
    if (k & 1)
        return base + TICKS_PER_STEP * (1.0 + 0.5 * swing_amount(e->prj));
    return base;
}

static void update_tempo(rx_engine* e)
{
    const double bpm = rx_project_bpm(e->prj);
    e->tick_inc = bpm * 24.0 / (60.0 * (double)e->sr);
}

float rx_engine_delay_seconds(const rx_project* p)
{
    static const float beats[RX_DLY_COUNT] = { 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f };
    const int d = rx_clampi(p->delay_div, 0, RX_DLY_COUNT - 1);
    return beats[d] * 60.0f / rx_project_bpm(p);
}

static void apply_params(rx_engine* e, int force)
{
    rx_project* p = e->prj;
    int t, i;

    for (t = 0; t < RX_ACID_TRACKS; ++t) {
        if (force || memcmp(&e->acid_cache[t], &p->acid_patch[t], sizeof(rx_acid_patch)) != 0) {
            const float pan = rx_p01(p->acid_patch[t].p[RX_AP_PAN]);
            e->acid_cache[t] = p->acid_patch[t];
            rx_acid_apply_patch(&e->acid[t], &p->acid_patch[t]);
            e->acid_level[t] = rx_p01(p->acid_patch[t].p[RX_AP_LEVEL]) * 0.9f;
            e->pan_l[RX_TRACK_ACID1 + t] = cosf(pan * RX_HALF_PI) * 1.41421356f;
            e->pan_r[RX_TRACK_ACID1 + t] = sinf(pan * RX_HALF_PI) * 1.41421356f;
            e->send[RX_TRACK_ACID1 + t] = rx_p01(p->acid_patch[t].p[RX_AP_DELAY]);
        }
    }

    if (force || memcmp(e->drum_cache, p->drum_param, sizeof(e->drum_cache)) != 0) {
        memcpy(e->drum_cache, p->drum_param, sizeof(e->drum_cache));
        rx_drums_apply_params(&e->kit, (const uint8_t(*)[RX_DP_COUNT])p->drum_param);
        for (i = 0; i < RX_DRUM_VOICES; ++i) {
            const float pan = rx_p01(p->drum_param[i][RX_DP_PAN]);
            e->pan_l[RX_TRACK_BD + i] = cosf(pan * RX_HALF_PI) * 1.41421356f;
            e->pan_r[RX_TRACK_BD + i] = sinf(pan * RX_HALF_PI) * 1.41421356f;
            e->send[RX_TRACK_BD + i] = rx_p01(p->drum_param[i][RX_DP_DELAY]);
        }
    }
    if (force || e->drum_kit_cache != (int)p->drum_kit) {
        e->drum_kit_cache = (int)p->drum_kit;
        rx_drums_set_kit(&e->kit, p->drum_kit);
    }
    e->params_valid = 1;
}

/* ================================================================ init */
void rx_engine_init(rx_engine* e, float sample_rate, rx_project* prj,
                    float* delay_mem, int delay_frames)
{
    int t;

    memset(e, 0, sizeof(*e));
    rx_math_init();

    e->sr = sample_rate;
    e->prj = prj;
    e->dly_buf = delay_mem;
    e->dly_len = delay_frames;
    if (e->dly_buf)
        memset(e->dly_buf, 0, sizeof(float) * 2 * (size_t)delay_frames);

    for (t = 0; t < RX_ACID_TRACKS; ++t) {
        rx_acid_init(&e->acid[t], sample_rate);
        e->acid_note[t] = -1;
        e->acid_gate_off[t] = -1.0;
        e->acid_out_note[t] = -1;
        e->midi.ch_acid[t] = (uint8_t)t;
    }
    rx_drums_init(&e->kit, sample_rate);
    e->drum_kit_cache = -1;

    e->midi.ch_drum = 9;
    e->midi.route_follow = 1;
    e->midi.sync_ext = 0;
    e->midi.clock_out = 1;
    e->midi.notes_out = 0;

    rx_ring_init(&e->midi_in);
    rx_ring_init(&e->ui_in);
    rx_ring_init(&e->midi_out);
    rx_ring_init(&e->ui_out);

    for (t = 0; t < RX_NUM_TRACKS; ++t)
        e->mute_gain[t] = 1.0f;

    e->lim_gain = 1.0f;
    e->ext_tick_samples = (double)sample_rate * 60.0 / (120.0 * 24.0);
    e->ext_bpm = 0.0f;
    rx_engine_project_changed(e);
}

void rx_engine_project_changed(rx_engine* e)
{
    int t;
    apply_params(e, 1);
    update_tempo(e);
    e->dly_time = rx_engine_delay_seconds(e->prj) * e->sr;
    for (t = 0; t < RX_ACID_TRACKS; ++t)
        e->play_acid[t] = e->prj->sel_acid[t];
    e->play_drum = e->prj->sel_drum;
}

/* ================================================================ song */
static void load_song_row(rx_engine* e)
{
    const rx_project* p = e->prj;
    const rx_song_row* r;
    int t;
    if (e->song_row >= p->song_len)
        e->song_row = 0;
    r = &p->song[e->song_row];
    for (t = 0; t < RX_ACID_TRACKS; ++t)
        e->play_acid[t] = r->acid[t];
    e->play_drum = r->drum;
}

int rx_engine_song_steps(const rx_project* p)
{
    int i, bars = 0;
    for (i = 0; i < p->song_len && i < RX_SONG_ROWS; ++i)
        bars += rx_clampi(p->song[i].repeat, 1, 16);
    return bars * RX_STEPS;
}

/* ================================================================ voices */
static void acid_seq_release(rx_engine* e, int t)
{
    if (e->acid_note[t] >= 0) {
        rx_acid_note_off(&e->acid[t], e->acid_note[t]);
        if (e->midi.notes_out && e->acid_out_note[t] >= 0)
            out_msg(e, (uint8_t)(0x80 | e->midi.ch_acid[t]), (uint8_t)e->acid_out_note[t], 0, 3);
        e->acid_out_note[t] = -1;
    }
    e->acid_note[t] = -1;
    e->acid_held[t] = 0;
    e->acid_gate_off[t] = -1.0;
}

static void drum_hit(rx_engine* e, int v, float vel, float acc, int send_out)
{
    rx_drums_trigger(&e->kit, v, vel, acc);
    if (send_out && e->midi.notes_out) {
        out_msg(e, (uint8_t)(0x90 | e->midi.ch_drum), (uint8_t)rx_drums_voice_to_note(v),
                (uint8_t)rx_clampi((int)(vel * 127.0f), 1, 127), 3);
        e->drum_out_off |= (uint16_t)(1u << v);
    }
}

static void queue_hit(rx_engine* e, int v, int samples, float vel, float acc)
{
    int i;
    for (i = 0; i < RX_MAX_PENDING; ++i) {
        if (e->pending[i].samples <= 0) {
            e->pending[i].voice = v;
            e->pending[i].samples = samples > 0 ? samples : 1;
            e->pending[i].vel = vel;
            e->pending[i].acc = acc;
            return;
        }
    }
}

/* ================================================================ sequencer */
static void do_step(rx_engine* e)
{
    rx_project* p = e->prj;
    const int k = e->step_count;
    const int bar_step = k % RX_STEPS;
    const double t0 = step_tick(e, k);
    const double t1 = step_tick(e, k + 1);
    int t, v;

    /* bar boundary: switch patterns / advance song */
    if (bar_step == 0) {
        if (k > 0) {
            if (p->play_mode == RX_PLAY_SONG && e->last_mode != RX_PLAY_SONG) {
                /* switched PATTERN -> SONG while playing: start the song cleanly */
                e->song_row = e->cue_row < p->song_len ? e->cue_row : 0;
                e->song_rep = 0;
                load_song_row(e);
            } else if (p->play_mode == RX_PLAY_SONG) {
                e->song_rep++;
                if (e->song_rep >= rx_clampi(p->song[e->song_row].repeat, 1, 16)) {
                    e->song_rep = 0;
                    e->song_row++;
                    if (e->song_row >= p->song_len) {
                        if (p->song_loop) {
                            e->song_row = 0;
                        } else {
                            e->song_finished = 1;
                            e->playing = 0;
                            for (t = 0; t < RX_ACID_TRACKS; ++t)
                                acid_seq_release(e, t);
                            return;
                        }
                    }
                }
                load_song_row(e);
            } else {
                for (t = 0; t < RX_ACID_TRACKS; ++t)
                    e->play_acid[t] = p->sel_acid[t];
                e->play_drum = p->sel_drum;
            }
        }
        e->last_mode = p->play_mode;
        for (t = 0; t < RX_ACID_TRACKS; ++t)
            e->acid_step[t] = 0;
        e->drum_step = 0;
    }

    /* ---- acid tracks */
    for (t = 0; t < RX_ACID_TRACKS; ++t) {
        const int pi = e->play_acid[t];
        const rx_acid_pattern* pat;
        const rx_acid_step* st;
        int len, note, vel;

        if (pi == RX_PATTERN_NONE || pi >= RX_PATTERNS) {
            acid_seq_release(e, t);
            continue;
        }
        pat = &p->acid_pat[t][pi];
        len = rx_clampi(pat->length, 1, RX_STEPS);
        st = &pat->step[e->acid_step[t] % len];
        e->acid_step[t]++;

        if (e->acid_note[t] >= 0 && !e->acid_held[t])
            acid_seq_release(e, t);

        if (!(st->flags & RX_STEP_GATE)) {
            if (e->acid_held[t])
                acid_seq_release(e, t);
            continue;
        }

        note = rx_clampi((int)st->note + (int)pat->transpose - 24, 0, 127);
        vel = (st->flags & RX_STEP_ACCENT) ? 110 : 80;

        if (e->acid_held[t] && e->acid_note[t] >= 0) {
            const int old = e->acid_note[t];
            rx_acid_note_on(&e->acid[t], note, vel);      /* legato -> slide */
            if (old != note)
                rx_acid_note_off(&e->acid[t], old);
            if (e->midi.notes_out) {
                out_msg(e, (uint8_t)(0x90 | e->midi.ch_acid[t]), (uint8_t)note, (uint8_t)vel, 3);
                if (e->acid_out_note[t] >= 0 && e->acid_out_note[t] != note)
                    out_msg(e, (uint8_t)(0x80 | e->midi.ch_acid[t]), (uint8_t)e->acid_out_note[t], 0, 3);
                e->acid_out_note[t] = note;
            }
        } else {
            rx_acid_note_on(&e->acid[t], note, vel);
            if (e->midi.notes_out) {
                out_msg(e, (uint8_t)(0x90 | e->midi.ch_acid[t]), (uint8_t)note, (uint8_t)vel, 3);
                e->acid_out_note[t] = note;
            }
        }
        e->acid_note[t] = note;
        e->acid_held[t] = (st->flags & RX_STEP_SLIDE) ? 1 : 0;
        e->acid_gate_off[t] = e->acid_held[t] ? -1.0 : t0 + (t1 - t0) * 0.5;
    }

    /* ---- drums */
    if (e->play_drum != RX_PATTERN_NONE && e->play_drum < RX_PATTERNS) {
        const rx_drum_pattern* dp = &p->drum_pat[e->play_drum];
        const int len = rx_clampi(dp->length, 1, RX_STEPS);
        const int s = e->drum_step % len;
        const float tacc = rx_p01(p->total_accent);
        const int flam_samples = (int)((float)rx_clampi(p->flam_ms, 5, 45) * 0.001f * e->sr);

        for (v = 0; v < RX_DRUM_VOICES; ++v) {
            switch (dp->step[v][s]) {
            case RX_DRUM_ON:
                drum_hit(e, v, 0.8f, 0.0f, 1);
                break;
            case RX_DRUM_ACCENT:
                drum_hit(e, v, 1.0f, tacc, 1);
                break;
            case RX_DRUM_FLAM:
                drum_hit(e, v, 0.55f, 0.0f, 1);
                queue_hit(e, v, flam_samples, 0.9f, 0.0f);
                break;
            default:
                break;
            }
        }
    }
    e->drum_step++;
}

static void seek_steps(rx_engine* e, int steps)
{
    rx_project* p = e->prj;
    int bar = steps / RX_STEPS;
    e->step_count = steps;
    e->pos_ticks = step_tick(e, steps);
    e->next_step_tick = e->pos_ticks;
    e->last_step_tick = e->pos_ticks;
    e->next_clock = (double)(int)e->pos_ticks;
    e->last_mode = p->play_mode;

    if (p->play_mode == RX_PLAY_SONG) {
        int row = e->cue_row, rep = 0;
        if (row >= p->song_len) row = 0;
        while (bar > 0) {
            rep++;
            if (rep >= rx_clampi(p->song[row].repeat, 1, 16)) {
                rep = 0;
                row++;
                if (row >= p->song_len) row = 0;
            }
            bar--;
        }
        e->song_row = row;
        e->song_rep = rep;
        load_song_row(e);
    } else {
        int t;
        for (t = 0; t < RX_ACID_TRACKS; ++t)
            e->play_acid[t] = p->sel_acid[t];
        e->play_drum = p->sel_drum;
    }
    /* per-track positions inside the bar */
    {
        int t;
        const int in_bar = steps % RX_STEPS;
        for (t = 0; t < RX_ACID_TRACKS; ++t)
            e->acid_step[t] = in_bar;
        e->drum_step = in_bar;
    }
}

static void transport_start(rx_engine* e, int from_steps, int send_start)
{
    int t;
    for (t = 0; t < RX_ACID_TRACKS; ++t)
        acid_seq_release(e, t);
    e->song_finished = 0;
    seek_steps(e, from_steps);
    e->playing = 1;
    if (send_start && e->midi.clock_out && !e->midi.sync_ext)
        out_msg(e, from_steps == 0 ? 0xFA : 0xFB, 0, 0, 1);
}

static void transport_stop(rx_engine* e, int send_stop)
{
    int t, v;
    if (e->playing && send_stop && e->midi.clock_out && !e->midi.sync_ext)
        out_msg(e, 0xFC, 0, 0, 1);
    e->playing = 0;
    for (t = 0; t < RX_ACID_TRACKS; ++t)
        acid_seq_release(e, t);
    for (v = 0; v < RX_DRUM_VOICES; ++v) {
        if (e->drum_out_off & (1u << v))
            out_msg(e, (uint8_t)(0x80 | e->midi.ch_drum), (uint8_t)rx_drums_voice_to_note(v), 0, 3);
    }
    e->drum_out_off = 0;
    for (t = 0; t < RX_MAX_PENDING; ++t)
        e->pending[t].samples = 0;
}

/* ================================================================ MIDI in */
static void set_cc_param(uint8_t* dst, uint8_t val, int maxv)
{
    if (maxv >= 127)
        *dst = val;
    else
        *dst = (uint8_t)((val * (maxv + 1)) / 128);
}

static void acid_cc(rx_engine* e, int t, int cc, int val)
{
    uint8_t* p = e->prj->acid_patch[t].p;
    switch (cc) {
    case 74: set_cc_param(&p[RX_AP_CUTOFF], (uint8_t)val, 127); break;
    case 71: set_cc_param(&p[RX_AP_RESO],   (uint8_t)val, 127); break;
    case 73: set_cc_param(&p[RX_AP_ENVMOD], (uint8_t)val, 127); break;
    case 72: set_cc_param(&p[RX_AP_DECAY],  (uint8_t)val, 127); break;
    case 16: set_cc_param(&p[RX_AP_ACCENT], (uint8_t)val, 127); break;
    case 17: set_cc_param(&p[RX_AP_DRIVE],  (uint8_t)val, 127); break;
    case 18: set_cc_param(&p[RX_AP_TONE],   (uint8_t)val, 127); break;
    case 19: set_cc_param(&p[RX_AP_DMIX],   (uint8_t)val, 127); break;
    case 20: set_cc_param(&p[RX_AP_DIST],   (uint8_t)val, RX_DIST_COUNT - 1); break;
    case 21: p[RX_AP_WAVE] = val >= 64 ? 1 : 0; break;
    case 22: set_cc_param(&p[RX_AP_TUNE],   (uint8_t)val, 24); break;
    case 7:  set_cc_param(&p[RX_AP_LEVEL],  (uint8_t)val, 127); break;
    case 10: set_cc_param(&p[RX_AP_PAN],    (uint8_t)val, 127); break;
    case 91: set_cc_param(&p[RX_AP_DELAY],  (uint8_t)val, 127); break;
    case 120: case 123:
        rx_acid_all_notes_off(&e->acid[t]);
        break;
    default: break;
    }
}

/* Where would a note played right now land in the pattern? */
static int record_target_step(const rx_engine* e, int current_count, int len)
{
    const double span = e->next_step_tick - e->last_step_tick;
    const double frac = span > 0.0 ? (e->pos_ticks - e->last_step_tick) / span : 0.0;
    int s = current_count - 1;            /* step that already fired */
    if (frac > 0.5)
        s += 1;                            /* closer to the next one */
    if (s < 0) s = 0;
    return s % len;
}

static void route_note(rx_engine* e, int target, int on, int note, int vel, int src)
{
    const int recording = (src == RX_SRC_MIDI) && e->rec_armed && e->playing;
    rx_project* p = e->prj;

    if (target == RX_TGT_ACID1 || target == RX_TGT_ACID2) {
        const int t = target - RX_TGT_ACID1;
        if (on) {
            rx_acid_note_on(&e->acid[t], note, vel);
            if (recording) {
                const int pi = p->sel_acid[t];
                rx_acid_pattern* pat = &p->acid_pat[t][pi];
                const int len = rx_clampi(pat->length, 1, RX_STEPS);
                const int s = record_target_step(e, e->acid_step[t], len);
                pat->step[s].note = (uint8_t)rx_clampi(note - ((int)pat->transpose - 24),
                                                       RX_ACID_NOTE_MIN, RX_ACID_NOTE_MAX);
                pat->step[s].flags = (uint8_t)(RX_STEP_GATE | (vel >= 100 ? RX_STEP_ACCENT : 0));
            }
        } else {
            rx_acid_note_off(&e->acid[t], note);
        }
    } else if (target == RX_TGT_DRUMS) {
        if (on) {
            const int v = rx_drums_note_to_voice(note);
            if (v >= 0) {
                const int acc = vel > 96;
                rx_drums_trigger(&e->kit, v, (float)vel / 127.0f, acc ? rx_p01(p->total_accent) : 0.0f);
                if (recording) {
                    rx_drum_pattern* dp = &p->drum_pat[p->sel_drum];
                    const int len = rx_clampi(dp->length, 1, RX_STEPS);
                    const int s = record_target_step(e, e->drum_step, len);
                    dp->step[v][s] = acc ? RX_DRUM_ACCENT : RX_DRUM_ON;
                }
            }
        }
    }
}

static int channel_target(const rx_engine* e, int ch)
{
    if (e->midi.route_follow)
        return RX_TGT_ACID1 + rx_clampi(e->ui_track, 0, 2);
    if (ch == e->midi.ch_acid[0]) return RX_TGT_ACID1;
    if (ch == e->midi.ch_acid[1]) return RX_TGT_ACID2;
    if (ch == e->midi.ch_drum)    return RX_TGT_DRUMS;
    return -1;
}

static void handle_clock(rx_engine* e)
{
    const uint64_t now = e->sample_clock;
    if (e->last_clock_sample != 0) {
        const double d = (double)(now - e->last_clock_sample);
        if (d > 0.0 && d < (double)e->sr) {
            e->ext_tick_samples += (d - e->ext_tick_samples) * 0.1;
            e->ext_bpm = (float)(60.0 * e->sr / (24.0 * e->ext_tick_samples));
        }
    }
    e->last_clock_sample = now;

    if (!e->playing)
        return;
    if (e->ext_wait_first) {
        e->ext_wait_first = 0;
    } else {
        e->ext_tick++;
    }
    if (e->pos_ticks < (double)e->ext_tick)
        e->pos_ticks = (double)e->ext_tick;
}

static void handle_event(rx_engine* e, const rx_event* ev)
{
    const uint8_t st = ev->data[0];
    const int ch = st & 0x0F;
    int target;

    /* --- realtime / transport */
    if (st >= 0xF0) {
        const int ext = e->midi.sync_ext && ev->src == RX_SRC_MIDI;
        const int ui  = ev->src == RX_SRC_UI;
        switch (st) {
        case 0xF8:
            if (ext)
                handle_clock(e);
            break;
        case 0xFA:
            if (ext) {
                transport_start(e, 0, 0);
                e->ext_tick = 0;
                e->ext_wait_first = 1;
                e->pos_ticks = 0.0;
            } else if (ui && !e->midi.sync_ext) {
                transport_start(e, 0, 1);
            }
            break;
        case 0xFB:
            if (ext) {
                e->playing = 1;
                e->ext_wait_first = 1;
            }
            break;
        case 0xFC:
            if (ext || (ui && !e->midi.sync_ext))
                transport_stop(e, 1);
            break;
        case 0xF2:
            if (ext) {
                const int spp = (ev->data[1] & 0x7F) | ((ev->data[2] & 0x7F) << 7);
                seek_steps(e, spp);
                e->ext_tick = spp * 6;
                e->ext_wait_first = 1;
            }
            break;
        case 0xFF: /* panic (UI only) */
            if (ui) {
                int t;
                transport_stop(e, 1);
                for (t = 0; t < RX_ACID_TRACKS; ++t)
                    rx_acid_all_notes_off(&e->acid[t]);
            }
            break;
        default:
            break;
        }
        return;
    }

    target = (ev->src == RX_SRC_UI && ev->port != RX_TGT_CHANNEL) ? ev->port : channel_target(e, ch);
    if (target < 0)
        return;

    switch (st & 0xF0) {
    case 0x90:
    case 0x80:
        if ((st & 0xF0) == 0x90 && ev->data[2] > 0) {
            route_note(e, target, 1, ev->data[1], ev->data[2], ev->src);
            if (ev->src == RX_SRC_MIDI) {
                rx_event n = *ev;
                n.port = (uint8_t)target;
                rx_ring_push(&e->ui_out, &n);
                e->midi_activity++;
            }
        } else {
            route_note(e, target, 0, ev->data[1], 0, ev->src); /* note-off / vel 0 */
        }
        break;
    case 0xB0:
        if (target == RX_TGT_ACID1 || target == RX_TGT_ACID2)
            acid_cc(e, target - RX_TGT_ACID1, ev->data[1], ev->data[2]);
        break;
    case 0xC0:
        if (target == RX_TGT_ACID1 || target == RX_TGT_ACID2)
            e->prj->sel_acid[target - RX_TGT_ACID1] = (uint8_t)(ev->data[1] % RX_PATTERNS);
        else if (target == RX_TGT_DRUMS)
            e->prj->sel_drum = (uint8_t)(ev->data[1] % RX_PATTERNS);
        break;
    case 0xE0:
        if (target == RX_TGT_ACID1 || target == RX_TGT_ACID2)
            rx_acid_pitch_bend(&e->acid[target - RX_TGT_ACID1], ev->data[1] | (ev->data[2] << 7));
        break;
    default:
        break;
    }
}

/* ================================================================ UI cmds */
static void ui_push(rx_engine* e, uint8_t port, uint8_t b0, uint8_t b1, uint8_t b2, int len)
{
    rx_event ev;
    ev.len = (uint8_t)len;
    ev.src = RX_SRC_UI;
    ev.port = port;
    ev.data[0] = b0;
    ev.data[1] = b1;
    ev.data[2] = b2;
    ev.reserved[0] = ev.reserved[1] = 0;
    rx_ring_push(&e->ui_in, &ev);
}

void rx_engine_cmd_play(rx_engine* e)  { ui_push(e, 0, 0xFA, 0, 0, 1); }
void rx_engine_cmd_stop(rx_engine* e)  { ui_push(e, 0, 0xFC, 0, 0, 1); }
void rx_engine_cmd_panic(rx_engine* e) { ui_push(e, 0, 0xFF, 0, 0, 1); }

void rx_engine_audition_acid(rx_engine* e, int track, int note, int on, int accent)
{
    ui_push(e, (uint8_t)(RX_TGT_ACID1 + (track ? 1 : 0)), on ? 0x90 : 0x80,
            (uint8_t)rx_clampi(note, 0, 127), on ? (accent ? 110 : 80) : 0, 3);
}

void rx_engine_audition_drum(rx_engine* e, int voice, int accent)
{
    ui_push(e, RX_TGT_DRUMS, 0x90, (uint8_t)rx_drums_voice_to_note(voice), accent ? 120 : 90, 3);
}

/* ================================================================ render */
static void process_transport_sample(rx_engine* e)
{
    int t;

    if (!e->playing)
        return;

    if (e->midi.sync_ext) {
        /* interpolate between clocks, never run ahead of the next one */
        const double limit = (double)e->ext_tick + 0.999;
        if (!e->ext_wait_first) {
            e->pos_ticks += 1.0 / e->ext_tick_samples;
            if (e->pos_ticks > limit)
                e->pos_ticks = limit;
        }
    }

    /* gate-offs */
    for (t = 0; t < RX_ACID_TRACKS; ++t) {
        if (e->acid_gate_off[t] >= 0.0 && e->pos_ticks >= e->acid_gate_off[t])
            acid_seq_release(e, t);
    }

    /* clock out + drum note-offs */
    if (!e->midi.sync_ext) {
        while (e->pos_ticks >= e->next_clock) {
            if (e->midi.clock_out)
                out_msg(e, 0xF8, 0, 0, 1);
            if (e->drum_out_off) {
                int v;
                for (v = 0; v < RX_DRUM_VOICES; ++v)
                    if (e->drum_out_off & (1u << v))
                        out_msg(e, (uint8_t)(0x80 | e->midi.ch_drum),
                                (uint8_t)rx_drums_voice_to_note(v), 0, 3);
                e->drum_out_off = 0;
            }
            e->next_clock += 1.0;
        }
    }

    /* steps */
    while (e->playing && !(e->midi.sync_ext && e->ext_wait_first) && e->pos_ticks >= e->next_step_tick) {
        e->last_step_tick = e->next_step_tick;
        do_step(e);
        e->step_count++;
        e->next_step_tick = step_tick(e, e->step_count);
    }

    if (!e->midi.sync_ext && e->playing && !e->ext_wait_first)
        e->pos_ticks += e->tick_inc;
}

void rx_engine_render(rx_engine* e, float* out, int frames)
{
    rx_project* p = e->prj;
    rx_event ev;
    float tpk[RX_NUM_TRACKS];
    float target_mute[RX_NUM_TRACKS];
    float dly_target, fb, dly_level, master, pk_l = 0.0f, pk_r = 0.0f;
    const float mute_c = 0.004f;
    int i, t;

    /* 1. events */
    e->cur_frame = 0;
    while (rx_ring_pop(&e->ui_in, &ev))
        handle_event(e, &ev);
    while (rx_ring_pop(&e->midi_in, &ev))
        handle_event(e, &ev);

    /* 2. parameters */
    apply_params(e, 0);
    update_tempo(e);

    for (t = 0; t < RX_NUM_TRACKS; ++t) {
        tpk[t] = 0.0f;
        target_mute[t] = p->mute[t] ? 0.0f : 1.0f;
    }

    dly_target = rx_engine_delay_seconds(p) * e->sr;
    if (dly_target > (float)(e->dly_len - 4))
        dly_target = (float)(e->dly_len - 4);
    fb = rx_p01(p->delay_fb) * 0.92f;
    dly_level = rx_p01(p->delay_level);
    master = rx_p01(p->master_vol);
    master = master * master * 1.25f;

    /* 3. samples */
    for (i = 0; i < frames; ++i) {
        float l = 0.0f, r = 0.0f, send = 0.0f, s;

        e->cur_frame = i;
        process_transport_sample(e);

        /* pending flam hits */
        for (t = 0; t < RX_MAX_PENDING; ++t) {
            if (e->pending[t].samples > 0 && --e->pending[t].samples == 0)
                drum_hit(e, e->pending[t].voice, e->pending[t].vel, e->pending[t].acc, 0);
        }

        /* acid */
        for (t = 0; t < RX_ACID_TRACKS; ++t) {
            const int tr = RX_TRACK_ACID1 + t;
            e->mute_gain[tr] += (target_mute[tr] - e->mute_gain[tr]) * mute_c;
            s = rx_acid_tick(&e->acid[t]) * e->acid_level[t] * e->mute_gain[tr];
            if (fabsf(s) > tpk[tr]) tpk[tr] = fabsf(s);
            l += s * e->pan_l[tr];
            r += s * e->pan_r[tr];
            send += s * e->send[tr];
        }

        /* drums */
        for (t = 0; t < RX_DRUM_VOICES; ++t) {
            const int tr = RX_TRACK_BD + t;
            e->mute_gain[tr] += (target_mute[tr] - e->mute_gain[tr]) * mute_c;
            if (!e->kit.v[t].active)
                continue;
            s = rx_drum_voice_tick(&e->kit.v[t]) * 0.72f * e->mute_gain[tr];
            if (fabsf(s) > tpk[tr]) tpk[tr] = fabsf(s);
            l += s * e->pan_l[tr];
            r += s * e->pan_r[tr];
            send += s * e->send[tr];
        }

        /* ping-pong delay with damped feedback */
        if (e->dly_buf && e->dly_len > 8) {
            float rp, frac, dl, dr;
            int i0, i1;
            e->dly_time += (dly_target - e->dly_time) * 0.0005f;
            rp = (float)e->dly_pos - e->dly_time;
            while (rp < 0.0f) rp += (float)e->dly_len;
            i0 = (int)rp;
            frac = rp - (float)i0;
            i1 = i0 + 1;
            if (i1 >= e->dly_len) i1 -= e->dly_len;
            dl = e->dly_buf[i0 * 2]     + frac * (e->dly_buf[i1 * 2]     - e->dly_buf[i0 * 2]);
            dr = e->dly_buf[i0 * 2 + 1] + frac * (e->dly_buf[i1 * 2 + 1] - e->dly_buf[i0 * 2 + 1]);
            e->dly_lp_l += (dr - e->dly_lp_l) * 0.45f;
            e->dly_lp_r += (dl - e->dly_lp_r) * 0.45f;
            e->dly_buf[e->dly_pos * 2]     = send + e->dly_lp_l * fb;
            e->dly_buf[e->dly_pos * 2 + 1] = e->dly_lp_r * fb;
            if (++e->dly_pos >= e->dly_len) e->dly_pos = 0;
            l += dl * dly_level;
            r += dr * dly_level;
        }

        /* master + limiter */
        l *= master;
        r *= master;
        {
            const float pk = rx_maxf(fabsf(l), fabsf(r));
            const float want = pk > 0.95f ? 0.95f / pk : 1.0f;
            if (want < e->lim_gain)
                e->lim_gain = want;                         /* instant attack */
            else
                e->lim_gain += (want - e->lim_gain) * 0.0002f; /* slow release */
        }
        l = rx_sat(l * e->lim_gain);
        r = rx_sat(r * e->lim_gain);

        if (fabsf(l) > pk_l) pk_l = fabsf(l);
        if (fabsf(r) > pk_r) pk_r = fabsf(r);

        out[i * 2]     = l;
        out[i * 2 + 1] = r;
        e->sample_clock++;
    }

    for (t = 0; t < RX_NUM_TRACKS; ++t)
        if (tpk[t] > e->track_peak[t])
            e->track_peak[t] = tpk[t];
    if (pk_l > e->out_peak_l) e->out_peak_l = pk_l;
    if (pk_r > e->out_peak_r) e->out_peak_r = pk_r;
}
