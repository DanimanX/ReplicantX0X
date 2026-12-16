/*
 * ReplicantX0X - core self tests (run in CI and before every release)
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "../core/rx_engine.h"
#include "../core/rx_midi.h"
#include "../core/rx_gen.h"
#include "../io/rx_io.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); failures++; } else { printf("ok   %s\n", msg); } } while (0)

#define SR 48000
#define DLY (SR * 2 + 16)

static rx_project prj;
static rx_engine  eng;
static float      dly[DLY * 2];
static float      buf[1024 * 2];

static double render_seconds(double secs, float* peak, int* bad)
{
    int blocks = (int)(secs * SR / 256), b, i;
    *peak = 0.0f;
    *bad = 0;
    for (b = 0; b < blocks; ++b) {
        rx_engine_render(&eng, buf, 256);
        for (i = 0; i < 512; ++i) {
            if (!isfinite(buf[i])) (*bad)++;
            if (fabsf(buf[i]) > *peak) *peak = fabsf(buf[i]);
        }
    }
    return secs;
}

static void test_parser(void)
{
    rx_midi_parser p;
    uint8_t out[3];
    const uint8_t stream[] = { 0x90, 60, 100, 62, 101, 0xF8, 64, 0, 0xF0, 1, 2, 3, 0xF7, 0xB0, 74, 10 };
    int i, n, notes = 0, clocks = 0, ccs = 0;
    rx_midi_parser_init(&p);
    for (i = 0; i < (int)sizeof(stream); ++i) {
        n = rx_midi_parse(&p, stream[i], out);
        if (n == 3 && (out[0] & 0xF0) == 0x90) notes++;
        if (n == 1 && out[0] == 0xF8) clocks++;
        if (n == 3 && (out[0] & 0xF0) == 0xB0) ccs++;
    }
    CHECK(notes == 3, "MIDI parser: running status + realtime interleave");
    CHECK(clocks == 1, "MIDI parser: realtime byte");
    CHECK(ccs == 1, "MIDI parser: sysex skipped, CC parsed");
}

static void test_demo_render(void)
{
    float peak;
    int bad;
    clock_t c0, c1;
    double secs = 8.0, cpu;

    rx_project_load_demo(&prj);
    rx_engine_init(&eng, SR, &prj, dly, DLY);
    rx_engine_cmd_play(&eng);

    c0 = clock();
    render_seconds(secs, &peak, &bad);
    c1 = clock();
    cpu = (double)(c1 - c0) / CLOCKS_PER_SEC;

    CHECK(bad == 0, "demo render: no NaN/Inf");
    CHECK(peak > 0.1f, "demo render: audible");
    CHECK(peak <= 1.0f, "demo render: limiter keeps output <= 0 dBFS");
    CHECK(eng.step_count > 60, "sequencer advanced");
    printf("     realtime factor on this host: %.1fx (%.3f s CPU for %.0f s audio)\n",
           secs / (cpu > 0 ? cpu : 1e-9), cpu, secs);
}

static void test_stop_silence(void)
{
    float peak;
    int bad;
    rx_engine_cmd_stop(&eng);
    render_seconds(4.0, &peak, &bad);   /* let tails and delay die out */
    render_seconds(0.5, &peak, &bad);
    CHECK(peak < 0.01f, "stop: voices and delay decay to silence");
}

static void test_all_voices(void)
{
    int v;
    for (v = 0; v < RX_DRUM_VOICES; ++v) {
        float peak;
        int bad;
        rx_engine_audition_drum(&eng, v, 1);
        render_seconds(0.25, &peak, &bad);
        if (peak < 0.02f || bad)
            printf("     voice %s peak %.4f bad %d\n", rx_drum_short_names[v], peak, bad);
        CHECK(peak >= 0.02f && !bad, rx_drum_short_names[v]);
    }
}

static void test_acid_live(void)
{
    float peak;
    int bad;
    eng.ui_track = 0;
    rx_engine_audition_acid(&eng, 0, 36, 1, 1);
    render_seconds(0.2, &peak, &bad);
    CHECK(peak > 0.05f && !bad, "acid voice: live note sounds");
    rx_engine_audition_acid(&eng, 0, 36, 0, 0);
    render_seconds(1.0, &peak, &bad);
    render_seconds(0.2, &peak, &bad);
    CHECK(peak < 0.02f, "acid voice: note off releases");
}

