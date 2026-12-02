// The game's own shape drawing (the original's L:\mcx\Vfx\vfx_translatedraw.cpp, inline assembly), ported by its
// behavior: a shape from a VFX shape table, plain or recolored, and alpha shapes blended through AlphaTable.
// docs/sprites.md.
//
// A shape's rows are runs of tokens: an even token n*2 repeats the next byte n times, an odd one n*2+1 copies the
// next n bytes, 1 skips the next byte's count of pixels and 0 ends the row. A shape whose rows start with the word 3
// (one pixel of color 0) is an alpha shape: each pixel becomes AlphaTable[color * 256 + the screen's pixel].
#include "Vfx/canvas.h"
#include "Vfx/sprites.h"

using sprites::Canvas;
using sprites::off32;
using sprites::TPtr;
using sprites::u16at;
using sprites::u32at;

// MCX.EXE 2.99.7.2601 @ 0x008024dc ?lookaside@@3IA (lookaside)
uint8_t* lookaside;

namespace {

enum class Mode { Draw, Translate };

// Past a row's tokens, to the next row.
TPtr skipRow(TPtr p) {
  for (;;) {
    const uint8_t t = *p;
    if (t == 0) return p + 1;
    if ((t & 1) && (t >> 1)) {
      p += 1 + (t >> 1);
    } else {
      p += 2;
    }
  }
}

// What a pixel becomes. `first` is the translated alpha run's quirk: only a run's first pixel is blended with its
// color; the original clears the color then, so the rest take AlphaTable's row 0 (docs/sprites.md).
struct Pixel {
  Mode mode;
  bool alpha;
  const Canvas& canvas;
  uint8_t of(uint8_t color, int64_t pos) const {
    if (!alpha) return mode == Mode::Translate ? lookaside[color] : color;
    const uint8_t blended = AlphaTable[(uint32_t(color) << 8) | canvas.get(pos)];
    return mode == Mode::Translate ? lookaside[blended] : blended;
  }
};

void draw(Mode mode, PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y) {
  // FIX (A): read only inside the table, the rows ending with it (Vfx/canvas.h, docs/sprites.md).
  TPtr p = sprites::shapeData(shapeTable, shapeNumber) + 0x18;
  bool alpha = u16at(p) == 3;
  // The clip: the pane, its near edges at least 0 and its far ones at most the window's width and height (not one
  // less: a row or column past the window can be written, docs/sprites.md).
  const WINDOW* w = pane->window;
  const uint32_t cx0 = uint32_t(pane->x0 & ~(pane->x0 >> 31));
  const uint32_t cy0 = uint32_t(pane->y0 & ~(pane->y0 >> 31));
  const uint32_t width = uint32_t(w->x_max) + 1, height = uint32_t(w->y_max) + 1;
  const uint32_t cx1 = pane->x1 >= int32_t(width) ? width : uint32_t(pane->x1);
  const uint32_t cy1 = pane->y1 >= int32_t(height) ? height : uint32_t(pane->y1);
  const uint32_t xmin = u32at(p - 0x10), ymin = u32at(p - 0xc), xmax = u32at(p - 8), ymax = u32at(p - 4);
  uint32_t top = ymin + uint32_t(y);
  uint32_t rows = ymax - ymin + 1;
  if (int32_t(top) < int32_t(cy0)) {
    uint32_t k = cy0 - top;
    if (rows <= k) return;
    rows -= k;
    for (; k && !p.past(); --k) p = skipRow(p);  // past the table every row is empty
    top = cy0;
  }
  // The bottom: the plain draw's alpha shapes keep one row less.
  const uint32_t last = top + rows - (alpha && mode == Mode::Draw ? 0 : 1);
  if (last > cy1) {
    const uint32_t d = last - cy1;
    if (rows <= d) return;
    rows -= d;
    // The recolored draw's alpha shapes cut at the bottom go on in its plain code (the original jumps there,
    // 0x006b8870): drawn as plain recolored shapes, unblended (docs/sprites.md).
    if (mode == Mode::Translate) alpha = false;
  }
  const uint32_t span = xmax - xmin;
  // The plain draw puts alpha shapes one pixel to the right.
  const uint32_t left = xmin + uint32_t(x) + (alpha && mode == Mode::Draw ? 1 : 0);
  bool clipped;
  if (int32_t(left) < int32_t(cx0)) {
    if (span <= cx0 - left) return;  // the shape's last column at cx0 or before
    clipped = true;
  } else {
    // The right edge: each variant tests it its own way (docs/sprites.md).
    const uint32_t right = span + left - (mode == Mode::Translate ? 1 : 0);
    clipped = (mode == Mode::Translate && !alpha) ? right >= cx1 : right > cx1;
    if (clipped && left <= right - cx1) return;
  }
  // FIX (A): a shape of no rows draws nothing; the original's row count would run down from 0 through 2^32 rows,
  // far past the table.
  if (rows == 0) return;
  const Canvas canvas(w);
  const Pixel px{mode, alpha, canvas};
  int64_t rowStart = off32(top * width + left);
  if (!clipped) {
    for (; rows; --rows, rowStart += width) {
      if (p.past()) return;
      int64_t pos = rowStart;
      for (;;) {
        const uint8_t t = *p++;
        uint32_t n = t >> 1;
        if (t == 0) break;
        if (t == 1) {
          pos += *p++;
        } else if (t & 1) {
          for (; n; --n, ++pos) canvas.put(pos, px.of(*p++, pos));
        } else {
          uint8_t c = *p++;
          for (; n; --n, ++pos) {
            canvas.put(pos, px.of(c, pos));
            if (alpha && mode == Mode::Translate) c = 0;
          }
        }
      }
    }
    return;
  }
  int64_t lo = off32(top * width + cx0), hi = off32(top * width + cx1);
  int64_t pos = rowStart;
  for (;;) {
    const uint8_t t = *p++;
    uint32_t n = t >> 1;
    if (t == 0) {
      lo += width;
      hi += width;
      rowStart += width;
      pos = rowStart;
      if (--rows == 0 || p.past()) return;
    } else if (t == 1) {
      pos += *p++;
      // FIX (A): the original's recolored draw goes on after a skip only when the screen's address is 0x8xxxxxxx
      // (where Windows 9x put DirectDraw surfaces), and otherwise stops the shape there (docs/sprites.md).
    } else if (t & 1) {
      for (; n; --n, ++pos, ++p) {
        if (pos < lo) continue;
        if (pos > hi) {
          p += n;
          break;
        }
        canvas.put(pos, px.of(*p, pos));
      }
    } else {
      uint8_t c = *p++;
      for (; n; --n, ++pos) {
        if (pos < lo) continue;
        if (pos > hi) break;
        const uint8_t v = px.of(c, pos);
        canvas.put(pos, v);
        if (alpha && mode == Mode::Translate) c = 0;
        // The clipped recolored run keeps what it wrote and recolors that again for the next pixel: its k-th pixel
        // inside the pane is the color recolored k times (docs/sprites.md).
        if (!alpha && mode == Mode::Translate) c = v;
      }
    }
  }
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006b7f00 ?AG_shape_draw@@YAXPAU_pane@@PAXJJJ@Z (AG_shape_draw)
void AG_shape_draw(PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y) {
  draw(Mode::Draw, pane, shapeTable, shapeNumber, x, y);
}

// MCX.EXE 2.99.7.2601 @ 0x006b83c0 ?AG_shape_lookaside@@YAXPAE@Z (AG_shape_lookaside)
void AG_shape_lookaside(uint8_t* table) { lookaside = table; }

// MCX.EXE 2.99.7.2601 @ 0x006b83d0 ?AG_shape_translate_draw@@YAXPAU_pane@@PAXJJJ@Z (AG_shape_translate_draw)
// As AG_shape_draw, each pixel through lookaside.
void AG_shape_translate_draw(PANE* pane, void* shapeTable, int32_t shapeNumber, int32_t x, int32_t y) {
  draw(Mode::Translate, pane, shapeTable, shapeNumber, x, y);
}
