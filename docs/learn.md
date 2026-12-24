# The map: theory pages, exercises and games

## The map
The list of pages and games became a map: a subject in every two columns, something to do in every row. This part says how it is now; what follows below it was written for the first version, and the list and its keys there are gone.

| | Notes | Intervals | Scales | Keys | Chords | Progressions | Solos | Rhythm |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Theōria | pages | pages | pages | pages | pages | pages | pages | pages, the paper |
| Praxis | note | interval | degree | signature | chord note | numeral | a mode's own note | a place in the bar |
| Onomazein | note | interval | scale | signature | chord | numeral | mode | rhythm |
| Synthesis | written notes | intervals up and down | scale | its sharps | chord | progression | mode | rhythm |
| Akroāsthai | note | interval | scale | major or minor | chord | progression | mode | rhythm |
| Paizein | Catch | Closest | Fade | Round the circle | Pairs | Follow, Land on it | Echo | Tap it back |

- `core/map.c` has the table of what is built (`PLACES`), the progress of each field, and `agar_learn_lines`: the list beside a page or a game, for the iPad and the browser alike.
- `core/ear.c` has the exercises by ear. Each has its levels in one table: what can be asked, and how it is played.
- Key 9 in row 8 is Train on the map, Map on Train and on the lists, and Show me in everything else.

### Akroāsthai
In the code it is Hear.
- Answers are large fields with fixed places, so a hand learns them, or keys to play when the answer is a note. Fields appear with the level; they never move.
- Two right in a row: next level. After the first mistake it takes five (`slipped` in `agar_rank`). Row 6 has the levels (keys 1-12) and Again (keys 13-16).
- Wrong: the wrong one is played, then the question again. Wrong twice, or Show me: Petri tells it.
- Nothing on the grid or the pads may give the answer away. `tests/test_ear.c` checks that.
- It needs a sound with a clear pitch: `agar_sings` in `core/sounds.c`. If the chosen track has drums, `ear_track` takes another.
- `tests/test_ear.c` answers nearly 4,000 questions only from the notes that were sent, at every level of every subject.

### Onomazein and Synthesis
In the code they are Name and Build.
- `core/see.c`. The levels are two tables at its top: which answers there are, how many parts, and how it is shown.
- Every question is a list of written notes (`agar_learn.note`: letter, sharp or flat, octave). The grid lights them, the window writes them on a staff, and Hear it plays them, all from the same list.
- Roots are chosen so that nothing needs a double sharp or flat.
- Name: rows 1-3 show it, rows 4 and 5 have the answers. Build: rows 1-5 are keys, or the steps of a rhythm. Notes of a chord come in any order (`group`).
- After a right answer it plays, so the ear learns with the eye.
- A quick look goes dark after a moment. Hear it shows it once more.
- Staff (row 6, keys 13 and 14) is remembered for both. The staff is drawn in `core/staff.h` from the shapes in `core/glyphs.h`.
- `tests/test_see.c` solves 3,500 questions only from the lit keys, the written notes or the words, with tables of its own.

### Games
- `core/play.c`: Closest, Pairs, Tap it back, Land on it. Catch and Round the circle are questions of `core/see.c` with a time limit (`SEE_TIME`), and so are the two exercises of Praxis with levels (`LEARN_SEEK`).
- They have levels like the exercises (`rank`), but a whole round of some counts as one right answer (`run_wanted` in `core/ear.c`).
- The first question against the clock has no limit. Row 5 shows the time.
- Tap it back tries your taps with delays from -40 to 160 ms and takes the best one, because fingers, cables and speakers are late.
- In Land on it a chord counts from a quarter of a second before the change to half a second after it.
- Fade and Echo have six ways each, Follow has 16 progressions: `LIST_FADE`, `LIST_ECHO`, `LIST_CHORDS`.
- `tests/test_play.c` plays every game to the end, also badly.