static void test_ext_clock(void)
{
    rx_event ev;
    int i, k;
    memset(&ev, 0, sizeof(ev));
    rx_project_load_demo(&prj);
    prj.play_mode = RX_PLAY_PATTERN;
    rx_engine_init(&eng, SR, &prj, dly, DLY);
    eng.midi.sync_ext = 1;

    ev.len = 1; ev.src = RX_SRC_MIDI; ev.data[0] = 0xFA;
    rx_ring_push(&eng.midi_in, &ev);
    /* 120 BPM -> 1000 samples per tick at 48 kHz; send 96 clocks = 1 bar */
    for (k = 0; k < 96; ++k) {
        ev.data[0] = 0xF8;
        rx_ring_push(&eng.midi_in, &ev);
        for (i = 0; i < 4; ++i)
            rx_engine_render(&eng, buf, 250);
    }
    CHECK(eng.step_count == 16, "external MIDI clock: 96 clocks = 16 steps");
    CHECK(eng.ext_bpm > 119.0f && eng.ext_bpm < 121.0f, "external MIDI clock: tempo detection");
}

static void test_clock_out(void)
{
    rx_event ev;
    int clocks = 0, starts = 0, b;
    rx_project_load_demo(&prj);
    rx_project_set_bpm(&prj, 120.0f);
    rx_engine_init(&eng, SR, &prj, dly, DLY);
    eng.midi.clock_out = 1;
    rx_engine_cmd_play(&eng);
    for (b = 0; b < SR / 256; ++b) {   /* ~1 second */
        rx_engine_render(&eng, buf, 256);
        while (rx_ring_pop(&eng.midi_out, &ev)) {
            if (ev.data[0] == 0xF8) clocks++;
            if (ev.data[0] == 0xFA) starts++;
        }
    }
    CHECK(starts == 1, "MIDI out: start sent");
    CHECK(clocks >= 47 && clocks <= 49, "MIDI out: 48 clocks per second at 120 BPM");
}

static void test_record(void)
{
    rx_event ev;
    int b;
    rx_project_init(&prj);
    rx_engine_init(&eng, SR, &prj, dly, DLY);
    eng.ui_track = 0;
    eng.rec_armed = 1;
    rx_engine_cmd_play(&eng);
    rx_engine_render(&eng, buf, 64);
    memset(&ev, 0, sizeof(ev));
    ev.len = 3; ev.src = RX_SRC_MIDI; ev.data[0] = 0x90; ev.data[1] = 41; ev.data[2] = 120;
    rx_ring_push(&eng.midi_in, &ev);
    for (b = 0; b < 4; ++b)
        rx_engine_render(&eng, buf, 64);
    CHECK((prj.acid_pat[0][0].step[0].flags & RX_STEP_GATE) && prj.acid_pat[0][0].step[0].note == 41,
          "live record: note written to step 1");
    CHECK(prj.acid_pat[0][0].step[0].flags & RX_STEP_ACCENT, "live record: velocity >= 100 -> accent");
}

static void test_kits(void)
{
    int k, v;
    for (k = 0; k < RX_KIT_COUNT; ++k) {
        rx_project_load_demo(&prj);
        prj.drum_kit = (uint8_t)k;
        rx_engine_init(&eng, SR, &prj, dly, DLY);
        CHECK(eng.kit.kit == k, "kit selected at init");
        for (v = 0; v < RX_DRUM_VOICES; ++v) {
            float peak;
            int bad;
            rx_engine_audition_drum(&eng, v, 1);
            render_seconds(0.25, &peak, &bad);
            if (peak < 0.02f || bad)
                printf("     kit %s voice %s peak %.4f bad %d\n",
                       rx_drums_kit_name(k), rx_drum_short_names[v], peak, bad);
            CHECK(peak >= 0.02f && !bad, "kit voice audible");
        }
        /* full demo song renders cleanly on this kit */
        rx_project_load_demo(&prj);
        prj.drum_kit = (uint8_t)k;
        rx_engine_init(&eng, SR, &prj, dly, DLY);
        rx_engine_cmd_play(&eng);
        {
            float peak;
            int bad;
            render_seconds(4.0, &peak, &bad);
            CHECK(bad == 0 && peak > 0.05f && peak <= 1.0f, "kit demo render clean");
        }
    }
}

