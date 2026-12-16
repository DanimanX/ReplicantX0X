<p align="center">
  <img src="assets/replicantx0x-demo.gif" alt="ReplicantX0X running the scripted tour: ACID 1 note grid and sound knobs, DRUMS grid and per-voice knobs switching 909/707/808 kits, MIXER, SONG and SETUP pages" width="480">
</p>
<p align="center"><em>The scripted UI tour captured from the real SDL2 build at 640x480 (10 fps), including the new live drum-kit cycle 909 → 707 → 808.</em></p>

# ReplicantX0X

[![Follow @DanimanX on X](https://img.shields.io/badge/follow-%40DanimanX-000000.svg?logo=x&logoColor=white)](https://x.com/DanimanX)

**Follow [@DanimanX](https://x.com/DanimanX) on X** for news, demos and new releases. Bug reports and ideas are welcome in [GitHub Issues](https://github.com/DanimanX/ReplicantX0X/issues).

**ReplicantX0X** is a portable acid + 909/707/808 groovebox and mini DAW for Linux handhelds
(RK3566 / H700 / A133P: RG353x, RG503, RGB30, RG34XX, RG35XX, TrimUI Smart Pro
with ArkOS, ROCKNIX, muOS, Knulli, AmberELEC, JELOS...) and the desktop. The UI
adapts to the screen shape, from 4:3 (640x480) to 16:9 wide panels. It combines the **TB-303-style acid
voice of [Replicant303](https://github.com/DanimanX/Replicant303)** and the
**TR-909-style kit of [Replicant909](https://github.com/DanimanX/Replicant909)**
— with selectable TR-707 and TR-808 kits — in one C99 DSP core with no heap
allocation, a x0x step sequencer, song mode, USB MIDI in/out/clock and WAV /
MIDI export.

The portable DSP core is about 3,260 lines of C99, plus the SDL2 front-end and
tools (about 7,530 lines in total), with no dynamic allocation in the engine
after boot: project 4,358 bytes, engine state 19,752 bytes. It is written to
stay light on a 1 GB handheld and to be the reference implementation for a
later [Replicant Card](https://github.com/DanimanX/Replicant-Analog-Card) / RK3566 port.

---

## Features

- **2 x TB-303 acid voices** (port of the Replicant303 DSP): PolyBLEP saw/square
  VCO, 4-pole diode ladder VCF, 303 envelopes with accent and capacitor slide,
  and a 5-model distortion unit (RAT, TUBE, HARD, FUZZ, FOLD) with drive, tone
  and dry/wet mix. Per voice: tune, cutoff, resonance, env mod, decay, accent,
  level, pan and delay send.
- **11-voice drum kit, 3 selectable flavours**: TR-909 (port of the Replicant909
  voices), TR-707 and TR-808. Shared voice layout BD, SD, LT, MT, HT, RS, CP
  analog models plus 6-bit PCM-generated CH, OH, CC and RC ROMs at 32 kHz, with
  open-hat choke, flam and total accent. Per voice: tune, decay, tone, attack,
  level, pan and delay send. The kit is a per-project setting (default 909) and
  can be switched on the DRUMS page with **SELECT + L1/R1**.
- **x0x sequencer**: 16 steps per pattern, 16 patterns per track, gate / accent
  / slide, pattern length 1..16, transpose, swing, copy / paste / clear with
  undo, 64-row song mode with repeats (1..16) and loop (pattern changes made
  while the song plays go into the playing row).
- **Pattern library and generators** (**SELECT + L2** on ACID / DRUMS): 16
  acid line presets and 24 drum groove presets, a random acid line generator
  (key, scale: minor, phrygian, dorian, minor pentatonic, blues, harmonic,
  octaves; density, accents, slides, octave jumps) and a random groove
  generator (techno, house, acid, breaks, electro, minimal, hard; density).
  **SELECT + R2** rolls a new one with the last settings; **SELECT + Y** undoes.
- **Mixer and master**: per-track level, pan, delay send and mute, a ping-pong
  delay with damped feedback (1/16, 1/8T, 1/8, 3/16, 1/4), BPM 30.0..300.0,
  swing, master volume and a master limiter.
- **USB MIDI**: class-compliant USB host controllers (any `/dev/snd/midiC*D*`),
  plus an optional `f_midi` gadget script so a PC/DAW sees the console as
  `ReplicantX0X`. Routing by page or by channel (ACID 1 = 1, ACID 2 = 2,
  DRUMS = 10), realtime recording, step recording, MIDI clock in/out, start/
  stop/continue and song position pointer, acid CC control, pitch bend, program
  change.
- **Persistence and export**: 16 named project slots plus autosave (`.rx0x`,
  the raw project struct) with a load / save browser and an on-screen keyboard
  to name the project, WAV render (16-bit stereo) and Standard MIDI File export,
  both from the SETUP page and headless with `rx_render`.
- **Adaptive SDL2 UI**: 480 lines high, 640 to 864 wide depending on the panel
  aspect (640 on 4:3, 720 on 3:2 RG34XX, 854 on 16:9 TrimUI Smart Pro), so wide
  screens use the full width instead of side bars. Force a width with
  `--width N`, `RX_WIDTH=N` or a `width` file next to the binary. Scaled to any panel, with a built-in bitmap font
  (Terminus, SIL OFL 1.1) and no external assets.

## Demo video (Blade acid techno)

<p align="center">
  <a href="assets/ReplicantX0X-blood-rave-acid.mp4">
    <img src="assets/screenshot-drums.png" alt="ReplicantX0X — Blood Rave Acid demo video (34 s, 1080p)" width="480">
  </a>
</p>

**[▶ Watch the 34-second demo — `assets/ReplicantX0X-blood-rave-acid.mp4` (1920x1080, 30 fps, H.264 + AAC)](assets/ReplicantX0X-blood-rave-acid.mp4)**

An original Blade-style acid techno track ("Blood Rave Acid", 135 BPM, D minor, 19 bars)
played by the engine itself: 2x TB-303 acid lines, the 11-voice drum kit (the 909, 707 and
808 models are swapped live during the four-on-the-floor section), ping-pong delay
and master limiter. Every sound comes from the real-time render of the project and the
screen in the video is the app's own 640x480 SDL2 UI captured at 30 fps during the same
run, including live edits (page changes, kit cycling with SELECT + L1/R1, cutoff sweeps
on ACID 1 and ACID 2, song view).

Generate it:

```sh
./build/rx_blade demo/blade_acid.rx0x
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=demo/audio.raw \
    ./build/replicantx0x --promo demo/frames --project demo/blade_acid.rx0x --home demo/home
python3 tools/render_promo.py demo assets/ReplicantX0X-blood-rave-acid.mp4
```

## Screenshots

| ACID notes | ACID sound |
|---|---|
| ![ACID 1 notes](assets/screenshot-acid.png) | ![ACID 1 sound](assets/screenshot-acid-sound.png) |
| **DRUMS grid — TR-909** | **DRUMS grid — TR-707** |
| ![DRUMS grid 909](assets/screenshot-drums.png) | ![DRUMS grid 707](assets/screenshot-drums-707.png) |
| **DRUMS grid — TR-808** | **DRUMS sound — TR-909** |
| ![DRUMS grid 808](assets/screenshot-drums-808.png) | ![DRUMS sound 909](assets/screenshot-drums-sound.png) |
| **DRUMS sound — TR-707** | **DRUMS sound — TR-808** |
| ![DRUMS sound 707](assets/screenshot-drums-sound-707.png) | ![DRUMS sound 808](assets/screenshot-drums-sound-808.png) |
| **MIXER** | **SONG** |
| ![MIXER](assets/screenshot-mixer.png) | ![SONG](assets/screenshot-song.png) |

![SETUP](assets/screenshot-setup.png)

## Install on a handheld (PortMaster)

Download `ReplicantX0X-aarch64.zip` from [Releases](https://github.com/DanimanX/ReplicantX0X/releases),
unzip it into `/roms/ports/` and launch **ReplicantX0X** from the ports menu.
The zip follows the PortMaster layout:

```
ReplicantX0X.sh          launcher (PortMaster control.txt aware, falls back to a direct run)
replicantx0x/
  replicantx0x           aarch64 binary (glibc 2.27+ / SDL2 2.0.14+)
  usb_midi_gadget.sh     optional USB MIDI device mode (create the file "usb_gadget" to enable)
  port.json              PortMaster metadata
  README.md  LICENSE  docs/CONTROLS.md
  projects/  exports/    created by the installer; saves and exports live here
```

Plug a USB MIDI keyboard into the USB-C port (OTG adapter) and play; no setup
is needed. To expose the console itself as a USB MIDI device to a PC, create the
empty file `usb_gadget` in the game folder (needs root and a USB-C port in
device mode).

Controls are in [`docs/CONTROLS.md`](docs/CONTROLS.md). The short version:
**START** play/stop, **L1/R1** change page, **A + direction** edits, **SELECT + A**
arms recording, **MENU** quits and autosaves.

## Build (desktop / native)

Needs CMake, a C99 compiler and SDL2 (`libsdl2-dev` on Debian/Ubuntu, `sdl2` on Arch):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Run it:

```sh
./build/replicantx0x --windowed          # or --fullscreen, --scale N, --rate HZ, --home DIR
```

Headless tools built alongside:

```sh
./build/rx_test                          # 78 core self-tests (parser, DSP, drum kits, sequencer, MIDI, project, export)
./build/rx_render -o demo.wav -m demo.mid    # render the factory demo song (19 bars, 37 s at 130 BPM)
./build/rx_render -p song.rx0x -o song.wav   # render a saved project
./build/rx_romdump outdir                # export the 4 six-bit drum ROMs as .hex and Quartus .mif
./build/rx_blade blade_acid.rx0x         # write the Blade acid techno demo project (135 BPM, 19 bars)
```

## Cross-compile for aarch64 handhelds

The arm64 build uses clang + lld against a minimal Debian bullseye arm64
sysroot (glibc 2.31, SDL 2.0.14 headers), so the binary runs on old firmwares:

```sh
scripts/make_sysroot.sh build/sysroot-arm64
cmake -S . -B build-arm64 -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-clang.cmake \
      -DRX_SYSROOT=$PWD/build/sysroot-arm64 -DRX_TARGET_A53=ON
cmake --build build-arm64 -j
scripts/package.sh build-arm64 dist/ReplicantX0X-aarch64.zip
```

The resulting binary needs at most `GLIBC_2.27` and links dynamically to
`libSDL2-2.0.so.0`. `RX_TARGET_A53=ON` adds `-mcpu=cortex-a53 -O2 -fno-math-errno`.

## MIDI

- **USB MIDI host**: every raw MIDI node in `/dev/snd/midiC*D*` is opened
  (read/write) and rescanned once per second, so hot-plug works.
- **Routing FOLLOW PAGE** (default): any channel plays the track on screen.
  **BY CHANNEL**: ACID 1 = ch 1, ACID 2 = ch 2, DRUMS = ch 10 (all configurable
  in SETUP). Drums use the GM / TR-909 note map (36 BD, 38 SD, 41 LT, 42 CH...) for all three kits.
- **Recording**: arm with SELECT + A. While playing, incoming notes are
  quantized into the nearest step; while stopped, each note is written to the
  cursor step and the cursor advances. Velocity >= 100 sets accent.
- **Acid CCs**: 74 cutoff, 71 resonance, 73 env mod, 72 decay, 16 accent,
  17 drive, 18 tone, 19 dist mix, 20 dist type, 21 wave, 22 tune, 7 level,
  10 pan, 91 delay send, 120/123 all notes off. Pitch bend is +/-2 semitones.
  Program change selects the pattern.
- **Sync**: INTERNAL sends MIDI clock and start/stop/continue (CLOCK OUT).
  EXTERNAL follows incoming clock, start/stop/continue and song position pointer.
- **USB device mode**: `scripts/usb_midi_gadget.sh start|stop|status` sets up an
  `f_midi` gadget over configfs; the gadget node shows up as `/dev/snd/midiC*D*`
  and is picked up like any other port.

## Project files

A project is the raw `rx_project` struct (4,358 bytes, `uint8_t` fields only,
versioned, magic `RX0X`, including the 15-character project name), saved
atomically (write to `.tmp`, rename) as
`projects/autosave.rx0x` and `projects/slot01.rx0x` .. `slot16.rx0x` under the
base directory (`RX_HOME`, `--home` or the current directory). Loaded files are
validated and clamped by `rx_project_sanitise`. `settings.cfg` stores the audio
buffer (128/256/512/1024 frames), MIDI channels, routing, sync, clock/notes out,
the selected slot and the confirm-button orientation.

## Architecture

```
core/       portable C99 DSP core, no OS calls, no heap:
              rx_acid.*     TB-303 voice (VCO, diode ladder VCF, envelopes, distortion)
              rx_drums.*    TR-909/707/808 kits + 6-bit drum ROM generator
              rx_engine.*   sequencer, song mode, mixer, delay, limiter, MIDI handling
              rx_midi.*     streaming MIDI parser (running status, sysex, realtime)
              rx_project.*  project format, defaults, factory demo, validation
              rx_gen.*      acid / drum preset library, random line + groove generators
              rx_ring.h     lock-free SPSC event rings (MIDI, UI, audio threads)
              rx_math.*     sine table, fast tanh, one-pole helpers
io/         rx_io.*     project save/load, WAV render, SMF export (hosted only)
platform/   linux/      SDL2 front-end: gfx, bitmap font, input, midi_linux, ui, main
tools/      rx_test, rx_render, rx_romdump, rx_blade, render_promo.py, gen_font.py
scripts/    make_sysroot.sh, package.sh, usb_midi_gadget.sh
cmake/      aarch64-clang.cmake cross toolchain file
```

Threading contract: `rx_engine_render()` runs on the SDL audio callback thread;
the MIDI thread owns `/dev/snd/midi*`; the UI thread edits the shared project
(single-byte edits are race-free; whole-project replacement happens with audio
locked). Events cross threads through lock-free single-producer rings. The
project struct can be mapped 1:1 into a block RAM and the engine has no
floating-point state that cannot be copied with `memcpy`.

## Replicant Card / FPGA port

The core was designed so it can move to the Replicant Card family without
rearchitecting the DSP. [`docs/FPGA_PORT.md`](docs/FPGA_PORT.md) documents the
usable signals and the integration plan for both cards:

- **Replicant Recompiled Card (RK3566, no FPGA on the card):** the same arm64
  binary runs on the RK3566 Linux image; audio goes out on `I2S3_M1` to the
  Pocket FPGA (48 kHz/16-bit), video on `BT.1120`, input via the Pocket
  `uinput` bridge. The card also has a 3.5 mm TRS MIDI IN/OUT pair on `UART8`
  that currently needs a serial MIDI backend in `midi_linux.c` (the shipped
  backend only opens ALSA raw MIDI nodes).
- **Replicant Analog Card (Cyclone V FPGA):** the card has no audio codec and
  its USB-C is power-only; audio and MIDI must travel through the Pocket slot
  (the card exposes 30 cartridge bus lines, 128 MB SDRAM and microSD). The
  portable core plus `rx_romdump` (drum ROMs as `.hex` / `.mif`) is the input
  to that future gateware.

## Verification

- `rx_test`: **90 checks pass** on the native build (MIDI parser, demo render
  with no NaN/Inf and limiter <= 0 dBFS, every drum voice of the 909, 707 and
  808 kits plus live kit switching and kit persistence, acid note on/off,
  external clock and tempo detection, MIDI out clock/start, live record,
  project save/load/roundtrip, SMF export, preset library, random acid /
  groove generators, live PATTERN/SONG switching).
- Native render speed on the development host (Intel i7-1370P, single thread):
  **about 50-58x realtime** (about 0.14-0.16 s CPU for 8 s of audio).
- The aarch64 build compiles cleanly with clang + lld against the bullseye
  sysroot and runs on real handheld hardware (see below). The USB MIDI gadget
  path has **not been tested on hardware**.
- The SDL2 UI was exercised end to end by the scripted `--tour` run (375
  frames: ACID / DRUMS / MIXER / SONG / SETUP pages, including the live
  909 → 707 → 808 → 909 kit cycle in grid and sound views), which produced the
  screenshots and GIF in `assets/`.

### Handheld test: Anbernic RG34XX (Knulli)

Tested on 2026-12-15 on an Anbernic RG34XX running Knulli (Batocera.linux 42,
Linux 4.9.170 aarch64, 973 MB RAM), IP `10.42.0.32`, with the
`ReplicantX0X-0.0.1-aarch64.zip` release asset (v0.0.1, SHA-256
`e8f4eabb490090eb0bbfb068ff2a333d006f99923738599380e483e57dbb8567`)
installed into `/userdata/roms/ports/`.

| Check | Result |
|---|---|
| Install via scp + unzip into `/userdata/roms/ports/` (PortMaster layout) | **OK** — `ReplicantX0X.sh` + `replicantx0x/` with executable bits |
| `./ReplicantX0X.sh` (fullscreen, launched from shell) | **OK** — stayed up for the whole run, no crash |
| Audio output | **OK** — `audio: 48000 Hz, 256 frames (alsa)` |
| Controller detection | **OK** — `input: raw joystick 'Anbernic RG34XX Controller' (15 buttons)` |
| Screen capture (`knulli-screenshot`) | **OK** — 720×480, ACID 1 page and demo pattern drawn correctly |
| Scripted UI tour (`--tour`, 157 frames, `SDL_VIDEODRIVER=mali`) | **OK** — rc=0, all pages rendered |
| Memory / CPU while running | **OK** — ~44.7 MB RSS, ~0.55 core of one CPU over 5 s |
| SDL video driver on this firmware | `mali` is the only available driver (kmsdrm, wayland, x11, offscreen and dummy are not built in); SDL picks it automatically |
| Audio when launched over SSH | Needs `XDG_RUNTIME_DIR=/var/run` in the environment (Knulli exports it to EmulationStation); without it ALSA returns `Host is down`. Same for other ports on this console |
| USB MIDI gadget (`usb_midi_gadget.sh`) | **Not tested on hardware** |
| Interactive physical buttons | **Not tested** — the tour injects button events; the pad was only checked as detected by SDL |

After the tests the port was left installed in `/userdata/roms/ports/` and EmulationStation was restarted so the Ports menu lists it.

## Status and known limitations

- Version **0.0.2**. Verified on the desktop build and on an Anbernic RG34XX
  with Knulli (see the handheld test table above); other handhelds are untested.
- The drum PCM ROMs are generated deterministically at start-up (no sample
  files); the 6-bit quantization is intentional.
- The MIDI backend reads `/dev/snd/midiC*D*` only; the Recompiled Card's TRS
  MIDI on `UART8` is not wired to it yet.
- No audio recording/overdub to WAV from live MIDI yet; export renders the
  song from the project.

## Credits

- Acid voice and sequencer behaviour ported from **Replicant303** (MIT).
- Drum kit ported from **Replicant909** (MIT); TR-707 and TR-808 models added in the same voice engine.
- Bitmap font rasterised from **Terminus Font** (SIL Open Font License 1.1).

## Contact

News, test reports and questions: **[@DanimanX on X](https://x.com/DanimanX)** or
[GitHub issues](https://github.com/DanimanX/ReplicantX0X/issues).

## License

[MIT](LICENSE) for ReplicantX0X's own code.
