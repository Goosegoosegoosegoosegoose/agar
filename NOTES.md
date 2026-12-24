# Notes for whoever works on this next

The README explains how to install and play Petri. This file holds what the app is about, what was decided, what comes next and how to work on it.

## The core idea

A track is a rhythm and a few notes. Everything else reshapes those two. You can let the app make the pattern, draw it by hand, or do both on the same track, and you learn the scale while you play.

Three modes look at the same song:

| Mode | Key in row 8 | What it is for |
| --- | --- | --- |
| Euclid | 11 | Makes patterns: hits spread evenly over the steps, shaped by 15 parameters |
| Biblion | 12 | The piano roll: the same notes, one by one |
| Petri | 13 | Playing and learning: scales and intervals, the map (theory, exercises on the keys, on a staff and by ear, games) and Train (today's practice, courses, races) |

Judge a new feature by whether it serves this idea.

## Where it stands

- It runs in AUM on a real iPad with a real grid, installed through AltStore with a free Apple ID.
- 16 banks of 16 patterns (`core/patterns.c`), 7 tracks, a page for every parameter, rounds with settings of their own (Cycles), steps that play only in some rounds or only in a Fill (When), ties, Direction, Random, settings for single steps, mutes, Temp, Clear, Copy, Undo, Length, several tracks or steps at once, all tracks at once, saving with the AUM session.
- Recording into Biblion, with a count-in and with MPE (`core/record.c`). Curves can be drawn in the window.
- The window follows the grid in all three modes (`core/window.c`).
- Not tried on real hardware yet: Biblion, the map and its exercises, Train, the answers every key gives, the three mode keys, the note colors, recording, patterns, Cycles, When, Fill, ties, the note menu, Direction, Random and drawing curves.
- Never measured on the real iPad: the "reply" and "longest audio pause" numbers, and an hour of playing with the screen locked.

## Decisions

- **A plugin inside AUM,** not a web page or a separate app. The grid script decides nothing: it sends keys and shows colors.
- **7 tracks,** so all of them fit on the grid with the control row still there.
- **The three modes never move,** and the lit one is where you are. Every page is at most 2 presses from every other one; `tools/navigation.c` measures it.
- **Biblion lies next to Euclid,** because those two are changed most often. Petri is the third.
- **Help is a key on every page** (row 8, key 2, bright yellow) and the ? in the window. While it is open, keys are explained and do nothing. The texts are in `core/help.c`; `tests/test_help.c` fails if a lit key on any page has none.
- **The Values row is dark where it isn't about the open page:** on Patterns, Tempo, Length, and on parameter pages that have the same values on row 1. Velocity, Sustain and Pitch keep it.
- **A tap opens a parameter's page, a hold shows it on all tracks.** Until December 23 it was the other way round. The columns for all tracks made no sense for names like scales: some keys went one scale on, others did nothing. Only amounts have them now.
- **The window shows only what is on the grid's open page.** Dark keys are left out, every block of keys has the name Help has for it (`named_rows` in `core/window.c`), and one panel says what the page is set to (`core/about.c`). `tests/test_window.c` compares the two key by key, for every page.
- **The rhythm paper isn't in the app or the repository,** because its author holds the rights. The window gets it from the archive the first time and keeps the copy on that iPad (`plugin/AgarReader.m`). The Learn pages about it are our own words. The names of known rhythms are in `core/about.c`.
- **A scale moves only the notes that don't fit it, a root moves the whole track to the new key.** Petri says what moved, and plays the notes while the music is stopped. How far a root moves a track goes by the root's fixed place next to middle C (`agar_home`), not by the shortest way, so the same root always gives the same notes, whatever was tried in between. All notes go together: if one would leave the range of MIDI, the track lands an octave nearer. It is the same for a track without a scale (Chromatic), so leave drum tracks out when you change several at once. A round with a root of its own plays all its notes in that key; `moved` in the track says how far, so the notes the other rounds play come back exactly.
- **The window follows the grid:** the same 16 columns, the same order, and the grid's own color for each key.
- **Holding a note means one thing,** the note menu, in Euclid and Biblion, on the grid and in the window (`core/note.c`). It had four meanings before. A change is worked out from how the track was, so it can spread and be pulled back. For the whole track it goes into the track's own value, so hits that come later have it too. Pitch uses the step's Transpose as long as that reaches, so the step goes on following the track's notes.
- **Four colors for the parameters,** by what they are about (`HUE_*` in `core/agar.h`): rhythm teal, notes violet, feel orange, output gray. Before, each of the 16 had its own, so color named a key and grouped nothing. The second function on a page gets one neighboring color.
- **Dark means not usable now.** `tools/usable.c` tries every key on every page and lists the lit ones that do nothing: only values that are chosen already, and pictures. The notes on the Petri keys are the exception.
- **Green means a step has settings of its own,** in Euclid, Biblion and the note menu. A single note's own velocity doesn't count, or every recorded note would be green.
- **The Keys page is laid out in fourths,** F#1 at the bottom left if all eight rows were notes. Rows 1-6 are notes; the track row stays, because losing it was confusing.
- **A note's color says how far it is above the root,** in every scale, every chord, every lesson and every game (`agar_interval_color` in `core/theory.c`): root yellow, 3rds pink, 5ths light blue, 7ths green. 2nds, 4ths and 6ths share a dark blue. Sounding notes are white. The colors differ by hue, not only by brightness, because the user needs that. No note is special for its name: a C looks like any other note in its place.
- **The interval stands under each note name,** nearly as big as the name.
- **Four layouts, each with less help:** One position, Full scale, Chord notes, Root only. Five notes was the first one until December 2026; the user found One position enough. Ctrl shows the plain notes. In a saved song `lights` still counts from the old list, so 1 is One position and 0 is read as 1.
- **In Biblion only the root's rows have a color of their own.** There color means who made a note: orange is drawn, light blue comes from Euclid, green has settings of its own.
- **Recording:** a note is drawn when it has ended and its own step has gone by; drawn earlier, it would be heard twice. It goes to the nearest step and into the scale, and what you hear while playing is already in the scale. The timing within a step isn't kept.
- **MPE curves are written once and never changed.** Drawing one makes a new one. Notes hold only a number, so Undo and copies stay small. There are 383 curves of up to 96 points. MPE tracks have an output of their own, because they need all its channels.
- **How strong things are is tuned by ear:** Pace, Ramp and how Probability is shared out (top of `core/engine.c`), and how long a hold is (`HOLD_SECONDS` in `core/pages.c`, 0.34 s).
- **On purpose:** Pulses can be 0, a single tap keeps Temp, Mute, Clear and Ctrl on, the tempo comes from AUM.
- **No Accent.** There was one, a second way to change velocity by a shape over a few bars. It could hardly be heard and was taken out on December 23. Random has its key.
- **Patterns save themselves.** The one that plays is `song.p`, the others are in the library. Undo stays inside a pattern: a change of pattern empties it. An overwritten or cleared pattern has an Undo of its own, for one of them.
- **One round's values are put into the tracks while a key or knob works,** and taken out again (`agar_cycle_in`, `agar_cycle_out`), so the pages don't have to know about rounds. Whoever copies or replaces a whole track calls `agar_cycle_out` first. The engine plays `in_round(c, track, round)`, never the track itself.
- **Random is worked out, not stored:** from the track's seed, the step and the round. So it sounds the same from wherever the song starts, and the roll can show it.
- **The count-in plays on the track's own synth,** because the plugin is meant for synths. With AUM stopped it starts the song a few bars before its beginning, where nothing plays.
- **Prev and Next are keys 14 and 15 of row 8 in every mode, and key 16 belongs to the mode.** So Down lies right under Up, and Layout under Move. In Euclid it is Fill.
- **A place is not a step.** A track goes through its places in time, and `agar_step_at` says which step is there: another one if the track runs backwards. Swing, Phrase and the end of a pass go by the place, everything a step has for itself by the step.
- **Rounds and Fill are asked last,** in `agar_due`. The step stays a hit, so Pulses, Freeze and Biblion don't change, and Style doesn't count a pulse that is silent. `tests/test_when.c` works all of it out a second time and compares.
- **A tie is a setting of a step** (`AP_TIE`), and `agar_hit` is false there. So Pulses, Freeze, Biblion and the end of repeats need no rule of their own; `agar_struck` says what would be there without it. How long a note is held is worked out when it starts (`held` in `core/engine.c`), and for the screen by `agar_held`.
- **Fill isn't part of the song:** it isn't saved, and Undo leaves it alone.
- A step's own settings turn with the hits when Rotate moves them.
- **Names:** what people see says Petri. What identifies the plugin stays Agar: bundle ids, component `aumi agar Scnc`, the word `agar` in saved songs, this repository's address, the release's file names, `agar.lua`. Changing those breaks updates and saved sessions.

## The look

- `core/window.c` decides what the window shows and what a finger does, in plain C: a list of boxes, lines, arcs and words. `plugin/AgarBoard.m` only draws that list. `core/biblion.c` does the same for the roll, which lies on top of it. The theory pages and games are `plugin/AgarLearnView`.
- **Look at a page without an iPad:** `python3 tools/window.py out.png k124` draws the window after key 124 (Petri) was pressed. `tools/window.c` lists what else it can do.
- `plugin/AgarTheme` has the colors, letters and ornaments as plain functions, `plugin/AgarControls` the buttons and words. All of it follows Papyrus and Night by itself.
- The keys are not themed: they have the grid's colors. `tests/test_window.c` checks that their columns are the grid's, in seven window sizes.
- **Cinzel has no small letters.** Never use it for notes, intervals or chords: Bb, m3 and ii would read BB, M3 and II.
- **A heading font of the user's own** can be loaded by holding the word Petri in the window. No such font may be in the repository, a build, a release or a log. `AgarGreek` is the only place that knows which font it is.
- Only free, openly licensed material. The ornaments are drawn by code. The music symbols are outlines of the font Bravura (SIL Open Font License): `tools/glyphs.py` makes `core/glyphs.h` from them, and `core/glyphs-OFL.txt` has to stay with it.

## Next

1. **An Experimental section,** a place to try new ideas once the features above have been checked.
2. **Later:** a played chord that feeds a track, one track driving another, CC tracks, retrigger steps, free Division and Time, and one gesture that moves all tracks. Timing within a step for recorded notes. Playing patterns one after the other by themselves.

Small things left: "Agar notes" and "Agar grid lights" in AUM's MIDI list keep their names until the user agrees to connect them again. Some words on the keys are under 13 points at 900 x 620 (Velocity, Channel, Repeats).

## Working on it

- **Every push to `main` is a release.** GitHub tests it, builds it on a Mac, tries it in the iPad simulator and publishes version 0.1.(run number), which AltStore offers as an update. Changes to `.md` files alone don't start a build.
- It takes about 30 minutes on one of GitHub's Intel Macs. Push to a side branch first when the plugin's own files changed: it is built and tried there too, but not published. In December 2026 the others were so short that jobs were cancelled before they started. If that happens ("not acquired by Runner"), run the failed job again. Do the same if a single iPad test fails that has nothing to do with the change: some of those Macs are so slow that a window isn't drawn in time. The version number stays the same.
- **Look at the window** before trusting a change to it. The job log holds pictures of four pages as base64 JPEG, between `PICTURE window0.png` and `PICTURE END`, each line starting with `PIC:`.
- **Tests without an iPad:** `tests/run.sh` runs all of them, as GitHub does, or only the ones you name (`tests/run.sh test_core test_train`).

  ```
  tests/run.sh
  python3 tests/test_link.py        # needs: pip install lupa
  ```

  `SEED=5 tests/run.sh test_core` tries other random key presses. They have found real bugs, so run a few seeds after changing `pages.c`.
- `tools/pictures.py FOLDER` draws the manual's pictures from the real core. Run it again when keys or colors change.
- **Threads:** keys and knobs go into queues, the audio thread empties them, changes the song and plays it, and everyone else reads a published copy. Nothing may change the song from outside the audio thread. The top of `core/agar.h` has the details.
- **Saved songs** are plain text (`agar_save` in `core/song.c`). Unknown words are skipped and missing ones get their normal value, so old and new versions can open each other's songs. The patterns that don't play come after the first `end`, where older versions stop reading: they open the pattern that played. Never change the `id` of a parameter.
- **Grid script:** version 2 sends keys as key pressure instead of notes, so a synth that hears the grid by accident stays silent. Version 1 still works.
- How the piano roll works: `docs/biblion.md`. How the map, the theory pages, the exercises by ear and the games work: `docs/learn.md`.

## Things that have confused people

- Notes on every key press: Petri mode was open. It plays on purpose. Tap Euclid to leave it.
- An update that doesn't show: AUM keeps a plugin loaded until AUM is closed completely. The window's last line shows the version that is running.
- No sound after removing the plugin and adding it again: the connection from "Agar notes" to the synth is gone, or nothing is playing. Connecting alone makes no sound.
- "iii" blinking in AUM's MIDI list: the grid answers the plugin once a second. It plays nothing.

## Sounds (`core/sounds.c`, `dsp/`)

- **A track has a sound and eight settings,** as parameters like any other (`AP_SOUND` to `AP_LEVEL`). They belong to the track in its pattern, not to a round. Clear, Copy and a new pattern leave them alone, as they do with the channel.
- **What this Petri can play** is `agar_core.plays`: nothing (the MIDI plugin), the models (Petri with sounds) or also the page's own instruments. The Sound page shows only those. In the MIDI plugin it can be used too, and says that it isn't heard there.
- **Every message says whose it is:** `agar_core.from` is the track while `emit` is called. So two tracks on one channel can have two sounds.
- **Petri with sounds is a second component of the same extension** (type aumu, subtype agas) and the same class. A MIDI plugin can't have a sound in AUM, and changing its type would have broken every saved session. `AgarAudioUnit` sorts what the core and a keyboard play by frame and lets `dsp/voices.cc` play it. It starts with the last song any Petri saved or opened (`last song.txt` in the extension's own folder); `agar_restore_sounding` gives the tracks sounds.
- **One Petri at a time has the grid and the pads:** `sOwner` in `AgarLink.m`, the newest or the one whose window was opened last. It works because one process runs all of an extension's plugins for a host; if a host does it otherwise, both have it, as before.
- `dsp/plaits` and `dsp/stmlib` are open code by Emilie Gillet under the MIT license, so `dsp/LICENSE` has to stay with them, and `web/build.py` puts it into the page. Its maker asks that the products' names are not used for things made from it.
- Left out of it: three FM models, whose stored sounds came from another maker's instrument, and the recorded words of the speaking one, which came from a chip. Changed: `voice.h`, `voice.cc`, `resources.*` (no FM sounds), and `resonator.h`, `particle.h`, `filter.h`, which drop numbers near zero. Without that a ringing voice takes 25 times as long in a browser.
- `dsp/voices.cc` makes 20 voices of the one it has. `TRIM` there makes the models equally loud with the settings they begin with (`AGAR_SOUND`). After a change to those, measure again.
- In Xcode the headers of `dsp` stay out of the project: one is called `string.h`. `-DTEST` chooses plain C++ in place of ARM instructions.

