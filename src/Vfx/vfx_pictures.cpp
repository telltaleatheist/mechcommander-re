// vfx.lib's picture readers: GIF, PCX and IFF (ILBM and PBM) pictures drawn into a pane a row at a time, and their
// palettes and sizes (docs/pictures.md).
//
// Every reader takes the file's size as its last argument (FIX (A)): the original takes only the file's address and
// trusts its numbers, reading on past its end (a chunk it can't find, a truncated picture); the port reads 0 there and
// stops the draw at the first row or code that starts past the end.
#include <cstring>
#include <vector>

#include "Vfx/vfx.h"

namespace {

// MCX.EXE 2.99.7.2601 @ 0x007a8645 (the row buffer, 0xd00 bytes), 0x007a9345 (the IFF row's unpacked bytes, 0x600),
// 0x007a9945 (the GIF code masks, 9 bytes), 0x007a994e (the interlace steps, 5), 0x007a9953 (the interlace starts, 5):
// one block, as in the exe, so a row that overruns one runs into the next as there (docs/pictures.md).
constexpr uint32_t ROW = 0, UNPACKED = 0xd00, MASKS = 0x1300, STEPS = 0x1309, STARTS = 0x130e, ROOM = 0x1313;
uint8_t statics[ROOM] = {};
PANE* gifPane = nullptr;  // 0x007a9958

void resetStatics() {
  static const uint8_t tail[ROOM - MASKS] = {0x00, 0x01, 0x03, 0x07, 0x0f, 0x1f, 0x3f, 0x7f, 0xff, 8, 8, 4, 2, 0,
                                             0,    4,    2,    1,    0};
  std::memset(statics, 0, MASKS);
  std::memcpy(statics + MASKS, tail, sizeof tail);
}

struct Init {
  Init() { resetStatics(); }
} init;

// FIX (A): the block's bytes past its end (the pane pointer and the exe's other data in the original) aren't
// written, and read as 0.
uint8_t getStatic(uint64_t i) { return i < ROOM ? statics[i] : 0; }
void putStatic(uint32_t i, uint8_t v) {
  if (i < ROOM) statics[i] = v;
}

// The row buffer copied into the pane. FIX (A): a row longer than the block copies the part inside it.
void rowToPane(PANE* pane, int32_t y, int32_t count) {
  VFX_line_to_pane(pane, y, statics + ROW, count > int32_t(ROOM) ? int32_t(ROOM) : count);
}

// The file, read a byte at a time; past its end 0 (and `over` set).
struct In {
  const uint8_t* data;
  uint32_t size;
  uint32_t at = 0;
  bool over = false;

  uint8_t at8(uint32_t i) {
    if (i < size) return data[i];
    over = true;
    return 0;
  }
  uint8_t next() { return at8(at++); }
  uint32_t le16(uint32_t i) { return uint32_t(at8(i)) | uint32_t(at8(i + 1)) << 8; }
  uint32_t be16(uint32_t i) { return uint32_t(at8(i)) << 8 | at8(i + 1); }
  bool same(uint32_t i, const char* tag) {
    for (int k = 0; k < 4; ++k)
      if (at8(i + k) != uint8_t(tag[k])) return false;
    return true;
  }
};

// MCX.EXE 2.99.7.2601 @ 0x00771794 _find_ILBM_property (find_ILBM_property)
// The data of the first chunk with this tag after the 12-byte FORM head: zero bytes between chunks skipped, each
// chunk's length taken from the low 16 bits of its 32-bit big-endian length. FIX (A): -1 when the file ends first;
// the original searches on through memory.
int64_t findProperty(const char* tag, In& in) {
  uint32_t at = 12;
  for (;;) {
    if (at >= in.size) return -1;
    if (in.data[at] == 0) {
      ++at;
      continue;
    }
    if (in.same(at, tag)) return int64_t(at) + 8;
    at += 8 + in.be16(at + 6);
  }
}

// The GIF decoder's state, in the caller's buffer of 0x502e bytes (VFX_GIF_draw):
//   +0 the next code, +4 the code at which the code size grows, +8 the row's next pixel, +0xc the row,
//   +0x10 the bytes left in the data block, +0x14 the bits read ahead, +0x18 their count, +0x1c the code size,
//   +0x20 the pixels left in the row, +0x24 the width, +0x28 the height, +0x2c the interlace flag (byte),
//   +0x2d the interlace pass (byte), +0x2e a code's bytes as they are found (4,096), +0x102e each code's first
//   byte, +0x202e its last, +0x302e the code before it (16 bits; 0xffff none, 0xfffe not yet a code).
// Addresses wrap at 32 bits as the original's do. FIX (A): a byte past the buffer isn't written and reads as 0.
constexpr uint32_t WORK = 0x502e, STACK = 0x2e, FIRST = 0x102e, LAST = 0x202e, PREFIX = 0x302e;

struct Gif {
  uint8_t* w;
  In in;
  bool stop = false;  // FIX (A): the draw ends (the data ran out, or a code's bytes ran past the buffer)

