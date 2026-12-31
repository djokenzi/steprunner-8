#!/bin/bash
# files_test.sh PROGRAM LAUNCHER_FOLDER PLUGIN_FOLDER : changing themes, own themes, faults, interrupted changes.
# Works in new folders under a temporary one and leaves them there.
set -u
P="$1"; Q="$3"; T=$(mktemp -d /tmp/sr8-files-test.XXXXXX) || exit 1; mkdir "$T/Launchers"; cp -r "$2" "$T/Launchers/app"; A="$T/Launchers/app"; MY="$T/Launchers/SR-8 My Themes"
n=0; bad=0; k=0; export ASAN_OPTIONS=detect_leaks=0; NF=$(cd "$Q/Plugin Skins" && find . -type f | wc -l)
ok() { n=$((n+1)); if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; bad=1; fi; }
clean() { [ "$(ls "$D" | sort | tr '\n' ,)" = "Plugin Skins,Presets,VST,plugin.json,version.xml," ]; }
is() { [ "$(head -n "${2:-1}" "$D/Plugin Skins/sr8-theme.txt" | tail -n 1)" = "$1" ] && clean; }
drive() { k=$((k+1)); R="${1:-$T/drive$k}"; export SR8_ROOTS="$R"; mkdir -p "$R/VST2 Plugins"; cp -r "$Q" "$R/VST2 Plugins/"; D="$R/VST2 Plugins/$(basename "$Q")"; }
app() { "$P" "$A" --apply "$1" 2>"$T/e"; }
whole() { python3 -I - "$D/Plugin Skins" "$Q/Plugin Skins" <<'Y'
import json,os,sys,re
from PIL import Image
a,b=sys.argv[1:]; s=open(a+"/TUI.json").read(); json.loads(s); want=set(re.findall(r'"([^"]+\.png)"',s)); have={f for f in os.listdir(a) if f.endswith("png")}
ok=want==have and open(a+"/Q-Links.json").read()==open(b+"/Q-Links.json").read()
f=lambda t:re.sub(r'"ff[0-9a-f]{6}"',"C",t); ok&=f(s)==f(open(b+"/TUI.json").read()) or len(json.loads(s)["pageData"]["tabs"])==3
for x in have: i=Image.open(a+"/"+x); i.load()
sys.exit(0 if ok else 1)
Y
}
drive; so=$(cd "$D" && find VST Presets *.* -type f -exec md5sum {} + | sort)
for t in Nightlight Harbour Ember Carbon Daylight Frost Paper Blossom Afterhours Rack Walnut Glass Borealis Daybreak Seraph Halo Plaza Mirage Abyss Chlorophyll Dune Laser; do app $t; ok "$t: every picture is there and opens, controls and Q-Links as shipped" "is $t && whole"; done
ok "the same number of files as shipped, plus the note" '[ $(cd "$D/Plugin Skins" && find . -type f | wc -l) = $((NF+1)) ]'
ok "plugin files and presets untouched" '[ "$so" = "$(cd "$D" && find VST Presets *.* -type f -exec md5sum {} + | sort)" ]'
"$P" "$A" --shot "$T/x.ppm" 1280 800 9 107 121 203 203 302 339 411 123 203 205 205 207 309 330 411 107 2>/dev/null
ok "Save writes the own theme next to the app" '[ -f "$MY/01.theme" ] && grep -q "from=Rack,Rack,Rack,Rack" "$MY/01.theme"'
printf 'SR8-THEME 1\nname=Icon\nfrom=Rack,Plaza,Rack,Rack\nstyle=-1,-1,-1,0,-1,-1,0,-1,-1,-1\ncolours=-,-,-,-,-,-,-,-,-,-,-,-\nicon=18,8,1,3,0,2\niconcolours=-,a0ff73,-,102030\n' > "$MY/09.theme"; app Icon; x=$(md5sum < "$D/Plugin Skins/browser_images/trackedit.png")
ok "own icon is written and the theme recognised" 'is "name=Icon" 2 && whole && { "$P" "$A" --apply NoSuch 2>"$T/e"; grep -q "in use: Icon" "$T/e"; }'
sed -i 's/^icon=18,/icon=Plaza,/' "$MY/09.theme"; app Icon; ok "the number for the icon's theme in 1.3.x means the same theme as its name now" '[ "$x" = "$(md5sum < "$D/Plugin Skins/browser_images/trackedit.png")" ]'
sed -i 's/^from=.*/from=Hairline,Hairline,Rack,Hairline/; s/^style=[-0-9]*,/style=20,/' "$MY/09.theme"; app Icon; ok "an own theme made of Hairline, with a new surface, still works" 'is "name=Icon" 2 && whole'
sed -i '/^icon/d' "$MY/09.theme"; app Icon; ok "a theme from before 1.3.0 loads and keeps the first icon" 'is "name=Icon" 2 && [ "$x" != "$(md5sum < "$D/Plugin Skins/browser_images/trackedit.png")" ]'; rm "$MY/09.theme"
app "My theme 1"; ok "own theme in use" 'is "name=My theme 1" 2 && whole'
ok "a saved theme has its icon written out" 'grep -Eq "^icon=-,[0-9]+,[0-9]+,[0-9]+,[0-9]+,[0-9]+$" "$MY/01.theme"'
"$P" "$A" --apply NoSuch 2>"$T/e"; ok "own theme is recognised as the one in use" 'grep -q "in use: My theme 1" "$T/e"'
printf 'SR8-THEME 1\nname=Bad\nfrom=Rack,Rack,Rack,Nope\nstyle=9,9\ncolours=zz\n' > "$MY/02.theme"; head -c 40 /dev/urandom > "$MY/03.theme"; : > "$MY/04.theme"
"$P" "$A" --apply NoSuch 2>"$T/e"; ok "damaged theme files are left out, the good one stays" 'grep -q "own themes: 1" "$T/e"'
"$P" "$A" --shot "$T/x.ppm" 1280 800 106 0 108 101 2>/dev/null; ok "one tap on Delete deletes nothing" '[ -f "$MY/01.theme" ]'
"$P" "$A" --shot "$T/x.ppm" 1280 800 106 0 108 108 2>/dev/null; ok "the second tap does" '[ ! -f "$MY/01.theme" ]'
drive; sed -i 's/"uid": *"SR-8"/"uid": "0x53522d38"/' "$D/plugin.json"; app Seraph; ok "a copy installed by the Open MPC installers (uid in hex) is found" 'grep -q 0x53522d38 "$D/plugin.json" && is Seraph && whole'
drive; "$P" "$A" --apply NoSuch 2>"$T/e"; ok "the shipped skin is recognised as Nightlight" 'grep -q "in use: Nightlight" "$T/e"'
app Rack; mv "$D/Plugin Skins" "$D/Plugin Skins.old"; mkdir "$D/Plugin Skins.new"; echo x > "$D/Plugin Skins.new/half"
app NoSuch; ok "power cut between the two renames: the old theme comes back" "is Rack"
cp -r "$D/Plugin Skins" "$D/Plugin Skins.old"; app NoSuch; ok "power cut before the clean-up: leftovers removed" "is Rack"
sed -i 's/"2.0.0"/"2.1.0"/' "$D/plugin.json"; app Glass; r=$?; ok "other plugin version: refused, theme kept" '[ $r = 1 ] && is Rack && grep -q "2.1.0" "$T/e"'
drive; app Rack; mv "$D/Presets" "$T/presets$k"; app Glass; r=$?; ok "the early test build that is also called 2.0.0: refused, theme kept" '[ $r = 1 ] && grep -qx Rack "$D/Plugin Skins/sr8-theme.txt" && grep -q "early test build" "$T/e"'
drive; app Paper; sed -i 's/^made=.*/made=1.4.1/' "$D/Plugin Skins/sr8-theme.txt"; "$P" "$A" --apply NoSuch 2>"$T/e"; ok "a theme written by 1.4.1 is recognised" 'grep -q "in use: Paper" "$T/e"'
drive; app Halo; printf 'Halo\n' > "$D/Plugin Skins/sr8-theme.txt"; "$P" "$A" --apply NoSuch 2>"$T/e"; ok "a note from 1.1.0 or 1.2.0 is not trusted" 'grep -q "in use: none of these" "$T/e"'
app Halo; ok "the same theme can be used again after that" 'is Halo && whole'
drive; X="$R/VST2 Plugins/Other - VST - X"; mkdir -p "$X/Plugin Skins"; echo '{"uid":"ABCD","version":"2.0.0"}' > "$X/plugin.json"
app Frost; ok "other plugins untouched" 'is Frost && [ -z "$(ls "$X/Plugin Skins")" ]'
mv "$D/Plugin Skins" "$T/moved"; app Ember; ok "works when Plugin Skins is missing" "is Ember"
S="$T/small"; mkdir "$S"
if mount -t tmpfs -o size=30m tmpfs "$S" 2>/dev/null; then
    drive "$S"; app Hairline; b=$(df --output=avail "$S" | tail -1); dd if=/dev/zero of="$S/fill" bs=1k count=$((b-2000)) 2>/dev/null
    app Walnut; r=$?; ok "drive full: refused, old theme kept, no leftovers" '[ $r = 1 ] && is Hairline && grep -q "drive is full" "$T/e"'
    mount -o remount,ro "$S"; app Paper; r=$?; ok "read-only drive: refused" '[ $r = 1 ] && is Hairline && grep -q "read-only" "$T/e"'; umount "$S"
else echo "skipped: cannot mount here"; fi
echo "$n checks"; exit $bad
