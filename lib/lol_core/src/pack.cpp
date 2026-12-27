#include "lol_core/pack.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "lol_core/game.h"
#include "lol_core/pbf.h"

// Two passes over the extract:
//   1. nodes: how much detail each ~450 m cell has, and every named place;
//      ways: which nodes the guess map's roads, rivers and borders use.
//   2. nodes: positions for the guess map and for everything near a candidate
//      spot; ways: the streets, buildings and areas around each candidate.
// Then the best candidates become spots. Memory follows what is kept, not the
// size of the country.

namespace lol {
namespace fs = std::filesystem;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kMPerDeg = 111195.0;
constexpr double kCell = 0.004;        // degrees of latitude, ~445 m
constexpr double kGather = 500;        // metres around a candidate kept in pass 2
constexpr double kScene = 260;         // metres around the player in a scene
constexpr double kHideWithin = 25000;  // names of places this close are hidden

struct Pt { double x = 0, y = 0; };
struct Geo { double lat = 0, lon = 0; };

uint64_t mix(uint64_t x) {
  x = (x ^ (x >> 33)) * 0xff51afd7ed558ccdull;
  x = (x ^ (x >> 33)) * 0xc4ceb9fe1a85ec53ull;
  return x ^ (x >> 33);
}

int64_t cellKey(int64_t row, int64_t col) { return row * 1000003LL + col; }
int64_t cellRow(double lat) { return int64_t(std::floor((lat + 90) / kCell)); }
double lonStep(int64_t row) {
  const double lat = double(row) * kCell - 90 + kCell / 2;
  return kCell / std::max(0.05, std::cos(lat * kPi / 180));
}
int64_t cellCol(int64_t row, double lon) { return int64_t(std::floor((lon + 180) / lonStep(row))); }

bool any(std::string_view v, std::initializer_list<std::string_view> list) {
  return std::find(list.begin(), list.end(), v) != list.end();
}

double number(std::string_view v) { // leading number of "12.5 m"; 0 if none
  double n = 0, unit = 0;
  bool digits = false;
  for (char c : v) {
    if (c >= '0' && c <= '9') {
      digits = true;
      if (unit > 0) { n += (c - '0') * unit; unit /= 10; }
      else n = n * 10 + (c - '0');
    } else if (c == '.' && unit == 0) unit = 0.1;
    else break;
  }
  return digits && n < 1e6 ? n : 0;
}

// ── What things are ─────────────────────────────────────────────────────────

int placeRank(std::string_view v) { // 0 = not a settlement
  if (v == "city") return 5;
  if (v == "town") return 4;
  if (v == "village") return 3;
  if (any(v, {"suburb", "borough", "quarter"})) return 2;
  if (any(v, {"hamlet", "neighbourhood", "municipality", "county", "district", "province", "state",
              "region", "island"})) return 1;
  return 0;
}

struct Road { const char *kind; double width; bool walk; };
Road roadOf(std::string_view v) {
  if (any(v, {"motorway", "motorway_link"})) return {"motorway", 15, false};
  if (any(v, {"trunk", "trunk_link"})) return {"trunk", 13, false};
  if (any(v, {"primary", "primary_link"})) return {"primary", 11, true};
  if (any(v, {"secondary", "secondary_link"})) return {"secondary", 9.5, true};
  if (any(v, {"tertiary", "tertiary_link"})) return {"tertiary", 8, true};
  if (any(v, {"residential", "unclassified", "living_street", "road"})) return {"street", 6.5, true};
  if (v == "pedestrian") return {"pedestrian", 7, true};
  if (v == "service") return {"service", 4, true};
  if (any(v, {"footway", "path", "cycleway", "steps", "track"})) return {"path", 2, true};
  return {nullptr, 0, false};
}

const char *areaOf(const Tags &t) {
  const auto natural = tag(t, "natural"), land = tag(t, "landuse"), leisure = tag(t, "leisure");
  if (natural == "water" || land == "reservoir" || land == "basin" || tag(t, "waterway") == "riverbank")
    return "water";
  if (natural == "wood" || land == "forest") return "wood";
  if (any(natural, {"beach", "sand"})) return "sand";
  if (any(leisure, {"park", "garden", "golf_course", "playground"}) ||
      any(land, {"grass", "meadow", "village_green", "recreation_ground", "cemetery", "orchard", "vineyard"}) ||
      any(natural, {"grassland", "scrub", "heath"}))
    return "green";
  if (any(land, {"farmland", "farmyard"})) return "farm";
  if (any(leisure, {"pitch", "track"})) return "pitch";
  if (tag(t, "amenity") == "parking") return "paved";
  return nullptr;
}

// What a sign is for: decides its colour and symbol.
const char *signOf(const Tags &t) {
  const auto amenity = tag(t, "amenity"), tourism = tag(t, "tourism");
  if (amenity == "place_of_worship") return "worship";
  if (any(amenity, {"restaurant", "cafe", "fast_food", "bar", "pub", "ice_cream", "food_court", "biergarten"}))
    return "food";
  if (any(amenity, {"school", "university", "college", "kindergarten", "library"})) return "school";
  if (any(amenity, {"hospital", "clinic", "doctors", "pharmacy", "dentist"})) return "health";
  if (any(amenity, {"bank", "atm", "post_office", "townhall", "police", "fire_station", "courthouse",
                    "community_centre", "embassy", "theatre", "cinema", "marketplace", "fuel"}))
    return "civic";
  if (any(tourism, {"hotel", "hostel", "guest_house", "motel"})) return "hotel";
  if (any(tourism, {"museum", "attraction", "gallery", "viewpoint", "zoo"}) || !tag(t, "historic").empty())
    return "sight";
  if (any(tag(t, "railway"), {"station", "halt", "tram_stop", "subway_entrance"}) ||
      tag(t, "highway") == "bus_stop" || amenity == "bus_station" || tag(t, "public_transport") == "station")
    return "transport";
  const auto shop = tag(t, "shop");
  if (!shop.empty() && shop != "vacant") return "shop";
  if (!tag(t, "office").empty() || !tag(t, "craft").empty()) return "office";
  return nullptr;
}

double buildingHeight(const Tags &t, int64_t id) {
  double h = number(tag(t, "height"));
  if (h <= 0) h = number(tag(t, "building:levels")) * 3.1 + (tag(t, "building:levels").empty() ? 0 : 1);
  if (h > 0) return std::clamp(h, 2.5, 400.0);
  // Unknown: a plausible height for the kind, different from its neighbours'.
  const auto kind = tag(t, "building");
  const double r = double(mix(uint64_t(id)) % 1000) / 1000;
  if (any(kind, {"garage", "garages", "shed", "hut", "carport", "roof", "greenhouse", "kiosk"})) return 2.7;
  if (any(kind, {"house", "detached", "bungalow", "farm", "semidetached_house", "terrace", "cabin"})) return 4.2 + 3.1 * int(r * 2);
  if (any(kind, {"apartments", "office", "hotel", "dormitory"})) return 10 + 3.1 * int(r * 5);
  if (any(kind, {"church", "cathedral", "mosque", "temple"})) return 13 + 5 * r;
  if (any(kind, {"industrial", "warehouse", "hangar", "retail", "supermarket"})) return 6 + 3 * r;
  return 4.2 + 3.1 * int(r * 3);
}

// "#rrggbb" if the tag is one, otherwise "" - the view never sees free text.
std::string hexColour(std::string_view v) {
  if (v.size() == 7 && v[0] == '#' &&
      std::all_of(v.begin() + 1, v.end(), [](char c) { return std::isxdigit(static_cast<unsigned char>(c)); }))
    return std::string(v);
  static const std::map<std::string_view, const char *> names = {
      {"white", "#eeeae2"}, {"grey", "#9a9a98"}, {"gray", "#9a9a98"}, {"red", "#a8574b"},
      {"brown", "#8a6a52"}, {"yellow", "#dcc27a"}, {"beige", "#d9cbb0"}, {"orange", "#cf8f5a"},
      {"pink", "#d8a9a4"}, {"blue", "#7f99b5"}, {"green", "#8aa583"}, {"black", "#45454a"}};
  const auto it = names.find(v);
  return it == names.end() ? std::string() : it->second;
}

// ── Pass 1 ──────────────────────────────────────────────────────────────────

struct Place { std::string name; std::vector<std::string> names; Geo at; int rank; double people; };
struct Line { char kind; std::vector<int64_t> refs; };

struct Survey : PbfHandler {
  struct Cell { uint32_t nodes = 0, signs = 0; };
  std::unordered_map<int64_t, Cell> cells;
  std::unordered_map<int64_t, std::pair<int64_t, int64_t>> rowcol; // only cells worth playing
  std::vector<Place> places;
  std::vector<Line> lines;
  int detail = 0; // smaller regions get smaller roads on the guess map

