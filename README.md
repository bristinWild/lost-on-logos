<p align="center"><img src="src/icons/icon.png" width="96" alt=""></p>

# Lost on Logos

You wake up in a street somewhere. Look around, walk a little, read the signs, then find yourself on the map.

A game for [Logos Basecamp](https://github.com/logos-co/logos-basecamp). The maps are OpenStreetMap data that [logos-osm](https://github.com/aegonmyy/logos-osm) distributes over Logos Storage and registers on the LEZ testnet. The streets are real 360° photos from [Panoramax](https://panoramax.fr) in 32 regions, or drawn from the map anywhere. Once they are on your computer, you play offline.

![The maps screen](docs/images/home.png)
![A drawn street in the game](docs/images/street.png)

## Playing

1. Choose a country and press **Get**. Regions **with real photos** are coloured islands and come first: up to 60 real 360° street photos (about 200 MB) come with the map. The others are line drawings, and you play on drawn streets.
2. The map is checked and turned into up to 120 places to get lost in. One bar shows the whole job.
3. **Play**: five streets, up to 5,000 points each. Drag or use the arrow keys to look around. On photos the wheel zooms; on drawn streets, click the road or press Up or W to walk.
4. Click the map to place your pin, then **Guess here**.

**Daily** gives everyone with the same version of a map the same five streets each day. Your first try is the one that counts.

On drawn streets, names that would give the answer away (the town you are in and places within 25 km) are hidden on signs: "Commissariat de •••". Photos are shown as they are, so a road sign may help you.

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
| `storage_status` | whether a storage node is up, before downloading |
| `fetch` (as a job), `job_status`, `cancel_job` | the download from Logos Storage, verified against the registered checksum |

If a region isn't registered, or no storage node is serving it, the game reads Geofabrik's published checksum and has the osm module fetch from Geofabrik and verify against that. The map's card always says where it came from.

## Photos

Panoramax is a federation of open photo servers run by OpenStreetMap communities, public bodies and individuals; anyone can run one. The game carries a list of chosen photos ([src/photos](src/photos)): 360° only, taken by day, under CC BY-SA 4.0, CC BY 4.0, CC0 or Licence Ouverte 2.0. The list is made from Panoramax's weekly export by [scripts/photo-index.py](scripts/photo-index.py), so nobody's server is searched.

- Photos are downloaded with a map, one at a time, straight from the server that hosts each one. Those servers see your IP address, as with any download. Nothing is contacted while you play.
- They are resized to 4096 x 2048 and saved again, which removes the camera's notes such as its position.
- The photographer, licence and server are shown with each answer, not before it, because a name can give the place away.
- Faces and number plates are blurred by Panoramax. To have a photo taken down, use the report button on its page there; the game skips photos that are gone.

There are none for India, most of Africa and much of Asia yet. Panoramax takes contributions from anyone.

## What it draws, and what it can't

OpenStreetMap has shapes and names, not photos, so this is a drawing: building footprints raised to their mapped height, roads, water, parks, trees, and the names of shops and streets. Where a building's height isn't mapped, it is estimated. Places with too little detail are left out.

Not drawn yet: buildings and lakes mapped as multipolygon relations, hills, and bridges at their height.

## How it looks

Only what the game draws is a cartoon. The street photos are shown as they were taken.

The islands are the regions' real shapes. The pictures in [src/qml/art](src/qml/art) are drawn by code: [scripts/art/outlines.py](scripts/art/outlines.py) cuts the shapes, [draw.js](scripts/art/draw.js) builds the toys and [render.py](scripts/art/render.py) saves them. The borders of India follow its official map.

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
| `LOST_ON_LOGOS_PHOTOS` | a folder with other photo lists |
| `LOST_ON_LOGOS_OUTLINES` | a folder with other map shapes |

## Roadmap

- [x] Generated street view, guess map, daily game
- [x] Maps through the osm module, or from a file
- [x] Real 360° photos from Panoramax
- [ ] Photo packs over Logos Storage, and ones made by the community
- [ ] Challenge a friend over Logos Delivery: same map, same streets
- [ ] Multipolygon buildings and lakes
- [ ] Windows and Android packages

## Licence

Code: [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE), at your option. Map data: © OpenStreetMap contributors, [ODbL](https://www.openstreetmap.org/copyright). Photos: their photographers, under the licence shown with each. Region shapes: [Natural Earth](https://www.naturalearthdata.com), public domain. Fonts: Lilita One and Nunito, [SIL OFL 1.1](src/qml/fonts).

An independent community project, not made or endorsed by Logos, OpenStreetMap or Geofabrik.