### Train
`core/train.c`. The tab after the map: Today, five courses, Mixed and races.
- The courses are written down there as short codes, a line for each day: `P58 N0.1 G0.1` is page 58, Onomazein for notes at level 1, Catch at level 1. The letters are explained above the table.
- A day is a list of `agar_task`: what to open, at which level, how many questions. It stays on its level, also when right answers open the next one on the map.
- A turn is one question, phrase or run. `agar_train_turn` counts it before the next one is asked, and says whether something else comes now. So Next skips one, and pressed often enough it skips a part.
- `LEARN_DAY`, `LEARN_RACE` and `LEARN_PART` are no modes. They are what else `AGAR_DO_LEARN` can open: a day opens its parts one after the other with the ordinary modes.
- Today: up to four exercises with the most misses, then what was begun and waits longest, one that is new, and a game. The plan is kept until it is done or the date changes. The core has no calendar: the plugin and the page tell it the day (`agar_today`).
- A race is `LEARN_FIND` with a clock: rows 1-5 are keys, row 6 is the time. No question there needs more than one key.
- The state of a day travels with `agar_learn` (`day`, `task`, `turns`, `plan`), so the window and the grid can show it. Pages and games that fill all six rows get a bar on top of the window (`day_bar` in `core/window.c`).
- Remembered as text lines: `course`, `at`, `today`, `part`, `race`, `row`, `seen`. Older versions skip them.
- `tests/test_train.c` plays all 80 days to the end, 41 days of Today, and 15 races.

### Pages about notes
Chapter 9 in `core/lesson_pages.h`. The window draws them itself (`note_page` in `core/staff.h`), because their examples are written on a staff. There is room for 64 pages in `memory.read`, and all of it is used.

# The first version
Pages were the row Read then, and Praxis was called Find it.

## What it is
A new tab **Learn** in the window, and the same on the grid's Keys page.

- **57 theory pages in 9 chapters, and the paper that Euclid's Pulses come from** (steps and intervals, scales, keys, chords, chords of a key, progressions, soloing, rhythm, the rhythm paper), with 180 examples. Each example has **Show me**: it lights up on rows 1-6 and plays. Everything is written once and spelled for the chosen track's key. Minor keys have their own examples where they differ.
- **Four games**, all judged on the grid:
  - **Fade**: scale up and down. After a clean run two notes go dark, last the yellow root. A slip brings the last ones back.
  - **Find it**: notes, "every F#", intervals, chord notes, numerals, note names, key signatures, relative keys.
  - **Echo**: a phrase, only its first note lit. A missed note is lit when the phrase comes again.
  - **Follow the chords**: eight progressions per major or minor key, lights for each chord, next chord and beats left on the iPad.
- **Memory** of 62 things (intervals, notes, keys, note names, numerals), best times and streaks. Missed ones come up more often.

## How it is used on the grid
Only while the Keys page is open. Three keys that were dark there are cyan now:

| Key in row 8 | Name | What it does |
| --- | --- | --- |
| 2 | Learn | Opens the list. In a page or game: back to the list. In the list: closes |
| 3 | Next | Next example (then next page), next question, next phrase, next chords. In the list: go on where you were |
| 9 | Show me | Plays the example, the scale, the phrase again. Find it: shows the answer (counts as missed). Follow: Agar plays a line over the chords for one round |

The list takes rows 1-6: a key per page in rows 1-4 (two chapters per row, colored by topic), the four games in row 5, with a key for every kind they have: Fade 1-2, Find it 3-7, Echo 8, Follow 9-16. Row 6 has the chapter about the rhythm paper.
The mode key Petri switches between the keys and the list too, and held it opens the list from any page. Layout (key 16), Move (row 7, key 16), Oct and the track row keep their jobs. Layout also sets how much a game uses: one position, everything, chord notes, or only roots.
Opening something on the grid brings the Learn tab to the front. Closing it there brings the Grid tab back.

## Right and wrong on the grid
- Right: a **white wave** runs out from the key.
- Wrong: the key **flickers**, and the key that was meant **blinks white** until it is played.
- White that stands still in Find it is the note the question starts from, or keys already found.
- No note ever gets another color for this.

