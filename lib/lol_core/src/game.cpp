#include "lol_core/game.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace lol {

double distanceM(double lat1, double lon1, double lat2, double lon2) {
  constexpr double rad = 3.14159265358979323846 / 180.0;
  const double a = std::sin((lat2 - lat1) * rad / 2), b = std::sin((lon2 - lon1) * rad / 2);
  const double h = a * a + std::cos(lat1 * rad) * std::cos(lat2 * rad) * b * b;
  return 2 * 6371008.8 * std::asin(std::min(1.0, std::sqrt(h)));
}

int scoreFor(double d, double diagonal) {
  if (!(d >= 0) || !(diagonal > 0))
    return 0;
  // Close enough is perfect: nobody can click a map to the metre.
  const double free = std::max(30.0, diagonal * 0.0005);
  if (d <= free)
    return kMaxScore;
  return int(std::lround(kMaxScore * std::exp(-10.0 * (d - free) / diagonal)));
}

namespace {
uint64_t splitmix(uint64_t &s) {
  uint64_t z = (s += 0x9e3779b97f4a7c15ull);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
  return z ^ (z >> 31);
}
} // namespace

std::vector<int> pickSpots(uint64_t seed, int spots, int rounds) {
  std::vector<int> all(size_t(std::max(0, spots)));
  std::iota(all.begin(), all.end(), 0);
  const size_t n = std::min(all.size(), size_t(std::max(0, rounds)));
  for (size_t i = 0; i < n; ++i)
    std::swap(all[i], all[i + size_t(splitmix(seed) % (all.size() - i))]);
  all.resize(n);
  return all;
}

uint64_t seedFrom(const std::string &text) {
  uint64_t h = 0xcbf29ce484222325ull; // FNV-1a
  for (unsigned char c : text)
    h = (h ^ c) * 0x100000001b3ull;
  return h;
}

} // namespace lol
