#include "Vfx/canvas.h"
#include "Vfx/sprites.h"

using sprites::Canvas;
using sprites::off32;
using sprites::TPtr;
using sprites::u32at;

// MCX.EXE 2.99.7.2601 @ 0x006b89b0 _VFX_nTile_draw (VFX_nTile_draw)
int32_t VFX_nTile_draw(PANE* pane, uint8_t* tile, int32_t x, int32_t y, uint8_t* table) {
  const WINDOW* w = pane->window;
  const int32_t stride = int32_t(uint32_t(w->x_max) + 1);
  const int32_t cx0 = pane->x0 < 0 ? 0 : pane->x0, cy0 = pane->y0 < 0 ? 0 : pane->y0;
  const int32_t cx1 = pane->x1 < stride ? pane->x1 : w->x_max;
  const int32_t cy1 = pane->y1 < int32_t(uint32_t(w->y_max) + 1) ? pane->y1 : w->y_max;
  auto add = [](int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); };
  auto sub = [](int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); };
  // FIX (A): docs/fixes.md (VFX_nTile_draw).
  const TPtr t = sprites::tableAt(tile);
  const int32_t rows = t[2], width = t[3];
  const int32_t X = add(sub(cx0, t[0]), x), Y = add(sub(cy0, t[1]), y);
  if (X >= cx1 || Y >= cy1 || X <= sub(cx0, width) || Y <= sub(cy0, rows)) return int32_t(0xcdcf0001);
  const int32_t firstRow = Y < cy0 ? sub(cy0, Y) : 0;
  const int32_t lastRow = add(rows, Y) > cy1 ? sub(cy1, Y) + 1 : rows;
  // FIX (A): docs/fixes.md (VFX_nTile_draw).
  if (firstRow >= lastRow) return 0;
  const intptr_t mode = reinterpret_cast<intptr_t>(table);
  const Canvas canvas(w);
  auto span = [&](int64_t at, const TPtr& src, int32_t n) {
    if (int64_t(n) > src.left()) n = int32_t(src.left());
    for (int32_t k = 0; k < n; ++k)
      canvas.put(at + k, mode == -1 ? 0x10 : mode == 0 ? src[k] : table[src[k]]);
  };
  TPtr entry = t + (4 + 4 * int64_t(firstRow));
  int64_t rowStart = off32(uint32_t(stride) * uint32_t(Y > cy0 ? Y : cy0));
  if (X > cx0 && add(width, X) < cx1) {
    TPtr p = t + off32(u32at(entry));
    for (int32_t row = firstRow; row < lastRow; ++row, rowStart += stride, entry += 4) {
      const int32_t length = int32_t(u32at(entry + 4) - u32at(entry));
      if (length == 0) continue;
      // FIX (A): docs/fixes.md (VFX_nTile_draw).
      span(rowStart + X + *p, p + 1, length - 1);
      p += length;
    }
    return 0;
  }
  for (int32_t row = firstRow; row < lastRow; ++row, rowStart += stride, entry += 4) {
    TPtr p = t + off32(u32at(entry));
    int32_t at = add(X, *p++);
    const int32_t n = int32_t(u32at(entry + 4) - u32at(entry)) - 1;
    const int32_t end = add(at, n);
    int32_t left = 0;
    if (at < cx0) {
      left = sub(cx0, at);
      p += left;
      at = cx0;
    }
    const int32_t right = end > cx1 ? sub(end, cx1) - 1 : 0;
    span(rowStart + at, p, n - left - right);
  }
  return 0;
}