  void node(int64_t, double lat, double lon, const Tags &t) override {
    if (!(std::abs(lat) <= 89) || !(std::abs(lon) <= 180)) return;
    const int64_t r = cellRow(lat), c = cellCol(r, lon), k = cellKey(r, c);
    Cell &cell = cells[k];
    ++cell.nodes;
    if (t.empty()) return;
    if (signOf(t) && !tag(t, "name").empty() && ++cell.signs == 1) rowcol[k] = {r, c};
    if (const int rank = placeRank(tag(t, "place")); rank && !tag(t, "name").empty()) {
      Place p{std::string(tag(t, "name")), {}, {lat, lon}, rank, number(tag(t, "population"))};
      for (const char *key : {"name", "name:en", "int_name", "official_name", "alt_name", "short_name"})
        if (const auto v = tag(t, key); !v.empty()) p.names.emplace_back(v);
      places.push_back(std::move(p));
    }
  }

  void way(int64_t, const std::vector<int64_t> &refs, const Tags &t) override {
    if (refs.size() < 2) return;
    char kind = 0;
    const auto hw = tag(t, "highway");
    if (any(hw, {"motorway", "trunk"})) kind = 'm';
    else if (hw == "primary") kind = 'p';
    else if (hw == "secondary" && detail >= 1) kind = 's';
    else if (any(hw, {"tertiary", "unclassified", "residential"}) && detail >= 2) kind = 't';
    else if (tag(t, "waterway") == "river") kind = 'w';
    else if (tag(t, "natural") == "coastline") kind = 'c';
    else if (tag(t, "boundary") == "administrative") {
      const auto level = tag(t, "admin_level");
      if (level == "2") kind = 'b';
      else if (any(level, {"3", "4"})) kind = 'a';
    }
    if (kind) lines.push_back({kind, refs});
  }
};

struct Candidate { Geo at; double score; };

std::vector<Candidate> chooseCandidates(const Survey &s, int wanted) {
  struct Scored { int64_t r, c; double score; };
  std::vector<Scored> all;
  int64_t r0 = INT64_MAX, r1 = INT64_MIN;
  for (const auto &[k, rc] : s.rowcol) {
    const auto &cell = s.cells.at(k);
    if (cell.nodes < 60) continue;
    all.push_back({rc.first, rc.second, std::min(cell.nodes, 1800u) + 45.0 * std::min(cell.signs, 40u)});
    r0 = std::min(r0, rc.first), r1 = std::max(r1, rc.first);
  }
  std::sort(all.begin(), all.end(), [](const Scored &a, const Scored &b) {
    return a.score != b.score ? a.score > b.score : std::tie(a.r, a.c) < std::tie(b.r, b.c);
  });
  // Best cells win, but only a few per part of the country, round after round,
  // so one well-mapped capital doesn't become the whole game.
  const int64_t block = std::max<int64_t>(2, (r1 - r0) / 24);
  std::map<std::pair<int64_t, int64_t>, std::vector<Scored>> blocks;
  for (const auto &a : all) blocks[{a.r / block, a.c / block}].push_back(a);
  std::vector<Candidate> out;
  std::set<std::pair<int64_t, int64_t>> used;
  for (size_t round = 0; int(out.size()) < wanted; ++round) {
    std::vector<Scored> layer;
    for (const auto &[k, v] : blocks)
      if (round < v.size()) layer.push_back(v[round]);
    if (layer.empty()) break;
    std::sort(layer.begin(), layer.end(), [](const Scored &a, const Scored &b) { return a.score > b.score; });
    for (const auto &a : layer) {
      if (int(out.size()) >= wanted) break;
      bool close = false;
      for (int dr = -1; dr <= 1; ++dr)
        for (int dc = -1; dc <= 1; ++dc) close |= used.count({a.r + dr, a.c + dc}) > 0;
      if (close) continue;
      used.insert({a.r, a.c});
      out.push_back({{(double(a.r) + 0.5) * kCell - 90, (double(a.c) + 0.5) * lonStep(a.r) - 180}, a.score});
    }
  }
  return out;
}

// ── Pass 2 ──────────────────────────────────────────────────────────────────

struct RawWay {
  int64_t id;
  enum { Road, Building, Area, River, Rail } type;
  const char *kind = "";
  double size = 0; // road width or building height
  bool walk = false, bridge = false;
  std::string name, colour;
  const char *sign = nullptr;
  bool pitched = false;
  std::vector<Pt> pts;
};
struct RawSign { std::string text; const char *kind; Pt at; };

struct Raw {
  Geo centre;
  double cosLat = 1;
  std::vector<RawWay> ways;
  std::vector<RawSign> signs;
  std::vector<Pt> trees;
  Pt local(const Geo &g) const {
    return {(g.lon - centre.lon) * kMPerDeg * cosLat, (g.lat - centre.lat) * kMPerDeg};
  }
  Geo geo(const Pt &p) const {
    return {centre.lat + p.y / kMPerDeg, centre.lon + p.x / (kMPerDeg * cosLat)};
  }
};

struct Gather : PbfHandler {
  std::vector<Raw> raws;
  std::unordered_map<int64_t, std::vector<int>> cells; // cell -> candidates near it
  std::unordered_map<int64_t, Geo> kept;
  std::vector<int64_t> mapIds; // sorted node ids of the guess map
  std::vector<Geo> mapAt;
  size_t hint = 0;
  double south = 90, west = 180, north = -90, east = -180;

