# StepRunner-8 Theme Editor

Version 1.0.0, for StepRunner-8 2.0.0 · tested on an MPC Live (first generation)

The Theme Editor changes how StepRunner-8 looks. It is a launcher app: it runs on the MPC itself, full screen. Choose
one of 22 ready themes, or build your own and keep up to 13 of them.

![The Theme Editor](theme-editor/ready.png)

> **Save your project before you press the tile.** The MPC software closes at once, without asking, and starts again
> when you leave the app. Changes you have not saved are lost.

## Requirements

- MPC OS **3.11** or later (older versions have no launcher apps).
- **StepRunner-8 2.0.0**. The app checks the version and does not touch any other.

## Install

1. Download `SR-8-Theme-Editor-1.0.0-launcher.zip` from the [Releases](https://github.com/djokenzi/steprunner-8/releases) page and unzip it.
2. Copy the folder `sr-8-theme-editor` into a folder named `Launchers` at the top of a drive (SD card, USB drive or the
   internal drive). Create `Launchers` if it does not exist.
3. On the MPC open *Preferences → Enhancements*, turn on **Enable Enhancements** and make sure **Launchers** is ticked.
4. Open the mode menu and go to the page after the last page of modes. Press **SR-8 THEME EDITOR**.

## Ready themes

1. Tap a theme. The picture shows StepRunner-8 in it.
2. Tap **PATTERN**, **STEP**, **TRACK**, **EUCLIDIAN** or **PERFORM** (or the picture) to see the other screens.
3. Tap **Use this theme**. The app writes the theme and MPC starts again. **Back to MPC** changes nothing.

The theme you use now is marked **IN USE**.

| Dark | Light | Hardware look | Painted |
|---|---|---|---|
| Nightlight (the default), Harbour, Ember, Carbon, Afterhours | Daylight, Frost, Paper, Blossom | Rack, Walnut, Glass | Borealis, Daybreak, Seraph, Halo, Plaza, Mirage, Abyss, Chlorophyll, Dune, Laser |

![The PERFORM tab in Seraph](theme-editor/perform.png)

## Your own themes

Choose a ready theme and tap **Make my own**, or tap **MINE** and **+ New**. A theme has five parts, and each can start
from any ready theme:

| Part | What you can change |
|---|---|
| **BACKGROUND** | 24 surfaces and the colours of page, panels and text |
| **BUTTONS** | Style, corners, lettering, and the colours of the edit modes |
| **STEPS** | Style, corners and colours of the 16 steps |
| **KNOBS** | Body, ring and pointer (1080 combinations) and their colours |
| **ICON** | The picture on the MPC's TRACK EDIT button: symbol, shape, back and colours |

![Building a knob](theme-editor/editor.png)

Tap a colour to open the colour screen: 56 ready colours, or HUE, SATURATION and BRIGHTNESS for any other.
**As in theme** goes back to the colour the part came with. Text is adjusted automatically so that it stays readable.

![The colour screen](theme-editor/colour.png)

- **Save** keeps the theme under MINE. **Save and use** also starts MPC with it. **Cancel** throws the changes away.
- Themes are named *My theme 1*, *My theme 2* and so on. They are small text files in `Launchers/SR-8 My Themes`, next to
  the app. They stay when you update the app, and you can copy them to another MPC.

![Designing the icon](theme-editor/icon.png)

## Good to know

- After 3 minutes without a touch (15 in the editor) the app goes back to MPC. Unsaved theme changes are then lost.
- Installing StepRunner-8 again brings back Nightlight. Choose your theme once more in the app.
- If StepRunner-8 is on several drives, every copy gets the theme.
- The app only changes the `Plugin Skins` folder inside StepRunner-8. Patterns, presets and projects are not touched.
- If something goes wrong, look at `theme-editor.log` in the app's folder.

## Remove

Choose **Nightlight** if you want the original look back. Then delete `sr-8-theme-editor` from `Launchers`, and
`SR-8 My Themes` too if you do not want to keep your own themes.

---

Community software, MIT licensed, not affiliated with or endorsed by Akai Professional. Fonts: SIL Open Font License.