  uint8_t rd8(uint32_t o) const { return o < WORK ? w[o] : 0; }
  void wr8(uint32_t o, uint8_t v) {
    if (o < WORK) w[o] = v;
  }
  uint32_t rd16(uint32_t o) const { return rd8(o) | uint32_t(rd8(o + 1)) << 8; }
  void wr16(uint32_t o, uint32_t v) {
    wr8(o, uint8_t(v));
    wr8(o + 1, uint8_t(v >> 8));
  }
  uint32_t rd32(uint32_t o) const { return rd16(o) | rd16(o + 2) << 16; }
  void wr32(uint32_t o, uint32_t v) {
    wr16(o, v);
    wr16(o + 2, v >> 16);
  }

  // MCX.EXE 2.99.7.2601 @ 0x00771acf _GIF_init_codetable (GIF_init_codetable)
  void initCodeTable(uint32_t clear) {
    wr32(0, clear + 2);
    wr32(4, clear << 1);
    int32_t i = 0;
    for (; i < int32_t(clear); ++i) {
      if (uint32_t(i) >= WORK) {  // every write from here on lies past the buffer (FIX (A), above)
        i = int32_t(clear);
        break;
      }
      wr8(FIRST + i, uint8_t(i));
      wr8(LAST + i, uint8_t(i));
      wr16(PREFIX + 2 * uint32_t(i), 0xffff);
    }
    for (; i < 0x1000; ++i) wr16(PREFIX + 2 * uint32_t(i), 0xfffe);
  }

  // MCX.EXE 2.99.7.2601 @ 0x00771b17 _GIF_getb (GIF_getb): the next byte of the data blocks.
  uint32_t getb() {
    if (rd32(0x10) == 0) wr32(0x10, in.next());
    const uint32_t v = in.next();
    wr32(0x10, rd32(0x10) - 1);
    return v;
  }

  // MCX.EXE 2.99.7.2601 @ 0x00771b30 _GIF_getbcode (GIF_getbcode): the next n bits (n up to 8; the mask from the
  // table after the row buffers, so a larger n takes the bytes after it).
  uint32_t getbcode(uint32_t n) {
    if (rd32(0x18) == 0) {
      wr32(0x14, getb());
      wr32(0x18, 8);
    }
    if (int32_t(rd32(0x18)) < int32_t(n)) {
      const uint32_t v = getb();
      wr32(0x14, rd32(0x14) | v << (rd32(0x18) & 31));
      wr32(0x18, rd32(0x18) + 8);
    }
    const uint32_t code = rd32(0x14) & getStatic(uint64_t(MASKS) + n);
    wr32(0x18, rd32(0x18) - n);
    wr32(0x14, rd32(0x14) >> (n & 31));
    return code;
  }

  // MCX.EXE 2.99.7.2601 @ 0x00771b76 _GIF_insertcode (GIF_insertcode): a new code, `prev` followed by the first
  // byte of `of`.
  void insertCode(uint32_t prev, uint32_t of) {
    // `next` read again before each write, as the original does (a write may land on it).
    wr16(PREFIX + 2 * rd32(0), prev);
    const uint8_t last = rd8(FIRST + of);
    wr8(LAST + rd32(0), last);
    const uint8_t first = rd8(FIRST + prev);
    wr8(FIRST + rd32(0), first);
    wr32(0, rd32(0) + 1);
    if (rd32(0) == rd32(4) && int32_t(rd32(0x1c)) < 12) {
      wr32(0x1c, rd32(0x1c) + 1);
      wr32(4, rd32(4) << 1);
    }
  }