  void near(const Geo &g, std::vector<int> &out) const {
    out.clear();
    const int64_t r = cellRow(g.lat);
    const auto it = cells.find(cellKey(r, cellCol(r, g.lon)));
    if (it == cells.end()) return;
    for (int i : it->second) {
      const Pt p = raws[size_t(i)].local(g);
      if (std::abs(p.x) < kGather && std::abs(p.y) < kGather) out.push_back(i);
    }
  }

  std::vector<int> hit;
  void node(int64_t id, double lat, double lon, const Tags &t) override {
    // Extracts list nodes by id, so this is a merge; search only if not.
    if (hint > 0 && hint <= mapIds.size() && mapIds[hint - 1] > id) hint = 0;
    if (hint < mapIds.size() && mapIds[hint] < id)
      hint = size_t(std::lower_bound(mapIds.begin() + long(hint), mapIds.end(), id) - mapIds.begin());
    if (hint < mapIds.size() && mapIds[hint] == id) mapAt[hint++] = {lat, lon};

    near({lat, lon}, hit);
    if (hit.empty()) return;
    kept[id] = {lat, lon};
    if (t.empty()) return;
    const bool tree = tag(t, "natural") == "tree";
    const char *sign = signOf(t);
    const auto name = tag(t, "name");
    for (int i : hit) {
      Raw &r = raws[size_t(i)];
      if (tree) r.trees.push_back(r.local({lat, lon}));
      else if (sign && (!name.empty() || std::string_view(sign) == "worship"))
        r.signs.push_back({std::string(name), sign, r.local({lat, lon})});
    }
  }

