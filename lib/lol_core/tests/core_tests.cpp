// Unit tests for lol_core. A small town is written as a real PBF file first,
// so the reader, the pack builder and the rules are tested on known input.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include <nlohmann/json.hpp>
#include <zlib.h>

#include "lol_core/game.h"
#include "lol_core/pack.h"
#include "lol_core/pbf.h"

namespace fs = std::filesystem;
using nlohmann::json;
static int failed = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); ++failed; } } while (0)

// ── A tiny PBF writer ───────────────────────────────────────────────────────
static std::string varint(uint64_t v) { std::string s; do { s += char((v & 0x7f) | (v > 0x7f ? 0x80 : 0)); v >>= 7; } while (v); return s; }
static std::string zz(int64_t v) { return varint(uint64_t(v) << 1 ^ uint64_t(v >> 63)); }
static std::string field(int n, const std::string &b) { return varint(uint64_t(n) << 3 | 2) + varint(b.size()) + b; }
static std::string field(int n, uint64_t v) { return varint(uint64_t(n) << 3) + varint(v); }
static std::string blob(const char *type, const std::string &data) {
  uLongf n = compressBound(uLong(data.size()));
  std::string z(n, '\0');
  compress(reinterpret_cast<Bytef *>(z.data()), &n, reinterpret_cast<const Bytef *>(data.data()), uLong(data.size()));
  z.resize(n);
  const std::string b = field(2, data.size()) + field(3, z), h = field(1, std::string(type)) + field(3, b.size());
  return std::string{char(h.size() >> 24), char(h.size() >> 16), char(h.size() >> 8), char(h.size())} + h + b;
}
using KV = std::vector<std::pair<std::string, std::string>>;
struct Town {
  std::vector<std::string> strings{""};
  std::string ids, lats, lons, kv, ways;
  int64_t id = 0, wid = 0, pLat = 0, pLon = 0;
  uint64_t str(const std::string &s) { strings.push_back(s); return strings.size() - 1; }
  int64_t node(double lat, double lon, const KV &t = {}) {
    const auto a = int64_t(std::llround(lat * 1e7)), o = int64_t(std::llround(lon * 1e7));
    ids += zz(1), lats += zz(a - pLat), lons += zz(o - pLon), pLat = a, pLon = o;
    for (const auto &[k, v] : t) kv += varint(str(k)) + varint(str(v));
    kv += varint(0);
    return ++id;
  }
  void way(const std::vector<int64_t> &refs, const KV &t) {
    std::string k, v, r; int64_t p = 0;
    for (const auto &[a, b] : t) k += varint(str(a)), v += varint(str(b));
    for (int64_t x : refs) r += zz(x - p), p = x;
    ways += field(3, field(1, uint64_t(++wid)) + field(2, k) + field(3, v) + field(8, r));
  }
  void save(const std::string &path) {
    std::string st;
    for (const auto &s : strings) st += field(1, s);
    const std::string dense = field(1, ids) + field(8, lats) + field(9, lons) + field(10, kv);
    const std::string data = field(1, st) + field(2, field(2, dense)) + field(2, ways);
    std::ofstream(path, std::ios::binary) << blob("OSMHeader", field(4, std::string("OsmSchema-V0.6"))) << blob("OSMData", data);
  }
};

// Eight towns, each one main street of houses with shops.
static void writeTowns(const std::string &path) {
  Town t;
  for (int c = 0; c < 8; ++c) {
    const double lat = 47.0021 + c * 0.05, lon = 8.0021 + (c % 3) * 0.08, m = 1 / 111195.0;
    const std::string name = "Testburg" + std::to_string(c);
    t.node(lat, lon, {{"place", "town"}, {"name", name}, {"population", "5000"}});
    std::vector<int64_t> road;
    for (int i = -10; i <= 10; ++i) road.push_back(t.node(lat, lon + i * 20 * m));
    std::vector<std::vector<int64_t>> houses;
    for (int i = -9; i <= 9; ++i)
      for (int side : {-1, 1}) {
        const double y = lat + side * 16 * m, x = lon + i * 18 * m;
        const auto a = t.node(y - 5 * m, x - 6 * m), b = t.node(y - 5 * m, x + 6 * m), d = t.node(y + 5 * m, x + 6 * m), e = t.node(y + 5 * m, x - 6 * m);
        houses.push_back({a, b, d, e, a});
      }
    for (int i = -4; i <= 4; ++i) t.node(lat + 9 * m, lon + i * 25 * m, {{"shop", "bakery"}, {"name", "Bakery " + name}});
    t.way(road, {{"highway", "primary"}, {"name", "Main Street"}});
    for (const auto &h : houses) t.way(h, {{"building", "yes"}, {"building:levels", "3"}, {"building:colour", "<b>evil"}});
  }
  t.save(path);
}

static json load(const fs::path &p) { std::ifstream in(p); return json::parse(in); }

