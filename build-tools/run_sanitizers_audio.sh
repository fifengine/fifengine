#!/usr/bin/env bash
# Builds and runs the audio C++ tests with AddressSanitizer + UBSan.
#
# Usage: build-tools/run_sanitizers_audio.sh [catch2 args...]

set -euo pipefail

cd "$(dirname "$0")/.."

PRESET="${PRESET:-clang22-x64-linux-dbg-san}"
BUILD_DIR="out/build/${PRESET}"

cmake --preset "${PRESET}"
cmake --build "${BUILD_DIR}" --target all_tests

export ALSOFT_DRIVERS="${ALSOFT_DRIVERS:-null}"
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-dummy}"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1:halt_on_error=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:print_stacktrace=1}"

"${BUILD_DIR}/tests/core_tests/all_tests" "[audio]" "$@"
