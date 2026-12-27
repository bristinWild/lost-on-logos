#pragma once
// A small streaming reader for OpenStreetMap .osm.pbf files: nodes and ways,
// one block at a time, so a country file never has to fit in memory.
// Relations are skipped (see docs/architecture.md).

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lol {

using Tag = std::pair<std::string_view, std::string_view>;
using Tags = std::vector<Tag>;

// The value of `key`, or "" when the tag is missing.
std::string_view tag(const Tags &tags, std::string_view key);

struct PbfHandler {
  virtual ~PbfHandler() = default;
  // String views are valid only during the call.
  virtual void node(int64_t id, double lat, double lon, const Tags &tags) = 0;
  virtual void way(int64_t id, const std::vector<int64_t> &refs, const Tags &tags) = 0;
};

// (bytes read, file size)
using PbfProgress = std::function<void(uint64_t, uint64_t)>;

// Reads the whole file. Throws std::runtime_error on anything malformed, and
// Cancelled when `cancel` turns true.
void readPbf(const std::string &path, PbfHandler &handler, const PbfProgress &progress = {},
             const std::atomic<bool> *cancel = nullptr);

struct Cancelled : std::exception {
  const char *what() const noexcept override { return "cancelled"; }
};

} // namespace lol
