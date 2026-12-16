# ReplicantX0X 0.0.4

Widescreen release: the UI now adapts to the shape of the screen, so 16:9
handhelds such as the TrimUI Smart Pro use the whole panel.

## What's new in 0.0.4

- **Adaptive layout**: the logical height stays 480 and the width follows the
  panel aspect, 640..864 (640 on 4:3, 720 on 3:2 RG34XX, 854 on 16:9 TrimUI
  Smart Pro 1280x720). Note roll and drum grid steps, mixer strips, master
  section, knobs, SONG / SETUP panels and the header spread over the width;
  dialogs stay centred. Square panels keep 640x480 with bars.
- **Force a width** with `--width N`, `RX_WIDTH=N` or a `width` file in the
  `replicantx0x/` folder (read by the launcher).
- **Launcher**: also finds PortMaster at `/mnt/SDCARD/Apps/PortMaster/PortMaster`
  (TrimUI stock / CrossMix layout).
- Includes everything from 0.0.3 (named saves, song-mode pattern fix, preset
  library and random generators).

## What is in it

- **2 x TB-303 acid voices** ported from Replicant303: PolyBLEP saw/square VCO,
  4-pole diode ladder VCF, 303 accent + slide envelopes, 5 distortion models
  (RAT, TUBE, HARD, FUZZ, FOLD), full per-voice control.
- **11-voice drum kits, selectable per project**: TR-909 (ported from
  Replicant909), TR-707 and TR-808.
- **x0x sequencer and song mode**: 16 steps, 16 patterns per track, gate /
  accent / slide, swing, length, transpose, clipboard + undo, 64-row song
  with repeats and loop.
- **Pattern library + generators**: 16 acid presets, 24 groove presets,
  random acid lines (key / scale / density / accents / slides / octaves) and
  random grooves (7 styles + density).
- **Mixer, master, ping-pong delay** (1/16, 1/8T, 1/8, 3/16, 1/4) and limiter.
- **USB MIDI** host via `/dev/snd/midiC*D*`, optional `f_midi` gadget script,
  MIDI clock in/out, start/stop/continue, SPP, live + step recording,
  acid CC control, pitch bend, program change.
- **16 named project slots + autosave** (`.rx0x`) with load/save browser and
  on-screen keyboard, WAV render and MIDI export.
- **Adaptive SDL2 UI** (4:3 to 16:9) with bitmap font, no external assets.

## Downloads

- `ReplicantX0X-0.0.4-aarch64.zip` — PortMaster package for RK3566 / H700 / A133P
  handhelds (ArkOS, ROCKNIX, muOS, Knulli, AmberELEC, JELOS), built against
  glibc 2.31 / SDL 2.0.14.
- `ReplicantX0X-0.0.4-linux-x86_64.tar.gz` — desktop build with the headless
  tools (`rx_render`, `rx_test`, `rx_romdump`).

## Verification

- `rx_test`: 90/90 checks pass on the native build (adds preset library,
  random generators and live PATTERN/SONG switching).
- Demo song byte-identical to 0.0.2 (now built from the preset library).
- New dialogs (slot browser, name keyboard, presets & random) exercised with a
  scripted UI run; save to a slot and reload checked.
- Every page and dialog captured at 640, 720 and 854 logical widths.
- Demo render at 130 BPM: 19 bars, 37 s, no NaN/Inf, master limiter <= 0 dBFS.
- Scripted UI tour exercised every page (ACID notes/sound, DRUMS grid/sound
  across 909/707/808, MIXER, SONG, SETUP).
- aarch64 binary needs at most GLIBC 2.27 and links dynamically to
  `libSDL2-2.0.so.0`.
- **Handheld test passed** on an Anbernic RG34XX with Knulli (Batocera.linux 42,
  Linux 4.9.170 aarch64) with the 0.0.1 package: PortMaster install, fullscreen
  launcher, ALSA 48 kHz audio, RG34XX controller detection, screen capture,
  157-frame UI tour, ~44.7 MB RSS. See the table in the README. 0.0.3 has not
  been re-tested on the handheld yet. 0.0.4 is untested on a TrimUI Smart Pro
  (layout verified with 854x480 captures on the desktop).

## Known limitations

- USB MIDI gadget untested on hardware; interactive physical buttons not tried
  on the console (the tour injects events). Other handhelds untested.
- The Replicant Recompiled Card TRS MIDI (UART8) is not wired to the app yet.
- Replicant Analog Card (Cyclone V) support is a documented plan, not code.

## Previously, in 0.0.3

- **Named saves**: SETUP → SAVE PROJECT opens a browser of the 16 slots
  (name, BPM, date), asks before overwriting and then an on-screen keyboard to
  name the project. LOAD PROJECT uses the same browser. PROJECT NAME renames
  with the keyboard (the old "hold A + up/down per character" editor is gone).
- **Song mode fix**: selecting a pattern with L2/R2 while the song plays was
  ignored (the song row kept playing its pattern). It now reassigns the
  pattern of the playing row (next bar) and the editors follow the song rows.
  Switching PATTERN → SONG while playing starts the song cleanly.
- **Pattern presets & random generator** (SELECT + L2 on ACID / DRUMS):
  16 acid line presets, 24 drum groove presets, a random acid line generator
  (key, 7 scales, density, accents, slides, octave jumps) and a random groove
  generator (7 styles + density). SELECT + R2 rolls with the last settings.
- New portable core module `rx_gen` (no heap, own RNG); the demo song is now
  built from the preset library (byte-identical to 0.0.2). 90 self-tests.

## Previously, in 0.0.2

- **Selectable TR-707 and TR-808 drum kits**: the 11-voice drum engine now has
  three models sharing the same layout (BD, SD, LT, MT, HT, RS, CP analog +
  deterministic 6-bit PCM CH/OH/CC/RC ROMs at 32 kHz, open-hat choke, flam,
  total accent). Cycle kits with **SELECT + L1/R1** on the DRUMS page; the kit
  is a per-project setting (default 909), clamped on load and saved in `.rx0x`.
- **UI**: the DRUMS page header shows the active kit (`KIT 909` / `707` / `808`)
  and voice names adapt (e.g. `RIM/CLAVE` on the 808); the tour/GIF now
  demonstrates the live 909 → 707 → 808 → 909 cycle in grid and sound views.
- **MIDI export**: the drum track is named after the active kit (`DRUMS 909`,
  `DRUMS 707`, `DRUMS 808`).
- **Regenerated assets**: screenshots for all three kits (grid and sound),
  a 375-frame UI tour GIF and a fresh 1920x1080 promo video with the kit cycle
  and 0.0.2 titles.
- **Version 0.0.2** in the app, CMake project and docs.
