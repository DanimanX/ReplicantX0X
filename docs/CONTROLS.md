# ReplicantX0X — Controls

Button names follow the labels printed on Anbernic / Powkiddy handhelds
(A = right face button, B = bottom, X = top, Y = left). If your firmware
swaps them, change **SETUP → CONFIRM BUTTON**.

## Everywhere

| Button | Action |
|---|---|
| **START** | Play / stop (on the SONG page: play from the selected row) |
| **L1 / R1** | Previous / next page (SONG · ACID 1 · ACID 2 · DRUMS · MIXER · SETUP) |
| **SELECT** (tap) | Switch view on ACID / DRUMS pages (notes ⇄ sound) |
| **SELECT + START** | Toggle SONG / PATTERN mode |
| **SELECT + A** | Arm / disarm recording |
| **SELECT + UP / DOWN** | Tempo ±1 BPM |
| **SELECT + X / Y** | Copy / paste pattern |
| **SELECT + B** | Clear pattern (the old one goes to the clipboard: SELECT+Y undoes) |
| **SELECT + L2** | Pattern presets & random generator (ACID / DRUMS pages, see below) |
| **SELECT + R2** | Roll a random pattern with the generator's last settings (undo with SELECT+Y) |
| **MENU** | Quit (the project is autosaved) |

"Hold A + direction" edits a value; a short tap of A is the main action.

## ACID 1 / ACID 2 — notes view

| Button | Action |
|---|---|
| LEFT / RIGHT | Select step |
| UP / DOWN | Note ±1 semitone (turns the step on) |
| A (tap) | Gate on / off |
| A + UP / DOWN | Octave ±12 |
| A + LEFT / RIGHT | Pattern length |
| X | Accent |
| Y | Slide |
| B | Clear step |
| L2 / R2 | Previous / next pattern (switches at the end of the bar while playing; in SONG mode it changes the pattern of the song row that is playing) |
| SELECT + LEFT / RIGHT | Transpose the pattern |

## ACID — sound view

D-pad selects a parameter, **A + UP/DOWN** fine, **A + LEFT/RIGHT** coarse.
X / Y preview the last note (normal / accented).
Parameters: WAVE, TUNE, CUTOFF, RESO, ENV MOD, DECAY, ACCENT, DIST (OFF, RAT,
TUBE, HARD, FUZZ, FOLD), DRIVE, TONE, D.MIX, LEVEL, PAN, DELAY send.

## DRUMS — grid view

| Button | Action |
|---|---|
| D-pad | Move (voice × step) |
| A (tap) | Step on / off (auditions when stopped) |
| X | Accent |
| Y | Flam |
| B | Clear step |
| A + LEFT / RIGHT | Pattern length |
| L2 / R2 | Previous / next pattern (in SONG mode while playing: changes the playing song row) |
| SELECT + L1 / R1 | Previous / next drum kit (909 · 707 · 808; stored in the project) |

## Pattern presets & random generator (SELECT + L2)

Opens on the ACID 1 / ACID 2 / DRUMS pages and works on the pattern shown.
The pattern is backed up when the window opens, so **Y** (or SELECT + Y later)
undoes.

| Button | Action |
|---|---|
| UP / DOWN | Choose a row |
| LEFT / RIGHT | Change its value |
| A | On **PRESET**: load the preset. On any other row: roll a random pattern |
| X | Roll another random pattern |
| Y | Undo (back to the pattern you had when the window opened) |
| L2 / R2 | Previous / next pattern without closing |
| START | Play / stop, to hear the result |
| B / SELECT / MENU | Close |

* **ACID**: 16 presets (transposed to the chosen KEY), random lines from KEY,
  SCALE (minor, phrygian, dorian, minor pentatonic, blues, harmonic minor,
  octaves), DENSITY, ACCENTS, SLIDES and OCTAVE JUMPS. Random lines are built
  from a 4/8-step motif with variations, biased to the root, fifth and octave.
