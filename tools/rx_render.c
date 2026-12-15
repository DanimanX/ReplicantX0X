/*
 * ReplicantX0X - headless tools
 * rx_render : render a project (or the factory demo) to WAV / MIDI.
 *
 *   rx_render [-p project.rx0x] [-o out.wav] [-m out.mid] [-r 48000]
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "../core/rx_project.h"
#include "../io/rx_io.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int progress(float p, void* user)
{
    (void)user;
    fprintf(stderr, "\rrendering %3d%%", (int)(p * 100.0f));
    return 0;
}

int main(int argc, char** argv)
{
    static rx_project prj;
    const char* in = NULL;
    const char* wav = "replicantx0x_demo.wav";
    const char* mid = NULL;
    int sr = 48000, i;

    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) in = argv[++i];
        else if (!strcmp(argv[i], "-o") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "-m") && i + 1 < argc) mid = argv[++i];
        else if (!strcmp(argv[i], "-r") && i + 1 < argc) sr = atoi(argv[++i]);
        else {
            fprintf(stderr, "usage: %s [-p project.rx0x] [-o out.wav] [-m out.mid] [-r rate]\n", argv[0]);
            return 1;
        }
    }

    if (in) {
        if (!rx_io_load_project(&prj, in)) {
            fprintf(stderr, "cannot load %s\n", in);
            return 1;
        }
    } else {
        rx_project_load_demo(&prj);
    }

    if (wav && !rx_io_render_wav(&prj, wav, sr, progress, NULL)) {
        fprintf(stderr, "\nWAV render failed\n");
        return 1;
    }
    fprintf(stderr, "\nwrote %s (%d bars)\n", wav, rx_io_export_bars(&prj));

    if (mid) {
        if (!rx_io_export_midi(&prj, mid)) {
            fprintf(stderr, "MIDI export failed\n");
            return 1;
        }
        fprintf(stderr, "wrote %s\n", mid);
    }
    return 0;
}
