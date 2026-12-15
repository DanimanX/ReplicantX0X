/*
 * ReplicantX0X - file I/O
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "rx_io.h"
#include "../core/rx_engine.h"
#include "../core/rx_drums.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ================================================================ project */
int rx_io_save_project(const rx_project* p, const char* path)
{
    char tmp[1024];
    FILE* f;
    size_t n;

    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f)
        return 0;
    n = fwrite(p, 1, sizeof(*p), f);
    if (fflush(f) != 0)
        n = 0;
    fclose(f);
    if (n != sizeof(*p)) {
        remove(tmp);
        return 0;
    }
    /* atomic replace so a power loss never corrupts the previous save */
    if (rename(tmp, path) != 0) {
        remove(tmp);
        return 0;
    }
    return 1;
}

int rx_io_load_project(rx_project* p, const char* path)
{
    rx_project tmp;
    FILE* f = fopen(path, "rb");
    size_t n;
    if (!f)
        return 0;
    memset(&tmp, 0, sizeof(tmp));
    n = fread(&tmp, 1, sizeof(tmp), f);
    fclose(f);
    if (n < 64)
        return 0;
    if (!rx_project_sanitise(&tmp))
        return 0;
    *p = tmp;
    return 1;
}

/* ================================================================ helpers */
static void put_le16(uint8_t* b, unsigned v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static void put_le32(uint8_t* b, unsigned long v)
{
    b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24);
}

/* Build an export copy: song mode without loop. Pattern mode -> 4 bars. */
static void export_copy(const rx_project* src, rx_project* dst)
{
    *dst = *src;
    if (dst->play_mode == RX_PLAY_PATTERN) {
        dst->song[0].acid[0] = src->sel_acid[0];
        dst->song[0].acid[1] = src->sel_acid[1];
        dst->song[0].drum = src->sel_drum;
        dst->song[0].repeat = 4;
        dst->song_len = 1;
        dst->play_mode = RX_PLAY_SONG;
    }
    dst->song_loop = 0;
}

int rx_io_export_bars(const rx_project* p)
{
    rx_project tmp;
    export_copy(p, &tmp);
    return rx_engine_song_steps(&tmp) / RX_STEPS;
}

