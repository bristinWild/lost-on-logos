#!/usr/bin/env bash
# Builds and runs the engine's unit tests. Needs CMake, zlib, nlohmann_json.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S lib/lol_core -B build/core -DCMAKE_BUILD_TYPE="${BUILD_TYPE:-Release}" ${CMAKE_ARGS:-}
cmake --build build/core -j
ctest --test-dir build/core --output-on-failure
