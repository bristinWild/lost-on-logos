#!/usr/bin/env python3
"""The coloured land behind the guess map, and the shapes of the map tiles.

    scripts/art/outlines.py <folder with the two Natural Earth files>

Natural Earth is public domain (github.com/nvkelso/natural-earth-vector, geojson/):
ne_10m_admin_0_countries_ind, whose borders follow India's official map, and
ne_10m_admin_1_states_provinces. Writes src/outlines/<region>.json, src/outlines/world.json and
build/shapes.json. Needs shapely.
"""
import json, math, os, sys
from shapely.geometry import shape, box, MultiPolygon
from shapely.ops import unary_union

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.join(here, "..", "..")
src = sys.argv[1]
read = lambda n: json.load(open(os.path.join(src, n + ".geojson")))["features"]
geo = lambda f: shape(f["geometry"]).buffer(0)
countries = {f["properties"]["NAME"]: geo(f) for f in read("ne_10m_admin_0_countries_ind")}
states = [f for f in read("ne_10m_admin_1_states_provinces") if f["geometry"]]


def part(term):
    if not term.startswith("@"):
        return countries[term]
    admin, names = term[1:].split(":")
    if names.startswith("geonunit="):
        got = [f for f in states if f["properties"]["admin"] == admin and f["properties"]["geonunit"] == names[9:]]
        assert got, term
    else:
        want = set(names.split(","))
        got = [f for f in states if f["properties"]["admin"] == admin and f["properties"]["name"] in want]
        assert {f["properties"]["name"] for f in got} == want, (term, want - {f["properties"]["name"] for f in got})
    return unary_union([geo(f) for f in got]).buffer(0.004).buffer(-0.004)


def polys(g):
    return [p for p in (g.geoms if hasattr(g, "geoms") else [g]) if p.geom_type == "Polygon" and not p.is_empty]


def rings(g, least):
    return [[c for x, y in p.exterior.coords for c in (round(x * 1000), round(y * 1000))] for p in polys(g) if p.area > least]


os.makedirs(os.path.join(root, "src/outlines"), exist_ok=True)
os.makedirs(os.path.join(root, "build"), exist_ok=True)
shapes, total = {}, 0
for line in open(os.path.join(here, "regions.txt")):
    path, what, *near = line.strip().split("|")
    if " - " in what:
        a, b = what.split(" - ")
        land = part(a).difference(part(b).buffer(0.02)).buffer(-0.03).buffer(0.04)
    else:
        land = unary_union([part(t) for t in what.split(" + ")])
    # Without far-away islands: they are not in the region's map file.
    parts = sorted(polys(land), key=lambda p: -p.area)
    main = parts[0]
    reach = float(near[0]) if near else max(3.0, math.sqrt(main.area) * 1.3)
    land = unary_union([p for p in parts if p.distance(main) < reach])
    w, s, e, n = land.bounds
    size = max(n - s, (e - w) * math.cos(math.radians((s + n) / 2)))
    land = land.simplify(size * 0.001)
    m = size * 0.35
    window = box(w - m * 1.6, s - m, e + m * 1.6, n + m)
    around = unary_union([c for c in countries.values() if c.intersects(window)]).intersection(window).simplify(size * 0.002)
    rid = path.replace("/", "_").replace("-", "_")
    out = {"land": rings(land, size * size * 2e-6), "around": rings(around, size * size * 2e-5)}
    f = os.path.join(root, "src/outlines", rid + ".json")
    json.dump(out, open(f, "w"), separators=(",", ":"))
    total += os.path.getsize(f)
    shapes[rid] = out["land"]
everywhere = unary_union(list(countries.values())).simplify(0.08)
f = os.path.join(root, "src/outlines/world.json")
json.dump({"land": [[round(v, -1) for v in r] for r in rings(everywhere, 0.03)]}, open(f, "w"), separators=(",", ":"))
total += os.path.getsize(f)
json.dump(shapes, open(os.path.join(root, "build/shapes.json"), "w"))
print(len(shapes), "regions,", total // 1000, "KB")