## Files
New: `core/learn.h`, `core/lessons.c`, `core/lesson_pages.h` (all texts), `core/practice.c`, `plugin/AgarLearnView.{h,m}`, `plugin/AgarMemory.{h,m}`, `tests/test_learn.c`.

## Hooks in existing files
| File | Hook | Why |
| --- | --- | --- |
| `core/agar.h` | includes `learn.h`; `agar_learn learn` in `agar_song` (96 bytes); `agar_practice practice` in `agar_core`; tags on those two structs; `taught` in `agar_voice`; prototypes of `agar_teach_scale` and `agar_practice_view` | state for the screen, private state, telling our notes from the track's |
| `core/theory.c` | `agar_teach` split: `agar_teach_scale` takes any scale and root | examples in other scales without touching the track |
| `core/engine.c` | a 4th kind of event in the render loop, `play_taught`, `end_taught`, `agar_practice_stop` when the grid is unplugged | our notes go the way of live notes, in order, and can all be ended |
| `core/pages.c` | one line each in `control`, `agar_pages_key`, `agar_pages_do`, `agar_pages_tick`, `agar_pages_loaded`, `agar_view`; `view_keys` leaves out the track's sounding notes while something of ours is open | |
| `plugin/AgarPane.h` | optional `wants:inFront:` | a tab can come to the front |
| `plugin/AgarViewController.m` | the pane in `Panes()`, the loop that asks `wants:inFront:` | |
| `plugin/AgarAudioUnit.m` | makes and stops `AgarMemory` | saved also when the window was never opened |
| `tests/AgarTests.m`, `tests/shim.c`, `build.yml` | two new tests, one function, one line | |

A trial merge with `main` 7629bf4 had no conflicts, and both core tests passed on the result.

## Decisions
- **Chord colors** are the scale colors, counted from the chord's root: root yellow, 3rd pink, 5th light blue, 7th green. The next root blinks one beat ahead.
- Fade: a slip takes back one stage, not all of them. All at once would send you to the start at nearly every try. The missed note then stays lit longest.
- The key of a mode, blues or pentatonic is the nearest major or minor one. "In major" and "in minor" pages use the relative pair, so the notes stay the chosen ones.
- The name Agar appears in the games' texts (`GAMES` in `core/practice.c`), in case it becomes Petri. The page texts don't use it.
- Rare spellings are the correct ones, with the everyday name behind: `C## (D)`.
- Games never change the key. After three clean runs in the dark Fade names the next key; you choose it on the circle.
- Follow keeps its chords on the track where it was started, so you can pick another track and solo on another synth.
- With something running, rhythm examples and chords start on a bar line, and get back to it when AUM jumps.
- What the games remember is in NSUserDefaults of the plugin, key `learn`, about 2 KB of text. Its item numbers must never change; add new ones at the end.

## Tests
`tests/test_learn.c`: every example in 12 keys and 19 scales is spelled right and stays on the grid; 70 of them are compared, note by note, with a table written by hand; every example really plays and ends; the rhythms equal what Steps, Pulses and Rotate make; Fade, Find it, Echo and Follow won and lost by playing; endings (page closed, song reopened, grid unplugged, all notes off); damaged memory; random keys, with the tracks unchanged. Run it with `SEED=n` for other keys.

`AgarTests.m`: the Learn tab in 900x620, 600x420, 744x1000 and 420x700 (pictures `zlearn0` to `zlearn6` in the job log), coming to the front and going back, and the memory surviving a new plugin. All passed on GitHub.

## Not tested, or not certain
- Nothing was heard on a real synth or played on a real grid. To judge by ear and hand: speeds of the examples, loudness of the chords in Follow, wave and flicker times (top of `core/practice.c`), and whether yellow, pink, light blue, green and dark blue are far enough apart on the LEDs.
- A mono synth can't play chords and solo at once. Start Follow on a poly synth, then tap another track.
- Two Agars in one session share the memory; the last one to save wins.
- The words for sound and mood of intervals and chords are a teacher's shorthand, not facts.

## Next
- "Your turn" after an example: the wave when you played it back.
- Bars per chord to choose (now one or two, by tempo).
- README: a short Learn section, and `window.png` could show this tab.
