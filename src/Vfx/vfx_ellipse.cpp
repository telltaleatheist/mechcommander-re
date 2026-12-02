// Ellipses: vfx.lib's VFX_ellipse_draw and VFX_ellipse_fill (vfxa.asm) and the game's own copies in
// L:\mcx\Vfx\vfx_ellipse.cpp (AG_ellipse_draw, AG_ellipse_fill, inline assembly), ported by their behavior.
// docs/vfx.md, "Ellipses".
//
// All four walk the same midpoint ellipse: the first quarter's points from the top, x stepping, then from where the
// slope passes 1, y stepping, each point mirrored into all four quarters (a point on an axis is drawn twice). The
// arithmetic is 32-bit and wraps, as the original's.
#include "Vfx/canvas.h"
#include "Vfx/sprites.h"
#include "Vfx/vfx.h"

using sprites::Canvas;
using sprites::off32;

namespace {

// The walk: `plot(x, y)` for each point of the quarter, x and y from the center. Returns what the original leaves
// in eax (the last step's value), which VFX_ellipse_draw and _fill return.
template <class Plot>
uint32_t walk(int32_t a, int32_t b, Plot plot) {
  const uint32_t b2 = uint32_t(b) * uint32_t(b), twoB2 = b2 << 1;  // 0x008023c4, 0x008023c8
  const uint32_t a2 = uint32_t(a) * uint32_t(a), twoA2 = a2 << 1;  // 0x008023f4, 0x008023ec
  uint32_t x = 0, y = uint32_t(b);                                 // 0x008023d0, 0x008023f0
  uint32_t dx = 0, dy = twoA2 * uint32_t(b);                       // 0x008023e0, 0x008023dc
  uint32_t d = (a2 >> 2) + b2 - a2 * uint32_t(b);                  // 0x008023d8
  while (int32_t(dx - dy) < 0) {
    plot(int32_t(x), int32_t(y));
    if (int32_t(d) >= 0) {
      --y;
      dy -= twoA2;
      d -= dy;
    }
    ++x;
    dx += twoB2;
    d += dx + b2;
  }
  const uint32_t diff = a2 - b2;
  d += uint32_t(int32_t(uint32_t(int32_t(diff) >> 1) + diff - dx - dy) >> 1);
  uint32_t last;
  for (;;) {
    plot(int32_t(x), int32_t(y));
    if (int32_t(d) < 0) {
      ++x;
      dx += twoB2;
      d += dx;
    }
    --y;
    dy -= twoA2;
    last = dy - a2;
    d -= last;
    if (int32_t(y) < 0) return last;
  }
}

// The box a routine clips to, in the window's pixels.
struct Box {
  int32_t x0, y0, x1, y1;
  bool has(int32_t x, int32_t y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
};

// The four mirrored points: (+x, +y), (+x, -y), (-x, +y), (-x, -y).
template <class Put>
void four(int32_t cx, int32_t cy, int32_t x, int32_t y, Put put) {
  put(int32_t(uint32_t(cx) + uint32_t(x)), int32_t(uint32_t(cy) + uint32_t(y)));
  put(int32_t(uint32_t(cx) + uint32_t(x)), int32_t(uint32_t(cy) - uint32_t(y)));
  put(int32_t(uint32_t(cx) - uint32_t(x)), int32_t(uint32_t(cy) + uint32_t(y)));
  put(int32_t(uint32_t(cx) - uint32_t(x)), int32_t(uint32_t(cy) - uint32_t(y)));
}

// A fill's two rows: the span from -x to +x clipped to the box, at +y then -y. A span wholly left or right of the
// box draws neither row, nor does a +y row above the box; a +y row below it skips to the -y row.
template <class Fill>
void rows(const Box& box, int32_t cx, int32_t cy, int32_t x, int32_t y, Fill fill) {
  int32_t right = int32_t(uint32_t(cx) + uint32_t(x));
  if (right < box.x0) return;
  if (!(right < box.x1)) right = box.x1;
  int32_t left = int32_t(uint32_t(cx) - uint32_t(x));
  if (left > box.x1) return;
  if (!(left > box.x0)) left = box.x0;
  const int32_t n = int32_t(uint32_t(right) - uint32_t(left)) + 1;
  // FIX (A): a span of no pixels (an empty box, or a center at the 32-bit edge) draws nothing; the original's count
  // runs through 2^32.
  const int32_t lower = int32_t(uint32_t(cy) + uint32_t(y));
  if (lower < box.y0) return;
  if (!(lower > box.y1) && n > 0) fill(lower, left, n);
  const int32_t upper = int32_t(uint32_t(cy) - uint32_t(y));
  if (upper < box.y0 || upper > box.y1) return;
  if (n > 0) fill(upper, left, n);
}

int64_t at(const WINDOW* w, int32_t x, int32_t y) {
  return off32(uint32_t(y) * (uint32_t(w->x_max) + 1) + uint32_t(x));
}

// VFX_ellipse_draw's and _fill's start: the pane clipped to the window (-1, -2 as the other VFX routines), the
// center moved by the pane's corner (not clipped).
bool vfxBox(const PANE* pane, Box& box, int32_t& result) {
  const WINDOW* w = pane->window;
  const int32_t width = int32_t(uint32_t(w->x_max) + 1), height = int32_t(uint32_t(w->y_max) + 1);
  if (width <= 0 || height <= 0) {
    result = VFX_BAD_WINDOW;
    return false;
  }
  box.x0 = pane->x0 > 0 ? pane->x0 : 0;
  box.y0 = pane->y0 > 0 ? pane->y0 : 0;
  box.x1 = pane->x1 < width - 1 ? pane->x1 : width - 1;
  box.y1 = pane->y1 < height - 1 ? pane->y1 : height - 1;
  if (box.x1 < box.x0 || box.y1 < box.y0) {
    result = VFX_BAD_PANE;
    return false;
  }
  return true;
}

// AG_ellipse_draw's and _fill's box: the pane cut to the window, with no check; the center moved by the box's corner.
Box agBox(const PANE* pane) {
  const WINDOW* w = pane->window;
  Box box;
  box.x0 = pane->x0 < 0 ? 0 : pane->x0;
  box.y0 = pane->y0 < 0 ? 0 : pane->y0;
  box.x1 = pane->x1 >= int32_t(uint32_t(w->x_max) + 1) ? w->x_max : pane->x1;
  box.y1 = pane->y1 >= int32_t(uint32_t(w->y_max) + 1) ? w->y_max : pane->y1;
  return box;
}

// A color AlphaPal.ini lists is drawn through AlphaTable: each pixel becomes AlphaTable[color][pixel].
bool special(int32_t color) {
  // FIX (A): a color past SpecialColor's table is a plain one; the original reads the memory after the table.
  return color >= 0 && color < ALPHA_COLORS && SpecialColor[color] == 1;
}
uint8_t alpha(int32_t color, uint8_t pixel) { return AlphaTable[uint32_t(uint8_t(color)) << 8 | pixel]; }

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0076fe90 _VFX_ellipse_draw (VFX_ellipse_draw)
// Never called; preserved. The outline of the ellipse of radii `a` and `b` around (cx, cy), from the pane's corner,
// in `color`. A radius of 0 draws the line from corner to corner of its box instead (VFX_line_draw's result).
int32_t VFX_ellipse_draw(PANE* pane, int32_t cx, int32_t cy, int32_t a, int32_t b, int32_t color) {
  if (a == 0 || b == 0)
    return VFX_line_draw(pane, int32_t(uint32_t(cx) - uint32_t(a)), int32_t(uint32_t(cy) - uint32_t(b)),
                         int32_t(uint32_t(cx) + uint32_t(a)), int32_t(uint32_t(cy) + uint32_t(b)), 0, color);
  Box box;
  int32_t result;
  if (!vfxBox(pane, box, result)) return result;
  cx = int32_t(uint32_t(cx) + uint32_t(pane->x0));
  cy = int32_t(uint32_t(cy) + uint32_t(pane->y0));
  const Canvas c(pane->window);
  return int32_t(walk(a, b, [&](int32_t x, int32_t y) {
    four(cx, cy, x, y, [&](int32_t px, int32_t py) {
      if (box.has(px, py)) c.put(at(pane->window, px, py), uint8_t(color));
    });
  }));
}

// MCX.EXE 2.99.7.2601 @ 0x007701d1 _VFX_ellipse_fill (VFX_ellipse_fill)
// As VFX_ellipse_draw, filled: each point's row from -x to +x.
int32_t VFX_ellipse_fill(PANE* pane, int32_t cx, int32_t cy, int32_t a, int32_t b, int32_t color) {
  if (a == 0 || b == 0)
    return VFX_line_draw(pane, int32_t(uint32_t(cx) - uint32_t(a)), int32_t(uint32_t(cy) - uint32_t(b)),
                         int32_t(uint32_t(cx) + uint32_t(a)), int32_t(uint32_t(cy) + uint32_t(b)), 0, color);
  Box box;
  int32_t result;
  if (!vfxBox(pane, box, result)) return result;
  cx = int32_t(uint32_t(cx) + uint32_t(pane->x0));
  cy = int32_t(uint32_t(cy) + uint32_t(pane->y0));
  const Canvas c(pane->window);
  return int32_t(walk(a, b, [&](int32_t x, int32_t y) {
    rows(box, cx, cy, x, y, [&](int32_t row, int32_t left, int32_t n) {
      const int64_t p = at(pane->window, left, row);
      for (int32_t i = 0; i < n; ++i) c.put(p + i, uint8_t(color));
    });
  }));
}

// MCX.EXE 2.99.7.2601 @ 0x006b6580 ?AG_ellipse_draw@@YAXPAU_pane@@JJJJJ@Z (AG_ellipse_draw)
// The game's copy of VFX_ellipse_draw: no window check, the center moved by the clipped corner, and a color
// AlphaPal.ini lists drawn through AlphaTable (a point on an axis twice).
void AG_ellipse_draw(PANE* pane, int32_t cx, int32_t cy, int32_t a, int32_t b, int32_t color) {
  if (a == 0 || b == 0) {
    VFX_line_draw(pane, int32_t(uint32_t(cx) - uint32_t(a)), int32_t(uint32_t(cy) - uint32_t(b)),
                  int32_t(uint32_t(cx) + uint32_t(a)), int32_t(uint32_t(cy) + uint32_t(b)), 0, color);
    return;
  }
  const Box box = agBox(pane);
  cx = int32_t(uint32_t(cx) + uint32_t(box.x0));
  cy = int32_t(uint32_t(cy) + uint32_t(box.y0));
  const Canvas c(pane->window);
  const bool translate = special(color);
  walk(a, b, [&](int32_t x, int32_t y) {
    four(cx, cy, x, y, [&](int32_t px, int32_t py) {
      if (!box.has(px, py)) return;
      const int64_t p = at(pane->window, px, py);
      c.put(p, translate ? alpha(color, c.get(p)) : uint8_t(color));
    });
  });
}

// MCX.EXE 2.99.7.2601 @ 0x006b6970 ?AG_ellipse_fill@@YAXPAU_pane@@JJJJJ@Z (AG_ellipse_fill)
// The game's copy of VFX_ellipse_fill, as AG_ellipse_draw is of the outline (a row on the axis translated twice).
void AG_ellipse_fill(PANE* pane, int32_t cx, int32_t cy, int32_t a, int32_t b, int32_t color) {
  if (a == 0 || b == 0) {
    VFX_line_draw(pane, int32_t(uint32_t(cx) - uint32_t(a)), int32_t(uint32_t(cy) - uint32_t(b)),
                  int32_t(uint32_t(cx) + uint32_t(a)), int32_t(uint32_t(cy) + uint32_t(b)), 0, color);
    return;
  }
  const Box box = agBox(pane);
  cx = int32_t(uint32_t(cx) + uint32_t(box.x0));
  cy = int32_t(uint32_t(cy) + uint32_t(box.y0));
  const Canvas c(pane->window);
  const bool translate = special(color);
  walk(a, b, [&](int32_t x, int32_t y) {
    rows(box, cx, cy, x, y, [&](int32_t row, int32_t left, int32_t n) {
      const int64_t p = at(pane->window, left, row);
      for (int32_t i = 0; i < n; ++i) c.put(p + i, translate ? alpha(color, c.get(p + i)) : uint8_t(color));
    });
  });
}