* **DRUMS**: 24 groove presets (four floor, house, Detroit, hard techno, acid
  jack, breaks, electro, minimal, trance, dub techno, tribal, industrial, EBM,
  2-step, disco, hip hop, Miami bass, jungle…) and random grooves in the styles
  TECHNO, HOUSE, ACID, BREAKS, ELECTRO, MINIMAL, HARD with a DENSITY control.

## DRUMS — sound view

Table of the 11 voices × TUNE, DECAY, TONE, ATTACK (snappy on SD), LEVEL, PAN,
DELAY. A + direction edits, A / X audition. SELECT + L1 / R1 also switches
the kit here; the current kit is shown in the header (`KIT 909` / `707` / `808`).

## SONG

| Button | Action |
|---|---|
| D-pad | Move (row × column ACID1 / ACID2 / DRUMS / REPEAT) |
| A + UP / DOWN | Pattern ±1 (`--` = silent) / repeats ±1 |
| A + LEFT / RIGHT | ±4 |
| A (tap) on an empty row | Extend the song up to that row |
| B | Clear cell |
| X / Y | Insert / delete row |
| L2 / R2 | Jump 8 rows |

In SONG mode the ACID / DRUMS pages follow the row that is playing, and
L2 / R2 there reassigns that row's pattern (it takes effect at the next bar).
SELECT + START switches between SONG and PATTERN mode, also while playing.

## SETUP — projects

| Item | Action |
|---|---|
| LOAD PROJECT... | Browser of the 16 slots (name, BPM, date). A loads (asks first) |
| SAVE PROJECT... | Choose a slot (asks before overwriting), then type the name |
| PROJECT NAME | Rename the current project without saving |

Name keyboard: D-pad moves, **A** types the key (or SPACE / DEL / OK),
**B** deletes, **X** space, **START** OK, **SELECT / MENU** cancel. Names are up
to 15 characters.

## MIXER

Rows: LEVEL, PAN, DELAY SEND, MUTE, and the MASTER strip (BPM, SWING,
MASTER, DELAY TIME, DELAY FEEDBACK, DELAY LEVEL, DRUM ACCENT, FLAM time).
A + direction edits, B mutes the selected track, X auditions drums.

## Screen size

The layout adapts to the panel: 640x480 on 4:3, 720x480 on 3:2 (RG34XX),
854x480 on 16:9 (TrimUI Smart Pro); step grids, mixer strips and panels
stretch to the width. Force a width with `--width 640..864`, the `RX_WIDTH`
environment variable, or a file named `width` (e.g. containing `640`) in the
`replicantx0x/` folder on the handheld.

## Desktop keyboard (testing on a PC)

Arrows = D-pad, X = A, Z = B, S = X, A = Y, Q / W = L1 / R1, 1 / 2 = L2 / R2,
Backspace = SELECT, Enter or Space = START, Esc = MENU.

## MIDI

* **Routing FOLLOW PAGE** (default): any channel plays the track on screen.
* **Routing BY CHANNEL**: ACID 1 = ch 1, ACID 2 = ch 2, DRUMS = ch 10
  (configurable). Drums use the GM / TR-909 note map (36 BD, 38 SD, 42 CH…)
  for the 909, 707 and 808 kits.
* **Recording**: arm with SELECT + A.
  *Playing* → notes are quantized into the pattern in real time.
  *Stopped* → step recording: every note is written at the cursor, which
  then advances.
* **Acid CCs**: 74 cutoff, 71 resonance, 73 env mod, 72 decay, 16 accent,
  17 drive, 18 tone, 19 dist mix, 20 dist type, 21 wave, 22 tune, 7 level,
  10 pan, 91 delay send, 120/123 all notes off. Pitch bend ±2 semitones.
  Program change selects the pattern.
* **Sync**: INTERNAL sends MIDI clock + start/stop (CLOCK OUT). EXTERNAL
  follows incoming clock, start/stop/continue and song position pointer.
