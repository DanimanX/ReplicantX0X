/*
 * ReplicantX0X - portable DSP core
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "rx_midi.h"

void rx_midi_parser_init(rx_midi_parser* p)
{
    p->status = 0;
    p->data[0] = p->data[1] = 0;
    p->count = 0;
    p->needed = 0;
    p->in_sysex = 0;
}

static uint8_t data_len(uint8_t status)
{
    switch (status & 0xF0) {
    case 0x80: case 0x90: case 0xA0: case 0xB0: case 0xE0:
        return 2;
    case 0xC0: case 0xD0:
        return 1;
    default:
        break;
    }
    switch (status) {
    case 0xF1: case 0xF3: return 1;
    case 0xF2: return 2;
    default: return 0;
    }
}

int rx_midi_parse(rx_midi_parser* p, uint8_t b, uint8_t out[3])
{
    if (b >= 0xF8) {               /* realtime: passes through anything */
        out[0] = b;
        return 1;
    }

    if (b & 0x80) {                /* status byte */
        if (b == 0xF0) {
            p->in_sysex = 1;
            p->status = 0;
            return 0;
        }
        if (b == 0xF7) {
            p->in_sysex = 0;
            p->status = 0;
            return 0;
        }
        p->in_sysex = 0;
        p->status = b;
        p->count = 0;
        p->needed = data_len(b);
        if (p->needed == 0) {      /* tune request etc. */
            out[0] = b;
            if (b >= 0xF0)
                p->status = 0;
            return 1;
        }
        return 0;
    }

    /* data byte */
    if (p->in_sysex || p->status == 0)
        return 0;

    p->data[p->count++] = b;
    if (p->count < p->needed)
        return 0;

    out[0] = p->status;
    out[1] = p->data[0];
    out[2] = p->needed > 1 ? p->data[1] : 0;
    p->count = 0;
    if (p->status >= 0xF0)          /* system common: no running status */
        p->status = 0;
    return 1 + p->needed;
}
