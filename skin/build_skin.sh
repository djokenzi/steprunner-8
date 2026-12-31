#!/usr/bin/env bash
# Parameters, pictures and the MPC screen: writes ../src/params.h and ../skins/. Needs Chrome + Playwright (or run it in the
# mpc-vst-html-art Docker image). Usage: skin/build_skin.sh <mpc-vst-plugins checkout>
set -euo pipefail
MV="$(cd "${1:?mpc-vst-plugins checkout}" && pwd)"; cd "$(dirname "$0")"
if grep -q '^#EDIT-HIDDEN# ' layout.conf; then echo "layout.conf has lines hidden for Skin Studio: run ./skin_edit.sh show first" >&2; exit 1; fi
python3 gen_params.py; python3 gen_params_h.py "$MV"
# v2.0.1: the shipped look is a theme (default Nightlight, the owner's choice). THEME=Original is the look up to 2.0.0.
T="${THEME:-Nightlight}"
if [ "$T" = Original ]; then
  python3 "$MV/tools/gen_vst.py" vst.json; K="$(ls -d build/skin/*/"Plugin Skins")"; python3 knob_text.py "$K"; python3 skin_dedupe.py "$K"
else
  python3 themes/themes.py --knob-names "$MV" "$PWD/build/themes" "$T"; K="build/themes/$T/Plugin Skins"; cp "build/themes/$T/trackedit.png" ../browser_images/
fi
rm -rf ../skins; cp -r "$K" ../skins; ls ../skins | wc -l
