# StepRunner-8

An 8-track, 64-step sequencer for Akai MPC standalone, with a native MPC screen. It makes no sound of its own: it plays a
drum program, DrumSynth or another plugin, and moves their parameters step by step.

Version 2 is built with the official MPC Plugin SDK. **Tested on an MPC Live (first generation) with MPC OS 3.11.**

[![Watch the StepRunner-8 video on YouTube](docs/screenshots/video.png)](https://youtu.be/BpxI2Xapxe0)

**[Watch the video](https://youtu.be/BpxI2Xapxe0)** (1:39): SCAN, presets, step locks, Euclidean, PERFORM, PRINT and the Theme Editor.

## New in version 2

- **No MIDI mapping.** Tap SCAN on the new SETUP tab, choose what to play and tap the parameters you want to sequence.
  Notes and parameter changes go straight to that drum program or plugin, with no MIDI port and no MIDI Learn.
- **Pads.** StepRunner-8's track gets a drum pad layout. Pads 1-8 play and select T1-T8.
- **Recording.** Press REC or OVERDUB on the MPC and play: the hits go into the pattern.
- **PRINT** turns a pattern into an MPC clip, or writes it into the arrangement.
- **Presets.** Default maps for drum programs and DrumSynth, and 32 genre patterns.
- **New look, and a [Theme Editor](docs/THEME-EDITOR.md)** that runs on the MPC, with 22 themes and your own.
- **No SSH and no root access needed:** copy one folder to a drive.

![The SETUP tab](docs/screenshots/setup.png)

## Features

- 8 tracks × 64 steps (4 pages of 16)
- Per track: length, speed (1/8x … 2x), direction (FWD / BWD / FBWD / BFWD), note, velocity, gate, probability, mute
- Per step: step conditions (1ST, A:B, FILL, PRE, NEI …), probability, velocity / length / pan locks, eight parameter
  locks (CC 1-8), micro-timing and ratchets
- After a locked step the parameter goes back to its own value
- Two Euclidean generators per track, random generators for trigs and every lock
- 8 patterns (cue the next one while playing), pattern length, shuffle, copy / paste of steps, pages, tracks and patterns
- PERFORM tab: mutes, live effects (loops, fill, build, echo, ghost notes, fade out …), PERFORM ALL offsets and 8 STATE
  slots per pattern that recall the whole sequencer
- Undo / redo

![The PERFORM tab](docs/screenshots/perform.png)

## Requirements

| | |
|---|---|
| MPC OS | 3.10.1 or later. 3.11 is recommended, and the Theme Editor needs it. |
| Tested | MPC Live (first generation), MPC OS 3.11.0.12 |
| Direct control of the MPC's own tracks, pads, recording, PRINT | 32-bit MPCs with MPC OS 3.10.1.12 or 3.11.0.12 |
| Not tested | MPC OS 3.10.1 and the 64-bit build |

On other MPC OS versions and on 64-bit models StepRunner-8 leaves the MPC's own tracks alone. There it still
sequences, links to plugins from the `VST2 Plugins` folder, and sends its notes through a MIDI port named StepRunner-8.

## Install

1. Download `StepRunner-8-2.0.0-mpc-sdk.zip` from [Releases](../../releases) and unzip it.
2. Remove an older StepRunner-8 from the MPC first: it has the same plugin id.
3. Copy the folder `djokenzi - VST - StepRunner-8` into a folder named `VST2 Plugins` at the top of a drive (SD card, USB
   drive or the internal drive).
4. On the MPC open *Preferences → Enhancements* and turn on **Enable Enhancements** and **External Plugin Support**.
5. Restart the MPC.

### Theme Editor (optional, MPC OS 3.11)

Download `SR-8-Theme-Editor-1.0.0-launcher.zip`, copy its folder into `Launchers` on a drive and open it from the mode
menu. **Save your project first:** MPC restarts. See the [Theme Editor guide](docs/THEME-EDITOR.md).

![The Theme Editor](docs/theme-editor/ready.png)

## Quick start

1. Put a drum program or DrumSynth on a track.
2. Load StepRunner-8 on a plugin track, open its **SETUP** tab and tap **SCAN**.
3. Choose your drum track with the PLUGIN arrows, if it is not chosen already.
4. Load a preset from *Default Maps*, *Drum Program* or *Drum Synth*, or tap steps on the **PROGRAM** tab.
5. Press play. StepRunner-8 follows the MPC's tempo and transport.

**The [manual](docs/MANUAL.md) explains every screen.**

## Coming from version 1.x

- Projects made with 1.x are meant to open in 2.0, because the plugin id and the saved format are the same. Keep a copy
  of the project all the same.
- CREATE DEFAULT MAP, FETCH NOTES and FETCH CC VALUES are gone. The SETUP tab and the *Default Maps* presets replace them.
- The demo videos ([StepRunner-8](https://youtu.be/jZ22XHM5tb0), [Mapper](https://www.youtube.com/watch?v=wTp898KZE78)),
  the browser [MPC Mapper](https://djokenzi.github.io/steprunner-8/mpcmap.html) ([guide](docs/MAPPER.md)) and the demo
  projects are for 1.x. Version 1.2.0 stays on the [Releases](../../releases) page for older MPC OS versions.

## Build from source

Put this folder in `plugins/` of a checkout of the [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) (made with SDK 1.2):

```sh
./test.sh                                       # offline tests, must print PASSED
python3 ../../tools/build.py .                  # both ARM builds and the plugin folder in build/
python3 presets/make.py ../.. "build/djokenzi - VST - StepRunner-8"   # the presets
python3 ../../tools/package.py .                # a zip in dist/
theme-editor/build.sh && theme-editor/pack.py   # the Theme Editor (needs: pip install ziglang)
```

Developer notes are in `PROJECT_NOTES.md`; the history of its predecessor, Trig Seq, is in `PROJECT_HISTORY.md`.

## License

MIT, see [LICENSE](LICENSE). `src/alsa_out.h`, `src/mpc_ids.inc` and the parameter interface in `src/mpc_tracks.h` come
from [biomassa/mpc-plugins](https://github.com/biomassa/mpc-plugins) (MIT, (c) 2026 Amos Troitski), `src/popup.h` from
[sd88me/mpc-vst-plugins](https://github.com/sd88me/mpc-vst-plugins) (MIT, (c) 2026 sd88me). Fonts in the themes: SIL Open
Font License. Community software, not affiliated with or endorsed by Akai Professional.

## Support

StepRunner-8 is free and developed in my spare time. If it's earned a place in your MPC workflow and you enjoy using it, a small donation helps keep new features coming.

[![Donate with PayPal](https://img.shields.io/badge/Donate-PayPal-00457C?style=for-the-badge&logo=paypal&logoColor=white)](https://www.paypal.com/ncp/payment/PP5SH6BWF8WW8)
