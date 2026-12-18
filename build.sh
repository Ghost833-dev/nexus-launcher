#!/usr/bin/env bash
set -euo pipefail

BUILD_TYPE="${1:-Debug}"
BUILD_DIR="${2:-build-$BUILD_TYPE}"

GENERATOR_ARGS=()
if command -v ninja >/dev/null 2>&1; then
  GENERATOR_ARGS=(-G Ninja)
fi

cmake -B "$BUILD_DIR" "${GENERATOR_ARGS[@]}" \
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

cmake --build "$BUILD_DIR" -j"$(nproc)"

if [[ "$BUILD_TYPE" == "Debug" ]]; then
  COMPILE_CMD="$BUILD_DIR/compile_commands.json"

  if [[ -f "$COMPILE_CMD" ]]; then
    if [[ "$OSTYPE" == "msys" || "$OSTYPE" == "cygwin" ]]; then
      cp "$COMPILE_CMD" compile_commands.json
      echo "Updated compile_commands.json in the root (copy for Windows)"
    else
      ln -sf "$COMPILE_CMD" compile_commands.json
      echo "Updated compile_commands.json in the root (symlink)"
    fi
  else
    echo "Warning: $COMPILE_CMD not found. CMake may have failed to generate it"
  fi
fi
