# Replicant Card / FPGA port

ReplicantX0X was built so the DSP can move to the Replicant Card family and to
RK3566 handhelds without re-architecting the engine. This document records what
the hardware actually exposes and what is still missing.

## What is already portable

`core/` is C99 with no OS calls and no heap allocation:

- `rx_engine_render()` is the only audio entry point; it works on interleaved
  stereo `float` blocks and is independent of the audio backend.
- The project is a plain `uint8_t` struct (4,358 bytes) with no padding and no
  endianness dependence: it can be mapped 1:1 into a block RAM or copied with
  `memcpy`.
- The engine state is a plain struct (19,696 bytes) that can live in SDRAM.
- The four 6-bit drum ROMs are generated deterministically at boot and can be
  exported for block RAM initialisation:

  ```sh
  ./build/rx_romdump outdir      # rom_ch/rom_oh/rom_cc/rom_rc as .hex and Quartus .mif
  ```

  The ROMs are 32 kHz, 6-bit two's complement: CH 4096 words, OH 16384, CC
  32768, RC 32768.
- The only libc dependency is `<math.h>` (`sinf`, `expf`, `powf`, `fmodf`,
  `floorf`, `fabsf`, `exp2f`, `sqrtf`) plus `lroundf` for the ROM quantiser.
- Timing uses `double` only in the sequencer/clock (`pos_ticks`, `tick_inc`);
  it is a candidate for fixed-point if the gateware CPU has no FP64.

## Replicant Recompiled Card (RK3566, no FPGA on the card)

The Replicant Recompiled Card carries a Rockchip RK3566 (4x Cortex-A55,
2 GB LPDDR4X) and uses the Pocket's own Cyclone V for the bridge. The same
aarch64 binary built by `cmake/aarch64-clang.cmake` runs on its Linux image:

| Path | Card signal | Notes |
|---|---|---|
| Audio out | `I2S3_M1` (GPIO4_C3 SCLK, C4 LRCK, C5 SDO, 48 kHz 16-bit master) | ALSA `default` routed to `hw:0,0` by `/etc/asound.conf`; the app already renders at 48 kHz stereo |
| Video | `VOP_BT1120` 640x480 @ 60 Hz | The UI is 640x480; `SDL_VIDEODRIVER=kmsdrm` is set by the launcher |
| Input | Pocket buttons via `rr-launcher` -> `/dev/uinput` gamepad | SDL reads it as a normal controller; `SDL_GAMECONTROLLERCONFIG` is set by `rr-launcher` / `control.txt` |
| MIDI | 2x 3.5 mm TRS MIDI IN/OUT (MMA Type A) on `UART8_M0`, 31,250 baud | **Not wired to the app yet**: `platform/linux/midi_linux.c` only opens `/dev/snd/midiC*D*`. The kernel image has no USB MIDI and no ALSA rawmidi UART driver for `ttyS8`; a serial MIDI backend (or a `snd-serial-u16550` node) is needed before TRS MIDI works |
| USB | `usb_host1` on the Wi-Fi/USB-C path | USB MIDI host works only where the kernel exposes a raw MIDI node; the stock Buildroot image has no `snd-usb-audio`/rawmidi modules enabled |

The package layout (`ReplicantX0X.sh` at the root of `/ports` plus a
`replicantx0x/` folder) matches the RR Card `/ports` PortMaster-style launcher.
Drop the `ReplicantX0X-aarch64.zip` contents into the `RR_PORTS` partition;
`rr-launcher` lists it from `port.json`.

### What has to be added for TRS MIDI

1. A serial backend in `midi_linux.c` that opens `/dev/ttyS8` at 31,250 8N1
   (`termios`) and feeds the same `rx_midi_parse()` / `rx_event` rings as the
   raw MIDI node path. The engine already handles running status, sysex,
   realtime bytes and clock.
2. Optional: expose the port as an ALSA rawmidi node in the image instead, so
   the existing `rescan()` finds it unchanged.
3. Test loopback against a TRS MIDI keyboard once the board is on hand.

## Replicant Analog Card (Cyclone V FPGA)

The Replicant Analog Card has a Cyclone V `5CEBA5F23C8` (29,080 ALMs), 128 MB
of SDR SDRAM, microSD over SPI, a 50 MHz oscillator and a 30-pin cartridge bus
to the Pocket. From `hardware/fpga_pinout/replicant_card_pinout.tcl` and
`docs/HARDWARE.md`:

- **No audio codec and no audio pins**: audio leaves through the Pocket core,
  not the card. The Pocket's `sound_i2s` / DAC is driven by the openFPGA core.
- **USB-C is power only** (5.1k Rd, feeds the TPS2116 power mux). There is no
  USB data path on the card, so USB MIDI in/out has to go through the Pocket.
- **Cartridge bus**: `cart_bank0[7:4]` carries BUS_CLK 31.97 MHz, BUS_DIR,
  VSYNC and SOFT_RST_N; `cart_bank1..3[7:0]` are 24 bidirectional data lines;
  `cart_pin30` is POCKET_READY and `cart_pin31` is CART_VALID.
- **SDRAM**: 128 MB dual-chip SDR SDRAM on a 100 MHz clock (`sdram_*` pins).
- **microSD** on SPI (`sd_*` pins), four status LEDs.

So a future X0X gateware would follow the DeadOrPocket model: the DSP runs on
the card (an embedded CPU/soft-core in the Cyclone V, with the project struct
and drum ROMs in on-chip RAM/block RAM and the delay buffer in SDRAM) and the
Pocket core renders audio/video and returns input over the cartridge bus. The
existing `rx_romdump` output is ready to initialise block RAM. This is a plan,
not implemented code: there is no Cyclone V project, bitstream or bus
protocol for X0X in this repository yet.

## Handheld targets

For RK3566 / H700 handhelds the shipped binary is the direct path: SDL2 audio
and video, `/dev/snd/midiC*D*` for USB MIDI host, and `usb_midi_gadget.sh`
(`f_midi` over configfs) for exposing the console as a USB MIDI device.