/* ================================================================ WAV */
int rx_io_render_wav(const rx_project* src, const char* path, int sr,
                     rx_progress_fn progress, void* user)
{
    enum { BLOCK = 512 };
    rx_project* prj = NULL;
    rx_engine* eng = NULL;
    float* dly = NULL;
    float buf[BLOCK * 2];
    int16_t pcm[BLOCK * 2];
    uint8_t hdr[44];
    FILE* f = NULL;
    unsigned long frames_total, frames_done = 0, data_bytes = 0, tail = 0;
    const int dly_frames = sr * 2 + 16;
    int ok = 0, i;

    prj = (rx_project*)malloc(sizeof(*prj));
    eng = (rx_engine*)malloc(sizeof(*eng));
    dly = (float*)malloc(sizeof(float) * 2 * (size_t)dly_frames);
    if (!prj || !eng || !dly)
        goto done;

    export_copy(src, prj);
    rx_engine_init(eng, (float)sr, prj, dly, dly_frames);
    eng->midi.clock_out = 0;
    eng->midi.notes_out = 0;
    eng->cue_row = 0;

    frames_total = (unsigned long)((double)rx_engine_song_steps(prj) * 15.0 / rx_project_bpm(prj) * sr)
                 + (unsigned long)sr * 3UL;

    f = fopen(path, "wb");
    if (!f)
        goto done;
    memset(hdr, 0, sizeof(hdr));
    fwrite(hdr, 1, sizeof(hdr), f);

    rx_engine_cmd_play(eng);

    for (;;) {
        rx_engine_render(eng, buf, BLOCK);
        for (i = 0; i < BLOCK * 2; ++i) {
            float s = buf[i] * 32767.0f;
            if (s > 32767.0f) s = 32767.0f;
            if (s < -32768.0f) s = -32768.0f;
            pcm[i] = (int16_t)s;
        }
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
        for (i = 0; i < BLOCK * 2; ++i)
            pcm[i] = (int16_t)(((uint16_t)pcm[i] >> 8) | ((uint16_t)pcm[i] << 8));
#endif
        if (fwrite(pcm, sizeof(int16_t), BLOCK * 2, f) != BLOCK * 2)
            goto done;
        data_bytes += BLOCK * 4;
        frames_done += BLOCK;

        if (!eng->playing) {
            tail += BLOCK;
            if (tail >= (unsigned long)sr * 2UL)
                break;
        }
        if (frames_done > frames_total + (unsigned long)sr * 10UL)
            break; /* safety */
        if (progress && (frames_done % (BLOCK * 32)) == 0) {
            float pr = (float)frames_done / (float)frames_total;
            if (pr > 1.0f) pr = 1.0f;
            if (progress(pr, user))
                goto done;
        }
    }

    /* header */
    memcpy(hdr, "RIFF", 4);
    put_le32(hdr + 4, 36 + data_bytes);
    memcpy(hdr + 8, "WAVEfmt ", 8);
    put_le32(hdr + 16, 16);
    put_le16(hdr + 20, 1);
    put_le16(hdr + 22, 2);
    put_le32(hdr + 24, (unsigned long)sr);
    put_le32(hdr + 28, (unsigned long)sr * 4UL);
    put_le16(hdr + 32, 4);
    put_le16(hdr + 34, 16);
    memcpy(hdr + 36, "data", 4);
    put_le32(hdr + 40, data_bytes);
    fseek(f, 0, SEEK_SET);
    fwrite(hdr, 1, sizeof(hdr), f);
    ok = 1;
    if (progress)
        progress(1.0f, user);

done:
    if (f)
        fclose(f);
    if (!ok && f)
        remove(path);
    free(prj);
    free(eng);
    free(dly);
    return ok;
}

/* ================================================================ SMF */
typedef struct {
    uint32_t tick;
    uint32_t seq;
    uint8_t  order;   /* 0 = note-off first, 1 = note-on, 2 = late off (slide overlap) */
    uint8_t  b[3];
} smf_ev;

typedef struct {
    smf_ev* ev;
    int     n, cap;
} smf_list;

static int list_add(smf_list* l, uint32_t tick, uint8_t order, uint8_t b0, uint8_t b1, uint8_t b2)
{
    if (l->n == l->cap) {
        int nc = l->cap ? l->cap * 2 : 1024;
        smf_ev* ne = (smf_ev*)realloc(l->ev, sizeof(smf_ev) * (size_t)nc);
        if (!ne)
            return 0;
        l->ev = ne;
        l->cap = nc;
    }
    l->ev[l->n].tick = tick;
    l->ev[l->n].seq = (uint32_t)l->n;
    l->ev[l->n].order = order;
    l->ev[l->n].b[0] = b0;
    l->ev[l->n].b[1] = b1;
    l->ev[l->n].b[2] = b2;
    l->n++;
    return 1;
}

static int ev_cmp(const void* a, const void* b)
{
    const smf_ev* x = (const smf_ev*)a;
    const smf_ev* y = (const smf_ev*)b;
    if (x->tick != y->tick) return x->tick < y->tick ? -1 : 1;
    if (x->order != y->order) return x->order < y->order ? -1 : 1;
    return x->seq < y->seq ? -1 : (x->seq > y->seq ? 1 : 0);
}

static void write_vlq(FILE* f, uint32_t v)
{
    uint8_t buf[5];
    int n = 0;
    buf[n++] = (uint8_t)(v & 0x7F);
    while ((v >>= 7) != 0)
        buf[n++] = (uint8_t)(0x80 | (v & 0x7F));
    while (n--)
        fputc(buf[n], f);
}

