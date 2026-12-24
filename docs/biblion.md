# Biblion, the piano roll


## What it does

### On the grid
Key 12 in the bottom row opens it, from every page. Euclid (key 11) goes back to the steps. With a step picked, it opens at that step.

| Keys | What they do |
| --- | --- |
| Rows 1-6 | A column per step, a row per note of the scale. **Tap** draws a note, takes one of yours away, or makes one from Pulses yours. You hear it while stopped |
| Press a note and tap in its row right away | The note ends there. Tap the same end again: one step less. A key to the left: it rings on over the end of the track. Hold several notes and all of them end there |
| Keep holding (1/3 s) | The note menu: velocity, pitch, length and more, for this note, its bar, the next bar or the track. See the README |
| Row 7, key 16 / row 8, key 16, right below it | Up / Down by one row. Hold to go on. Orange: there are notes that way |
| Row 7, key 8 | Freeze: what the track plays now becomes drawn notes |
| Prev, Next | The 16 steps to show, as on the other pages. A held note can end on another page |
| Clear and a column / Clear and Biblion | Resets that step / removes all drawn notes of the track. Hits from Pulses below them come back |
| Copy (Ctrl and Clear) | Steps can be copied here too |

These keys were free on every page except Keys. No existing key, page or color changed.

Colors: the root's rows yellow, the others dark blue, both dim, so that only the notes stand out. Drawn notes orange, like a hit placed by hand, and pink as long as they last. Notes from Pulses light blue, like their hits. Playhead white, and notes keep their color under it. Everything differs by hue; a test checks that.

### On the iPad
The same six rows and 16 columns as on the grid, right above its keys. Up, Down, Prev and Next move both. Two fingers zoom, a drag beside a note scrolls.

| Finger | What it does |
| --- | --- |
| Tap a key | Draws a note |
| Tap a hollow note | It came from Pulses. Now it is yours, and sounds the same |
| Tap one of yours | Picks it. Higher, Lower, Shorter, Longer and Remove are below, and Curve on an MPE track. A second tap removes it |
| Drag a note's end, or a short note to the right | Its length |
| Drag up, down or left, and from there anywhere | Moves it |
| Hold a note | The note menu |
| Velocity on, drag a note up or down | Its velocity, note by note, also in chords |

Small white ticks are repeats. A small hollow orange note shows where Voicing, Style or Range really play a drawn one. Gray lines are the other tracks.

## What each setting means for drawn notes

| Setting | Meaning |
| --- | --- |
| Steps | Cuts off the end of the drawing. More steps bring it back |
| Pulses | Adds hits with the track's own notes between the drawn ones. Never moves or removes a drawn one |
| Rotate | Turns the drawing, with lengths, velocities and everything else a step has for itself |
| Division | The same drawing, faster or slower. Lengths are in steps |
| Direction | The steps come in another order. Each note keeps its length and still sounds from its start |
| When | A step can play in some rounds only, or only in a Fill. Its notes are dark while it is silent |
| Length | Starts the drawing over, wherever it is |
| Repeats, Time, Pace, Ramp | Play the drawn note or chord again. The repeats of a long note end where it ends |
| Voicing | Moves the chord drawn on a step, as it does the track's chord. Each note keeps its length |
| Style | Poly: the chord as drawn. Mono: one note of it at a time, repeats walk on through it. So a drawn chord with Repeats becomes an arpeggio |
| Range, Phrase | Move what is drawn along the scale |
| Velocity | Moves all notes. The difference that was set for one note stays |
| Random | Moves what is drawn, and its velocity and length, a different amount for each step |
| Cycles | What is drawn belongs to every round. A round can have its own Pulses, Rotate, Range and so on |
| Sustain | A part of the drawn length. 100% = as drawn |
| Ties (row 4 of the Sustain page) | Hold a drawn note longer, step by step. Setting a shorter length by hand takes the ties behind it away. A note drawn on a tied step plays, so its tie is gone |
| Timing, Delay | Move the start. The length stays |
| Probability | Leaves out the whole step, chord and all |
| Transpose | Moves everything, on the roll too |
| Harmony | The notes of the track are all the different ones that are drawn. One of them moves a scale step at a time, everywhere it is drawn |
| Notes +8, -8 (Ctrl on the Pitch page) | Drawn notes too |
| Scale | A drawn note that isn't in the scale bends to the nearest one, and comes back when it is |
| Root | Every drawn note moves to the new key, by the same amount. The roll goes along, so the picture stays the same |
| Temp, Undo, Clear, Copy, mutes, saving | Like everything else. One Undo per gesture |

A long note that sounds follows its drawing: it stops when it is removed, shortened, muted, or the host jumps.

## Data and format

