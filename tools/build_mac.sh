#!/bin/bash
# Builds the game on macOS for testing (school PCs use the Visual Studio project).
# Usage: RAYLIB_SRC=/path/to/raylib/src tools/build_mac.sh
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
: "${RAYLIB_SRC:?Set RAYLIB_SRC to the raylib/src folder that contains libraylib.a}"
OUT="$ROOT/raylib_game/tideline"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# Sound fix for recent macOS: the miniaudio inside this raylib version loads
# CoreAudio at runtime by a relative path that newer macOS refuses, so it falls
# back to a silent "Null" device. Rebuilding raudio.c with MA_NO_RUNTIME_LINKING
# links CoreAudio directly. This object replaces the archive's raudio.o (the
# linker only pulls archive members for symbols that are still missing).
clang -c "$RAYLIB_SRC/raudio.c" -o "$TMP/raudio.o" -std=c99 -O1 -w \
  -D_GNU_SOURCE -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 -DMA_NO_RUNTIME_LINKING \
  -I"$RAYLIB_SRC" -I"$RAYLIB_SRC/external/glfw/include"

clang++ -std=c++14 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-reorder \
  -I"$RAYLIB_SRC" "$ROOT"/raylib_game/*.cpp "$TMP/raudio.o" "$RAYLIB_SRC/libraylib.a" \
  -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo \
  -framework CoreAudio -framework AudioToolbox -framework CoreFoundation \
  -o "$OUT"
echo "Built $OUT"
