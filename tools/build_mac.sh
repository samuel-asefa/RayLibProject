#!/bin/bash
# Builds the game on macOS for testing (school PCs use the Visual Studio project).
# Usage: RAYLIB_SRC=/path/to/raylib/src tools/build_mac.sh
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
: "${RAYLIB_SRC:?Set RAYLIB_SRC to the raylib/src folder that contains libraylib.a}"
clang++ -std=c++14 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
  -I"$RAYLIB_SRC" "$ROOT"/raylib_game/*.cpp "$RAYLIB_SRC/libraylib.a" \
  -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo -framework CoreAudio -framework AudioToolbox \
  -o "$ROOT/raylib_game/evolution_arena"
echo "Built $ROOT/raylib_game/evolution_arena"