  void way(int64_t id, const std::vector<int64_t> &refs, const Tags &t) override {
    if (refs.size() < 2 || t.empty()) return;
    RawWay w;
    w.id = id;
    const auto hw = tag(t, "highway"), building = tag(t, "building"), water = tag(t, "waterway");
    if (tag(t, "location") == "underground" || tag(t, "tunnel") == "yes") return;
    const bool closed = refs.front() == refs.back() && refs.size() >= 4;
    if (!building.empty() && building != "no" && closed) {
      w.type = RawWay::Building;
      w.size = buildingHeight(t, id);
      w.colour = hexColour(tag(t, "building:colour"));
      const auto roof = tag(t, "roof:shape");
      w.pitched = any(roof, {"gabled", "hipped", "pyramidal", "half-hipped"}) ||
                  (roof.empty() && any(building, {"house", "detached", "farm", "semidetached_house", "bungalow", "church", "chapel"}));
      if (const char *s = signOf(t)) w.sign = s, w.name = std::string(tag(t, "name"));
    } else if (const Road r = roadOf(hw); r.kind) {
      if (tag(t, "area") == "yes") {
        if (!closed) return;
        w.type = RawWay::Area, w.kind = "paved";
      } else {
        w.type = RawWay::Road, w.kind = r.kind, w.walk = r.walk, w.size = r.width;
        if (const double lanes = number(tag(t, "lanes")); lanes >= 1 && lanes <= 10 && r.width > 5)
          w.size = std::max(5.0, lanes * 3.3 + 1);
        w.bridge = !tag(t, "bridge").empty() && tag(t, "bridge") != "no";
        w.name = std::string(tag(t, "name"));
      }
    } else if (const char *a = areaOf(t); a && closed) w.type = RawWay::Area, w.kind = a;
    else if (any(water, {"river", "canal", "stream"})) {
      w.type = RawWay::River, w.kind = "water";
      w.size = number(tag(t, "width"));
      if (w.size <= 0) w.size = water == "river" ? 24 : water == "canal" ? 12 : 2.5;
      w.size = std::min(w.size, 300.0);
    } else if (any(tag(t, "railway"), {"rail", "tram", "light_rail", "narrow_gauge"}))
      w.type = RawWay::Rail, w.kind = "rail", w.size = 3;
    else return;

    // A building is small: if neither end is near a candidate, none of it is.
    std::vector<const Geo *> at(refs.size(), nullptr);
    auto find = [&](size_t i) { const auto it = kept.find(refs[i]); at[i] = it == kept.end() ? nullptr : &it->second; };
    if (w.type == RawWay::Building) {
      find(0), find(refs.size() / 2);
      if (!at[0] || !at[refs.size() / 2]) return;
    }
    size_t known = 0;
    std::set<int> touched;
    for (size_t i = 0; i < refs.size(); ++i) {
      find(i);
      if (!at[i]) continue;
      ++known;
      near(*at[i], hit);
      touched.insert(hit.begin(), hit.end());
    }
    if (known < 2) return;
    const bool ring = w.type == RawWay::Building || w.type == RawWay::Area;
    if (w.type == RawWay::Building && known != refs.size()) return;
    if (ring && (known < 4 || known * 10 < refs.size() * 6)) return;
    for (int i : touched) {
      Raw &r = raws[size_t(i)];
      if (ring) {
        RawWay copy = w;
        for (const Geo *g : at) if (g) copy.pts.push_back(r.local(*g));
        r.ways.push_back(std::move(copy));
        continue;
      }
      // A line that leaves and comes back is several lines.
      RawWay part = w;
      auto flush = [&] { if (part.pts.size() >= 2) r.ways.push_back(part); part.pts.clear(); };
      for (const Geo *g : at) {
        if (!g) { flush(); continue; }
        const Pt p = r.local(*g);
        if (std::hypot(p.x, p.y) > 4 * kGather) { flush(); continue; }
        part.pts.push_back(p);
      }
      flush();
    }
  }
};

// ── From raw surroundings to a scene ────────────────────────────────────────

bool inside(const std::vector<Pt> &ring, const Pt &p) {
  bool in = false;
  for (size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
    if ((ring[i].y > p.y) != (ring[j].y > p.y) &&
        p.x < (ring[j].x - ring[i].x) * (p.y - ring[i].y) / (ring[j].y - ring[i].y) + ring[i].x)
      in = !in;
  return in;
}

Pt middle(const std::vector<Pt> &pts) {
  Pt m;
  const size_t n = pts.size() > 1 ? pts.size() - 1 : pts.size(); // rings repeat their first point
  for (size_t i = 0; i < n; ++i) m.x += pts[i].x / double(n), m.y += pts[i].y / double(n);
  return m;
}

double r1(double v) { const double x = std::round(v * 10) / 10; return x == 0 ? 0.0 : x; }

json flat(const std::vector<Pt> &pts, const Pt &origin) {
  json a = json::array();
  for (const Pt &p : pts) a.push_back(r1(p.x - origin.x)), a.push_back(r1(p.y - origin.y));
  return a;
}

double minDistance(const RawWay &w, const Pt &o) {
  double best = 1e9;
  for (size_t i = 0; i + 1 < w.pts.size(); ++i) {
    const Pt &a = w.pts[i], &b = w.pts[i + 1];
    const double dx = b.x - a.x, dy = b.y - a.y, len = dx * dx + dy * dy;
    const double t = len > 0 ? std::clamp(((o.x - a.x) * dx + (o.y - a.y) * dy) / len, 0.0, 1.0) : 0;
    best = std::min(best, std::hypot(a.x + dx * t - o.x, a.y + dy * t - o.y));
  }
  return best;
}

struct Spot { Geo at; json scene; double quality = 0; };

// Finds the best place to stand and describes everything around it.
// quality 0 means "nothing to guess from here".
Spot makeSpot(const Raw &raw, const std::vector<std::string> &hide, uint64_t salt) {
  Spot spot;
  std::vector<RawSign> signs = raw.signs;
  std::vector<Pt> houses;
  for (const RawWay &w : raw.ways) {
    if (w.type != RawWay::Building) continue;
    houses.push_back(middle(w.pts));
    if (w.sign && (!w.name.empty() || std::string_view(w.sign) == "worship"))
      signs.push_back({w.name, w.sign, houses.back()});
  }

  Pt best;
  double bestScore = -1, yaw = 0;
  std::string street;
  for (const RawWay &w : raw.ways) {
    if (w.type != RawWay::Road || !w.walk || w.bridge) continue;
    const double base = w.size >= 6 ? 1.0 : 0.45; // rather a street than an alley
    for (size_t i = 0; i + 1 < w.pts.size(); ++i) {
      const Pt a = w.pts[i], b = w.pts[i + 1];
      const double len = std::hypot(b.x - a.x, b.y - a.y);
      for (double d = 0; d < len; d += 25) {
        const Pt p{a.x + (b.x - a.x) * d / len, a.y + (b.y - a.y) * d / len};
        if (std::abs(p.x) > 235 || std::abs(p.y) > 235) continue;
        double s = 0;
        for (const Pt &h : houses) if (const double q = std::hypot(h.x - p.x, h.y - p.y); q < 90) s += 1 - q / 120;
        for (const auto &g : signs) if (const double q = std::hypot(g.at.x - p.x, g.at.y - p.y); q < 70) s += (g.text.empty() ? 1 : 4) * (1 - q / 100);
        s = s * base + (w.name.empty() ? 0 : 2);
        if (s <= bestScore) continue;
        bestScore = s, best = p, street = w.name;
        yaw = std::atan2(b.x - a.x, b.y - a.y);
      }
    }
  }
  if (bestScore < 0) return spot;
  for (const RawWay &w : raw.ways)
    if (w.type == RawWay::Building && inside(w.pts, best)) return spot; // an arcade: no view
  if (mix(salt) & 1) yaw += kPi;

  int closeHouses = 0, closeSigns = 0;
  for (const Pt &h : houses) closeHouses += std::hypot(h.x - best.x, h.y - best.y) < 110;

  json roads = json::array(), buildings = json::array(), areas = json::array(), lines = json::array(),
       signList = json::array(), trees = json::array();
  std::vector<std::pair<double, const RawWay *>> near;
  for (const RawWay &w : raw.ways)
    if (const double d = w.type == RawWay::Area ? 0 : minDistance(w, best); d < kScene) near.push_back({d, &w});
  std::stable_sort(near.begin(), near.end(), [](const auto &a, const auto &b) { return a.first < b.first; });

  size_t nb = 0;
  std::set<std::string> streets;
  for (const auto &[d, w] : near) {
    switch (w->type) {
    case RawWay::Building: {
      if (++nb > 700) break;
      json b{{"p", flat(w->pts, best)}, {"h", r1(w->size)}, {"s", int(mix(uint64_t(w->id)) % 1000)}};
      if (!w->colour.empty()) b["c"] = w->colour;
      if (w->pitched) b["r"] = 1;
      buildings.push_back(std::move(b));
      break;
    }
    case RawWay::Road:
      roads.push_back({{"k", w->kind}, {"w", r1(w->size)}, {"walk", w->walk}, {"p", flat(w->pts, best)}});
      if (!w->name.empty() && d < 120) streets.insert(w->name);
      break;
    case RawWay::Area: areas.push_back({{"k", w->kind}, {"p", flat(w->pts, best)}}); break;
    default: lines.push_back({{"k", w->kind}, {"w", r1(w->size)}, {"p", flat(w->pts, best)}});
    }
  }

  std::stable_sort(signs.begin(), signs.end(), [&](const RawSign &a, const RawSign &b) {
    return std::hypot(a.at.x - best.x, a.at.y - best.y) < std::hypot(b.at.x - best.x, b.at.y - best.y);
  });
  for (const RawSign &s : signs) {
    const double d = std::hypot(s.at.x - best.x, s.at.y - best.y);
    if (d > 180 || signList.size() >= 90) break;
    closeSigns += d < 110 && !s.text.empty();
    signList.push_back({{"t", hideNames(s.text, hide)}, {"k", s.kind}, {"x", r1(s.at.x - best.x)}, {"y", r1(s.at.y - best.y)}});
  }
  // One name plate per street, at its nearest point a few metres off the road.
  for (const auto &name : streets) {
    double bd = 1e9; Pt at;
    for (const auto &[d, w] : near) {
      if (w->type != RawWay::Road || w->name != name) continue;
      for (size_t i = 0; i + 1 < w->pts.size(); ++i) {
        const Pt a = w->pts[i], b = w->pts[i + 1];
        const double len = std::hypot(b.x - a.x, b.y - a.y);
        if (len < 1) continue;
        for (double q = 0; q <= len; q += 6) {
          const double off = w->size / 2 + 1.2;
          const Pt p{a.x + (b.x - a.x) * q / len + (b.y - a.y) / len * off, a.y + (b.y - a.y) * q / len - (b.x - a.x) / len * off};
          const double e = std::abs(std::hypot(p.x - best.x, p.y - best.y) - 14); // near, but not in your face
          if (e < bd) bd = e, at = p;
        }
      }
    }
    if (bd < 100) signList.push_back({{"t", hideNames(name, hide)}, {"k", "street"}, {"x", r1(at.x - best.x)}, {"y", r1(at.y - best.y)}});
  }
  for (const Pt &t : raw.trees)
    if (std::hypot(t.x - best.x, t.y - best.y) < 160 && trees.size() < 800) trees.push_back(r1(t.x - best.x)), trees.push_back(r1(t.y - best.y));

  if (closeHouses < 5 || (closeSigns == 0 && streets.empty())) return spot;
  spot.quality = std::min(closeHouses, 60) + 6.0 * std::min(closeSigns, 15) + 4.0 * double(std::min<size_t>(streets.size(), 5));
  spot.at = raw.geo(best);
  spot.scene = {{"yaw", std::round(yaw * 1000) / 1000}, {"seed", int(mix(salt) % 100000)},
                {"roads", std::move(roads)}, {"buildings", std::move(buildings)}, {"areas", std::move(areas)},
                {"lines", std::move(lines)}, {"signs", std::move(signList)}, {"trees", std::move(trees)}};
  return spot;
}

// ── The guess map ───────────────────────────────────────────────────────────

void simplify(const std::vector<Pt> &in, double tolerance, std::vector<Pt> &out) { // Douglas-Peucker
  out.clear();
  if (in.size() < 3) { out = in; return; }
  std::vector<bool> keep(in.size(), false);
  keep.front() = keep.back() = true;
  std::vector<std::pair<size_t, size_t>> todo{{0, in.size() - 1}};
  while (!todo.empty()) {
    const auto [a, b] = todo.back();
    todo.pop_back();
    const double dx = in[b].x - in[a].x, dy = in[b].y - in[a].y, len = std::hypot(dx, dy);
    double far = 0; size_t at = a;
    for (size_t i = a + 1; i < b; ++i) {
      const double d = len > 0 ? std::abs((in[i].x - in[a].x) * dy - (in[i].y - in[a].y) * dx) / len
                               : std::hypot(in[i].x - in[a].x, in[i].y - in[a].y);
      if (d > far) far = d, at = i;
    }
    if (far > tolerance) keep[at] = true, todo.push_back({a, at}), todo.push_back({at, b});
  }
  for (size_t i = 0; i < in.size(); ++i) if (keep[i]) out.push_back(in[i]);
}

// Joins ways of one kind end to end, so simplifying works on whole roads.
void join(std::vector<Line> &lines) {
  std::unordered_map<int64_t, std::vector<size_t>> starts;
  for (size_t i = 0; i < lines.size(); ++i) starts[lines[i].refs.front()].push_back(i);
  std::vector<bool> used(lines.size(), false);
  std::vector<Line> out;
  for (size_t i = 0; i < lines.size(); ++i) {
    if (used[i]) continue;
    used[i] = true;
    Line l = std::move(lines[i]);
    for (bool more = true; more && l.refs.size() < 4000;) {
      more = false;
      const auto it = starts.find(l.refs.back());
      if (it == starts.end()) break;
      for (size_t j : it->second)
        if (!used[j] && lines[j].kind == l.kind) {
          used[j] = true, more = true;
          l.refs.insert(l.refs.end(), lines[j].refs.begin() + 1, lines[j].refs.end());
          break;
        }
    }
    out.push_back(std::move(l));
  }
  lines = std::move(out);
}

void writeFile(const fs::path &p, const std::string &s) {
  std::ofstream out(p, std::ios::binary);
  out << s;
  out.close();
  if (!out) throw std::runtime_error("cannot write the game pack - is the disk full?");
}

std::string dump(const json &j) { return j.dump(-1, ' ', false, json::error_handler_t::replace); }

// ── Hiding names ────────────────────────────────────────────────────────────

// Lower case for Latin, Greek and Cyrillic, one code point at a time.
std::vector<uint32_t> foldCase(const std::string &s) {
  std::vector<uint32_t> out;
  for (size_t i = 0; i < s.size();) {
    const auto c = static_cast<unsigned char>(s[i]);
    const int n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    uint32_t u = n == 1 ? c : c & (0xff >> (n + 1));
    for (int k = 1; k < n && i + size_t(k) < s.size(); ++k) u = u << 6 | (static_cast<unsigned char>(s[i + size_t(k)]) & 0x3f);
    i += size_t(n);
    if ((u >= 'A' && u <= 'Z') || (u >= 0xc0 && u <= 0xde && u != 0xd7) || (u >= 0x391 && u <= 0x3a9) || (u >= 0x410 && u <= 0x42f)) u += 32;
    else if (u >= 0x100 && u < 0x180 && u != 0x130 && u != 0x131) u |= 1;
    else if (u >= 0x400 && u <= 0x40f) u += 80;
    out.push_back(u);
  }
  return out;
}
bool alphabetic(uint32_t u) { return (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9') || (u >= 0xc0 && u < 0x530); }

} // namespace

std::string hideNames(const std::string &text, const std::vector<std::string> &places) {
  if (text.empty()) return text;
  const std::vector<uint32_t> hay = foldCase(text);
  std::vector<bool> hidden(hay.size(), false);
  bool found = false;
  for (const auto &place : places) {
    const std::vector<uint32_t> n = foldCase(place);
    if (n.empty() || n.size() > hay.size()) continue;
    const bool words = alphabetic(n[0]);
    if (n.size() < (words ? 3u : 2u)) continue; // "Y" or "O" would eat every sign
    for (size_t i = 0; i + n.size() <= hay.size(); ++i) {
      if (!std::equal(n.begin(), n.end(), hay.begin() + long(i))) continue;
      if (words && ((i > 0 && alphabetic(hay[i - 1])) || (i + n.size() < hay.size() && alphabetic(hay[i + n.size()])))) continue;
      std::fill(hidden.begin() + long(i), hidden.begin() + long(i + n.size()), true);
      found = true;
    }
  }
  if (!found) return text;
  std::string out;
  size_t k = 0;
  bool dots = false;
  for (size_t i = 0; i < text.size(); ++k) {
    const auto c = static_cast<unsigned char>(text[i]);
    const size_t n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    if (k < hidden.size() && hidden[k]) { if (!dots) out += "\u2022\u2022\u2022"; dots = true; }
    else out += text.substr(i, n), dots = false;
    i += n;
  }
  return out;
}

PackResult buildPack(const std::string &pbf, const std::string &dir, const PackOptions &opts,
                     const PackProgress &progress, const std::atomic<bool> *cancel) {
  auto report = [&](double from, double to) {
    return [&, from, to, last = -1.0](uint64_t done, uint64_t total) mutable {
      const double v = from + (to - from) * double(done) / double(std::max<uint64_t>(1, total));
      if (progress && v - last >= 0.005) progress(last = v);
    };
  };

  Survey survey;
  std::error_code ec;
  const auto size = fs::file_size(pbf, ec);
  survey.detail = ec ? 0 : size < 12'000'000 ? 2 : size < 150'000'000 ? 1 : 0;
  readPbf(pbf, survey, report(0, 0.45), cancel);
  const auto candidates = chooseCandidates(survey, opts.spots * 2);
  survey.cells = {}, survey.rowcol = {};
  if (candidates.empty())
    throw std::runtime_error("this map has too little street detail to play on");

  Gather gather;
  gather.raws.reserve(candidates.size());
  for (const auto &c : candidates) {
    Raw r;
    r.centre = c.at, r.cosLat = std::cos(c.at.lat * kPi / 180);
    const int64_t row = cellRow(c.at.lat);
    for (int64_t dr = -1; dr <= 1; ++dr) {
      const int64_t col = cellCol(row + dr, c.at.lon);
      for (int64_t dc = -1; dc <= 1; ++dc) gather.cells[cellKey(row + dr, col + dc)].push_back(int(gather.raws.size()));
    }
    gather.raws.push_back(std::move(r));
  }
  join(survey.lines);
  for (const auto &l : survey.lines) gather.mapIds.insert(gather.mapIds.end(), l.refs.begin(), l.refs.end());
  std::sort(gather.mapIds.begin(), gather.mapIds.end());
  gather.mapIds.erase(std::unique(gather.mapIds.begin(), gather.mapIds.end()), gather.mapIds.end());
  gather.mapAt.assign(gather.mapIds.size(), {999, 999});
  readPbf(pbf, gather, report(0.45, 0.9), cancel);

  // Spots, best first within the order the candidates were chosen in.
  std::vector<Spot> spots;
  for (size_t i = 0; i < gather.raws.size() && int(spots.size()) < opts.spots; ++i) {
    if (cancel && cancel->load()) throw Cancelled();
    const Raw &raw = gather.raws[i];
    std::vector<std::string> hide{opts.name};
    for (const auto &p : survey.places)
      if (std::abs(p.at.lat - raw.centre.lat) < 0.3 && distanceM(p.at.lat, p.at.lon, raw.centre.lat, raw.centre.lon) < kHideWithin)
        hide.insert(hide.end(), p.names.begin(), p.names.end());
    Spot s = makeSpot(raw, hide, seedFrom(opts.region) ^ mix(i + 1));
    if (s.quality > 0) spots.push_back(std::move(s));
  }
  if (int(spots.size()) < kRounds)
    throw std::runtime_error("this map has too few detailed streets for a game");

  // The playable extent: the places and spots, not a stray node at sea.
  double south = 90, north = -90, west = 180, east = -180;
  auto grow = [&](const Geo &g) {
    south = std::min(south, g.lat), north = std::max(north, g.lat), west = std::min(west, g.lon), east = std::max(east, g.lon);
  };
  for (const auto &p : survey.places) if (p.rank >= 3) grow(p.at);
  for (const auto &s : spots) grow(s.at);
  const double padLat = std::max(0.004, (north - south) * 0.04), padLon = std::max(0.004, (east - west) * 0.04);
  south -= padLat, north += padLat, west -= padLon, east += padLon;
  const double diagonal = distanceM(south, west, north, east), midCos = std::cos((south + north) / 2 * kPi / 180);

  json lines = json::array();
  double tolerance = diagonal / 5000;
  for (int attempt = 0; attempt < 8; ++attempt, tolerance *= 1.7) {
    lines = json::array();
    size_t points = 0;
    std::vector<Pt> pts, slim;
    for (const auto &l : survey.lines) {
      pts.clear();
      auto flush = [&] {
        simplify(pts, tolerance, slim);
        double length = 0;
        for (size_t i = 1; i < slim.size(); ++i) length += std::hypot(slim[i].x - slim[i - 1].x, slim[i].y - slim[i - 1].y);
        if (slim.size() >= 2 && length > tolerance * 3) {
          json p = json::array();
          for (const Pt &q : slim) // 1e-5 degrees, longitude first
            p.push_back(int64_t(std::llround(q.x / (kMPerDeg * midCos) * 1e5))), p.push_back(int64_t(std::llround(q.y / kMPerDeg * 1e5)));
          points += slim.size();
          lines.push_back({{"k", std::string(1, l.kind)}, {"p", std::move(p)}});
        }
        pts.clear();
      };
      for (int64_t ref : l.refs) {
        const auto it = std::lower_bound(gather.mapIds.begin(), gather.mapIds.end(), ref);
        const Geo g = it != gather.mapIds.end() && *it == ref ? gather.mapAt[size_t(it - gather.mapIds.begin())] : Geo{999, 999};
        if (g.lat > 90) flush();
        else pts.push_back({g.lon * kMPerDeg * midCos, g.lat * kMPerDeg});
      }
      flush();
    }
    if (points < 60000) break;
  }

  std::stable_sort(survey.places.begin(), survey.places.end(), [](const Place &a, const Place &b) {
    return a.rank != b.rank ? a.rank > b.rank : a.people > b.people;
  });
  json places = json::array();
  for (const auto &p : survey.places) {
    if (p.rank < 2 || places.size() >= 1500) break;
    places.push_back({{"n", p.name}, {"r", p.rank}, {"at", {std::llround(p.at.lon * 1e5), std::llround(p.at.lat * 1e5)}}});
  }

  json list = json::array();
  for (const auto &s : spots) {
    const Place *closest = nullptr;
    double d = 1e12;
    for (const auto &p : survey.places) {
      if (p.rank < 2 || std::abs(p.at.lat - s.at.lat) > 1) continue;
      if (const double q = distanceM(p.at.lat, p.at.lon, s.at.lat, s.at.lon); q < d) d = q, closest = &p;
    }
    list.push_back({{"lat", s.at.lat}, {"lon", s.at.lon}, {"near", closest ? closest->name : opts.name}});
  }

  const json pack{{"format", 1}, {"region", opts.region}, {"name", opts.name}, {"version", opts.version},
                  {"source", opts.source}, {"diagonal", std::round(diagonal)},
                  {"map", {{"box", {west, south, east, north}}, {"lines", std::move(lines)}, {"places", std::move(places)}}},
                  {"spots", std::move(list)}};

  // Write beside the target, then swap: a half-built pack is never played.
  const fs::path target(dir), temp(dir + ".part"), old(dir + ".old");
  fs::remove_all(temp), fs::remove_all(old);
  fs::create_directories(temp);
  for (size_t i = 0; i < spots.size(); ++i) {
    writeFile(temp / ("spot-" + std::to_string(i) + ".json"), dump(spots[i].scene));
    if (progress && i % 20 == 0) progress(0.9 + 0.1 * double(i) / double(spots.size()));
  }
  writeFile(temp / "pack.json", dump(pack));
  if (fs::exists(target)) fs::rename(target, old);
  fs::rename(temp, target);
  fs::remove_all(old);
  if (progress) progress(1);
  return {int(spots.size()), diagonal};
}

} // namespace lol