static void test_kit_switch_live(void)
{
    float peak;
    int bad;
    rx_project_load_demo(&prj);
    prj.drum_kit = RX_KIT_909;
    rx_engine_init(&eng, SR, &prj, dly, DLY);
    rx_engine_cmd_stop(&eng);
    render_seconds(0.05, &peak, &bad);
    prj.drum_kit = RX_KIT_707;
    rx_engine_render(&eng, buf, 64);
    CHECK(eng.kit.kit == RX_KIT_707, "kit switch picked up without reinit");
    prj.drum_kit = RX_KIT_808;
    rx_engine_render(&eng, buf, 64);
    CHECK(eng.kit.kit == RX_KIT_808, "kit switch 808 picked up");

    /* the three kits sound different for the same voice */
    {
        float p909, p707, p808;
        rx_project_init(&prj);
        prj.drum_kit = RX_KIT_909;
        rx_engine_init(&eng, SR, &prj, dly, DLY);
        rx_engine_audition_drum(&eng, RX_BD, 0);
        render_seconds(0.2, &p909, &bad);
        prj.drum_kit = RX_KIT_707;
        rx_engine_init(&eng, SR, &prj, dly, DLY);
        rx_engine_audition_drum(&eng, RX_BD, 0);
        render_seconds(0.2, &p707, &bad);
        prj.drum_kit = RX_KIT_808;
        rx_engine_init(&eng, SR, &prj, dly, DLY);
        rx_engine_audition_drum(&eng, RX_BD, 0);
        render_seconds(0.2, &p808, &bad);
        CHECK(fabsf(p909 - p707) > 0.001f && fabsf(p909 - p808) > 0.001f && fabsf(p707 - p808) > 0.001f,
              "kits produce distinct sounds");
    }
}

static void test_kit_io(void)
{
    static rx_project a, b;
    rx_project_init(&a);
    CHECK(a.drum_kit == RX_KIT_909, "default kit is 909");
    a.drum_kit = RX_KIT_808;
    CHECK(rx_io_save_project(&a, "rx_test_kit.rx0x"), "kit project save");
    CHECK(rx_io_load_project(&b, "rx_test_kit.rx0x"), "kit project load");
    CHECK(b.drum_kit == RX_KIT_808, "kit survives save/load");
    a.drum_kit = 255;
    CHECK(rx_project_sanitise(&a) && a.drum_kit == RX_KIT_COUNT - 1, "kit clamped by sanitiser");
    remove("rx_test_kit.rx0x");
}

static void test_io(void)
{
    static rx_project a, b;
    rx_project_load_demo(&a);
    CHECK(rx_io_save_project(&a, "rx_test_project.rx0x"), "project save");
    CHECK(rx_io_load_project(&b, "rx_test_project.rx0x"), "project load");
    CHECK(memcmp(&a, &b, sizeof(a)) == 0, "project roundtrip identical");
    CHECK(rx_io_export_midi(&a, "rx_test_song.mid"), "SMF export");
    remove("rx_test_project.rx0x");
    remove("rx_test_song.mid");
    printf("     project size: %u bytes, engine state: %u bytes\n",
           (unsigned)sizeof(rx_project), (unsigned)sizeof(rx_engine));
}

