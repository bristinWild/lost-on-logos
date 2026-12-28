#!/usr/bin/env python3
"""Chooses the street photos of the game: src/photos/<region>.json.

Reads Panoramax's weekly export (https://docs.panoramax.fr/federated-catalog/
data_export/) rather than its API, which asks not to be searched area by area.
Only 360 degree photos under an open licence are taken, spread over the region.
No photo is downloaded here: the list holds where each one is, who took it and
under which licence.

    pip install duckdb
    ./scripts/photo-index.py                     # every region
    ./scripts/photo-index.py belgium switzerland
    PHOTO_EXPORT=file.parquet ...                # a local copy of the export
"""
import json, os, pathlib, sys, time, urllib.request

import duckdb

ROOT = pathlib.Path(__file__).resolve().parent.parent
EXPORT = os.environ.get("PHOTO_EXPORT", "https://api.panoramax.xyz/data/geoparquet/panoramax.parquet")
GEOFABRIK = os.environ.get("REGION_SHAPES", "https://download.geofabrik.de/index-v1.json")
AGENT = "LostOnLogos/0.2 (+https://github.com/bristinWild/lost-on-logos)"
# May be shown and shared with credit. Non-commercial licences are left out.
LICENCES = ("CC-BY-SA-4.0", "CC-BY-4.0", "CC0-1.0", "etalab-2.0")
WANTED, LEAST = 60, 15

# The regions of the osm module (logos-osm REGIONS) and their Geofabrik ids.
REGIONS = """germany france great-britain italy spain poland netherlands belgium switzerland austria
czech-republic sweden norway denmark finland portugal greece ireland-and-northern-ireland=ireland hungary romania
bulgaria ukraine belarus turkey canada mexico japan south-korea indonesia thailand vietnam
malaysia-singapore-brunei=malaysia philippines pakistan bangladesh iran australia brazil argentina colombia peru
chile south-africa egypt nigeria kenya morocco ethiopia us/california us/texas us/florida us/new-york us/washington
us/illinois us/georgia us/pennsylvania central-zone=india/central-zone eastern-zone=india/eastern-zone
north-eastern-zone=india/north-eastern-zone northern-zone=india/northern-zone southern-zone=india/southern-zone
western-zone=india/western-zone guangdong=china/guangdong jiangsu=china/jiangsu shandong=china/shandong
zhejiang=china/zhejiang sichuan=china/sichuan henan=china/henan""".split()


def shapes():
    with urllib.request.urlopen(urllib.request.Request(GEOFABRIK, headers={"User-Agent": AGENT}), timeout=120) as r:
        return {f["properties"]["id"]: f["geometry"] for f in json.load(r)["features"]}


def polygons(g):
    return [g["coordinates"]] if g["type"] == "Polygon" else g["coordinates"]


def inside(polys, x, y):
    def ring(r):
        hit, j = False, len(r) - 1
        for i in range(len(r)):
            (xi, yi), (xj, yj) = r[i][:2], r[j][:2]
            if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
                hit = not hit
            j = i
        return hit
    return any(ring(p[0]) and not any(ring(h) for h in p[1:]) for p in polys)


def spread(rows, n):
    """n rows, each as far as possible from those already chosen."""
    chosen, left = [rows[0]], rows[1:]
    far = [1e18] * len(left)
    while left and len(chosen) < n:
        c = chosen[-1]
        far = [min(f, (r["lon"] - c["lon"]) ** 2 * 0.5 + (r["lat"] - c["lat"]) ** 2) for f, r in zip(far, left)]
        i = max(range(len(left)), key=far.__getitem__)
        chosen.append(left.pop(i))
        far.pop(i)
    return chosen


