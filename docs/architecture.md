# Architecture

```
Basecamp
├─ view (src/qml)                       draws; never holds an answer
│    Main ─ HomeScreen  maps to play and to get
│         └ GameScreen ─ StreetView (street.js)  the street
│                      └ GuessMap                the map
│      │ lost_on_logos.rep (Qt Remote Objects)
├─ backend (src/lost_on_logos_backend)  downloads, packs, the current game, scores
│      │ links lib/lol_core             map reader, pack builder, rules (no Qt)
│      │ modules().osm
└─ osm module (aegonmyy/logos-osm)      registry, Logos Storage, checksums
```

## From a map to a game pack

Country files are hundreds of megabytes and hold no index, so they are read once and turned into a pack of a few megabytes. The download is then deleted. `buildPack()` reads the file twice:

1. **Survey.** Counts nodes and named shops per ~450 m cell; collects settlements; notes which nodes the guess map's roads, rivers and borders use.
2. **Gather.** Keeps positions for the guess map and everything within 500 m of each candidate cell.

Candidates are the richest cells, taken in rounds over a grid of the country so that one well-mapped capital doesn't become the whole game. In each, the best point on a walkable street is chosen, and cells without enough buildings, signs or street names are dropped.

A pack is a folder:

- `pack.json`: the guess map, and the position of every spot
- `spot-<n>.json`: one scene in metres around the player, without coordinates

It is written next to its final place and swapped in, so a failed build never damages a map you already have.

## Keeping the answer secret

The backend owns the game. The view gets a scene with local coordinates only, and the true position only in the reply to a guess. Names of places within 25 km are replaced by dots when the pack is built. This stops accidental spoilers; somebody who opens `pack.json` can of course read it.

## Untrusted input

A map can be any file from disk. The PBF reader checks every length and index, limits block sizes to the format's own maximum, and is tested with damaged files under AddressSanitizer. Text from the map reaches the view only as canvas or plain text, colours only as `#rrggbb`. Pack ids from the view are checked, never used as paths.

## Falling back to Geofabrik

`fetch` in the osm module can fall back to Geofabrik itself, but it checks today's file against the registered checksum, which fails after a full download once Geofabrik has published a newer one. So the first attempt is storage only, and only after a storage node has sent the first bytes: osm retries a dead node for two minutes and can't be interrupted while one stays silent. If there is no such node, the backend reads Geofabrik's current `.md5` and calls `fetch` with that checksum, in a second session whose storage is in memory and empty, so osm goes to Geofabrik at once.

## Drawing

`street.js` is a painter's algorithm on a 2D canvas: ground first, then walls, trees and signs from far to near. It needs no GPU and no Qt Quick 3D, so it works wherever Basecamp does.
