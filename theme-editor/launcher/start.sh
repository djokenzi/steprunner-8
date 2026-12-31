#!/bin/sh
# StepRunner-8 Theme Editor. MPC runs this when the tile is pressed (a launcher, MPC OS 3.11).
# It stops MPC, shows the chooser full screen, and starts MPC again however the chooser ends.
# Unsaved changes in the open project are lost, as with any restart of MPC.
D="${AZ0X_SCRIPT_SRCDIR:-$(cd "$(dirname "$0")" && pwd)}"
T=/tmp/sr8-theme-editor
LOG="$D/theme-editor.log"
( : > "$LOG" ) 2>/dev/null || LOG=/tmp/sr8-theme-editor.log
exec > "$LOG" 2>&1
echo "$(date) start, $(uname -m), $D"

mkdir -p "$T" || exit 1
if [ -f "$T/pid" ] && kill -0 "$(cat "$T/pid")" 2>/dev/null; then echo "already running"; exit 0; fi
echo $$ > "$T/pid"

# The program runs from /tmp: a drive can be mounted without permission to run programs.
case "$(uname -m)" in aarch64|arm64) B=themes_app-arm64 ;; *) B=themes_app-arm32 ;; esac
cp "$D/bin/$B" "$T/themes_app" && chmod 755 "$T/themes_app" || { echo "cannot copy the program"; rm -rf "${T:?}"; exit 1; }

# Everything is checked while MPC still runs. If this fails, MPC is not touched.
"$T/themes_app" "$D" --self-test || { rm -rf "${T:?}"; exit 1; }

STOPPED=0
finish() {
    trap - EXIT
    if [ "$STOPPED" = 1 ]; then sync; systemctl start acvs; echo "MPC started again ($?)"; fi
    rm -rf "${T:?}"
}
trap finish EXIT
trap 'exit 1' HUP INT TERM

sync
STOPPED=1
systemctl stop acvs || { echo "MPC could not be stopped"; exit 1; }
"$T/themes_app" "$D"
echo "$(date) chooser ended ($?)"
