#!/usr/bin/env bash
# Render the lightweight PS3 runtime UI on the PC using the baked raw assets.
# Useful to check live-element coordinates without booting a console/emulator.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="build-preview"
mkdir -p "$OUT"
gcc -O2 -std=gnu99 -Wall -Wextra -DPSCLOUD_PREVIEW \
    -Iinclude \
    source/ui.c source/font.c source/services.c source/preview_net.c source/pc_runtime_preview.c \
    -o "$OUT/pc_runtime_preview" $(pkg-config --cflags --libs cairo freetype2) -lm
"$OUT/pc_runtime_preview" "$OUT"
