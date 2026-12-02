// The original's L:\mcx\Vfx\vfx_map_polygon.cpp: a pixel, the status bars and DrawTransparent. docs/sprites.md.
#include <utility>

#include "Vfx/canvas.h"
#include "Vfx/sprites.h"

using sprites::Canvas;
using sprites::off32;

// MCX.EXE 2.99.7.2601 @ 0x006b6ed0 ?AG_pixel_write@@YAXPAU_pane@@JJK@Z (AG_pixel_write)
// A pixel at (x, y) in the pane, only strictly inside it: a pixel on the pane's own edges is left out. The window
// isn't checked (FIX (A): a pixel outside its buffer is dropped, docs/sprites.md).
void AG_pixel_write(PANE* pane, int32_t x, int32_t y, uint32_t color) {
  const int32_t px = int32_t(uint32_t(x) + uint32_t(pane->x0)), py = int32_t(uint32_t(y) + uint32_t(pane->y0));
  if (px <= pane->x0 || px >= pane->x1 || py <= pane->y0 || py >= pane->y1) return;
  const WINDOW* w = pane->window;
  Canvas(w).put(off32((uint32_t(w->x_max) + 1) * uint32_t(py) + uint32_t(px)), uint8_t(color));
}

namespace {
// A pane's clip as AG_StatusBar and DrawTransparent take it: near edges at least 0, far ones at most the window's
// last column and row.
struct PaneClip {
  int32_t stride, x0, y0, x1, y1;
  explicit PaneClip(const PANE* pane) {
    const WINDOW* w = pane->window;
    stride = int32_t(uint32_t(w->x_max) + 1);
    x0 = pane->x0 < 0 ? 0 : pane->x0;
    y0 = pane->y0 < 0 ? 0 : pane->y0;
    x1 = pane->x1 < stride ? pane->x1 : w->x_max;
    y1 = pane->y1 < int32_t(uint32_t(w->y_max) + 1) ? pane->y1 : w->y_max;
  }
};
int32_t add(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t sub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006b6d00 ?AG_StatusBar@@YAXPAU_pane@@HHHHHH@Z (AG_StatusBar)
// A bar from (x0, y0) to (x1, y1) in the window's pixels (not the pane's), clipped to the pane: its frame darkened
// through AlphaTable's row 264 (the frame's top and bottom rows are the bar's own, before clipping) and its first
// `fill` + 1 pixels inside through `color`'s row. x0 past x1 swaps them and fills from the other end. Nothing is
// drawn for a bar less than 3 pixels wide.
void AG_StatusBar(PANE* pane, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t color, int32_t fill) {
  const PaneClip c(pane);
  if (x0 > x1) {
    std::swap(x0, x1);
    fill = sub(0, fill);
  }
  if (y0 > y1) std::swap(y0, y1);
  const int32_t top = y0, bottom = y1;
  if (x0 >= c.x1 || y0 >= c.y1 || x1 <= c.x0 || y1 <= c.y0) return;
  if (x0 < c.x0) {
    fill = add(fill, sub(x0, c.x0));
    x0 = c.x0;
  }
  if (y0 < c.y0) y0 = c.y0;
  if (x1 > c.x1) x1 = c.x1;
  if (y1 > c.y1) y1 = c.y1;
  if (add(x0, fill) >= x1) fill = sub(sub(x1, x0), 2);
  if (fill < 0) fill = 0;
  const int32_t width = sub(x1, x0);
  if (width < 3) return;
  const Canvas canvas(pane->window);
  const uint8_t* frame = AlphaTable + 0x108 * 256;
  // FIX (A): a color past AlphaTable's 280 rows fills nothing (the original reads whatever follows the table). The
  // game passes 0x109 and 0x10a.
  if (uint32_t(color) >= uint32_t(ALPHA_COLORS)) fill = 0;
  const uint8_t* shade = AlphaTable + ((uint32_t(color) % ALPHA_COLORS) << 8);
  int64_t row = off32(uint32_t(c.stride) * uint32_t(y0) + uint32_t(x0));
  for (int32_t y = y0; y <= y1; ++y, row += c.stride) {
    if (y == top || y == bottom) {
      for (int32_t k = 1; k < width; ++k) canvas.put(row + k, frame[canvas.get(row + k)]);
      continue;
    }
    canvas.put(row, frame[canvas.get(row)]);
    canvas.put(row + width, frame[canvas.get(row + width)]);
    if (fill)
      for (int32_t k = 1; k <= fill + 1; ++k) canvas.put(row + k, shade[canvas.get(row + k)]);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006b6f20 ?DrawTransparent@@YAJPAU_pane@@PAU_window@@HHHH@Z (DrawTransparent)
// The top left width by height of `source` copied into the pane at (x, y) from its corner (as clipped to 0), each
// byte but 255 (transparent). Returns 0, or 1 when the block is wholly outside the pane. The original has an MMX
// loop (Processor 2) and a 4-byte one; both copy the same pixels (docs/sprites.md).
int32_t DrawTransparent(PANE* pane, WINDOW* source, int32_t x, int32_t y, int32_t width, int32_t height) {
  const PaneClip c(pane);
  x = add(x, c.x0);
  y = add(y, c.y0);
  if (x >= c.x1 || y >= c.y1 || x <= sub(c.x0, width) || y <= sub(c.y0, height)) return 1;
  const int32_t sourceStride = int32_t(uint32_t(source->x_max) + 1);
  int64_t from = 0;
  if (x < c.x0) {
    width = add(width, sub(x, c.x0));
    from = off32(uint32_t(sub(c.x0, x)));
    x = c.x0;
  }
  if (y < c.y0) {
    height = add(height, sub(y, c.y0));
    from += off32(uint32_t(sub(c.y0, y)) * uint32_t(sourceStride));
    y = c.y0;
  }
  if (add(x, width) > add(c.x1, 1)) width = add(sub(c.x1, x), 1);
  if (add(y, height) > add(c.y1, 1)) height = add(sub(c.y1, y), 1);
  // FIX (A): a block of no width or height draws nothing; the original's loops would count down from 0 through
  // 2^32, far past both buffers.
  if (width <= 0 || height <= 0) return 0;
  const Canvas canvas(pane->window), src(source);
  int64_t to = off32(uint32_t(c.stride) * uint32_t(y) + uint32_t(x));
  for (int32_t row = 0; row < height; ++row, to += c.stride, from += sourceStride) {
    for (int32_t k = 0; k < width; ++k) {
      // FIX (A): a byte outside the source's buffer is taken as transparent.
      if (!src.inside(from + k)) continue;
      const uint8_t v = src.buffer[from + k];
      if (v != 0xff) canvas.put(to + k, v);
    }
  }
  return 0;
}
