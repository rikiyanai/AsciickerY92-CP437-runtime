#!/usr/bin/env bash
# Exercise the production XP loader and loose-item/block geometry boundary.
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -O1 -ffunction-sections -fdata-sections -c engine/tinfl.c -o "$out/tinfl.o"
c++ -O1 -std=c++20 -ffunction-sections -fdata-sections -Wl,--gc-sections \
  -I. -Iengine -Iengine/render tools/check_world_item_sources.cpp \
  engine/sprite.cpp engine/glyph_sidecar.cpp engine/glyph_manifest.cpp \
  engine/glyph_plane.cpp engine/glyph_coverage_lookup.cpp engine/glyph_compositor.cpp \
  engine/third_party/cjson/cJSON.c "$out/tinfl.o" -o "$out/check-world-items"
"$out/check-world-items" assets/sprites/item-witch-hat.xp \
  assets/sprites/item-witch-wand.xp assets/sprites/witch-broom.xp \
  assets/sprites/wolfie.xp assets/sprites/bigbee.xp