static void test_generators(void)
{
    static rx_project a;
    uint32_t seed = 1234;
    int i, s, v, bad = 0, gates = 0, slides_ok = 1, root_first = 1, hits = 0, sparse = 0, busy = 0;
    rx_acid_gen g;

    for (i = 0; i < rx_gen_acid_preset_count(); ++i) {
        rx_acid_pattern pat;
        rx_gen_acid_preset(&pat, i, 11);
        for (s = 0; s < RX_STEPS; ++s)
            if (pat.step[s].note < RX_ACID_NOTE_MIN || pat.step[s].note > RX_ACID_NOTE_MAX) bad++;
        if (!rx_gen_acid_preset_name(i)[0]) bad++;
    }
    CHECK(bad == 0 && rx_gen_acid_preset_count() >= 16, "acid presets in range and named");

    for (i = 0; i < rx_gen_drum_preset_count(); ++i) {
        rx_drum_pattern dp;
        int n = 0;
        rx_gen_drum_preset(&dp, i);
        for (v = 0; v < RX_DRUM_VOICES; ++v)
            for (s = 0; s < RX_STEPS; ++s) n += dp.step[v][s] != 0;
        if (n == 0 || dp.length != RX_STEPS) bad++;
    }
    CHECK(bad == 0 && rx_gen_drum_preset_count() >= 24, "drum presets load and are not empty");

    for (i = 0; i < 200; ++i) {
        rx_acid_pattern pat;
        rx_acid_pattern_clear(&pat);
        rx_gen_acid_defaults(&g, i & 1);
        g.key = i % 12;
        g.scale = i % RX_SCALE_COUNT;
        rx_gen_acid_random(&pat, &g, &seed);
        if (!(pat.step[0].flags & RX_STEP_GATE) || pat.step[0].note != g.base + g.key) root_first = 0;
        for (s = 0; s < RX_STEPS; ++s) {
            if (pat.step[s].note < RX_ACID_NOTE_MIN || pat.step[s].note > RX_ACID_NOTE_MAX) bad++;
            if (pat.step[s].flags & RX_STEP_GATE) gates++;
            if ((pat.step[s].flags & RX_STEP_SLIDE) && !(pat.step[(s + 1) % RX_STEPS].flags & RX_STEP_GATE))
                slides_ok = 0;
        }
    }
    CHECK(bad == 0, "random acid notes in range");
    CHECK(root_first, "random acid line starts on the root");
    CHECK(slides_ok, "random acid slides always lead into a note");
    CHECK(gates > 200 * 8 && gates < 200 * 16, "random acid density is plausible");

    for (i = 0; i < 100; ++i) {
        rx_drum_pattern dp;
        rx_drum_pattern_clear(&dp);
        rx_gen_drum_random(&dp, i % RX_GROOVE_COUNT, 50, &seed);
        if (!dp.step[RX_BD][0]) bad++;
        for (s = 0; s < RX_STEPS; ++s) {
            if (dp.step[RX_OH][s] && dp.step[RX_CH][s]) bad++;
            for (v = 0; v < RX_DRUM_VOICES; ++v) hits += dp.step[v][s] != 0;
        }
        rx_gen_drum_random(&dp, i % RX_GROOVE_COUNT, 0, &seed);
        for (v = 0; v < RX_DRUM_VOICES; ++v) for (s = 0; s < RX_STEPS; ++s) sparse += dp.step[v][s] != 0;
        rx_gen_drum_random(&dp, i % RX_GROOVE_COUNT, 100, &seed);
        for (v = 0; v < RX_DRUM_VOICES; ++v) for (s = 0; s < RX_STEPS; ++s) busy += dp.step[v][s] != 0;
    }
    CHECK(bad == 0 && hits > 100 * 10, "random grooves: kick on 1, OH chokes CH");
    CHECK(sparse < busy, "groove density control works");

    /* demo still built from the library */
    rx_project_load_demo(&a);
    {
        rx_acid_pattern pat;
        rx_drum_pattern dp;
        rx_gen_acid_preset(&pat, 9, 0);
        rx_gen_drum_preset(&dp, 7);
        CHECK(memcmp(&pat, &a.acid_pat[1][1], sizeof(pat)) == 0 &&
              memcmp(&dp, &a.drum_pat[7], sizeof(dp)) == 0, "demo patterns come from the preset library");
    }
}

static void test_song_mode_switch(void)
{
    int i;
    rx_project_load_demo(&prj);
    prj.play_mode = RX_PLAY_PATTERN;
    prj.sel_drum = 5;
    rx_engine_init(&eng, SR, &prj, dly, DLY);
    eng.cue_row = 0;
    rx_engine_cmd_play(&eng);
    for (i = 0; i < 40; ++i) rx_engine_render(&eng, buf, 256);
    CHECK(eng.playing && eng.play_drum == 5, "pattern mode plays the selected pattern");
    /* switch to SONG while playing: next bar starts the song at the cue row */
    prj.play_mode = RX_PLAY_SONG;
    for (i = 0; i < (int)(2.2 * SR / 256); ++i) rx_engine_render(&eng, buf, 256);
    CHECK(eng.song_row == 0 && eng.play_drum == prj.song[0].drum, "live PATTERN->SONG starts the song at row 1");
    /* editing the playing song row takes effect at the next bar */
    prj.song[eng.song_row].drum = 9;
    for (i = 0; i < (int)(2.2 * SR / 256); ++i) rx_engine_render(&eng, buf, 256);
    CHECK(eng.play_drum == 9 || eng.song_row != 0, "song row edit follows on the next bar");
    rx_engine_cmd_stop(&eng);
    rx_engine_render(&eng, buf, 256);
}

int main(void)
{
    test_parser();
    test_demo_render();
    test_stop_silence();
    test_all_voices();
    test_acid_live();
    test_ext_clock();
    test_clock_out();
    test_record();
    test_kits();
    test_kit_switch_live();
    test_kit_io();
    test_io();
    test_generators();
    test_song_mode_switch();
    printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL TESTS PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
