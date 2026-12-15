/*
 * ReplicantX0X - file I/O (hosted platforms only, uses stdio + malloc)
 * rx_io.h : project save/load, WAV render, Standard MIDI File export.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_IO_H
#define RX_IO_H

#include "../core/rx_project.h"

#ifdef __cplusplus
extern "C" {
#endif

int rx_io_save_project(const rx_project* p, const char* path);
int rx_io_load_project(rx_project* p, const char* path);

/* progress: called with 0..1, return non-zero to cancel */
typedef int (*rx_progress_fn)(float progress, void* user);

/* Render the song (or 4 bars of the selected patterns in pattern mode)
 * to a 16-bit stereo WAV. */
int rx_io_render_wav(const rx_project* p, const char* path, int sample_rate,
                     rx_progress_fn progress, void* user);

/* Export the song as a type-1 SMF: tempo, ACID1 (ch1), ACID2 (ch2), DRUMS (ch10) */
int rx_io_export_midi(const rx_project* p, const char* path);

/* Project bars that will be rendered/exported */
int rx_io_export_bars(const rx_project* p);

#ifdef __cplusplus
}
#endif

#endif /* RX_IO_H */
