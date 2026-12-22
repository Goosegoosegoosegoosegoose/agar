# Agar

A S.C.I.E.N.C.E. lab project. Agar is what grows inside the Petri dish.

Agar is a MIDI plugin (AUv3) for AUM on the iPad. It links a FREEPOET Grid to the iPad: key presses go in, colors come back. This first version is a test. It answers four questions before the real sequencer gets built:

1. Does a plugin built without a Mac of our own install and show up in AUM?
2. Can it light all 128 keys in different colors?
3. Do keys play notes through AUM without a noticeable delay?
4. Does the beat keep going when AUM is not on the screen?

## Install

### On the iPad (once)

1. On the Windows PC, install [AltServer and AltStore](https://faq.altstore.io/altstore-classic/how-to-install-altstore-windows). Use a spare Apple ID if you can.
2. In AltStore on the iPad, open **Sources**, tap **+** and paste:

   `https://github.com/Goosegoosegoosegoosegoose/agar/releases/latest/download/apps.json`

3. Install Agar from that source. If AltStore asks about app extensions, **keep** them: the plugin is one.

Later versions show up as an Update button. A free Apple ID needs a renewal every 7 days. AltStore tries that by itself while AltServer runs on a PC on the same Wi-Fi.

### On the grid

The grid needs the RGB firmware from the Petri repository (`FP-Grid-260826-rgb.uf2`) and has to be in iii mode.

1. If Petri starts with the grid, run `first("idle.lua")` in diii, then unplug and replug.
2. Upload `grid/agar.lua`.
3. Run `first("agar.lua")`, then unplug and replug. One orange key blinks at the bottom right: it is waiting for the iPad.

To get Petri back: `first("petri.lua")`, then unplug and replug. Nothing of Petri is changed.

## Try it

1. Plug the grid into the iPad's hub.
2. In AUM, add a MIDI track and pick **Agar**. The grid should fill with moving color.
3. In AUM's MIDI routing, connect **Agar notes** to a synth. Leave **Agar grid lights** alone; it is only a second way to reach the grid.
4. Press keys. They turn white and play A minor pentatonic.
5. Bottom row: the first key starts and stops a beat, the second changes the lights (moving rainbow, all colors at once, dark).
6. With the beat running, go to another app for a minute, then lock the screen for a minute.

Then open Agar in AUM and read the numbers at the top.

| Number | Good | Worth a look |
| --- | --- | --- |
| Grid reply | under 10 ms | over 20 ms |
| Longest audio pause | under 50 ms | over 200 ms |

If the top line stays on "Looking for the grid", the last line lists the MIDI devices the iPad sees.

## How it is put together

| Folder | What |
| --- | --- |
| `core/` | Everything that doesn't need an iPad, in plain C: keys, notes, beat, colors |
| `grid/` | `agar.lua`, the script for the grid |
| `plugin/` | The AUv3 plugin around the core: link to the grid, link to the host, the window |
| `app/` | The small app that carries the plugin |
| `tests/` | Core and grid script tested together without hardware, and the plugin in the iPad simulator |
| `.github/workflows/` | Tests, builds and publishes on GitHub's computers |

The messages between the plugin and the grid are listed at the top of `core/agar.h`.