def main():
    only = set(sys.argv[1:])
    db = duckdb.connect()
    db.execute("INSTALL httpfs; LOAD httpfs; SET http_retries = 8; SET preserve_insertion_order = false;")
    t = time.time()
    rows, groups = db.execute("SELECT num_rows, num_row_groups FROM parquet_file_metadata(?)", [EXPORT]).fetchone()
    print(f"export: {rows:,} photos in {groups} groups", flush=True)
    # The export is in beta: show its columns, for when they change.
    for name, kind, *_ in db.execute("DESCRIBE SELECT * FROM read_parquet(?)", [EXPORT]).fetchall():
        print(f"  {name}: {kind}")
    if "--columns" in sys.argv:
        print(db.execute("SELECT assets, providers, instance, bbox, \"pers:interior_orientation\" FROM read_parquet(?) LIMIT 1", [EXPORT]).fetchone())
        return
    # One pass over the few columns that matter, keeping 360 degree photos that
    # are sharp, open and taken by day; then at most one per ~1 km cell.
    marks = ",".join(f"'{l}'" for l in LICENCES)
    db.execute(f"""
        CREATE TABLE pano AS
        SELECT arg_min(p, hash(p.id)) AS p FROM (
            SELECT {{'id': id, 'lon': bbox.xmin, 'lat': bbox.ymin, 'licence': license, 'az': "view:azimuth",
                     'url': list_filter(assets, lambda a: list_contains(a.roles, 'data'))[1].href, 'by': list_last(providers).name, 'from': instance.name,
                     'bytes': "original_file:size", 'day': strftime(datetime, '%Y-%m-%d')}} AS p
            FROM read_parquet(?)
            WHERE "pers:interior_orientation".field_of_view = 360 AND license IN ({marks})
              AND "panoramax:horizontal_pixel_density" >= 14
              AND "original_file:size" BETWEEN 700000 AND 12000000
              AND (hour(datetime) + bbox.xmin / 15 + 24) % 24 BETWEEN 8.5 AND 17
              AND datetime > TIMESTAMP '2018-01-01')
        GROUP BY floor(p.lon * 80), floor(p.lat * 100)""", [EXPORT])
    n = db.execute("SELECT count(*) FROM pano").fetchone()[0]
    print(f"{n:,} usable 360 degree places, {time.time() - t:.0f} s", flush=True)
    shape = shapes()
    out = ROOT / "src/photos"
    out.mkdir(parents=True, exist_ok=True)
    for entry in REGIONS:
        gid, _, path = entry.partition("=")
        path = path or gid
        if only and path not in only:
            continue
        if gid not in shape:
            print(f"{path:28} no outline")
            continue
        polys = polygons(shape[gid])
        xs = [c[0] for p in polys for c in p[0]]
        ys = [c[1] for p in polys for c in p[0]]
        found = [r[0] for r in db.execute(
            "SELECT p FROM pano WHERE p.lon BETWEEN ? AND ? AND p.lat BETWEEN ? AND ? ORDER BY hash(p.id) LIMIT 20000",
            [min(xs), max(xs), min(ys), max(ys)]).fetchall()]
        found = [r for r in found if (r["url"] or "").startswith("https://") and inside(polys, r["lon"], r["lat"])]
        print(f"{path:28} {len(found):6} places", flush=True)
        if len(found) < LEAST:
            continue
        # Half spread out for variety, half where people take photos: towns.
        far = spread(found[:4000], WANTED // 2)
        ids = {r["id"] for r in far}
        picked = far + [r for r in found if r["id"] not in ids][: WANTED - len(far)]
        photos = [{"id": r["id"], "url": r["url"], "lat": round(r["lat"], 6), "lon": round(r["lon"], 6),
                   "az": int(r["az"] or 0), "by": r["by"] or r["from"], "licence": r["licence"], "from": r["from"],
                   "day": r["day"], "bytes": int(r["bytes"])} for r in picked]
        photos.sort(key=lambda r: r["id"])
        name = path.replace("/", "_").replace("-", "_") + ".json"
        (out / name).write_text(json.dumps({"region": path, "photos": photos}, ensure_ascii=False, indent=0) + "\n")


main()
