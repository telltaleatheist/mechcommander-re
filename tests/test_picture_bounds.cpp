// The picture readers and the screenshot writers stay inside the file, their buffers and the palette
// (docs/pictures.md, FIX (A)). Each file, decoder buffer and palette is its own allocation of exactly its size, so
// under the address sanitizer a read or write past one fails the run; every draw must also end.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "Color/Color.h"
#include "Engine/Writegif.h"
#include "Lib/writefolder.h"
#include "Vfx/vfx.h"
#include "check.h"

namespace {

struct Screen {
  static constexpr int32_t W = 64, H = 48;
  std::unique_ptr<uint8_t[]> buffer{new uint8_t[W * H]};
  WINDOW window{buffer.get(), W - 1, H - 1, nullptr, nullptr};
  PANE pane{&window, 0, 0, W - 1, H - 1};
  Screen() { std::memset(buffer.get(), 0xee, W * H); }
};

// A file in an allocation of exactly its size (one byte for an empty one, never read).
struct Exact {
  std::unique_ptr<uint8_t[]> data;
  uint32_t size;
  explicit Exact(const std::vector<uint8_t>& v) : data(new uint8_t[v.empty() ? 1 : v.size()]), size(uint32_t(v.size())) {
    if (!v.empty()) std::memcpy(data.get(), v.data(), v.size());
  }
};

void le16(std::vector<uint8_t>& v, uint32_t x) {
  v.push_back(uint8_t(x));
  v.push_back(uint8_t(x >> 8));
}
void be16(std::vector<uint8_t>& v, uint32_t x) {
  v.push_back(uint8_t(x >> 8));
  v.push_back(uint8_t(x));
}
void be32(std::vector<uint8_t>& v, uint32_t x) {
  be16(v, x >> 16);
  be16(v, x);
}
void tag(std::vector<uint8_t>& v, const char* t) { v.insert(v.end(), t, t + 4); }

// A GIF head: no global table, one picture of w by h with the given flags, then the code size and the data.
std::vector<uint8_t> gif(uint32_t w, uint32_t h, uint8_t flags, uint8_t codeSize, const std::vector<uint8_t>& data) {
  std::vector<uint8_t> v = {'G', 'I', 'F', '8', '7', 'a'};
  le16(v, w), le16(v, h);
  v.insert(v.end(), {0x70, 0, 0, ','});
  le16(v, 0), le16(v, 0), le16(v, w), le16(v, h);
  v.push_back(flags);
  v.push_back(codeSize);
  v.insert(v.end(), data.begin(), data.end());
  return v;
}

std::vector<uint8_t> pcx(uint32_t lineBytes, uint32_t rows, const std::vector<uint8_t>& body) {
  std::vector<uint8_t> v(128, 0);
  v[0] = 0x0a, v[1] = 5, v[2] = 1, v[3] = 8;
  v[10] = uint8_t(rows - 1), v[11] = uint8_t((rows - 1) >> 8);
  v[0x42] = uint8_t(lineBytes), v[0x43] = uint8_t(lineBytes >> 8);
  v.insert(v.end(), body.begin(), body.end());
  return v;
}

// An IFF file: FORM, its type, BMHD (when width isn't -1), CMAP of `cmap` bytes, BODY.
std::vector<uint8_t> iff(const char* type, int64_t width, uint32_t height, uint8_t compression, uint32_t cmap,
                         const std::vector<uint8_t>& body) {
  std::vector<uint8_t> v;
  tag(v, "FORM");
  be32(v, 0);
  tag(v, type);
  if (width >= 0) {
    tag(v, "BMHD");
    be32(v, 20);
    be16(v, uint32_t(width)), be16(v, height), be16(v, 0), be16(v, 0);
    v.insert(v.end(), {8, 0, compression, 0});
    be16(v, 0);
    v.insert(v.end(), {10, 11});
    be16(v, 320), be16(v, 200);
  }
  tag(v, "CMAP");
  be32(v, cmap);
  v.insert(v.end(), cmap, 0x40);
  tag(v, "BODY");
  be32(v, uint32_t(body.size()));
  v.insert(v.end(), body.begin(), body.end());
  return v;
}

void drawAll(const std::vector<uint8_t>& file) {
  Screen s;
  Exact f(file);
  std::unique_ptr<uint8_t[]> work(new uint8_t[0x502e]);
  std::memset(work.get(), 0x5a, 0x502e);
  std::unique_ptr<uint8_t[]> palette(new uint8_t[0x300]);
  VFX_GIF_draw(&s.pane, f.data.get(), work.get(), f.size);
  VFX_GIF_palette(f.data.get(), palette.get(), f.size);
  VFX_GIF_resolution(f.data.get(), f.size);
  VFX_PCX_draw(&s.pane, f.data.get(), f.size);
  VFX_PCX_palette(f.data.get(), int32_t(f.size), palette.get());
  VFX_PCX_resolution(f.data.get(), f.size);
  VFX_ILBM_draw(&s.pane, f.data.get(), f.size);
  VFX_ILBM_palette(f.data.get(), palette.get(), f.size);
  VFX_ILBM_resolution(f.data.get(), f.size);
}

}  // namespace

