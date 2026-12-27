// Builds a game pack from the command line: lol-pack map.osm.pbf out-dir "Name"
#include <cstdio>
#include <exception>

#include "lol_core/pack.h"

int main(int argc, char **argv) {
  if (argc < 4) {
    std::fprintf(stderr, "usage: lol-pack <map.osm.pbf> <out-dir> <name>\n");
    return 2;
  }
  try {
    lol::PackOptions o;
    o.region = o.name = argv[3];
    const auto r = lol::buildPack(argv[1], argv[2], o, [](double p) { std::fprintf(stderr, "\r%3d%%", int(p * 100)); });
    std::printf("\n%d spots, map diagonal %.0f km\n", r.spots, r.diagonalM / 1000);
  } catch (const std::exception &e) {
    std::fprintf(stderr, "\n%s\n", e.what());
    return 1;
  }
}
