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
| **SELECT + R2** | Randomize pattern (acid line or groove; undo with SELECT+Y) |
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
| L2 / R2 | Previous / next pattern (switches at the end of the bar while playing) |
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
| L2 / R2 | Previous / next pattern |
| SELECT + L1 / R1 | Previous / next drum kit (909 · 707 · 808; stored in the project) |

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

## MIXER

Rows: LEVEL, PAN, DELAY SEND, MUTE, and the MASTER strip (BPM, SWING,
MASTER, DELAY TIME, DELAY FEEDBACK, DELAY LEVEL, DRUM ACCENT, FLAM time).
A + direction edits, B mutes the selected track, X auditions drums.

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
