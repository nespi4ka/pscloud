#!/usr/bin/env bash
# Bake the static 1280x720 screens used by the lightweight PS3 runtime.
# Writes data/ui_*.raw (big-endian XRGB) and docs/bake/ui_*.png (human preview).
# Needs gcc, cairo, freetype2 (same as the PC preview build).
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="build-preview"
mkdir -p "$OUT" data docs/bake
gcc -O2 -std=gnu99 -Wall -Wextra -DPSCLOUD_PREVIEW \
    -Iinclude \
    source/ui_static.c source/font.c source/services.c source/preview_net.c source/bake_assets.c \
    -o "$OUT/bake_ui" $(pkg-config --cflags --libs cairo freetype2) -lm
"$OUT/bake_ui" data docs/bake
ls -lh data/ui_*.raw
