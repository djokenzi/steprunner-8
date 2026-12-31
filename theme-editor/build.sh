#!/bin/sh
# Builds the two programs into bin/ (static, no libraries). Needs: pip install ziglang.
cd "$(dirname "$0")" && mkdir -p bin && set -e
python3 -m ziglang cc -target arm-linux-musleabihf -mcpu=cortex_a17 -O3 -ffast-math -w -static -s -o bin/themes_app-arm32 src/themes_app.c -lm
python3 -m ziglang cc -target aarch64-linux-musl -O3 -ffast-math -w -static -s -o bin/themes_app-arm64 src/themes_app.c -lm
