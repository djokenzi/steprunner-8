# StepRunner-8: guide for an AI assistant (or a new developer)

StepRunner-8 is an 8-track, 64-step sequencer for Akai MPC standalone, built with the official
[MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk). Read `PROJECT_NOTES.md` first: it has the
design, the decisions and the version history. `PROJECT_HISTORY.md` holds the history of its predecessor, Trig Seq.

## The owner

- The owner, Marko (djokenzi), writes in Serbian. Answer in Serbian, concisely.
- He is new to git and GitHub. Give copy-paste commands, one at a time, and say where to run them.
- He commits and pushes himself.

## Layout

`src/` the plugin, `skin/` the screen's sources, `skins/` the generated screen (do not edit), `presets/`, `tests/`,
`docs/`, `theme-editor/` the launcher app.

## Setup and test

See README "Build from source". `./test.sh` runs the sequencer, LINK, print and preset tests and must print PASSED;
`tests/mpc.sh` runs the ARM build in a mock MPC under qemu.
Test memory scans as a 32-bit process under `setarch linux32 -R` too: the stack is then at the top of the address space.

## Releases

One GitHub release per version holds `StepRunner-8-<version>-mpc-sdk.zip` (the plugin folder, which the Open MPC catalog
converts) and the Theme Editor's zip. The Theme Editor accepts exactly one plugin version (`theme-editor/app/skin/version.txt`),
so it needs a release with every new plugin version. Its catalog entry pins the zip's address and sha256: a new version is a
pull request there. A published release and its tag are never changed.

## Rules

- **Parameters are append-only.**
  - A new parameter goes at the end of `gen_params.py`, at the end of the `P_...` enum (before `P_OWN_COUNT`) and into
    `KEYCHECK`.
  - A read-only parameter also goes into the `told[]` list in `setParameter` and the `effCanBeAutomated` exclusions.
  - Adding options to a read-only option parameter is fine. Never reorder or remove parameters.
- **Version bump**, all of these:
  - `plugin.json` `"version"`;
  - `PROJECT_NOTES.md`: the "Status:" line, and a new entry under "## History";
  - `docs/MANUAL.md`: the version line.
- **Saved projects must keep loading.** The chunk format is text lines, and new lines must be ignorable by older
  versions. Add a host test for every new behaviour in `tests/host_test.cpp`.
- **Skin preview without a device.** After `tools/build.py`, run the SDK's `tools/preview_ui.py plugins/StepRunner8 --file TUI.json`.
- **Skin RAM.** MPC decodes every skin picture when the window opens. Avoid many full-screen pictures (one per
  `when=` option adds up fast); share a background and put small pictures on top. `skin/build_skin.sh` runs `skin_dedupe.py`.
- **Docs.** All docs and code comments are in English. The manual is `docs/MANUAL.md`, with screenshots in
  `docs/manual/`.
- Do not mention or compare with other companies' sequencers in docs or UI.
