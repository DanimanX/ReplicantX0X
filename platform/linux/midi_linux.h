/*
 * ReplicantX0X - Linux/SDL2 front-end
 * midi_linux.h : USB MIDI through ALSA raw MIDI device nodes
 * (/dev/snd/midiC*D*). No libasound needed.
 *
 *  - USB host mode : any class-compliant USB MIDI keyboard / pad /
 *                    interface plugged in the USB-C port (OTG adapter or
 *                    powered hub) shows up as /dev/snd/midiCxDy.
 *  - USB device mode: when the console is configured as a USB MIDI gadget
 *                    (scripts/usb_midi_gadget.sh, f_midi) the gadget side
 *                    is also a raw MIDI node, so a PC/DAW sees the console
 *                    as "ReplicantX0X" and can clock / play it.
 *
 * Hot-plug is handled by rescanning once per second.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_MIDI_LINUX_H
#define RX_MIDI_LINUX_H

#include "../../core/rx_engine.h"

#define RX_MIDI_MAX_PORTS 8

typedef struct {
    char name[48];
    char path[32];
    int  in_ok, out_ok;
} rx_midi_port_info;

int  midi_linux_start(rx_engine* e);
void midi_linux_stop(void);

/* Snapshot of connected ports for the UI. Returns count. */
int  midi_linux_ports(rx_midi_port_info* out, int max);

/* Called by the audio callback at the start of every block (timestamping
 * of MIDI out, so clock jitter is not tied to the audio buffer size). */
void midi_linux_block_start(double time_sec, double sample_rate);

#endif
