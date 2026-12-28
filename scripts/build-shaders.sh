#!/usr/bin/env bash
# Compiles src/qml/shaders for every graphics API Qt uses (Metal, OpenGL,
# Vulkan, Direct3D). Use Qt 6.4's qsb: older Qt can't read newer files.
set -euo pipefail
cd "$(dirname "$0")/../src/qml/shaders"
"${QSB:-/usr/lib/qt6/bin/qsb}" --glsl "100es,120,150,300es" --hlsl 50 --msl 12 -o pano.frag.qsb pano.frag
