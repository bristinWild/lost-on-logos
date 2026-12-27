#include "lol_core/pbf.h"

#include <cstring>
#include <fstream>
#include <stdexcept>

#include <zlib.h>

namespace lol {

std::string_view tag(const Tags &tags, std::string_view key) {
  for (const auto &t : tags)
    if (t.first == key)
      return t.second;
  return {};
}

namespace {

constexpr uint32_t kMaxHeader = 64 * 1024;        // limits from the PBF spec
constexpr uint32_t kMaxBlob = 32 * 1024 * 1024;

[[noreturn]] void bad(const char *what) {
  throw std::runtime_error(std::string("not a readable OSM PBF file: ") + what);
}

// Minimal protobuf cursor. Every read is bounds-checked: the file may be
// anything a person picked from disk.
struct Cursor {
  const uint8_t *p, *end;

  explicit Cursor(std::string_view s)
      : p(reinterpret_cast<const uint8_t *>(s.data())), end(p + s.size()) {}

  bool more() const { return p < end; }

  uint64_t varint() {
    uint64_t v = 0;
    for (int shift = 0; shift < 64; shift += 7) {
      if (p >= end)
        bad("truncated number");
      const uint8_t b = *p++;
      v |= uint64_t(b & 0x7f) << shift;
      if (!(b & 0x80))
        return v;
    }
    bad("number too long");
  }

  int64_t zigzag() {
    const uint64_t v = varint();
    return int64_t(v >> 1) ^ -int64_t(v & 1);
  }

  std::string_view bytes() {
    const uint64_t n = varint();
    if (n > uint64_t(end - p))
      bad("truncated field");
    std::string_view s(reinterpret_cast<const char *>(p), size_t(n));
    p += n;
    return s;
  }

  // Returns the field number, sets the wire type.
  uint32_t key(int &wire) {
    const uint64_t k = varint();
    wire = int(k & 7);
    return uint32_t(k >> 3);
  }

  void skip(int wire) {
    size_t n = 0;
    switch (wire) {
    case 0: varint(); return;
    case 1: n = 8; break;
    case 2: bytes(); return;
    case 5: n = 4; break;
    default: bad("unknown field type");
    }
    if (n > size_t(end - p))
      bad("truncated field");
    p += n;
  }
};

std::string inflateBlob(std::string_view blob) {
  Cursor c(blob);
  std::string_view raw, z;
  uint64_t rawSize = 0;
  bool hasRaw = false, hasZlib = false;
  while (c.more()) {
    int w;
    const uint32_t f = c.key(w);
    if (f == 1 && w == 2) raw = c.bytes(), hasRaw = true;
    else if (f == 2 && w == 0) rawSize = c.varint();
    else if (f == 3 && w == 2) z = c.bytes(), hasZlib = true;
    else c.skip(w);
  }
  if (hasRaw)
    return std::string(raw);
  if (!hasZlib)
    bad("unsupported compression");
  if (rawSize > kMaxBlob)
    bad("block too large");
  std::string out(size_t(rawSize), '\0');
  uLongf n = uLongf(out.size());
  if (uncompress(reinterpret_cast<Bytef *>(out.data()), &n,
                 reinterpret_cast<const Bytef *>(z.data()), uLong(z.size())) != Z_OK ||
      n != out.size())
    bad("damaged block");
  return out;
}

struct Block {
  std::vector<std::string_view> strings;
  std::vector<std::string_view> groups;
  int64_t granularity = 100, latOffset = 0, lonOffset = 0;

