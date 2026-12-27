<p align="center"><img src="src/icons/icon.png" width="96" alt=""></p>

# Lost on Logos

You wake up in a street somewhere. Look around, walk a little, read the signs, then find yourself on the map.

A game for [Logos Basecamp](https://github.com/logos-co/logos-basecamp). The streets are real: they are drawn from OpenStreetMap data that [logos-osm](https://github.com/aegonmyy/logos-osm) distributes over Logos Storage and registers on the LEZ testnet. Once a map is on your computer, you play offline.

![A street in the game](docs/images/street.png)

## Playing

1. Choose a country and press **Get**. The map is downloaded, checked, and turned into up to 120 places to get lost in.
2. **Play**: five streets, up to 5,000 points each. Drag or use the arrow keys to look around; click the road, or press Up or W, to walk.
3. Click the map to place your pin, then **Guess here**.

**Daily** gives everyone with the same version of a map the same five streets each day. Your first try is the one that counts.

Names that would give the answer away (the town you are in and places within 25 km) are hidden on signs: "Commissariat de •••".

You can also play on any `.osm.pbf` file you already have, for example your own state from [Geofabrik](https://download.geofabrik.de).

## Installing

In Basecamp, add both catalogues under Settings, Package Repositories:

```
https://raw.githubusercontent.com/aegonmyy/logos-modules-release-base/main/logos-repo.json
https://apps.bristinborah.com/logos-repo.json
```

The first has the `osm` module this game needs; the second has **Lost on Logos**. Then install Lost on Logos.

## How it uses the osm module

Every call goes through `modules().osm.invokeOpJson` ([src/lost_on_logos_backend.cpp](src/lost_on_logos_backend.cpp)). The game only reads: no wallet, no hosting, no transactions.

| Operation | What for |
|---|---|
| `open` | a session of its own, with its own cache folder |
| `regions` | the list of regions |
| `lookup_bulk`, `sizes` | which are registered on chain, and how big they are |
| `lookup` | the CID and checksum of the chosen region |
| `fetch` (as a job), `job_status`, `cancel_job` | the download from Logos Storage, verified against the registered checksum |

If a region isn't registered, or no storage node is serving it, the game reads Geofabrik's published checksum and has the osm module fetch from Geofabrik and verify against that. The map's card always says where it came from.

## What it draws, and what it can't

OpenStreetMap has shapes and names, not photos, so this is a drawing: building footprints raised to their mapped height, roads, water, parks, trees, and the names of shops and streets. Where a building's height isn't mapped, it is estimated. Places with too little detail are left out.

Not drawn yet: buildings and lakes mapped as multipolygon relations, hills, and bridges at their height.

## Building

```sh
nix build .#lgx-portable     # result/*.lgx, for Basecamp's "install from file"
./scripts/test-core.sh       # the engine's unit tests
```

The app test plays the whole app, backend and interface, against the real osm library, with a local server in place of Logos Storage and Geofabrik:

```sh
pip install osmium && ./scripts/get-test-data.sh
OSM_LIB=$PWD/build/data/liblogos_osm.so MAP_FILE=$PWD/build/data/map.osm.pbf ./scripts/test-app.sh
```

Add `LIVE_REGION=china/henan` to use the real registry and network instead. How the pieces fit together is in [docs/architecture.md](docs/architecture.md).

| Variable | Overrides |
|---|---|
| `LOST_ON_LOGOS_REGISTRY` | the registry's program account |
| `LOST_ON_LOGOS_STORAGE` | the storage node to read from |
| `LOST_ON_LOGOS_GEOFABRIK` | the Geofabrik address |

## Roadmap

- [x] Generated street view, guess map, daily game
- [x] Maps through the osm module, or from a file
- [ ] Challenge a friend over Logos Delivery: same map, same streets
- [ ] Multipolygon buildings and lakes
- [ ] Windows and Android packages

## Licence

Code: [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE), at your option. Map data: © OpenStreetMap contributors, [ODbL](https://www.openstreetmap.org/copyright).

An independent community project, not made or endorsed by Logos, OpenStreetMap or Geofabrik.
