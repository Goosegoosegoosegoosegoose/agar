# Notes for picking this up again

Written on December 22, 2026, so a new chat can continue without the old one. The README explains how to install and play Agar. This file holds what was decided, what comes next and how to work on it.

## Where it stands

- Agar runs in AUM on a real iPad with a real FREEPOET Grid, installed through AltStore with a free Apple ID. Version 0.1.10 worked as intended.
- Built: 7 tracks, a page for every parameter except Cycles and Random, settings for single steps, mutes, Temp, Clear, Copy, Undo, Length, several tracks or steps at once, all tracks at once, a Keys page that teaches scales, saving with the AUM session.
- On December 22 every key on every page was compared with the T-1's manual, and what was off got fixed (see the audit below). None of that has been tried on the real grid yet.
- The manual is the Claude doc "Agar manual". `tools/pictures.py FOLDER` draws its pictures from the real core, so run it again when keys or colors change.
- Dark keys, because nothing is behind them yet: Cycles, Random, Bank, Pattern. Tempo only says that AUM sets it.
- Never measured on the real iPad: the "reply" and "longest audio pause" numbers, and an hour of playing with the screen locked.

## Decisions

- **A plugin inside AUM,** not a web page or a separate app. The grid script decides nothing: it sends keys and shows colors.
- **7 tracks,** not the T-1's 16, so all of them fit on the grid with the control row still there.
- **The T-1's rules** come from its manual. They are written out in the Claude doc "T-1 manual readout and grid port plan", and the first layout is the page "T-1 grid mockup". Both still say 16 tracks.
- **The Keys page matches a LinnStrument 200** key for key: fourths, F#1 at its bottom left. Rows 1-6 are notes; the track row stays, because losing it was confusing.
- **Note colors:** C is always red, in every scale and layout, as a landmark for the fingers. The root is yellow unless it is C, other naturals are blue, sharps and flats green, sounding notes white. The colors differ by hue, not by brightness, because the user needs that. Ctrl shows the steps in the colors of the linnscale script: root yellow, third and fifth green, the rest white.
- **Five layouts to learn with,** each with a little less help: Five notes (the pentascales of eNovativePiano, the user's course), One position, Full scale, C and root, Usual layout.
- **The grid's layout stays as it is.** New things from Petri come as extra pages and as the look on the iPad.
- **Undo** and the circle of fifths are ours. The T-1 has neither.
- **Guesses, to be tuned by ear:** how strong Accent, Pace and Ramp are and how Probability is shared out (top of `core/engine.c`), and how long a hold is (`HOLD_SECONDS` in `core/pages.c`, 0.34 s).

## The audit against the T-1

Fixed on December 22: steps above 16 were silent, because Length was 1 bar (it is Endless now). Style moves with every note and has a direction. Sustain, Phrase and Groove reach the repeats too. Range and Accent go below 0. Delay counts in note values, up to a quarter. Timing +8 is a triplet swing. Taking out a hit lowers Pulses. Clear resets what the next key sets, wherever that key is. New: several tracks or steps together, Copy (Ctrl and Clear), endless repeats, Voicing, Style, Range, Accent and Timing for single steps.

Still different:

- **Not built:** Cycles, Random and Rate, Bank, Pattern and Quantize, FX tracks with Hold, CC tracks, Output (one track driving another), retrigger steps, free Division and Time, CV.
- **On purpose:** 7 tracks, Pulses can be 0, a single tap keeps Temp, Mute, Clear and Ctrl on, holding a parameter opens a page, tempo from AUM.
- **Unclear in the manual:** the normal Length (the website says 1 bar, the guidebook for OS 2.0 says infinite), what Timing x2 and x4 mean exactly, how the 16 values of a groove fit its length.
- A step's own settings stay where they are when Rotate moves the hits.

## Next

The order is a suggestion.

### 1. The Petri name and look: done, two things left

What people see says Petri. What identifies it stays Agar: bundle ids, component `aumi agar Scnc`, the word `agar` in saved songs, this repository's address, the release's file names, `agar.lua` (`petri.lua` is the older sequencer, still on the grid).

- **The look** is in `plugin/AgarTheme` (colors, letters, ornaments: plain functions) and `plugin/AgarControls` (tabs, buttons, sliders, the frame around the grid). A new tab uses `AgarColor`, `AgarWrite`, `AgarTabs` and `AgarButton`, and follows Papyrus and Night by itself.
- **The keys are not themed.** Size, place, labels, colors and letters are those of before. A test checks size and place at 900 x 620.
- **Cinzel has no small letters.** Never use it for notes, intervals or chords: Bb, m3 and ii would read BB, M3 and II.
- **The user's own heading font is Herolith,** for personal use only. It must never be in the repository, a build, a release or a log. They load it by holding the word Petri in the window. `AgarGreek` is the only place that knows which font it is.
- Left: "Agar notes" and "Agar grid lights" in AUM's MIDI list keep their names until the user agrees to connect them again.
- Left: some words on the keys are under 13 points at 900 x 620 (Velocity, Channel, Repeats).

### 2. A piano roll

Draw notes on a track, then use everything else on them.

- On the grid: rows 1-6, a column per step, a row per note of the track's scale, track row kept. Opened by one of the two free keys in the bottom row. Prev and Next move through the steps; moving up and down still needs keys (Ctrl with Prev and Next?).
- Petri's gestures: tap to add or remove, heard while stopped. Hold a note and tap further right for its length. Faint bands on the root and fifth rows.
- On the iPad: the same roll, bigger, two octaves or more at once. It needs its own messages in the queues, because a grid key number can't describe it.
- Most of the engine is there. A drawn note is a hit placed by hand (`hand`) plus the step's own notes (`AL_NOTES`), and its length can be the step's Sustain. Voicing, Range, Repeats and the rest already work on whatever `agar_pool()` returns.
- To solve: Sustain stops at 400% of a step, which is too short for long notes. Notes of one chord would share a length. Rotate moves hits but leaves a step's own settings where they are; drawn notes have to move along.

### 3. Patterns and banks

16 banks of 16 patterns as on the T-1, changes waiting for Quantize, Temp saved into a pattern slot, copy. The saved song format needs a line that says which pattern the tracks belong to.

### 4. Theory pages and games

For the user's piano course: short pages with a "Show me" button that lights the grid and plays, and games that ask for notes, intervals and chords and remember what gets missed.

### 5. An Experimental section

Asked for on December 22: a place to try new ideas once the features above have been checked. The first ones come from the way Caterina Barbieri builds pieces out of one pattern.

### Later

Random (looping 16-step sequences that drift), Cycles, FX tracks with Hold (a chord played on a LinnStrument feeds a track), one track driving another, CC tracks for the Nymphes and the Micromonsta 2, retrigger steps, and a conductor layer that moves all tracks with one gesture.

## Working on it

- **Every push to `main` is a release.** GitHub tests it, builds it on a Mac, tries it in the iPad simulator and publishes version 0.1.(run number), which AltStore offers as an update. Changes to `.md` files alone don't start a build.
- It takes 3 to 15 minutes. If the Mac job fails with "not acquired by Runner", GitHub was short of Macs: run the failed job again.
- **Look at the window** before trusting a change to it. The job log holds pictures of four pages as base64 JPEG, between `PICTURE window0.png` and `PICTURE END`, each line starting with `PIC:`.
- **Tests without an iPad:**

  ```
  gcc -std=gnu11 -O1 -g -Wall -Wextra -Wno-format-truncation -Wno-misleading-indentation -Werror \
    -fsanitize=address,undefined core/*.c tests/test_core.c -lm -o /tmp/test_core && /tmp/test_core
  python3 tests/test_link.py        # needs: pip install lupa
  ```

  `SEED=5 /tmp/test_core` tries other random key presses. They have found real bugs, so run a few seeds after changing `pages.c`.
- **Threads:** keys and knobs go into queues, the audio thread empties them, changes the song and plays it, and everyone else reads a published copy. Nothing may change the song from outside the audio thread. The top of `core/agar.h` has the details.
- **Saved songs** are plain text (`agar_save` in `core/song.c`). Unknown words are skipped and missing ones get their normal value, so old and new versions can open each other's songs. Never change the `id` of a parameter.
- **Grid script:** version 2 sends keys as key pressure instead of notes, so a synth that hears the grid by accident stays silent. Version 1 still works.

## Things that have confused people

- Notes on every key press: the Keys page was open. It plays on purpose. Tap Keys again to leave it.
- An update that doesn't show: AUM keeps a plugin loaded until AUM is closed completely. The window's last line shows the version that is running (from 0.1.10 on).
- No sound after reloading Agar: the connection from "Agar notes" to the synth is gone, or nothing is playing. Connecting alone makes no sound.
- "iii" blinking in AUM's MIDI list: the grid answers Agar once a second. It plays nothing.
- SideStore and AltStore on the same free Apple ID: SideStore started crashing once AltStore was installed. Use one of them.