  std::string_view str(uint64_t i) const {
    if (i >= strings.size())
      bad("string index out of range");
    return strings[size_t(i)];
  }
  double coord(int64_t offset, int64_t v) const {
    return 1e-9 * (double(offset) + double(granularity) * double(v));
  }
};

void readDense(const Block &b, std::string_view data, PbfHandler &h, Tags &tags) {
  std::string_view ids, lats, lons, kv;
  Cursor c(data);
  while (c.more()) {
    int w;
    const uint32_t f = c.key(w);
    if (w == 2 && f == 1) ids = c.bytes();
    else if (w == 2 && f == 8) lats = c.bytes();
    else if (w == 2 && f == 9) lons = c.bytes();
    else if (w == 2 && f == 10) kv = c.bytes();
    else c.skip(w);
  }
  Cursor ci(ids), ca(lats), co(lons), ck(kv);
  int64_t id = 0, lat = 0, lon = 0;
  while (ci.more()) {
    id += ci.zigzag();
    lat += ca.zigzag();
    lon += co.zigzag();
    tags.clear();
    while (ck.more()) {
      const uint64_t k = ck.varint();
      if (k == 0)
        break;
      const uint64_t v = ck.varint();
      tags.emplace_back(b.str(k), b.str(v));
    }
    h.node(id, b.coord(b.latOffset, lat), b.coord(b.lonOffset, lon), tags);
  }
}

void packedTags(const Block &b, std::string_view keys, std::string_view vals, Tags &tags) {
  tags.clear();
  Cursor k(keys), v(vals);
  while (k.more()) {
    const uint64_t ki = k.varint(), vi = v.varint();
    tags.emplace_back(b.str(ki), b.str(vi));
  }
}

void readNode(const Block &b, std::string_view data, PbfHandler &h, Tags &tags) {
  Cursor c(data);
  int64_t id = 0, lat = 0, lon = 0;
  std::string_view keys, vals;
  while (c.more()) {
    int w;
    const uint32_t f = c.key(w);
    if (f == 1 && w == 0) id = c.zigzag();
    else if (f == 2 && w == 2) keys = c.bytes();
    else if (f == 3 && w == 2) vals = c.bytes();
    else if (f == 8 && w == 0) lat = c.zigzag();
    else if (f == 9 && w == 0) lon = c.zigzag();
    else c.skip(w);
  }
  packedTags(b, keys, vals, tags);
  h.node(id, b.coord(b.latOffset, lat), b.coord(b.lonOffset, lon), tags);
}

void readWay(const Block &b, std::string_view data, PbfHandler &h, Tags &tags,
             std::vector<int64_t> &refs) {
  Cursor c(data);
  int64_t id = 0;
  std::string_view keys, vals, rr;
  while (c.more()) {
    int w;
    const uint32_t f = c.key(w);
    if (f == 1 && w == 0) id = int64_t(c.varint());
    else if (f == 2 && w == 2) keys = c.bytes();
    else if (f == 3 && w == 2) vals = c.bytes();
    else if (f == 8 && w == 2) rr = c.bytes();
    else c.skip(w);
  }
  packedTags(b, keys, vals, tags);
  refs.clear();
  Cursor r(rr);
  int64_t ref = 0;
  while (r.more())
    refs.push_back(ref += r.zigzag());
  h.way(id, refs, tags);
}

void readBlock(std::string_view data, PbfHandler &h) {
  Block b;
  Cursor c(data);
  while (c.more()) {
    int w;
    const uint32_t f = c.key(w);
    if (f == 1 && w == 2) {
      Cursor s(c.bytes());
      while (s.more()) {
        int sw;
        if (s.key(sw) == 1 && sw == 2) b.strings.push_back(s.bytes());
        else s.skip(sw);
      }
    } else if (f == 2 && w == 2) b.groups.push_back(c.bytes());
    else if (f == 17 && w == 0) b.granularity = int64_t(c.varint());
    else if (f == 19 && w == 0) b.latOffset = int64_t(c.varint());
    else if (f == 20 && w == 0) b.lonOffset = int64_t(c.varint());
    else c.skip(w);
  }
  Tags tags;
  std::vector<int64_t> refs;
  for (std::string_view g : b.groups) {
    Cursor gc(g);
    while (gc.more()) {
      int w;
      const uint32_t f = gc.key(w);
      if (f == 1 && w == 2) readNode(b, gc.bytes(), h, tags);
      else if (f == 2 && w == 2) readDense(b, gc.bytes(), h, tags);
      else if (f == 3 && w == 2) readWay(b, gc.bytes(), h, tags, refs);
      else gc.skip(w);
    }
  }
}

} // namespace

void readPbf(const std::string &path, PbfHandler &handler, const PbfProgress &progress,
             const std::atomic<bool> *cancel) {
  std::ifstream in(path, std::ios::binary);
  if (!in)
    throw std::runtime_error("cannot open " + path);
  in.seekg(0, std::ios::end);
  const uint64_t size = uint64_t(in.tellg());
  in.seekg(0);

  uint64_t pos = 0;
  bool sawHeader = false;
  std::string buf;
  while (pos < size) {
    if (cancel && cancel->load())
      throw Cancelled();
    uint8_t len[4];
    if (!in.read(reinterpret_cast<char *>(len), 4))
      bad("truncated file");
    const uint32_t hn = uint32_t(len[0]) << 24 | uint32_t(len[1]) << 16 | uint32_t(len[2]) << 8 | len[3];
    if (hn == 0 || hn > kMaxHeader)
      bad("wrong header");
    buf.resize(hn);
    if (!in.read(buf.data(), hn))
      bad("truncated file");
    std::string type;
    uint64_t blobSize = 0;
    Cursor c(buf);
    while (c.more()) {
      int w;
      const uint32_t f = c.key(w);
      if (f == 1 && w == 2) type = std::string(c.bytes());
      else if (f == 3 && w == 0) blobSize = c.varint();
      else c.skip(w);
    }
    if (blobSize == 0 || blobSize > kMaxBlob)
      bad("wrong block size");
    if (!sawHeader && type != "OSMHeader")
      bad("no OSM header");
    sawHeader = true;
    buf.resize(size_t(blobSize));
    if (!in.read(buf.data(), std::streamsize(blobSize)))
      bad("truncated file");
    if (type == "OSMData")
      readBlock(inflateBlob(buf), handler);
    pos += 4 + hn + blobSize;
    if (progress)
      progress(pos, size);
  }
  if (!sawHeader)
    bad("empty file");
}

} // namespace lol