static void write_be32(FILE* f, uint32_t v)
{
    fputc((int)(v >> 24) & 0xFF, f); fputc((int)(v >> 16) & 0xFF, f);
    fputc((int)(v >> 8) & 0xFF, f);  fputc((int)v & 0xFF, f);
}

static void write_track(FILE* f, smf_list* l, const char* name, const uint8_t* extra_meta, int extra_len)
{
    long len_pos, end_pos;
    uint32_t last = 0;
    int i, nlen = (int)strlen(name);

    fwrite("MTrk", 1, 4, f);
    len_pos = ftell(f);
    write_be32(f, 0);

    /* track name */
    write_vlq(f, 0);
    fputc(0xFF, f); fputc(0x03, f); write_vlq(f, (uint32_t)nlen);
    fwrite(name, 1, (size_t)nlen, f);
    if (extra_meta && extra_len > 0)
        fwrite(extra_meta, 1, (size_t)extra_len, f);

    if (l && l->n > 0) {
        qsort(l->ev, (size_t)l->n, sizeof(smf_ev), ev_cmp);
        for (i = 0; i < l->n; ++i) {
            write_vlq(f, l->ev[i].tick - last);
            last = l->ev[i].tick;
            fwrite(l->ev[i].b, 1, 3, f);
        }
    }
    write_vlq(f, 0);
    fputc(0xFF, f); fputc(0x2F, f); fputc(0x00, f);

    end_pos = ftell(f);
    fseek(f, len_pos, SEEK_SET);
    write_be32(f, (uint32_t)(end_pos - len_pos - 4));
    fseek(f, end_pos, SEEK_SET);
}