int main() {
  // Rules
  CHECK(std::abs(lol::distanceM(48.8566, 2.3522, 51.5074, -0.1278) - 343556) < 1000); // Paris-London
  CHECK(lol::scoreFor(0, 500000) == 5000);
  CHECK(lol::scoreFor(5000, 500000) < 5000 && lol::scoreFor(5000, 500000) > 4300);
  CHECK(lol::scoreFor(500000, 500000) == 0);
  CHECK(lol::scoreFor(std::nan(""), 500000) == 0);
  const auto a = lol::pickSpots(42, 100), b = lol::pickSpots(42, 100), c = lol::pickSpots(43, 100);
  CHECK(a == b && a != c && a.size() == 5 && std::set<int>(a.begin(), a.end()).size() == 5);
  CHECK(lol::pickSpots(1, 3).size() == 3 && lol::pickSpots(1, 0).empty());

  // Hidden names
  CHECK(lol::hideNames("Café Zürich", {"ZÜRICH"}) == "Café •••");
  CHECK(lol::hideNames("Romantic Hotel", {"Rom"}) == "Romantic Hotel");
  CHECK(lol::hideNames("郑州银行", {"郑州"}) == "•••银行");
  CHECK(lol::hideNames("Кафе МОСКВА 1", {"Москва"}) == "Кафе ••• 1");
  CHECK(lol::hideNames("O Bar", {"O"}) == "O Bar");
  CHECK(lol::hideNames("\xff\xe4", {"x"}) == "\xff\xe4"); // broken text survives

  // Pack
  const fs::path tmp = fs::temp_directory_path() / "lol-core-tests";
  fs::remove_all(tmp), fs::create_directories(tmp);
  const std::string pbf = (tmp / "towns.osm.pbf").string(), dir = (tmp / "pack").string();
  writeTowns(pbf);
  lol::PackOptions o;
  o.region = "test/towns", o.name = "Towns", o.version = "20260101";
  double last = 0; bool rising = true;
  const auto r = lol::buildPack(pbf, dir, o, [&](double p) { rising &= p >= last && p <= 1; last = p; });
  CHECK(r.spots >= 5 && r.spots <= 8 && rising && last == 1);
  const json pack = load(fs::path(dir) / "pack.json");
  CHECK(pack["spots"].size() == size_t(r.spots) && pack["map"]["places"].size() == 8 && !pack["map"]["lines"].empty());
  std::set<std::string> nearby;
  for (int i = 0; i < r.spots; ++i) {
    std::ifstream in(fs::path(dir) / ("spot-" + std::to_string(i) + ".json"));
    std::stringstream ss; ss << in.rdbuf();
    CHECK(ss.str().find("Testburg") == std::string::npos); // the answer never reaches the player
    CHECK(ss.str().find("lat") == std::string::npos && ss.str().find("evil") == std::string::npos);
    const json s = json::parse(ss.str());
    CHECK(s["buildings"].size() >= 5 && s["buildings"][0]["h"] == 10.3 && !s["roads"].empty() && !s["signs"].empty());
    nearby.insert(pack["spots"][size_t(i)]["near"]);
    const auto &p = pack["spots"][size_t(i)];
    CHECK(p["lat"] > 46.9 && p["lat"] < 47.5 && p["lon"] > 7.9 && p["lon"] < 8.3);
  }
  CHECK(nearby.size() == size_t(r.spots)); // spread over the towns

  // Same input, same pack
  lol::buildPack(pbf, (tmp / "again").string(), o);
  CHECK(load(tmp / "again" / "pack.json") == pack);

  // Damaged and hostile files fail with an error and leave the old pack alone
  std::ifstream in(pbf, std::ios::binary);
  std::stringstream ss; ss << in.rdbuf();
  const std::string good = ss.str();
  auto rejects = [&](const std::string &bytes) {
    const std::string p = (tmp / "bad.pbf").string();
    std::ofstream(p, std::ios::binary) << bytes;
    try { lol::buildPack(p, dir, o); } catch (const std::runtime_error &) { return true; }
    return false;
  };
  CHECK(rejects("") && rejects("hello, this is not a map") && rejects(good.substr(0, good.size() / 2)));
  for (size_t i = 0; i < good.size(); i += 37) { // flipped bytes must never crash
    std::string x = good; x[i] = char(x[i] ^ 0x5a);
    rejects(x);
    if (!fs::exists(fs::path(dir) / "pack.json")) { CHECK(!"pack lost"); break; }
  }
  std::atomic<bool> stop{true};
  bool cancelled = false;
  try { lol::buildPack(pbf, dir, o, {}, &stop); } catch (const lol::Cancelled &) { cancelled = true; }
  CHECK(cancelled);

  fs::remove_all(tmp);
  std::printf(failed ? "%d check(s) failed\n" : "all core tests passed\n", failed);
  return failed ? 1 : 0;
}