// Files that send the original past their end or its buffers: each reader, each must end inside them.
TEST(picture_bounds_broken) {
  // GIF: no data, no end code, a code size of 12 and of 31 (a clear code past the tables), a block of length 0,
  // a first code not in the table (its first byte 0xffff codes along), no width (rows never end), interlaced with
  // no height (the pass runs past the step tables), a width past the row buffers.
  drawAll(gif(10, 4, 0, 8, {}));
  drawAll(gif(10, 4, 0, 8, {3, 0x00, 0x01, 0x02}));
  drawAll(gif(10, 4, 0, 12, {4, 0xff, 0xff, 0xff, 0xff}));
  drawAll(gif(10, 4, 0, 31, {4, 0x12, 0x34, 0x56, 0x78}));
  drawAll(gif(10, 4, 0, 8, {0, 0x80, 0x01, 0x02, 0x03, 0x04, 0x05}));
  drawAll(gif(10, 4, 0, 2, {2, 0x3c, 0x00, 0}));
  drawAll(gif(0, 4, 0, 2, {8, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0}));
  drawAll(gif(4, 0, 0x40, 2, {8, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0}));
  {
    std::vector<uint8_t> data = {255};
    data.insert(data.end(), 255, 0x00);  // 8-bit codes 0 (with the code size growing): many pixels
    drawAll(gif(0xffff, 2, 0, 8, data));
  }
  // A table run past 4,096 codes with no clear: random 12-bit codes.
  {
    std::mt19937 r(5);
    std::vector<uint8_t> data;
    for (int b = 0; b < 60; ++b) {
      data.push_back(255);
      for (int i = 0; i < 255; ++i) data.push_back(uint8_t(r()));
    }
    data.push_back(0);
    drawAll(gif(640, 480, 0, 8, data));
  }
  // PCX: no rows of data, a row longer than the block, runs past the file.
  drawAll(pcx(10, 3, {}));
  drawAll(pcx(0xffff, 2, {0xff, 0x11, 0xff, 0x22}));
  drawAll(pcx(5, 1000, {0xc5, 0x10}));
  drawAll(pcx(0, 3, {1, 2, 3}));
  // IFF: no BMHD, no BODY, no CMAP, a body cut short (packed and not), a row longer than the unpacked buffer, a
  // width of 0, a chunk whose length runs past the end, a file of under 12 bytes.
  drawAll(iff("ILBM", -1, 0, 0, 768, {1, 2, 3}));
  drawAll(iff("PBM ", 20, 10, 1, 0, {0x81, 0x55}));
  drawAll(iff("ILBM", 40, 10, 0, 768, {1, 2, 3}));
  drawAll(iff("PBM ", 0xffff, 3, 1, 768, {0x81, 0x55, 0x81, 0x66}));
  drawAll(iff("PBM ", 0, 3, 0, 768, {1, 2}));
  drawAll(iff("ILBM", 33, 0, 1, 768, {0x81, 0x55}));
  {
    std::vector<uint8_t> v = iff("PBM ", 8, 2, 0, 16, {1, 2, 3});
    v[16 + 6] = 0xff, v[16 + 7] = 0xff;  // BMHD's length
    drawAll(v);
  }
  drawAll({'F', 'O', 'R', 'M', 0, 0});
  drawAll({});
  EXPECT(true);
}

// Random damage to each kind of small file: every reader must end inside them.
TEST(picture_bounds_random) {
  std::mt19937 r(35);
  const std::vector<std::vector<uint8_t>> seeds = {
      gif(16, 8, 0, 4, {6, 0x10, 0x32, 0x54, 0x76, 0x98, 0x0b, 0}),
      gif(16, 8, 0x40, 2, {4, 0x8c, 0x2d, 0x99, 0x01, 0}),
      pcx(16, 8, {0xc8, 1, 0xc8, 2, 3, 4, 5}),
      iff("ILBM", 16, 4, 1, 768, {0xf1, 0x33, 0xf1, 0x44}),
      iff("PBM ", 9, 4, 0, 96, std::vector<uint8_t>(40, 7)),
  };
  int files = 0;
  for (int k = 0; k < 4000; ++k) {
    std::vector<uint8_t> v = seeds[size_t(k) % seeds.size()];
    switch (r() % 4) {
      case 0: v.resize(r() % (v.size() + 1)); break;
      case 1:
        for (int i = int(r() % 6); i >= 0; --i) v[r() % v.size()] = uint8_t(r());
        break;
      case 2: v.resize(v.size() + r() % 64, uint8_t(r())); break;
      default:
        for (int i = int(r() % 3); i >= 0 && v.size() > 40; --i) v[r() % 40] = uint8_t(r() & 1 ? 0xff : r());
    }
    drawAll(v);
    ++files;
  }
  EXPECT(files == 4000);
}

// The screenshot writers: a palette of fewer than 256 colors (its own allocation) and none at all; the files go in
// the write folder.
TEST(picture_bounds_screenshots) {
  namespace fs = std::filesystem;
  const fs::path folder = fs::path(MCG_TEST_TMP) / "shots";
  fs::create_directories(folder);
  setWriteFolder(folder.string());
  Palette* saved = gamePalette;
  alignas(Palette) static unsigned char block[sizeof(Palette)];
  std::memset(block, 0, sizeof block);
  auto* p = reinterpret_cast<Palette*>(block);
  std::unique_ptr<uint8_t[]> rgb(new uint8_t[10 * 3]);
  std::memset(rgb.get(), 0x3f, 30);
  p->rgb = rgb.get();
  p->numColors = 10;
  gamePalette = p;
  std::unique_ptr<uint8_t[]> image(new uint8_t[16 * 4]);
  for (int i = 0; i < 64; ++i) image[i] = uint8_t(i * 4);
  writeTGA8Bit("a.tga", image.get(), 16, 4);
  writeTGA("b.tga", image.get(), 16, 4);
  gamePalette = nullptr;
  writeTGA8Bit("c.tga", image.get(), 16, 4);
  gamePalette = saved;
  setWriteFolder("");
  EXPECT(fs::file_size(folder / "a.tga") == 18 + 768 + 64);
  EXPECT(fs::file_size(folder / "b.tga") == 18 + 64 * 3);
  EXPECT(fs::file_size(folder / "c.tga") == 18 + 768 + 64);
  EXPECT(!fs::exists("a.tga"));
}
