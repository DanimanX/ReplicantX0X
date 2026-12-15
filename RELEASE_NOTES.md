# ReplicantX0X 0.0.1

First public release: a portable acid + 909 groovebox / mini DAW for Linux
handhelds and the desktop.

## What is in it

- **2 x TB-303 acid voices** ported from Replicant303: PolyBLEP saw/square VCO,
  4-pole diode ladder VCF, 303 accent + slide envelopes, 5 distortion models
  (RAT, TUBE, HARD, FUZZ, FOLD), full per-voice control.
- **11-voice drum kits, selectable per project**: TR-909 (ported from
  Replicant909), TR-707 and TR-808. BD, SD, LT, MT, HT, RS, CP analog models +
  deterministic 6-bit PCM CH/OH/CC/RC ROMs at 32 kHz, open-hat choke, flam,
  total accent. Switch with SELECT + L1/R1 on the DRUMS page; default is 909.
- **x0x sequencer and song mode**: 16 steps, 16 patterns per track, gate /
  accent / slide, swing, length, transpose, randomizer, clipboard + undo,
  64-row song with repeats and loop.
- **Mixer, master, ping-pong delay** (1/16, 1/8T, 1/8, 3/16, 1/4) and limiter.
- **USB MIDI** host via `/dev/snd/midiC*D*`, optional `f_midi` gadget script,
  MIDI clock in/out, start/stop/continue, SPP, live + step recording,
  acid CC control, pitch bend, program change.
- **16 project slots + autosave** (`.rx0x`), WAV render and MIDI export.
- **640x480 SDL2 UI** with bitmap font, no external assets.

## Downloads

- `ReplicantX0X-0.0.1-aarch64.zip` — PortMaster package for RK3566 / H700
  handhelds (ArkOS, ROCKNIX, muOS, Knulli, AmberELEC, JELOS), built against
  glibc 2.31 / SDL 2.0.14.
- `ReplicantX0X-0.0.1-linux-x86_64.tar.gz` — desktop build with the headless
  tools (`rx_render`, `rx_test`, `rx_romdump`).

## Verification

- `rx_test`: 78/78 checks pass on the native build (includes the 707 and 808 kits).
- Demo render at 130 BPM: 19 bars, 37 s, no NaN/Inf, master limiter <= 0 dBFS.
- Scripted UI tour exercised every page (ACID notes/sound, DRUMS grid/sound,
  MIXER, SONG, SETUP).
- aarch64 binary needs at most GLIBC 2.27 and links dynamically to
  `libSDL2-2.0.so.0`.
- **Handheld test passed** on an Anbernic RG34XX with Knulli (Batocera.linux 42,
  Linux 4.9.170 aarch64): PortMaster install, fullscreen launcher, ALSA 48 kHz
  audio, RG34XX controller detection, screen capture, 157-frame UI tour, ~44.7 MB
  RSS. See the table in the README.

## Known limitations

- USB MIDI gadget untested on hardware; interactive physical buttons not tried
  on the console (the tour injects events). Other handhelds untested.
- The Replicant Recompiled Card TRS MIDI (UART8) is not wired to the app yet.
- Replicant Analog Card (Cyclone V) support is a documented plan, not code.
