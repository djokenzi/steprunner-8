#!/usr/bin/env bash
# v2.1.0: StepRunner-8 as 32-bit ARM inside a mock MPC (needs arm-linux-gnueabihf-g++ and qemu-arm); with a copy of the MPC program: the lookup in it too.
set -euo pipefail
cd "$(dirname "$0")/.."; mkdir -p build/mock; G="arm-linux-gnueabihf-g++ -std=c++17 -w -Wno-psabi -Isrc -I${SDK:-../..}/framework"; R="timeout 580 qemu-arm -L /usr/arm-linux-gnueabihf"
# v2.11.1: the SDK's compiler, with the flags tools/build.py uses: its C++ library is not the MPC's, and only a test built like the plugin shows that
S="${SDK:-../..}"; Z="$S/.sdk-tools/zigenv/bin/python -m ziglang c++"; ZA="-target arm-linux-gnueabihf.2.31 -mcpu=cortex_a17 -std=c++17 -w -O2 -Isrc -I$S/framework"
if [ -n "${1:-}" ]; then $G -O1 -marm tests/mpc_real.cpp -o build/mock/real -lpthread -ldl; $R build/mock/real "$1"; $Z $ZA tests/clip_real.cpp -o build/mock/clip_real -lpthread -ldl; $R build/mock/clip_real "$1"; $G -O1 -marm -static tests/mpc_pads.cpp -o build/mock/pads -lpthread; $R build/mock/pads "$1" || true; fi
$G -O2 -fPIC -shared -DSTEPRUNNER_TEST src/steprunner8.cpp -o build/mock/sr.so -lpthread -ldl
$G -O1 -marm -rdynamic -fpermissive -fno-devirtualize tests/mpc_mock.cpp -o build/mock/mock -lpthread -ldl
i=0; for f in '0x5a31c207' '0x7ffffff5' '0'; do i=$((i+1)); $G -O1 -marm -rdynamic -fpermissive -fno-devirtualize -DMPCV='"3.10.1.12"' -DPADS="$f" -DCLIPS="$f" tests/mpc_mock.cpp -o build/mock/old$i -lpthread -ldl; done   # build 3: MPC OS 3.10.1, pads of an unknown device
rm -rf build/mock/presets; P="$(ls -d build/*/Presets 2>/dev/null | head -1)"; if [ -n "$P" ]; then python3 tests/unpack_presets.py "$S" "$P" build/mock/presets; export PRESETS="$PWD/build/mock/presets"; fi
SR8_KEEPPORT=1 $R build/mock/mock "$PWD/build/mock/sr.so"
for k in 1 2 3; do echo "MPC OS 3.10.1, unknown pads $k"; SR8_KEEPPORT=1 $R build/mock/old$k "$PWD/build/mock/sr.so"; done
for k in 1 2; do echo "our plugin wrapped in another object of the MPC (MPC Live), way $k"; WRAP=$k SR8_KEEPPORT=1 $R build/mock/mock "$PWD/build/mock/sr.so"; done
$Z $ZA -fPIC -shared -ffunction-sections -fdata-sections -Wl,--gc-sections -DSTEPRUNNER_TEST src/steprunner8.cpp -o build/mock/sr_sdk.so -lpthread -ldl; echo "the same, built like the plugin that is shipped"; SR8_KEEPPORT=1 $R build/mock/mock "$PWD/build/mock/sr_sdk.so"
[ -n "${SHIPPED:-}" ] && for f in build/*/VST/*arm32.so; do echo "$f"; $R build/mock/mock "$PWD/$f"; done
true