int rx_io_export_midi(const rx_project* src, const char* path)
{
    enum { PPQ = 96, STEP = PPQ / 4 };
    rx_project prj;
    smf_list acid[RX_ACID_TRACKS];
    smf_list drums;
    FILE* f;
    float sw;
    int row, rep, s, t, v, ok = 1;
    uint32_t bar_tick = 0;
    int held[RX_ACID_TRACKS], cur_note[RX_ACID_TRACKS];

    export_copy(src, &prj);
    memset(acid, 0, sizeof(acid));
    memset(&drums, 0, sizeof(drums));
    sw = (float)prj.swing / 127.0f;
    for (t = 0; t < RX_ACID_TRACKS; ++t) {
        held[t] = 0;
        cur_note[t] = -1;
    }

    for (row = 0; row < prj.song_len; ++row) {
        const rx_song_row* r = &prj.song[row];
        for (rep = 0; rep < (r->repeat ? r->repeat : 1); ++rep) {
            for (s = 0; s < RX_STEPS; ++s) {
                const uint32_t t0 = bar_tick + (uint32_t)(s / 2) * (2 * STEP)
                                  + ((s & 1) ? (uint32_t)(STEP * (1.0f + 0.5f * sw)) : 0);
                const uint32_t t1 = bar_tick + (uint32_t)((s + 1) / 2) * (2 * STEP)
                                  + (((s + 1) & 1) ? (uint32_t)(STEP * (1.0f + 0.5f * sw)) : 0);

                for (t = 0; t < RX_ACID_TRACKS; ++t) {
                    const uint8_t ch = (uint8_t)t;
                    const rx_acid_pattern* pat;
                    const rx_acid_step* st;
                    int note, vel;

                    if (r->acid[t] == RX_PATTERN_NONE) {
                        if (cur_note[t] >= 0)
                            ok &= list_add(&acid[t], t0, 0, (uint8_t)(0x80 | ch), (uint8_t)cur_note[t], 0);
                        cur_note[t] = -1;
                        held[t] = 0;
                        continue;
                    }
                    pat = &prj.acid_pat[t][r->acid[t]];
                    st = &pat->step[s % (pat->length ? pat->length : 16)];
                    if (!(st->flags & RX_STEP_GATE)) {
                        if (held[t] && cur_note[t] >= 0)
                            ok &= list_add(&acid[t], t0, 0, (uint8_t)(0x80 | ch), (uint8_t)cur_note[t], 0);
                        held[t] = 0;
                        cur_note[t] = -1;
                        continue;
                    }
                    note = rx_clampi((int)st->note + (int)pat->transpose - 24, 0, 127);
                    vel = (st->flags & RX_STEP_ACCENT) ? 110 : 80;
                    ok &= list_add(&acid[t], t0, 1, (uint8_t)(0x90 | ch), (uint8_t)note, (uint8_t)vel);
                    if (held[t] && cur_note[t] >= 0)   /* legato overlap for slide */
                        ok &= list_add(&acid[t], t0 + 2, 2, (uint8_t)(0x80 | ch), (uint8_t)cur_note[t], 0);
                    held[t] = (st->flags & RX_STEP_SLIDE) ? 1 : 0;
                    if (held[t]) {
                        cur_note[t] = note;
                    } else {
                        ok &= list_add(&acid[t], t0 + (t1 - t0) / 2, 0, (uint8_t)(0x80 | ch), (uint8_t)note, 0);
                        cur_note[t] = -1;
                    }
                }

                if (r->drum != RX_PATTERN_NONE) {
                    const rx_drum_pattern* dp = &prj.drum_pat[r->drum];
                    const int ds = s % (dp->length ? dp->length : 16);
                    for (v = 0; v < RX_DRUM_VOICES; ++v) {
                        const uint8_t st = dp->step[v][ds];
                        const uint8_t note = (uint8_t)rx_drums_voice_to_note(v);
                        if (st == RX_DRUM_OFF)
                            continue;
                        if (st == RX_DRUM_FLAM) {
                            ok &= list_add(&drums, t0, 1, 0x99, note, 70);
                            ok &= list_add(&drums, t0 + 3, 0, 0x89, note, 0);
                            ok &= list_add(&drums, t0 + 4, 1, 0x99, note, 115);
                            ok &= list_add(&drums, t0 + 10, 0, 0x89, note, 0);
                        } else {
                            ok &= list_add(&drums, t0, 1, 0x99, note, st == RX_DRUM_ACCENT ? 127 : 100);
                            ok &= list_add(&drums, t0 + 6, 0, 0x89, note, 0);
                        }
                    }
                }
            }
            bar_tick += RX_STEPS * STEP;
        }
    }
    for (t = 0; t < RX_ACID_TRACKS; ++t)
        if (cur_note[t] >= 0)
            ok &= list_add(&acid[t], bar_tick, 0, (uint8_t)(0x80 | t), (uint8_t)cur_note[t], 0);

    f = ok ? fopen(path, "wb") : NULL;
    if (f) {
        const uint32_t uspq = (uint32_t)(60000000.0f / rx_project_bpm(&prj));
        uint8_t tempo[] = { 0x00, 0xFF, 0x51, 0x03, 0, 0, 0, 0x00, 0xFF, 0x58, 0x04, 4, 2, 24, 8 };
        tempo[4] = (uint8_t)(uspq >> 16);
        tempo[5] = (uint8_t)(uspq >> 8);
        tempo[6] = (uint8_t)uspq;

        fwrite("MThd", 1, 4, f);
        write_be32(f, 6);
        fputc(0, f); fputc(1, f);      /* format 1 */
        fputc(0, f); fputc(4, f);      /* 4 tracks */
        fputc(0, f); fputc(PPQ, f);
        write_track(f, NULL, "ReplicantX0X", tempo, (int)sizeof(tempo));
        write_track(f, &acid[0], "ACID 1", NULL, 0);
        write_track(f, &acid[1], "ACID 2", NULL, 0);
        char drum_name[16];
        snprintf(drum_name, sizeof(drum_name), "DRUMS %s", rx_drums_kit_name(prj.drum_kit));
        write_track(f, &drums, drum_name, NULL, 0);
        ok = ferror(f) == 0;
        fclose(f);
    } else {
        ok = 0;
    }

    for (t = 0; t < RX_ACID_TRACKS; ++t)
        free(acid[t].ev);
    free(drums.ev);
    return ok;
}
