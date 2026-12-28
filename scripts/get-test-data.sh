#!/usr/bin/env bash
# Fetches what test-app.sh needs into build/data: the osm library this app is
# pinned to (flake.nix) and a few real, small OpenStreetMap extracts joined into
# one map (from GraphHopper's test files, © OpenStreetMap contributors, ODbL).
# Needs curl and Python with `pip install osmium`.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/data
rev="$(sed -n 's|.*aegonmyy/logos-osm/\([0-9a-f]*\)".*|\1|p' flake.nix)"
curl -fsSL --retry 5 --retry-all-errors "https://raw.githubusercontent.com/aegonmyy/logos-osm/$rev/module/vendor/x86_64-linux/liblogos_osm.so" -o build/data/liblogos_osm.so
for f in monaco north-bayreuth moscow berlin-siegessaeule campo-grande; do
  curl -fsSL --retry 5 --retry-all-errors "https://raw.githubusercontent.com/graphhopper/graphhopper/772ddedf264eea2f11d046e94c88236af807ee1c/core/files/$f.osm.gz" -o "build/data/$f.osm.gz"
done
python3 - <<'PY'
import glob, os, osmium
out = "build/data/map.osm.pbf"
if os.path.exists(out): os.remove(out)
r = osmium.MergeInputReader()
for f in sorted(glob.glob("build/data/*.osm.gz")): r.add_file(f)
w = osmium.SimpleWriter(out)
r.apply(w)
w.close()
print(out, os.path.getsize(out), "bytes")
PY