  // MCX.EXE 2.99.7.2601 @ 0x00771bbc _GIF_dopixel (GIF_dopixel)
  void doPixel(uint8_t v) {
    putStatic(ROW + rd32(8), v);
    wr32(8, rd32(8) + 1);
    wr32(0x20, rd32(0x20) - 1);
    if (rd32(0x20) != 0) return;
    rowToPane(gifPane, int32_t(rd32(0xc)), int32_t(rd32(0x24)));
    wr32(8, 0);
    wr32(0x20, rd32(0x24));
    if (rd8(0x2c) != 0) {
      wr32(0xc, rd32(0xc) + getStatic(STEPS + rd8(0x2d)));
      if (int32_t(rd32(0xc)) >= int32_t(rd32(0x28))) {
        wr8(0x2d, uint8_t(rd8(0x2d) + 1));
        wr32(0xc, getStatic(STARTS + rd8(0x2d)));
      }
    } else {
      wr32(0xc, rd32(0xc) + 1);
      if (int32_t(rd32(0xc)) >= int32_t(rd32(0x28))) wr32(0xc, 0);
    }
  }
};

// A GIF's color tables: 3 << ((flags & 7) + 1) bytes when bit 7 is set.
uint32_t tableBytes(uint8_t flags) { return (flags & 0x80) ? 3u << ((flags & 7) + 1) : 0; }

}  // namespace

// For the tests: the block of row buffers and tables (ROOM bytes), read or set.
void VFX_picture_statics(uint8_t* out) { std::memcpy(out, statics, ROOM); }
void VFX_picture_statics_set(const uint8_t* in) { std::memcpy(statics, in, ROOM); }

// MCX.EXE 2.99.7.2601 @ 0x007717d6 _VFX_ILBM_draw (VFX_ILBM_draw)
// Never called; preserved. An IFF picture (FORM ILBM: 8 bit planes; any other FORM type: one byte a pixel) drawn
// from the pane's corner, cut to the pane's width and height. Returns the low byte of BMHD's transparent color; the
// original returns what was on its stack when masking is 1 (nothing drawn); the port returns 0.
int32_t VFX_ILBM_draw(PANE* pane, const uint8_t* ilbm, uint32_t size) {
  In in{ilbm, size};
  const int32_t paneW = int32_t(uint32_t(pane->x1) - uint32_t(pane->x0) + 1);
  const int32_t paneH = int32_t(uint32_t(pane->y1) - uint32_t(pane->y0) + 1);
  const bool planar = (uint32_t(in.at8(8)) | uint32_t(in.at8(9)) << 8 | uint32_t(in.at8(10)) << 16 |
                       uint32_t(in.at8(11)) << 24) == 0x4d424c49;  // "ILBM"
  const int64_t bmhd = findProperty("BMHD", in);
  if (bmhd < 0) return 0;  // FIX (A): no BMHD in the file
  const uint32_t at = uint32_t(bmhd);
  int32_t width = int32_t(in.be16(at));
  int32_t height = int32_t(in.be16(at + 2));
  if (height >= paneH) height = paneH;
  uint32_t rows = uint32_t(height);  // counted down to 0, so 0 or less runs through 2^32 (the file ends first)
  if (in.at8(at + 9) == 1) return 0;  // masking 1: nothing drawn
  const uint8_t compression = in.at8(at + 10);
  const int32_t transparent = in.at8(at + 13);
  int32_t planeRow = (width >> 3) + ((width & 7) != 0);
  planeRow += planeRow & 1;
  const int32_t rowBytes = width + (width & 1);
  // FIX (A): a picture of no width draws nothing; the original's row copy runs through 2^32 bytes.
  if (width == 0) return transparent;
  if (width >= paneW) width = paneW;
  const int64_t body = findProperty("BODY", in);
  if (body < 0) return transparent;  // FIX (A): no BODY in the file
  uint32_t src = uint32_t(body);
  int32_t y = 0;
  do {
    if (src >= size) break;  // FIX (A): the rows end with the file
    bool fromFile = true;
    uint32_t row = src;
    if (compression == 1) {  // ByteRun1, into the unpacked row
      uint32_t o = UNPACKED;
      while (o < UNPACKED + uint32_t(rowBytes)) {
        const uint32_t n = in.at8(src++);
        if (n == 0x80) continue;
        if (n < 0x80) {
          for (uint32_t k = 0; k <= n; ++k) putStatic(o++, in.at8(src++));
        } else {
          const uint8_t v = in.at8(src++);
          for (uint32_t k = 0; k < uint8_t(1 - n); ++k) putStatic(o++, v);
        }
      }
      fromFile = false;
      row = UNPACKED;
    } else {
      src += uint32_t(rowBytes);
    }
    auto source = [&](uint32_t i) { return fromFile ? in.at8(row + i) : getStatic(row + i); };
    if (planar) {
      // Each pixel's bit from each of the 8 planes (rows of planeRow bytes, one after another).
      int32_t left = width, bytes = planeRow;
      uint32_t o = ROW, b = 0;
      for (;;) {
        bool done = false;
        for (uint8_t bit = 0x80; bit; bit >>= 1) {
          uint8_t v = 0;
          uint32_t plane = 0;
          for (uint32_t p = 1; p < 0x100; p <<= 1, plane += uint32_t(planeRow))
            if (source(b + plane) & bit) v |= uint8_t(p);
          putStatic(o++, v);
          if (--left == 0) {
            done = true;
            break;
          }
        }
        if (done) break;
        ++b;
        if (--bytes == 0) break;
      }
      rowToPane(pane, y, width);
    } else if (fromFile) {
      if (width <= 0 || uint64_t(row) + uint32_t(width) <= size) {
        VFX_line_to_pane(pane, y, ilbm + row, width);
      } else {  // FIX (A): a row running past the file's end copied with 0 there; the original copies what follows
        std::vector<uint8_t> copy(static_cast<size_t>(width));
        for (int32_t i = 0; i < width; ++i) copy[size_t(i)] = in.at8(row + uint32_t(i));
        VFX_line_to_pane(pane, y, copy.data(), width);
      }
    } else {
      VFX_line_to_pane(pane, y, statics + UNPACKED, width > int32_t(ROOM - UNPACKED) ? int32_t(ROOM - UNPACKED)
                                                                                     : width);
    }
    ++y;
  } while (--rows != 0);
  return transparent;
}

