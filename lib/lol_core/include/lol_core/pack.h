#pragma once
// Turns an OSM extract into a game pack: a folder with
//   pack.json      the guess map (roads, rivers, borders, place names) and the
//                  true position of every spot - never sent to the view whole
//   spot-<n>.json  one street scene, in metres around the player, with no
//                  coordinates and with place names that give it away hidden

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace lol {

struct PackOptions {
  std::string region;  // "china/henan"
  std::string name;    // "Henan"
  std::string version; // "20261222"
  std::string source;  // where the bytes came from, for display
  int spots = 120;     // how many to aim for
};

struct PackResult {
  int spots = 0;
  double diagonalM = 0;
};

// 0..1 over the whole build.
using PackProgress = std::function<void(double)>;

// Builds into `dir` (replaced only on success). Throws std::runtime_error with
// a message for the player, or Cancelled (pbf.h).
PackResult buildPack(const std::string &pbf, const std::string &dir, const PackOptions &opts,
                     const PackProgress &progress = {}, const std::atomic<bool> *cancel = nullptr);

// Replaces every name of `places` found in `text` with dots. Latin, Greek and
// Cyrillic names must match a whole word; other scripts match anywhere.
std::string hideNames(const std::string &text, const std::vector<std::string> &places);

} // namespace lol
