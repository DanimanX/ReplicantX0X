/*
 * ReplicantX0X - portable DSP core
 * rx_midi.h : byte-stream MIDI parser (running status, realtime bytes
 * interleaved anywhere, SysEx skipped). One parser per input port.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_MIDI_H
#define RX_MIDI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t status;     /* running status */
    uint8_t data[2];
    uint8_t count;      /* data bytes received */
    uint8_t needed;     /* data bytes needed for status */
    uint8_t in_sysex;
} rx_midi_parser;

void rx_midi_parser_init(rx_midi_parser* p);

/* Feed one byte. Returns the message length (1..3) when a complete
 * message is available in out[], otherwise 0. */
int rx_midi_parse(rx_midi_parser* p, uint8_t byte, uint8_t out[3]);

#ifdef __cplusplus
}
#endif

#endif /* RX_MIDI_H */
