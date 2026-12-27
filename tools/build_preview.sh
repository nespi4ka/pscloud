#!/usr/bin/env bash
# Build and run the PC preview renderer (Linux, needs gcc, cairo, freetype).
# This uses the full Cairo UI (source/ui_static.c) to show every screen with
# dynamic data filled in, for documentation and layout checks.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="${1:-build-preview}"
mkdir -p "$OUT"
gcc -O2 -std=gnu99 -Wall -Wextra -DPSCLOUD_PREVIEW \
    -Iinclude \
    source/ui_static.c source/font.c source/services.c source/preview_net.c source/pc_preview.c \
    -o "$OUT/pc_preview" $(pkg-config --cflags --libs cairo freetype2) -lm
"$OUT/pc_preview" "$OUT" "${2:-1280}" "${3:-720}"
