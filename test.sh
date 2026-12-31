#!/usr/bin/env bash
# Offline tests (x86, ASan/UBSan; no device, no ALSA). SDK = the MPC Plugin SDK (default ../..). Must end with PASSED.
set -euo pipefail
cd "$(dirname "$0")"; SDK="$(cd "${SDK:-../..}" && pwd)"; mkdir -p build/test; B="$PWD/build/test"
F="-g -std=c++17 -Wall -Wextra -Wno-unused-parameter -DSTEPRUNNER_TEST -Isrc -I$SDK/framework"
A="-O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined"
g++ $F $A src/steprunner8.cpp tests/host_test.cpp -o "$B/host_test" -lpthread -lm -ldl
(cd tests && "$B/host_test") > "$B/host_test.log" 2>&1 || { grep -E "FAIL|ERROR|runtime" "$B/host_test.log"; tail -5 "$B/host_test.log"; exit 1; }
tail -1 "$B/host_test.log"
if [ -f tests/link_test.cpp ]; then
  for n in one two; do mkdir -p "$B/$n/VST" "$B/$n/Plugin Skins"; cp tests/target/*.json "$B/$n/Plugin Skins/"; done
  g++ -g -O1 -std=c++17 -fPIC -shared -DTARGET_UID=0x54677431 -I"$SDK/framework" tests/target/target.cpp -o "$B/one/VST/one.so"
  g++ -g -O1 -std=c++17 -fPIC -shared -DTARGET_UID=0x54677432 -I"$SDK/framework" tests/target/target.cpp -o "$B/two/VST/two.so"
  g++ $F -O1 src/steprunner8.cpp tests/link_test.cpp -o "$B/link_test" -lpthread -lm -ldl
  "$B/link_test" "$B/one/VST/one.so" "$B/two/VST/two.so"
fi
g++ $F $A -w tests/print_test.cpp -o "$B/print_test" -lpthread -lm -ldl; "$B/print_test"
P="$(ls -d build/*/Presets 2>/dev/null | head -1 || true)"; if [ -n "$P" ]; then python3 tests/unpack_presets.py "$SDK" "$P" "$B/presets"; g++ $F $A -w tests/preset_test.cpp -o "$B/preset_test" -lpthread -lm -ldl; ASAN_OPTIONS=detect_leaks=0 "$B/preset_test" "$B/presets" "$P" | tail -1; fi
echo PASSED