- `agar_note {pitch, steps, louder, curve}` in `lock_notes`: every note of a step has its own length and velocity offset.
- `locked`, `lock`, `lock_notes`, `lock_note_count` now go by the place before rotation, like `hand`. Use `agar_slot(t, step)` for direct access. `agar_get`, `agar_set`, `agar_hit`, `agar_pool`, `agar_own` still take the step you hear.
- Songs are `agar 4`: two new words in a step's line, `long` and `louder`, only if there is something to tell. Versions 2 and 3 open with every step setting where it was heard. An older Agar opens version 4 songs and skips the two words; if Rotate isn't 0, it puts step settings in the wrong place.
- Recorded curves: `curves` in a step's line has the numbers, `curve` lines near the end hold the points, 12 hex digits each. `input` and `mpe` belong to the track. See `core/record.c`.
- Messages: bit 29 set, bits 31 and 30 clear (`agar_roll`, decoded in `agar_roll_do`).

## New files

- `core/roll.c`: changing drawn notes, Freeze, Harmony, the grid page, the messages.
- `core/biblion.h`, `core/biblion.c`: the big roll without the iPad: layout, what a finger means, a list of shapes to draw. Not in the brief. It is in C so that every gesture and window size can be tested and looked at without a Mac.
- `plugin/AgarRollView.{h,m}`: draws that list and passes on touches.
- `tests/test_roll.c`, `tests/RollTests.m`.

## Hooks in existing files

| Where | Why |
| --- | --- |
| `agar.h` | `agar_note`, `AV_ROLL`, `roll_low`, `meter`, `meter_value`, `pass_start`, `pass_walk`, `pass_known`, `agar_roll_state`, three fields in `agar_voice`, declarations |
| `song.c` | `agar_slot`, `agar_own`, slots inside get, set, hit and pool, lengths kept in `agar_set_pool`, saving and loading |
| `engine.c` `voiced` | Remembers which note of the step a pitch came from (lowest 3 bits) |
| `engine.c` `sounds` | Taken out of `echo_play`, so the roll (`agar_pass`) and the player use the same code |
| `engine.c` `follow`, `new_pass` | Long notes keep to their drawing. The roll knows where Style is |
| `engine.c` `take` | One line for bit 29 |
| `pages.c` data access | `agar_slot(...)` in `unset`, `per_step`, `step_key`, `reset_step`, `reset_param`, `copy_step`, `copy_param`. `hand_index` is gone |
| `pages.c` one to three lines each | `top` (`view_roll`), `agar_view_rows`, `copy_key`, `control` (keys 13, 16, Clear, Prev/Next), `track_row` (keys 8, 16), `choose_track`, `holdable`, `harmony`, `octave`, `tap` (hint on the Pitch page), `agar_pages_key` (press, release), `agar_pages_tick`, `agar_pages_loaded`, end of `agar_view` |
| `pages.c` `remember` | Now `agar_remember`, not static |
| `AgarViewController.m` | An import and the entry in `Panes()` |
| `project.yml`, `build.yml` | `tests/RollTests.m`, one line for `test_roll.c` |

`view_steps` and `hold` are untouched. In `agar_pages_key` there are two added lines, so the `step_held` change on `main` should merge easily. Code from other branches that reads `t->locked[step]` or `t->lock_notes[step][k]` directly needs `agar_slot` and `.pitch`.

## Changes to existing tests

`tests/test_core.c`, two lines.
- `silence()` skips key 13 like Play and Keys: the roll plays a note you draw while stopped.
- `tidy()`: `lock_notes` entries are structs now.

## Decisions

- **A part of the engine is different for all tracks.** A note exactly on the edge between two parts of a phrase shape belongs to the new part. Before, rounding of the running clock decided. In my comparison of the old and new core with random songs, that is the only difference in MIDI for tracks without drawn notes or rotated step settings (about 1-2% of the lines, only with Range on).
- Touching a note that Pulses made turns its step into a drawn one. With a Poly style it keeps the rest of the chord, with Mono it gets the touched note alone.
- Freeze never changes the sound of the pass that is playing. Voicing, Style and Range go into the notes. If Repeats walk on through the notes, that can't be drawn on steps: then the chords are drawn and those three stay on.
- Tapping the tail of a long note removes it. Petri started a new note there. A note is one thing here, on the grid and on the screen.
- Lengths are whole steps, up to the track's length. Sustain per step does shorter ones.
- Harmony on a drawn track skips a note with no free step beside it. Otherwise a melody would leap.
- The grid roll's position isn't saved with the song. It opens where the notes are.

## Untested

- A real iPad, a real grid, real fingers. How far 1/3 s of holding and 26 pt of "note's end" feel right has to be tried.
- Two real fingers for zoom. The test only sends their positions.
- VoiceOver.
- With Probability on and a Mono style, the light blue notes are what would play if none were skipped.

## Next

- Following the playhead on long tracks, on the iPad.
- The Pitch page could show drawn notes in orange. For now it says that the track is all drawn.
- A split: Keys on rows 4-6 under the roll on rows 1-3.

## Text for the README

> **Biblion** is a piano roll for the chosen track, on rows 1-6. Tap to draw a note. Hold a note and tap further right for its length. Notes you drew are orange, notes from Pulses are light blue. Freeze turns the light blue ones into yours. Up and Down move through the notes, Prev and Next through the steps. Everything else in Agar works on drawn notes. The window has the same roll, bigger, on the tab Biblion.