// MCX.EXE 2.99.7.2601 @ 0x0077199d _VFX_ILBM_palette (VFX_ILBM_palette)
// Never called; preserved. CMAP's first 256 colors, each byte taken to 6 bits.
void VFX_ILBM_palette(const uint8_t* ilbm, uint8_t* palette, uint32_t size) {
  In in{ilbm, size};
  const int64_t cmap = findProperty("CMAP", in);
  if (cmap < 0) return;  // FIX (A): no CMAP in the file
  for (uint32_t i = 0; i < 0x300; ++i) palette[i] = in.at8(uint32_t(cmap) + i) >> 2;
}

// MCX.EXE 2.99.7.2601 @ 0x007719ce _VFX_ILBM_resolution (VFX_ILBM_resolution)
// Never called; preserved. BMHD's width << 16 | height.
uint32_t VFX_ILBM_resolution(const uint8_t* ilbm, uint32_t size) {
  In in{ilbm, size};
  const int64_t bmhd = findProperty("BMHD", in);
  if (bmhd < 0) return 0;  // FIX (A): no BMHD in the file
  return in.be16(uint32_t(bmhd)) << 16 | in.be16(uint32_t(bmhd) + 2);
}

// MCX.EXE 2.99.7.2601 @ 0x007719fb _VFX_PCX_draw (VFX_PCX_draw)
// Never called; preserved. A PCX picture's rows (ymax - ymin in 16 bits, plus one) of bytesPerLine bytes each,
// unpacked into the row buffer (a run may overshoot the row; the overshoot isn't carried) and copied into the pane
// from its corner. Returns 0.
int32_t VFX_PCX_draw(PANE* pane, const uint8_t* pcx, uint32_t size) {
  In in{pcx, size};
  const int32_t rows = int32_t((in.le16(0xa) - in.le16(6)) & 0xffff);
  const uint32_t lineBytes = in.le16(0x42);
  in.at = 0x80;
  for (int32_t y = 0; y <= rows; ++y) {
    if (in.at >= size) break;  // FIX (A): the rows end with the file
    uint32_t o = ROW;
    do {
      const uint8_t b = in.next();
      if ((b & 0xc0) == 0xc0) {
        const uint8_t v = in.next();
        for (uint32_t k = 0; k < uint32_t(b & 0x3f); ++k) putStatic(o++, v);
      } else {
        putStatic(o++, b);
      }
    } while (o < ROW + lineBytes);
    rowToPane(pane, y, int32_t(lineBytes));
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00771a7d _VFX_PCX_palette (VFX_PCX_palette)
// Never called; preserved. The file's last 768 bytes, each taken to 6 bits.
void VFX_PCX_palette(const uint8_t* pcx, int32_t size, uint8_t* palette) {
  In in{pcx, uint32_t(size)};
  for (uint32_t i = 0; i < 0x300; ++i) palette[i] = in.at8(uint32_t(size) - 0x300 + i) >> 2;
}

// MCX.EXE 2.99.7.2601 @ 0x00771aa8 _VFX_PCX_resolution (VFX_PCX_resolution)
// Never called; preserved. (xmax - xmin + 1) << 16 | (ymax - ymin + 1), each in 16 bits.
uint32_t VFX_PCX_resolution(const uint8_t* pcx, uint32_t size) {
  In in{pcx, size};
  return ((in.le16(8) - in.le16(4) + 1) & 0xffff) << 16 | ((in.le16(0xa) - in.le16(6) + 1) & 0xffff);
}

// MCX.EXE 2.99.7.2601 @ 0x00771c39 _VFX_GIF_draw (VFX_GIF_draw)
// A GIF's first picture (the descriptor right after the global color table: no extension blocks skipped) drawn from
// the pane's corner, its rows in order or interlaced, through `work` (0x502e bytes, the decoder's state, above).
// Returns the background color's index. FIX (A): the draw ends where the data runs out or a code's bytes would run
// past `work`; the original reads and writes on through memory.
int32_t VFX_GIF_draw(PANE* pane, const uint8_t* gif, uint8_t* work, uint32_t size) {
  gifPane = pane;
  Gif g{work, In{gif, size}};
  In& in = g.in;
  std::memset(work, 0, STACK);
  const int32_t background = in.at8(0xb);
  uint32_t at = 0xd + tableBytes(in.at8(0xa));
  g.wr32(0x24, in.le16(at + 5));
  g.wr32(0x28, in.le16(at + 7));
  const uint8_t flags = in.at8(at + 9);
  g.wr8(0x2c, flags & 0x40);
  at += 10 + tableBytes(flags);
  g.wr32(0x10, 0);
  in.at = at;
  const uint32_t minSize = in.next();
  const uint32_t clear = 1u << (minSize & 31), end = clear + 1;
  g.wr32(0x1c, minSize + 1);
  g.initCodeTable(clear);
  uint32_t prev = 0xffff;
  g.wr8(0x2d, 0);
  g.wr32(0x20, g.rd32(0x24));
  g.wr32(8, 0);
  g.wr32(0xc, 0);
  constexpr uint32_t depth = 8;  // the bits a pixel (edx); always 8, so the two-pixels-a-byte path below never runs
  for (;;) {
    if (in.over) return background;  // FIX (A), above
    const uint32_t bits = g.rd32(0x1c);
    uint32_t code;
    if (int32_t(bits) <= 8) {
      code = g.getbcode(bits);
    } else {
      const uint32_t low = g.getbcode(8);
      code = g.getbcode(bits - 8) << 8 | low;
    }
    if (in.over) return background;
    if (code == clear) {
      g.initCodeTable(clear);
      g.wr32(0x1c, minSize + 1);
      prev = 0xffff;
      continue;
    }
    if (code == end) {  // the rest of the data blocks skipped
      for (;;) {
        while (g.rd32(0x10) != 0) {
          in.next();
          g.wr32(0x10, g.rd32(0x10) - 1);
          if (in.over) return background;
        }
        g.wr32(0x10, in.next());
        if (in.over || g.rd32(0x10) == 0) break;
      }
      return background;
    }
    if (g.rd16(PREFIX + 2 * code) != 0xfffe) {
      if (prev != 0xffff) g.insertCode(prev, code);
    } else {
      g.insertCode(prev, prev);
    }
    // The code's bytes, last first, then drawn first first.
    uint32_t c = code, sp = STACK, count = 0;
    do {
      if (sp >= WORK) return background;  // FIX (A), above
      g.wr8(sp++, g.rd8(LAST + c));
      ++count;
      c = g.rd16(PREFIX + 2 * c);
    } while (c != 0xffff);
    if (depth == 1) {
      do {
        --sp;
        g.doPixel(g.rd8(sp) & 1);
        g.doPixel(uint8_t(g.rd8(sp) >> 1));
      } while (--count);
    } else {
      do {
        --sp;
        g.doPixel(g.rd8(sp));
      } while (--count);
    }
    prev = code;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00771e52 _VFX_GIF_palette (VFX_GIF_palette)
// The global color table, then the first picture's own table over it, each byte taken to 6 bits.
void VFX_GIF_palette(const uint8_t* gif, uint8_t* palette, uint32_t size) {
  In in{gif, size};
  uint32_t at = 0xd;
  uint32_t n = tableBytes(in.at8(0xa));
  for (uint32_t i = 0; i < n; ++i) palette[i] = in.at8(at++) >> 2;
  n = tableBytes(in.at8(at + 9));
  at += 10;
  for (uint32_t i = 0; i < n; ++i) palette[i] = in.at8(at++) >> 2;
}

// MCX.EXE 2.99.7.2601 @ 0x00771eb3 _VFX_GIF_resolution (VFX_GIF_resolution)
// The first picture's width << 16 | height.
uint32_t VFX_GIF_resolution(const uint8_t* gif, uint32_t size) {
  In in{gif, size};
  const uint32_t at = 0xd + tableBytes(in.at8(0xa));
  return in.le16(at + 5) << 16 | in.le16(at + 7);
}
