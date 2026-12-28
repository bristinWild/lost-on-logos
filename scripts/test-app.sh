#!/usr/bin/env bash
# Runs the backend and the view against the real osm library, with a local
# server standing in for Logos Storage and Geofabrik.
#   LIVE_REGION=china/henan  use the real network and that region instead
#   OSM_LIB   liblogos_osm.so   MAP_FILE  a small .osm.pbf   SHOTS  (optional) folder
set -euo pipefail
cd "$(dirname "$0")/.."
: "${OSM_LIB:?path to liblogos_osm.so}" "${MAP_FILE:?path to a small .osm.pbf}"
cmake -S tests/app -B build/app -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build/app -j2
work="$(mktemp -d)"
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" QT_QUICK_BACKEND="${QT_QUICK_BACKEND:-software}" LOGOS_USER_DIR="$work/user" MAP_FILE OSM_LIB LOST_ON_LOGOS_OUTLINES="$PWD/src/outlines"
if [ -n "${LIVE_REGION:-}" ]; then # the real network instead of the local server
  export LOST_ON_LOGOS_PHOTOS="$PWD/src/photos"
  trap 'rm -rf "$work"' EXIT
  timeout 1800 build/app/app_test
  exit
fi
python3 tests/app/server.py "$MAP_FILE" "$work/registry.json" "$work/photos" > "$work/port" & server=$!
trap 'kill $server 2>/dev/null; rm -rf "$work"' EXIT
until [ -s "$work/port" ]; do sleep 0.1; done
export LOST_ON_LOGOS_STORAGE="http://127.0.0.1:$(cat "$work/port")" REGISTRY_JSON="$work/registry.json"
export LOST_ON_LOGOS_PHOTOS="$work/photos" LOST_ON_LOGOS_PANORAMAX="$LOST_ON_LOGOS_STORAGE"
export LOST_ON_LOGOS_GEOFABRIK="$LOST_ON_LOGOS_STORAGE"
unset http_proxy HTTP_PROXY https_proxy HTTPS_PROXY all_proxy ALL_PROXY
timeout 300 build/app/app_test