## Lights on an instrument's pads (`core/pads.c`)

- An instrument with 8 rows of pads that takes colors as CC 20 (column), 21 (row) and 22 (color) and gives its settings as NRPNs (NRPN 299 asks for one). Its layout decides which pad plays which note, and a color belongs to a note, so every tuning works. Only pages that show certain keys (`exact`) are copied as a picture, when the pads are tuned like the grid. Color 0 gives a pad its own light back.
- The page in the browser asks all the time and follows a change by itself. **The plugin asks only when the lights are switched on:** the answers go to everything the instrument is connected to in AUM, and a synth could take an NRPN for a setting of its own.
- It was tried with the instrument's own open firmware, built for a computer: every tuning, both sizes, splits, left-handed. Not with a real one.

## Petri in the browser (`web/`)

- **It is the same core,** compiled to WebAssembly. `web/petri.c` is to the page what the Objective-C is to the iPad: touches and time go in, notes, lights and a picture come out. So a change to the core needs no work here, only a new build.
- `pen.js` is `plugin/AgarTheme.m` again, `petri.js` is the window, the lessons, MIDI and saving, `sound.js` the instruments, since there is no synth. `page.html` holds the page and its styles, `songs/` the songs it comes with. The number at the end of a song's file name is its tempo.
- The page is the host: Petri runs free, and the tempo is set below the window. `PLACES` in `petri.js` swaps the few sentences that speak of the iPad's host. A new one has to be added there; `web/test.mjs` finds it.
- Build: `python3 web/build.py OUT/index.html VERSION https://goosegoosegoosegoosegoose.github.io/Petri/`, test: `node web/test.mjs OUT/index.html`. The page lives in the repository Petri, branch `gh-pages`, as `index.html`. **After every release: build it, test it, push it there.** The browser version of the older Petri is `classic.html` there, and `ipad.html` still belongs to that one.
- The sound models run beside the page in an audio worklet (`voices.js`), or in the page where a browser has none. `sound.js` has the instruments that only the page has: they are `AGAR_SOUND` from Lyre on. Test: `python3 web/build.py --voices V.wasm`, then `node web/voices.test.mjs V.wasm`.
- Its letters are GFS Neohellenic (`web/fonts/`), under the SIL Open Font License, and the page says so in its first lines. They are wider than the plugin's, so the page is built with its own `AGAR_LETTER`.
