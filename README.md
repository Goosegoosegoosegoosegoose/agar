![Petri](docs/petri.png)

# Petri

Petri is a sequencer you play on a grid of 16 by 8 lit keys. It runs on the iPad, as a MIDI plugin (AUv3) in AUM, and plays your synths.

**[Play it in your browser](https://goosegoosegoosegoosegoose.github.io/Petri/)**, with a few sounds of its own. Nothing to install.

**The idea:** a track is a rhythm and a few notes, and everything else reshapes those two. You can let Petri make the pattern, draw it yourself, or do both on the same track. It teaches you the scale you are playing while you play it.

It has three modes, always on the same three keys:

- **Euclid** makes patterns. It spreads hits evenly over the steps, and 14 parameters shape them.
- **Biblion** is a piano roll of the same track. Change any note Euclid made, or draw your own.
- **Petri** is for playing and learning: scales, intervals, theory, ear training and games.

![Petri's window in AUM: the grid's keys with their names, on papyrus](https://github.com/Goosegoosegoosegoosegoose/agar/releases/latest/download/window.png)

The window shows the grid with a name on every key. It comes in Papyrus and in Night, for the stage. Tap the moon or the sun at the top right to change it.

The headings are in Cinzel. To use a font of your own, hold the word Petri at the top of the window and pick a .ttf or .otf file. It stays on your iPad. Hold the word again to change it or to go back.

In the files and in AUM's MIDI list it still goes by its first name, Agar: what grows in a Petri dish. That way updates and saved AUM sessions keep working.

## Install

### On the iPad (once)

1. On the Windows PC, install [AltServer and AltStore](https://faq.altstore.io/altstore-classic/how-to-install-altstore-windows). Use a spare Apple ID if you can.
2. In AltStore on the iPad, open **Sources**, tap **+** and paste:

   `https://github.com/Goosegoosegoosegoosegoose/agar/releases/latest/download/apps.json`

3. Install Petri from that source. If AltStore asks about app extensions, **keep** them: the plugin is one.

Later versions show up as an Update button. A free Apple ID needs a renewal every 7 days. AltStore tries that by itself while AltServer runs on a PC on the same Wi-Fi.

### On the grid

You need a FREEPOET Grid with the RGB firmware from the older Petri's repository (`FP-Grid-260826-rgb.uf2`), in iii mode.

1. If the older Petri (`petri.lua`) starts with the grid, run `first("idle.lua")` in diii, then unplug and replug.
2. Upload `grid/agar.lua`.
3. Run `first("agar.lua")`, then unplug and replug. One orange key blinks at the bottom right: it is waiting for the iPad.

To put a newer `agar.lua` on the grid, do the same three steps again. Older ones keep working.

To get the older Petri back: `first("petri.lua")`, then unplug and replug. Nothing of it is changed.

## Play

1. Plug the grid into the iPad's hub.
2. In AUM, add a MIDI track and pick **Petri**. The grid lights up by itself, and Petri's window shows the same keys with names on them.
3. In AUM's MIDI routing, connect **Agar notes** to a synth. Leave **Agar grid lights** alone; it is only a second way to reach the grid.
4. Press play in AUM. Track 1 starts with a small arpeggio in A minor.

### Petri with sounds

The app installs a second plugin, **Petri with sounds**. It is the same Petri, but an instrument: load it in an AUM audio channel, and it plays its tracks itself, without a synth. It still sends every note, so other synths can play along. A new one starts with the song of the Petri you saved or opened last, and every track gets a sound.

- **Sound** (row 7, key 8) opens the sounds of the chosen track: rows 1 and 2 have 22 of them, row 3 their settings, row 5 the values. The same sound again brings back the settings it came with. **MIDI** (row 1, key 1) means the track only sends notes.
- **Harmonics, Timbre and Morph** mean something else for every sound, and the window says what. **Decay** is how slowly it fades, **Hold** how much stays while a note is held, **Color** the end of the sound, **Blend** mixes in its second sound.
- On an MPE track every note bends by itself, pressure makes it louder and slide brighter.
- A keyboard that AUM connects to Petri with sounds plays the sound of the chosen track.

Use one of the two plugins, not both: only one Petri has the grid, the newest or the one whose window you opened last. The sound models are open code by Emilie Gillet, under the MIT license ([dsp/LICENSE](dsp/LICENSE)).

Track 1 plays on MIDI channel 1, track 2 on channel 2, and so on. To give each synth its own track, open the synth's MIDI connections in AUM and set the Channel filter at the bottom of the list.

### The keys

| Row | What it does |
| --- | --- |
| 1-4 | The steps of the chosen track. **Tap** to add or remove a hit. **Hold** a step for the note menu, see below. Hold several at once, or tap them with **Ctrl**, to change them together with rows 5 and 6 |
| 5 | 16 values for the chosen parameter. It is dark on pages that have no use for it |
| 6 | The parameters. **Tap** one to open its page, tap it again to go back to the steps. **Hold** one that is an amount, like Velocity, to see it on all 7 tracks: a column for each track, and its second function on the right |
| 7 | The 7 tracks on the left, a mute key for each on the right. **Hold** a track and tap others to change them together |
| 8 | Play, Help, Pattern, Temp, Mute, Clear, Ctrl, Length, Tempo, Undo, Euclid, Biblion, Petri, Prev, Next, and one that changes with the mode: Layout in Petri, Down in Biblion, Fill in Euclid |

### Help

**Help** is the bright yellow key in the bottom row (row 8, key 2), on every page. The **?** at the top of the window does the same.

- **Hold it** for a look, or **tap it** to keep it open. Tap it again to close it.
- The window shows the page you are on as a small picture, with a number on every block of keys, and says what each block does.
- While Help is open, **press any key on the grid**. The window tells you what it does, and nothing happens to your music. You can also tap a key in the picture.
- **Rows 5-7** and **Row 8** at the top right explain the keys that are the same on most pages.

### Colors

Row 6 has four colors, one for each group of parameters:

- **Rhythm** is teal: Steps, Pulses, Division, Cycles, Repeats, Time and When.
- **Notes** are violet: Voicing, Range, Pitch and Scale.
- **Feel** is orange: Velocity, Sustain, Random and Timing.
- **Output** is gray: Channel.

A parameter's page and its values have the color of its group. A second function has a color next to it: green, blue or yellow.

- **Dark** means it does nothing right now. With a step picked, the parameters it can't have for itself are dark. The one exception are the notes in Petri: dark ones still play.
- **Green** steps and notes have settings of their own. Clear and the step takes them away.
- **Prev and Next** are lit if there is a page that way, and white if the music is on it right now. The window shows which page it is, like 2/4.

### The three modes

Keys 11, 12 and 13 of the bottom row are the three modes: Euclid, Biblion and Petri. They are there on every page, and the lit one is where you are.

- **Euclid** makes the patterns: the steps, the parameters and everything on this page so far. Tap it from anywhere to get to the steps. Tap it again for all tracks: it shows all 7 tracks at once, on rows 1-7. Tap to add or remove a hit in any of them. Hold a key to open its track.
- **Petri** is for playing and for learning scales, on rows 1-6. The notes are laid out in fourths: a half step per key, a fourth per row. It plays the chosen track's channel, and row 7 still chooses the track. The scale is the track's own.
  - A note's color says how far it is above the root: root yellow, 3rd pink, 5th light blue, 7th green. The 2nd, 4th and 6th are dark blue. Notes outside the scale are dark, sounding ones white. Chords use the same colors, counted from the chord's root.
  - **Layout** steps through four pictures: one hand position, the full scale, only its chord notes (root, 3rd, 5th, 7th), and only the root. **Ctrl** shows the plain notes instead, like the white keys of a piano. **Move** (row 7, key 16) puts the hand position somewhere else. Under each note name stands its interval from the root. **Hold Layout** for the scales and the root; tap Petri to go back.
  - The window shows the circle of fifths, all 19 scales, the intervals, the half and whole steps and the chords of the key. It names the notes, intervals and chords you hold.
- **Biblion** is a piano roll for the chosen track, on rows 1-6. Tap to draw a note. **Hold** one for the note menu, see below. For its length, press it and tap further right in its row right away. Notes you drew are orange, notes from Pulses are light blue. **Freeze** turns the light blue ones into yours. **Up** and **Down** move through the notes, Prev and Next through the steps. Everything else works on drawn notes too. A tap on a light blue note makes it yours; the next tap takes it away.

### The note menu

Hold a note for a third of a second, in Euclid or Biblion, on the grid or in the window. In Euclid the menu is about everything on that step, in Biblion about that one note.

| Row | What it does |
| --- | --- |
| 1-4 | All steps of the track, up to four bars. The note you held is white, the others that change with it are pink. Tap another one to go to it |
| 5 | Values. For one note its own value, for more notes how much to add: 0 is key 8 |
| 6 | What to change: Velocity, Timing, Voicing, Pitch and the others a step can have for itself, on their usual keys. **Ctrl** shows the second ones, like Probability |
| 7 | How far it goes, see below. The mutes stay on the right |
| 8 | Play, Temp, Clear, Ctrl, Undo, Fill and the three modes |

- **Pitch** has octaves on keys 1-5 and scale steps on keys 8-16. They add up.
- **How far**, from near to far: **Note**, **Beat**, **Bar**, **Next bar** (from this note to the end of the next bar), **Next 3** (to the end of the next three), **Every bar** (the same place in every bar) and **Track**. What the track is too short for is dark.
- **Same pitch** (key 8) narrows any of them to the pitch of the note you hold. Tap it again for every pitch.
- **How far** can be chosen before or after the value. A change spreads, and tapping Note pulls it back. Velocity, Timing and Pitch are added to what each note has, so the differences stay. The others become the same for all.
- **Next bar** is nearly dark if there is none. On a track of one bar, tap it twice: the track plays its steps twice from then on, and the second half can be different.
- **Length:** in Biblion, Sustain is the note's length in steps.
- **Clear** and a setting: these notes are like the rest of the track again.
- **To leave:** change something while you hold the note, and letting go closes the menu. Otherwise it stays; tap the lit mode key. One Undo takes back everything you did in there.

### The window

It shows the page that is open on the grid and nothing else: the same rows, columns and colors. A key that is dark on the grid leaves its place empty here. Every group of keys has its name above it, and you can tap them here too.

The room that is left has one panel about the open page: a picture, what it is set to right now, and what it does. The Scale page has the circle of fifths there, the notes of the scale with their distance from the root, and the chord on each note. Notes the track plays have a white edge.

- **Euclid:** the steps on top, with their notes. Below them the values of the chosen parameter, and its panel with one or two knobs for the values in between. Drag a knob up or to the right. Tap the panel to open the parameter's page. **Patterns** at the top opens the patterns.
- **Biblion:** the grid's six rows of notes. Tap to draw, tap a hollow note to make it yours, tap your own to pick it and once more to remove it. Drag a note's end for its length. Drag the note itself to move it; start up or down if it is one step long. **Hold** it for the note menu. Below the roll is the note you picked, with buttons to move it, make it longer or take it away. Velocity, Rec and MPE are at the top.
- **Petri:** knobs for Scale and Root below the keys. Its tabs are Keys, the Map, Train, and Look up: Intervals (all 15, with their sound and their job) and Degrees (all 7, with their chords). **Show me on the keys** lights one up on the grid too.

### Recording an instrument

1. In AUM's MIDI routing, connect your keyboard or controller to **Petri**. Don't connect it to the synth as well, or you hear every note twice: Petri passes it on.
2. Choose the track. Then hold the **Biblion** key, or tap **Rec** in the window. The key blinks red.
3. Press Play and play. It counts a bar first, on the synth of that track, and the Rec key shows the beats that are left. When AUM is stopped and you press Petri's own Play key, the song starts after the count. When AUM plays, the music goes on while it counts. The **Tempo** key has the settings: no count or up to 4 bars, and with or without the click. Every note lands on its nearest step and is drawn when you let go. The track loops, so you can add more each time round. The Petri keys on the grid are recorded too.
4. Hold Biblion again to stop. One Undo takes back one round of the track.

Notes outside the track's scale go to the nearest note that is in it, and you hear that too. Choose the scale Chrom to keep every note. Notes are kept to the step: for finer timing use a smaller Division. A track has 64 steps at most, 4 bars of 16ths.

**Which instrument goes where:** tap Channel for its page. Row 1 is the channel the track plays on. Row 3 is the channel it records from. "Any in" takes everything while the track is shown. With a channel chosen, the track records that channel all the time, so two people can record two tracks at once.

**Lights on its pads:** if the instrument has pads that can be lit, and is connected by USB, the Channel page has a key **Pads** (row 4, key 5). Then the pads show the track's scale in the colors of Petri, white for the notes it plays, and what the pages and exercises of the map show. Petri asks the instrument for its layout when you switch the lights on. After a change of octave or tuning there, switch them off and on again.

**MPE:** turn on **MPE** in the Biblion window or on the Channel page (row 4, key 3). Then every note keeps its own bend, pressure and slide, and plays them back. The track then plays through its own output, **Agar MPE**: connect that to a synth in MPE mode, with the same bend range as your controller (usually 48). All MPE tracks share this one output and its 15 channels, so use one MPE synth.

**Drawing a curve:** a dotted line on a note shows how it is bent. Pick the note, then tap **Curve**. Choose Bend, Pressure or Slide and draw with a finger, from left to right. Every stroke is one Undo. **Flat** takes one of the three out, **Bend further** gives the bend more room: 2, 12 or 48 half steps up and down.

### Patterns and banks

Tap **Pattern** (row 8, key 3).

- Row 1 has the 16 patterns of a bank. Tap one to change to it. While music plays, it comes in on the next bar, exactly.
- Row 2 has the 16 banks.
- Row 4 says when a new pattern comes in: now, on the beat, or after 1 to 8 bars.

Nothing has to be saved: whatever you do in a pattern stays in it. A pattern that is still empty starts with the same channels and scales. Tap the one that plays to call a change off. Hold Pattern, choose one and let go, and you are back on the page you came from.

**Copy** (Ctrl and Clear) and **Clear** work on patterns too, and one Undo takes them back. **Temp** with an empty pattern: what you tried out becomes that pattern, and the old one is as it was before.

### Cycles: rounds that differ

Tap **Cycles** for its page. Row 1 is how many rounds the track has. Row 2 shows them; the white one plays. Tap a round, then change anything on any page: pulses, notes up or down, velocity. It counts for that round only, and the Cycles key blinks to remind you. Tap the round again, or **All** (row 4, key 1), to change every round again. Clear and a round makes it like the others. What you draw belongs to every round, and so do Steps, Division, Length and Channel.

### When a step plays: rounds and Fill

Tap **When** (row 6, key 16) for its page.

- **Rounds:** row 1 is how many rounds to count, row 2 which of them it plays in. "of 4" and then 4: only every fourth round. The white key is the round that plays now.
- **Fill:** row 3. **In Fill** plays only while Fill is on, **No Fill** only while it is off. **Fill** is the last key of row 8 in Euclid. Hold it for as long as you want the fill, or tap it on and off.
- **Row 4** has the steps. Tap the ones you mean, then choose above. With none picked, it counts for the whole track. Steps with a setting of their own are green. Clear and a step takes it away.

A step that is silent this time is dark, on the grid and in the window. Every step counts for itself: one can play every 3rd round and another every 4th.

### Ties

Tap **Sustain** for its page. Row 4 has a key for each step: tap one to tie it. A tied step doesn't play. It holds the note before it, so two ties make a note three steps long. In the last step the note lasts as long as Sustain says. Ties work on hits from Pulses and on notes you drew, over the end of the track and in every direction. They turn along with Rotate.

Tied steps are pink, like the long notes in Biblion. Tap one on the steps and it plays again. With **When**, a tie can hold in some rounds only: in the others the step is silent.

### Direction

Row 3 of the **Division** page: **Forward**, **Reverse** from the last step to the first, or **Ping-pong**, there and back. Each track has its own. With Cycles, a single round can run backwards. Notes are not turned round: each one still starts and then lasts, and swing stays where it was.

### Random

Tap **Random** for its page. Row 1 moves the notes along the scale, row 2 changes the velocity, row 3 the length. Every step gets its own amount and keeps it, so it is a part of the pattern: the roll shows it, and Freeze turns it into notes. **Drift** (row 4) says how often a step gets a new one. **New** (row 4, key 16) throws all of them again.

### Every key answers

You always see what a press did, on the grid and in the window:

| Answer | On the grid | In the window |
| --- | --- | --- |
| Changed | The keys that look different go back to their old look once, and then stay new | A card in the color of what you changed, with the old value and the new one |
| It was like that already | Only the white flash of the touch | A plain card says so |
| Not possible now | The key blinks red twice | A card with a red edge says what is in the way |
| It waits | What waits blinks slowly until it happens | A card stays that long |

If the change can't be seen on the open page, its parameter in row 6 and its track in row 7 blink instead.

### The map

The **Map**, in Petri mode, is where everything to learn and practice is. On the grid: hold Petri, from any page. Or tap it again when you are on its keys.

- **A subject is always the same two columns:** Notes, Intervals, Scales, Keys, Chords, Progressions, Solos, Rhythm.
- **Something to do is always the same row:** Theōria, Praxis, Onomazein, Synthesis, Akroāsthai, Paizein.
- **Train** (row 8, key 9) has today's practice, five courses and races. See below.

| Row | What it is |
| --- | --- |
| Theōria | 63 short pages, spelled for the key of your track. **Show me** lights an example on the grid and plays it |
| Praxis | Petri asks for a note, an interval, a chord note, a key: you press it |
| Onomazein | To name. Keys light up and you say what they are: notes, intervals, scales, keys, chords, numerals, modes, rhythms |
| Synthesis | Putting together. Petri gives a name, such as F#m7 or ii V I, and you play all of its notes. In Rhythm you tap its steps |
| Akroāsthai | To listen. Petri plays something and you say what it was. **Again** plays it once more |
| Paizein | To play. A game or more for every subject |

Onomazein, Synthesis and Akroāsthai have an exercise for every subject, and about 200 levels together. The games have 52 more, and Praxis for Solos and Rhythm 14. Two right answers in a row open the next level, until your first mistake. After that it takes five. Row 6 has the levels, and you can tap any of them.

**Staff** (row 6, keys 13 and 14) writes Onomazein and Synthesis as notes on a staff in the window, in four clefs. Off, they are lit keys. **Hear it**, next to it, plays what is asked.

| Game | Subject | How it goes |
| --- | --- | --- |
| Catch | Notes | Play the note it names before the lights in row 5 are out |
| Closest | Intervals | From the yellow key, press the nearest key with that note or interval, and go on from there |
| Fade | Scales | Play the scale while its lights go out. Six ways to play it |
| Round the circle | Keys | In 5ths or 4ths, against the clock |
| Pairs | Chords | Cards face down. Find the two chords that sound the same, or a name and its sound |
| Follow the chords | Progressions | Play over 16 progressions, the lights show the notes of each chord |
| Land on it | Progressions | When the chord changes, your first note has to be in it |
| Echo | Solos | Play the phrase back. Six kinds of phrases |
| Tap it back | Rhythm | Petri plays a bar, the next one is yours. In the last levels you find beat 1 |

A wrong answer by ear is played too, so you hear the difference, and then the question again. Petri remembers what you miss and asks it more often. The exercises by ear use the track you have chosen. If it plays drums, they take another one.

### Train

The **Train** tab says what to practice. On the grid: hold Petri, then row 8, key 9.

| Rows | What it is |
| --- | --- |
| 1 to 5 | Five courses, 16 days each, a key for every day: **First steps**, **Ear**, **Reading** (notes on a staff), **Harmony**, **Solos**. The brighter key is the next day. Days that are done are in full color. Nothing is locked |
| 6, keys 1 to 4 | **Today**: eight parts, about ten minutes. What you missed most, what you began and haven't done for a while, something new, and a game. A new plan every day |
| 6, keys 5 and 6 | **Mixed**: everything in the row Praxis, and most often what you miss |
| 6, keys 7 to 16 | **Races**: how many can you get right in 60 seconds? Notes, intervals, chords, keys, or all. The time starts with your first key, and only what is right at once counts |

A day has four to eight parts, and each part is something from the map with a number of questions. The next part opens by itself. Row 6 shows the parts, or the top of the window does: yellow is where you are, green is done, and you can tap any of them. **Next** skips a question. You can leave at any time: the day goes on where you stopped.

What you do in Train counts on the map as well. It also counts the days without a break.

**Look up**, the last tab, has every interval and every degree of your scale, each with its sound and its shape on the grid.

**The rhythm paper** is in Theōria, under Rhythm. Euclid's Pulses come from it: Godfried Toussaint, "The Euclidean Algorithm Generates Traditional Musical Rhythms", Bridges 2005, https://archive.bridgesmathart.org/2005/bridges2005-47.pdf

- **The full paper** opens on its first page, in the window. The first time it comes from the archive above, so the iPad has to be online. After that the iPad keeps its own copy. The paper isn't part of Petri and isn't in this repository.
- **Seven short pages** tell it in Petri's own words, with its rhythms to see and play, and the Steps, Pulses and Rotate that make them.
- **The Pulses page** names a rhythm when it is a known one, or says which Rotate turns it into one.

Temp, Mute, Clear and Ctrl work two ways: tap to switch them on and off, or hold them while you press something else. A tapped Clear switches itself off after one reset.

| Key | What it does |
| --- | --- |
| Play | Stops and restarts Petri while AUM plays. Runs Petri on its own when AUM is stopped |
| Temp | Change anything. Letting go, or tapping it again, brings everything back |
| Mute | Pick several tracks. They drop out or come back together when you let go or tap it again |
| Clear | Resets what you tap next: a value, a parameter, a step or a track. With a note on the Pitch page it keeps only that note. With Play it ends every note, for a synth that got stuck |
| Ctrl | The Values row shows the parameter's second function, such as Probability for Velocity. Steps: tap several to change them together. Pitch page: the Oct keys move the notes |
| Ctrl and Clear | Copy. Tap a track, a step or a parameter, then tap where it goes |
| Length | When the track starts over |
| Help | What every key of this page does |
| Pattern | The patterns, in 16 banks |
| Tempo | The beat, and the count before recording |
| Undo | Takes back the last 50 changes, one at a time |
| Prev, Next | Which 16 steps to show, for longer tracks. An octave down or up in Petri |

The song is saved with the AUM session.

### Not in yet

A played chord that feeds a track, one track that drives another, and CC tracks. Tempo is set in AUM.

How far Timing, Pace and Ramp go is a first guess. The numbers are at the top of `core/engine.c`.

### If something is off

**A synth plays when you press any key on the grid.** It hears the grid directly, besides Petri. Open AUM's MIDI matrix and remove every connection from the grid (its name has "iii" in it) to a synth; only **Agar notes** should go to synths. A synth app that is open outside AUM can listen to the grid too. The grid script from December 22 on can't cause this any more: its messages make no sound.

While AUM is stopped, the Pitch page plays the note or chord you pick, on purpose. The keys in Petri mode always play.

The last line of the window shows which version of Petri is running and the connection to the grid. In a small window it shows hints instead, unless the grid is missing. AUM keeps a plugin until you close AUM completely, so an update may still show the old number. "Reply" should be under 10 ms and "Longest audio pause" under 50 ms. If it says "Looking for the grid", it also lists the MIDI devices the iPad sees.

## How it is put together

| Folder | What |
| --- | --- |
| `core/` | The sequencer in plain C, without anything that needs an iPad: `song.c` tracks and parameters, `engine.c` notes and timing, `pages.c` keys and lights, `theory.c` scales and intervals, `agar.c` the link to the grid |
| `grid/` | `agar.lua`, the script for the grid |
| `plugin/` | The AUv3 plugin around the core: link to the grid, link to the host, the window. `AgarTheme` has its colors, letters and ornaments |
| `app/` | The small app that carries the plugin |
| `tests/` | Core and grid script tested together without hardware, and the plugin in the iPad simulator |
| `tools/` | `make_source.py` writes the list AltStore reads, `pictures.py` draws every page for the manual |
| `.github/workflows/` | Tests, builds and publishes on GitHub's computers |

The messages between the plugin and the grid are listed at the top of `core/agar.h`.

Plans, decisions and how to work on it: [NOTES.md](NOTES.md).

The letters are Cinzel and Patrick Hand, both under the SIL Open Font License (`plugin/fonts/`). The music symbols come from the font Bravura, under the same license (`core/glyphs.h`, `core/glyphs-OFL.txt`).
