// The VFX library's base routines, ported from the assembly (vfxa.asm) by their behavior. docs/vfx.md.
//
// Every routine starts the same way: the pane clipped to its window, with -1 for a window of no width or height
// and -2 for a pane with nothing inside it. Coordinates are 32-bit and wrap as the original's do.
#include "Vfx/vfx.h"

#include <algorithm>
#include <cstring>

#include "Vfx/canvas.h"

using sprites::Canvas;
using sprites::off32;
using sprites::TPtr;

// MCX.EXE 2.99.7.2601 @ 0x007a995c (VFX_shape_lookaside's table)
uint8_t VFX_shape_xlat[256];

namespace {

int32_t add32(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t sub32(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
// 1 when a - b is negative as 32 bits (the original shifts the difference's sign bit out).
uint32_t below(int32_t a, int32_t b) { return (uint32_t(a) - uint32_t(b)) >> 31; }
uint32_t abs32(int32_t v) {
  const uint32_t s = uint32_t(v >> 31);
  return (uint32_t(v) ^ s) - s;
}
uint32_t u32at(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return v;
}

// The pane clipped to its window, in the window's pixels.
struct Clip {
  uint8_t* buffer;
  int32_t width;
  int32_t x0, y0, x1, y1;
};

int32_t clipPane(const PANE* pane, Clip& c) {
  const WINDOW* w = pane->window;
  if (int64_t(w->x_max) + 1 <= 0 || int64_t(w->y_max) + 1 <= 0) return VFX_BAD_WINDOW;
  c.width = add32(w->x_max, 1);
  c.x0 = pane->x0 > 0 ? pane->x0 : 0;
  c.y0 = pane->y0 > 0 ? pane->y0 : 0;
  c.x1 = pane->x1 < w->x_max ? pane->x1 : w->x_max;
  c.y1 = pane->y1 < w->y_max ? pane->y1 : w->y_max;
  if (c.x1 < c.x0 || c.y1 < c.y0) return VFX_BAD_PANE;
  c.buffer = w->buffer;
  return 0;
}

// A pixel's address: the buffer plus y times the width plus x, as 32 bits.
uint8_t* at(uint8_t* buffer, int32_t width, int32_t x, int32_t y) {
  return buffer + int32_t(uint32_t(y) * uint32_t(width) + uint32_t(x));
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0076cc4c _VFX_pixel_write (VFX_pixel_write)
// Returns the pixel's old color, or -3 when it is outside the pane.
int32_t VFX_pixel_write(PANE* pane, int32_t x, int32_t y, uint8_t color) {
  Clip c;
  if (int32_t r = clipPane(pane, c)) return r;
  x = add32(x, pane->x0);
  y = add32(y, pane->y0);
  if (x < c.x0 || x > c.x1 || y < c.y0 || y > c.y1) return VFX_OFF_PANE;
  uint8_t* p = at(c.buffer, c.width, x, y);
  const int32_t old = *p;
  *p = color;
  return old;
}

// MCX.EXE 2.99.7.2601 @ 0x0076cd27 _VFX_pixel_read (VFX_pixel_read)
int32_t VFX_pixel_read(PANE* pane, int32_t x, int32_t y) {
  Clip c;
  if (int32_t r = clipPane(pane, c)) return r;
  x = add32(x, pane->x0);
  y = add32(y, pane->y0);
  if (x < c.x0 || x > c.x1 || y < c.y0 || y > c.y1) return VFX_OFF_PANE;
  return *at(c.buffer, c.width, x, y);
}

namespace {

// Where a clipped line meets an edge (docs/vfx.md, Lines). The slope is the minor axis's step per major step as a
// 32-bit fraction. Along the minor axis, n major steps on: n times the slope, rounded.
int32_t alongMinor(int32_t n, uint32_t slope, int32_t sign) {
  const uint32_t v = uint32_t((uint64_t(uint32_t(n)) * slope + 0x80000000u) >> 32);
  return int32_t((v ^ uint32_t(sign)) - uint32_t(sign));
}

// Along the major axis, n minor steps on: for the line's start, the first step there (from n - 1, rounded up); for
// its end, the last before it. The original divides 64 bits by 32 and faults when the result doesn't fit, which
// only coordinates that wrap past 32 bits can bring; the port draws nothing then (FIX (bug), docs/vfx.md).
bool majorStart(int32_t n, uint32_t slope, int32_t sign, int32_t& out) {
  const uint64_t num = (uint64_t(uint32_t(n) - 1) << 32) | 0x80000000u;
  if (num / slope > 0xffffffffu) return false;
  uint32_t v = uint32_t(num / slope);
  v += (num % slope) != 0;
  out = int32_t((v ^ uint32_t(sign)) - uint32_t(sign));
  return true;
}

bool majorEnd(int32_t n, uint32_t slope, int32_t sign, int32_t& out) {
  const uint64_t num = (uint64_t(uint32_t(n)) << 32) | 0x80000000u;
  if (num / slope > 0xffffffffu) return false;
  uint32_t v = uint32_t(num / slope);
  v -= (num % slope) == 0;
  out = int32_t((v ^ uint32_t(sign)) - uint32_t(sign));
  return true;
}

// One pixel in mode 0 or 1.
inline void plot(uint8_t* p, int32_t mode, intptr_t parm) {
  if (mode == LD_TRANSLATE)
    *p = reinterpret_cast<const uint8_t*>(parm)[*p];
  else
    *p = uint8_t(parm);
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0076cdfd _VFX_line_draw (VFX_line_draw)
// A line from (x0, y0) to (x1, y1), both ends drawn, clipped to the pane. Mode 0 draws the color, 1 replaces each
// pixel by its entry in a 256-byte table, 2 (or more) calls a function with each pixel's place in the pane.
// Returns 2 when nothing is drawn; else 1 if it was clipped, 0 if not; a straight line's result is the original's
// stack (the port's 0). Nothing reads it.
int32_t VFX_line_draw(PANE* pane, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t mode, intptr_t parm) {
  Clip c;
  if (int32_t r = clipPane(pane, c)) return r;
  x0 = add32(x0, pane->x0);
  x1 = add32(x1, pane->x0);
  y0 = add32(y0, pane->y0);
  y1 = add32(y1, pane->y0);
  const int32_t dx = sub32(x1, x0), sx = dx >> 31;
  const int32_t dy = sub32(y1, y0), sy = dy >> 31;
  const int32_t adx = int32_t(abs32(dx)), ady = int32_t(abs32(dy));
  int32_t X0 = x0, Y0 = y0, X1 = x1, Y1 = y1;
  const int32_t rowStep = sub32(c.width ^ sy, sy);  // a row down, or up
  int32_t step;
  uint32_t count;
  uint32_t clipped = 0;

  if (dx == 0 || dy == 0) {
    // Straight: clipped by clamping each end.
    if (dx == 0) {
      if (x0 < c.x0 || x0 > c.x1) return 2;
      if ((y0 > y1 ? y0 : y1) < c.y0 || (y0 < y1 ? y0 : y1) > c.y1) return 2;
      Y0 = y0 > c.y0 ? y0 : c.y0;
      Y0 = Y0 < c.y1 ? Y0 : c.y1;
      Y1 = y1 > c.y0 ? y1 : c.y0;
      Y1 = Y1 < c.y1 ? Y1 : c.y1;
      step = rowStep;
      count = abs32(sub32(Y1, Y0)) + 1;
    } else {
      if (y0 < c.y0 || y0 > c.y1) return 2;
      if ((x0 > x1 ? x0 : x1) < c.x0 || (x0 < x1 ? x0 : x1) > c.x1) return 2;
      X0 = x0 > c.x0 ? x0 : c.x0;
      X0 = X0 < c.x1 ? X0 : c.x1;
      X1 = x1 > c.x0 ? x1 : c.x0;
      X1 = X1 < c.x1 ? X1 : c.x1;
      step = (sx + 1) | sx;
      count = abs32(sub32(X1, X0)) + 1;
    }
  } else {
    const int32_t sxy = sx ^ sy;
    int32_t t;
    uint32_t slope = 0xffffffffu;
    if (adx != ady) {
      const uint32_t num = uint32_t(adx < ady ? adx : ady), div = uint32_t(adx < ady ? ady : adx);
      slope = uint32_t((uint64_t(num) << 32) / div);
    }
    // Each end's outside bits (left, right, above, below, high to low); one edge clipped at a time, the start's
    // first, until both ends are inside or both are outside the same edge. With coordinates that wrap past 32
    // bits an end can be put back outside each time, and the original never returns; the port draws nothing after
    // 64 rounds (FIX (bug), docs/vfx.md).
    for (int round = 0;; ++round) {
      if (round == 64) return 2;
      const uint32_t dl = below(X0, c.x0) << 3 | below(c.x1, X0) << 2 | below(Y0, c.y0) << 1 | below(c.y1, Y0);
      const uint32_t dh = below(X1, c.x0) << 3 | below(c.x1, X1) << 2 | below(Y1, c.y0) << 1 | below(c.y1, Y1);
      clipped |= dl | dh << 8;
      if ((dl | dh) == 0) break;
      if (dl & dh) return 2;
      if (adx >= ady) {
        if (dl & 8) {
          X0 = c.x0;
          Y0 = add32(y0, alongMinor(sub32(c.x0, x0), slope, sxy));
        } else if (dl & 4) {
          X0 = c.x1;
          Y0 = add32(y0, alongMinor(sub32(x0, c.x1), slope, ~sxy));
        } else if (dl & 2) {
          Y0 = c.y0;
          if (!majorStart(sub32(c.y0, y0), slope, sxy, t)) return 2;
          X0 = add32(x0, t);
        } else if (dl & 1) {
          Y0 = c.y1;
          if (!majorStart(sub32(y0, c.y1), slope, ~sxy, t)) return 2;
          X0 = add32(x0, t);
        } else if (dh & 8) {
          X1 = c.x0;
          Y1 = add32(y0, alongMinor(sub32(x0, c.x0), slope, ~sxy));
        } else if (dh & 4) {
          X1 = c.x1;
          Y1 = add32(y0, alongMinor(sub32(c.x1, x0), slope, sxy));
        } else if (dh & 2) {
          Y1 = c.y0;
          if (!majorEnd(sub32(y0, c.y0), slope, ~sxy, t)) return 2;
          X1 = add32(x0, t);
        } else {
          Y1 = c.y1;
          if (!majorEnd(sub32(c.y1, y0), slope, sxy, t)) return 2;
          X1 = add32(x0, t);
        }
      } else {
        if (dl & 8) {
          X0 = c.x0;
          if (!majorStart(sub32(c.x0, x0), slope, sxy, t)) return 2;
          Y0 = add32(y0, t);
        } else if (dl & 4) {
          X0 = c.x1;
          if (!majorStart(sub32(x0, c.x1), slope, ~sxy, t)) return 2;
          Y0 = add32(y0, t);
        } else if (dl & 2) {
          Y0 = c.y0;
          X0 = add32(x0, alongMinor(sub32(c.y0, y0), slope, sxy));
        } else if (dl & 1) {
          Y0 = c.y1;
          X0 = add32(x0, alongMinor(sub32(y0, c.y1), slope, ~sxy));
        } else if (dh & 8) {
          X1 = c.x0;
          if (!majorEnd(sub32(x0, c.x0), slope, ~sxy, t)) return 2;
          Y1 = add32(y0, t);
        } else if (dh & 4) {
          X1 = c.x1;
          if (!majorEnd(sub32(c.x1, x0), slope, sxy, t)) return 2;
          Y1 = add32(y0, t);
        } else if (dh & 2) {
          Y1 = c.y0;
          X1 = add32(x0, alongMinor(sub32(y0, c.y0), slope, ~sxy));
        } else {
          Y1 = c.y1;
          X1 = add32(x0, alongMinor(sub32(c.y1, y0), slope, sxy));
        }
      }
    }

    if (adx != ady) {
      // Stepped: one pixel along the major axis each time, the minor axis when the fraction carries.
      uint8_t* p = at(c.buffer, c.width, X0, Y0);
      const bool yMajor = adx < ady;
      count = abs32(yMajor ? sub32(Y1, Y0) : sub32(X1, X0)) + 1;
      uint32_t frac = abs32(yMajor ? sub32(Y0, y0) : sub32(X0, x0)) * slope + 0x80000000u;
      const int32_t minor = yMajor ? (sx == -1 ? -1 : 1) : rowStep;
      const int32_t major = yMajor ? rowStep : (sx == -1 ? -1 : 1);
      if (mode > LD_TRANSLATE) {
        // Quirk (kept): an x-major line steps x by dy's sign and y by dx's, so one whose dx and dy differ in
        // sign comes out mirrored.
        int32_t x = sub32(X0, pane->x0), y = sub32(Y0, pane->y0);
        const int32_t along = 2 * sy + 1, across = sx == -1 ? -1 : 1;
        for (; count; --count) {
          reinterpret_cast<VFX_LINE_FN>(parm)(x, y);
          const bool carry = frac + slope < frac;
          frac += slope;
          if (yMajor) {
            if (carry) x += across;
            y += along;
          } else {
            if (carry) y += across;
            x += along;
          }
        }
        return clipped != 0;
      }
      for (; count; --count) {
        plot(p, mode, parm);
        p += major;
        const bool carry = frac + slope < frac;
        frac += slope;
        if (carry) p += minor;
      }
      return clipped != 0;
    }
    step = add32(rowStep, (sx + 1) | sx);  // diagonal
    count = abs32(sub32(X1, X0)) + 1;
  }

  // Straight or diagonal: a fixed step.
  if (mode > LD_TRANSLATE) {
    int32_t x = sub32(X0, pane->x0), y = sub32(Y0, pane->y0);
    const int32_t ystep = int32_t(dy != 0) | sy, xstep = int32_t(dx != 0) | sx;
    for (; count; --count) {
      reinterpret_cast<VFX_LINE_FN>(parm)(x, y);
      y += ystep;
      x += xstep;
    }
  } else {
    uint8_t* p = at(c.buffer, c.width, X0, Y0);
    for (; count; --count, p += step) plot(p, mode, parm);
  }
  return clipped != 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0076f7cc _VFX_pane_wipe (VFX_pane_wipe)
// The pane, clipped to its window, filled with the color.
int32_t VFX_pane_wipe(PANE* pane, int32_t color) {
  Clip c;
  if (int32_t r = clipPane(pane, c)) return r;
  uint8_t* p = at(c.buffer, c.width, c.x0, c.y0);
  const size_t width = size_t(uint32_t(sub32(c.x1, c.x0)) + 1);
  for (int32_t y = c.y0; y <= c.y1; ++y, p += c.width) std::memset(p, uint8_t(color), width);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0076f8ab _VFX_pane_copy (VFX_pane_copy)
// The source pane's pixels from (sx, sy) on to the target pane at (tx, ty), as far as both panes reach. With a
// color (0 to 255) for `fill`, that part of the target is filled with it instead; with 0x100 or more, the color in
// its low byte is left out (transparent). Rows and columns go in the order that is safe when the two panes share a
// window and their origins, judged on each pane's own coordinates (docs/vfx.md).
int32_t VFX_pane_copy(PANE* source, int32_t sx, int32_t sy, PANE* target, int32_t tx, int32_t ty, int32_t fill) {
  Clip s, t;
  if (int32_t r = clipPane(source, s)) return r;
  if (int32_t r = clipPane(target, t)) return r;
  // Each pane's clipped rectangle in its own coordinates.
  const int32_t sl = sub32(s.x0, source->x0), st = sub32(s.y0, source->y0);
  const int32_t sr = sub32(s.x1, source->x0), sb = sub32(s.y1, source->y0);
  const int32_t tl = sub32(t.x0, target->x0), tt = sub32(t.y0, target->y0);
  const int32_t tr = sub32(t.x1, target->x0), tb = sub32(t.y1, target->y0);
  const int32_t ox = sub32(sx, tx), oy = sub32(sy, ty);
  // What both reach, in the source's coordinates, then the target's.
  int32_t v;
  const int32_t a = sl > (v = add32(tl, ox)) ? sl : v;
  const int32_t b = st > (v = add32(tt, oy)) ? st : v;
  const int32_t cr = sr < (v = add32(tr, ox)) ? sr : v;
  const int32_t d = sb < (v = add32(tb, oy)) ? sb : v;
  if (cr < a || d < b) return VFX_OFF_PANE;
  const int32_t e = tl > (v = sub32(sl, ox)) ? tl : v;
  const int32_t f = tt > (v = sub32(st, oy)) ? tt : v;
  const int32_t g = tr < (v = sub32(sr, ox)) ? tr : v;
  const int32_t h = tb < (v = sub32(sb, oy)) ? tb : v;
  const int32_t w = add32(sub32(cr, a), 1), rows = add32(sub32(d, b), 1);

  uint32_t so = uint32_t(source->y0) * uint32_t(s.width) + uint32_t(source->x0);
  uint32_t to = uint32_t(target->y0) * uint32_t(t.width) + uint32_t(target->x0);
  int32_t sstep, tstep;
  if (b > f) {  // top down
    so += uint32_t(b) * uint32_t(s.width);
    to += uint32_t(f) * uint32_t(t.width);
    sstep = s.width;
    tstep = t.width;
  } else {  // bottom up
    so += uint32_t(d) * uint32_t(s.width);
    to += uint32_t(h) * uint32_t(t.width);
    sstep = -s.width;
    tstep = -t.width;
  }
  const bool forward = a > e;
  if (forward) {
    so += uint32_t(a);
    to += uint32_t(e);
    sstep = sub32(sstep, w);
    tstep = sub32(tstep, w);
  } else {  // right to left
    so += uint32_t(cr);
    to += uint32_t(g);
    sstep = add32(sstep, w);
    tstep = add32(tstep, w);
  }
  const uint8_t* sp = s.buffer + int32_t(so);
  uint8_t* tp = t.buffer + int32_t(to);
  const int32_t dir = forward ? 1 : -1;

  if (fill & 0xf0000000) {
    // A copy: the odd bytes one at a time, then 4 at a time (read, then written), as the original does; it
    // matters where the two overlap.
    const int32_t back = forward ? 0 : 3;
    for (int32_t n = rows; n; --n, sp += sstep, tp += tstep) {
      for (int32_t k = w & 3; k; --k, sp += dir, tp += dir) *tp = *sp;
      sp -= back;
      tp -= back;
      for (uint32_t k = uint32_t(w) >> 2; k; --k, sp += 4 * dir, tp += 4 * dir) {
        uint32_t q;
        std::memcpy(&q, sp, 4);
        std::memcpy(tp, &q, 4);
      }
      sp += back;
      tp += back;
    }
  } else if ((fill & 0xffffff00) == 0) {
    for (int32_t n = rows; n; --n, tp += tstep) {
      std::memset(forward ? tp : tp - w + 1, uint8_t(fill), size_t(uint32_t(w)));
      tp += forward ? w : -w;
    }
  } else {
    const uint8_t key = uint8_t(fill);
    for (int32_t n = rows; n; --n, sp += sstep, tp += tstep)
      for (int32_t k = w; k; --k, sp += dir, tp += dir)
        if (*sp != key) *tp = *sp;
  }
  return 0;
}

namespace {

// The shape's data, read only inside its table (FIX (A), Vfx/canvas.h).
TPtr shapeData(const uint8_t* table, int32_t n) {
  const TPtr t = sprites::tableAt(table);
  return t + sprites::u32at(t + 8 + int64_t(n) * 8);
}

SHAPEHEADER header(const TPtr& shape) {
  SHAPEHEADER h;
  h.bounds = sprites::u32at(shape);
  h.origin = sprites::u32at(shape + 4);
  h.xmin = int32_t(sprites::u32at(shape + 8));
  h.ymin = int32_t(sprites::u32at(shape + 0xc));
  h.xmax = int32_t(sprites::u32at(shape + 0x10));
  h.ymax = int32_t(sprites::u32at(shape + 0x14));
  return h;
}

// A shape's rows (docs/vfx.md, Shapes): a byte b, then
//   b = 0: the row ends;  b = 1: skip the next byte's count of pixels;
//   b even: b/2 pixels of the next byte's color;  b odd: the next b/2 bytes are pixels.
// FIX (A): the pixels are written through the window's buffer (none outside it), and the rows end where the table
// does (the rows after would all be empty); the original paints a damaged shape past its box (docs/sprites.md).
template <bool Translate>
inline uint8_t color(uint8_t c) {
  return Translate ? VFX_shape_xlat[c] : c;
}

// n pixels of one color from pos, those inside the buffer.
void fill(const Canvas& canvas, int64_t pos, int64_t n, uint8_t v) {
  int64_t a = pos < 0 ? 0 : pos, b = pos + n > canvas.size ? canvas.size : pos + n;
  if (a < b) std::memset(canvas.buffer + a, v, size_t(b - a));
}

// MCX.EXE 2.99.7.2601 @ 0x0076dd3c _DrawShapeUnclipped (DrawShapeUnclipped)
// MCX.EXE 2.99.7.2601 @ 0x0076e2fa _XlatShapeUnclipped (XlatShapeUnclipped)
template <bool Translate>
int32_t drawUnclipped(const PANE* pane, const TPtr& shape, int32_t x, int32_t y) {
  x = add32(x, pane->x0);
  y = add32(y, pane->y0);
  const WINDOW* win = pane->window;
  if (int64_t(win->x_max) + 1 <= 0) return 0;
  const int32_t width = add32(win->x_max, 1);
  const Canvas canvas(win);
  const SHAPEHEADER hd = header(shape);
  int64_t row = off32(uint32_t(add32(hd.ymin, y)) * uint32_t(width) + uint32_t(add32(hd.xmin, x)));
  int32_t rows = add32(hd.ymax, 1);
  if (rows <= hd.ymin) return 0;
  rows = sub32(rows, hd.ymin);
  TPtr s = shape + int64_t(sizeof(SHAPEHEADER));
  for (; rows; --rows, row += width) {
    if (s.past()) break;
    int64_t p = row;
    for (;;) {
      const uint8_t b = *s++, n = b >> 1;
      if (b & 1) {
        if (n == 0) {
          p += *s++;
        } else {
          for (int k = 0; k < n; ++k) canvas.put(p + k, color<Translate>(s[k]));
          p += n;
          s += n;
        }
      } else {
        if (n == 0) break;
        fill(canvas, p, n, color<Translate>(*s++));
        p += n;
      }
    }
  }
  return 0;
}

template <bool Translate>
int32_t shapeDraw(PANE* pane, const uint8_t* table, int32_t shapeNumber, int32_t x, int32_t y) {
  Clip c;
  if (int32_t r = clipPane(pane, c)) return r;
  const int32_t wx = add32(x, pane->x0), wy = add32(y, pane->y0);
  const TPtr shape = shapeData(table, shapeNumber);
  const SHAPEHEADER hd = header(shape);
  const int32_t x0 = add32(hd.xmin, wx), y0 = add32(hd.ymin, wy);
  const int32_t x1 = add32(hd.xmax, wx), y1 = add32(hd.ymax, wy);
  TPtr s = shape + int64_t(sizeof(SHAPEHEADER));
  if (x1 < x0 || y1 < y0) return VFX_NO_SHAPE;
  const uint32_t dl = below(x0, c.x0) << 3 | below(c.x1, x0) << 2 | below(y0, c.y0) << 1 | below(c.y1, y0);
  const uint32_t dh = below(x1, c.x0) << 3 | below(c.x1, x1) << 2 | below(y1, c.y0) << 1 | below(c.y1, y1);
  if (dl & dh) return VFX_OFF_PANE;
  if ((dl | dh) == 0) {
    drawUnclipped<Translate>(pane, shape, x, y);
    return 0;
  }
  const bool leftCut = dl & 8, rightCut = dh & 4;
  const Canvas canvas(pane->window);

  int64_t row = off32(uint32_t(y0) * uint32_t(c.width) + uint32_t(x0));
  int32_t line = y0;
  // The rows above the pane are read past.
  for (; line < c.y0; ++line, row += c.width) {
    if (s.past()) return 0;
    for (;;) {
      const uint8_t b = *s++, n = b >> 1;
      if (b & 1)
        s += n ? n : 1;
      else if (n)
        ++s;
      else
        break;
    }
  }
  // The pane's left and right columns on this row.
  int64_t left = row - x0 + c.x0;
  int64_t right = row - x0 + c.x1;
  for (; line <= y1; ++line, row += c.width, left += c.width, right += c.width) {
    if (line > c.y1 || s.past()) break;
    int64_t p = row;
    // The row's states: up to the left edge, between the edges (with or without a right edge), past the right.
    enum { LEFT, MIDDLE, RIGHT, PAST } state = leftCut ? LEFT : rightCut ? RIGHT : MIDDLE;
    for (;;) {
      const uint8_t b = *s++;
      int32_t n = b >> 1;
      if (b == 0) break;
      if (b == 1) {
        p += *s++;
        continue;
      }
      const bool run = !(b & 1);
      if (state == LEFT) {
        const int64_t gap = left - p;
        if (gap >= n) {  // wholly left of the pane
          p += n;
          s += run ? 1 : n;
          continue;
        }
        if (gap >= 0) {
          p += gap;
          n -= int32_t(gap);
          if (!run) s += gap;
        }
        state = rightCut ? RIGHT : MIDDLE;
      }
      if (state == RIGHT && p > right) state = PAST;
      if (state == PAST) {
        p += n;
        s += run ? 1 : n;
        continue;
      }
      int32_t over = 0;
      if (state == RIGHT) {
        over = int32_t(p + n - 1 - right);
        if (over < 0) over = 0;
        n -= over;
      }
      if (run) {
        fill(canvas, p, n, color<Translate>(*s++));
      } else {
        for (int32_t k = 0; k < n; ++k) canvas.put(p + k, color<Translate>(s[k]));
        s += n + over;
      }
      p += n + over;
    }
  }
  return 0;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0076d938 _VFX_shape_draw (VFX_shape_draw)
// The table's shape number `shapeNumber` with its origin at (x, y) in the pane, clipped to it. Returns 0, or -4 for
// a shape whose rectangle is empty, -3 for one wholly outside the pane.
int32_t VFX_shape_draw(PANE* pane, const uint8_t* shapeTable, int32_t shapeNumber, int32_t x, int32_t y) {
  return shapeDraw<false>(pane, shapeTable, shapeNumber, x, y);
}

// MCX.EXE 2.99.7.2601 @ 0x0076de03 _VFX_shape_lookaside (VFX_shape_lookaside)
void VFX_shape_lookaside(const uint8_t* table) { std::memcpy(VFX_shape_xlat, table, sizeof VFX_shape_xlat); }

// MCX.EXE 2.99.7.2601 @ 0x0076de22 _VFX_shape_translate_draw (VFX_shape_translate_draw)
// As VFX_shape_draw, each color looked up in VFX_shape_lookaside's table.
int32_t VFX_shape_translate_draw(PANE* pane, const uint8_t* shapeTable, int32_t shapeNumber, int32_t x, int32_t y) {
  return shapeDraw<true>(pane, shapeTable, shapeNumber, x, y);
}

// MCX.EXE 2.99.7.2601 @ 0x00771eeb _VFX_shape_bounds (VFX_shape_bounds)
uint32_t VFX_shape_bounds(const uint8_t* shapeTable, int32_t shapeNumber) {
  return header(shapeData(shapeTable, shapeNumber)).bounds;
}

// MCX.EXE 2.99.7.2601 @ 0x00771f0d _VFX_shape_origin (VFX_shape_origin)
uint32_t VFX_shape_origin(const uint8_t* shapeTable, int32_t shapeNumber) {
  return header(shapeData(shapeTable, shapeNumber)).origin;
}

// MCX.EXE 2.99.7.2601 @ 0x00771f30 _VFX_shape_resolution (VFX_shape_resolution)
// The width in the high 16 bits, the height in the low.
uint32_t VFX_shape_resolution(const uint8_t* shapeTable, int32_t shapeNumber) {
  const SHAPEHEADER h = header(shapeData(shapeTable, shapeNumber));
  return uint32_t(sub32(h.xmax, h.xmin) + 1) << 16 | (uint32_t(sub32(h.ymax, h.ymin) + 1) & 0xffff);
}

// MCX.EXE 2.99.7.2601 @ 0x00771f64 _VFX_shape_minxy (VFX_shape_minxy)
// xmin in the high 16 bits, ymin in the low.
uint32_t VFX_shape_minxy(const uint8_t* shapeTable, int32_t shapeNumber) {
  const SHAPEHEADER h = header(shapeData(shapeTable, shapeNumber));
  return uint32_t(h.xmin) << 16 | (uint32_t(h.ymin) & 0xffff);
}

// MCX.EXE 2.99.7.2601 @ 0x00771f8e _VFX_shape_palette (VFX_shape_palette)
// The shape's colors written into a 256-color RGB palette: a count, then each entry an index and its 3 bytes.
// A count of 0 runs on in the original (to 2^32); the port does nothing.
void VFX_shape_palette(const uint8_t* shapeTable, int32_t shapeNumber, uint8_t* palette) {
  const TPtr t = sprites::tableAt(shapeTable);
  const uint32_t off = sprites::u32at(t + 8 + int64_t(shapeNumber) * 8 + 4);
  if (off == 0) return;
  const TPtr p = t + off;
  for (uint32_t n = sprites::u32at(p), i = 0; i < n; ++i) {
    const TPtr e = p + 4 + 4 * int64_t(i);
    if (e.past()) break;  // FIX (A): the entries end with the table
    for (int k = 0; k < 3; ++k) palette[e[0] * 3 + k] = e[1 + k];
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00771fd9 _VFX_shape_colors (VFX_shape_colors)
// The shape's color entries (4 bytes each) copied out; returns their count, 0 for none.
int32_t VFX_shape_colors(const uint8_t* shapeTable, int32_t shapeNumber, uint32_t* colors) {
  const TPtr t = sprites::tableAt(shapeTable);
  const uint32_t off = sprites::u32at(t + 8 + int64_t(shapeNumber) * 8 + 4);
  if (off == 0) return 0;
  const uint32_t n = sprites::u32at(t + off);
  // FIX (A): only the entries inside the table are copied (a damaged count would run through the caller's array).
  if (colors)
    for (uint32_t i = 0; i < n && t.holds(int64_t(off) + 4 + 4 * int64_t(i), 4); ++i)
      colors[i] = sprites::u32at(t + off + 4 + 4 * int64_t(i));
  return int32_t(n);
}

// MCX.EXE 2.99.7.2601 @ 0x00772021 _VFX_shape_set_colors (VFX_shape_set_colors)
int32_t VFX_shape_set_colors(uint8_t* shapeTable, int32_t shapeNumber, const uint32_t* colors) {
  const TPtr t = sprites::tableAt(shapeTable);
  const uint32_t off = sprites::u32at(t + 8 + int64_t(shapeNumber) * 8 + 4);
  if (off == 0) return 0;
  const uint32_t n = sprites::u32at(t + off);
  if (colors)  // FIX (A): only the entries inside the table are written
    for (uint32_t i = 0; i < n; ++i) {
      const int64_t at = int64_t(off) + 4 + 4 * int64_t(i);
      if (!t.holds(at, 4)) break;
      std::memcpy(t.writable(at), &colors[i], 4);
    }
  return int32_t(n);
}

// MCX.EXE 2.99.7.2601 @ 0x0077206b _VFX_shape_count (VFX_shape_count)
int32_t VFX_shape_count(const uint8_t* shapeTable) { return int32_t(sprites::u32at(sprites::tableAt(shapeTable) + 4)); }

// MCX.EXE 2.99.7.2601 @ 0x0077207e _VFX_shape_list (VFX_shape_list)
// The numbers of the shapes whose data no earlier shape shares (0 always), into the list if given; returns how
// many. An empty table runs on in the original; the port returns 1.
int32_t VFX_shape_list(const uint8_t* shapeTable, uint32_t* indexList) {
  const TPtr t = sprites::tableAt(shapeTable);
  // FIX (A): only the entries inside the table (a damaged count would run through the caller's list).
  const uint32_t count = uint32_t(std::max<int64_t>(0, std::min<int64_t>(sprites::u32at(t + 4), (t.left() - 8) / 8)));
  int32_t found = 1;
  if (indexList) *indexList++ = 0;
  for (uint32_t i = 1; i < count; ++i) {
    const uint32_t off = sprites::u32at(t + 8 + 8 * int64_t(i));
    uint32_t j = 0;
    while (j < i && sprites::u32at(t + 8 + 8 * int64_t(j)) != off) ++j;
    if (j < i) continue;
    if (indexList) *indexList++ = i;
    ++found;
  }
  return found;
}

// ---- Fonts (docs/fonts.md) ----

namespace {
// A character's place in the font, and whether it may be drawn. FIX (A) (docs/fonts.md): the original adds any
// offset it finds, and a character past the font's table (140 to 255 in the fonts of 140 offsets) takes its
// "offset" from pixels, which points anywhere. The port keeps only what lies in the font's data: its head, its
// table, and the pixels of the characters the table holds (where they end is worked out from them). A character
// in the table is drawn as the original does while its pixels lie in the data; one past the table is never drawn.
// Either has a width only when its offset lands inside the data; otherwise there is no character (null).
struct Glyph {
  const uint8_t* at;
  bool drawable;
};

int32_t tableCount(const uint8_t* font) {
  const int32_t n = int32_t(u32at(font + 4));
  return n < 0 ? 0 : n;
}

// The end of the font's data: past its table and every character the table holds.
uint64_t fontEnd(const uint8_t* font) {
  const int32_t n = tableCount(font);
  const int64_t rows = int32_t(u32at(font + 8));
  uint64_t end = 0x10 + uint64_t(n) * 4;
  for (int32_t i = 0; i < n; ++i) {
    const uint32_t off = u32at(font + 0x10 + size_t(i) * 4);
    if (off < 0x10 + uint64_t(n) * 4) continue;  // not in the data: no pixels of its own
    const int64_t w = int32_t(u32at(font + off));
    const uint64_t e = uint64_t(off) + 4 + uint64_t(w > 0 && rows > 0 ? w * rows : 0);
    if (e > end) end = e;
  }
  return end;
}

Glyph glyph(const uint8_t* font, int32_t character) {
  const int32_t n = tableCount(font);
  const uint64_t tableEnd = 0x10 + uint64_t(n) * 4;
  const bool inTable = uint32_t(character) < uint32_t(n);
  const uint64_t slot = 0x10 + uint64_t(uint32_t(character)) * 4;
  if (inTable) {
    const uint32_t off = u32at(font + slot);
    if (off >= tableEnd) return {font + off, true};  // the shipped fonts' every character: within the data
  }
  // Anything else is checked against where the data ends.
  const uint64_t end = fontEnd(font);
  if (slot + 4 > end) return {nullptr, false};
  const uint32_t off = u32at(font + slot);
  if (uint64_t(off) + 4 > end) return {nullptr, false};
  if (!inTable) return {font + off, false};
  const int64_t w = int32_t(u32at(font + off)), rows = int32_t(u32at(font + 8));
  return {font + off, uint64_t(off) + 4 + uint64_t(w > 0 && rows > 0 ? w * rows : 0) <= end};
}

// Whether adding d to n leaves n at 0 or below (the original's add, then jle: the true sum's sign).
bool shrinksAway(int32_t& n, int32_t d) {
  const int64_t sum = int64_t(n) + d;
  n = int32_t(sum);
  return sum <= 0;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00771488 _VFX_font_height (VFX_font_height)
int32_t VFX_font_height(const uint8_t* font) { return int32_t(u32at(font + 8)); }

// MCX.EXE 2.99.7.2601 @ 0x0077149b _VFX_character_width (VFX_character_width)
// FIX (A): 0 for a character outside the font's data (glyph, above).
int32_t VFX_character_width(const uint8_t* font, int32_t character) {
  const Glyph g = glyph(font, character);
  return g.at ? int32_t(u32at(g.at)) : 0;
}

// MCX.EXE 2.99.7.2601 @ 0x007714bb _VFX_character_draw (VFX_character_draw)
// The character with its top left at (x, y) in the pane, clipped to it. With a translation table each pixel is
// looked up in it and an entry of 255 is left out; without, every pixel is copied, 0 included. Returns the
// character's width, drawn or not (the step to the next), or -1 or -2.
int32_t VFX_character_draw(PANE* pane, int32_t x, int32_t y, const uint8_t* font, int32_t character,
                           const uint8_t* translate) {
  Clip c;
  if (int32_t r = clipPane(pane, c)) return r;
  x = add32(x, pane->x0);
  y = add32(y, pane->y0);
  int32_t rows = VFX_font_height(font);
  const Glyph g = glyph(font, character);
  if (!g.at) return 0;  // FIX (A): no character in the font's data (glyph, above)
  const int32_t width = int32_t(u32at(g.at));
  if (width == 0) return 0;
  if (!g.drawable) return width;  // FIX (A): past the table, or its pixels past the data: its width, nothing drawn
  const uint8_t* src = g.at + 4;
  int32_t cols = width;
  // The right edge, then the left, then the bottom, then the top.
  int32_t e = sub32(sub32(add32(c.x1, 1), cols), x);
  if (e < 0 && shrinksAway(cols, e)) return width;
  e = sub32(x, c.x0);
  if (e < 0) {
    if (shrinksAway(cols, e)) return width;
    src -= int64_t(e);
    x = sub32(x, e);
  }
  e = sub32(sub32(add32(c.y1, 1), rows), y);
  if (e < 0 && shrinksAway(rows, e)) return width;
  e = sub32(y, c.y0);
  if (e < 0) {
    if (shrinksAway(rows, e)) return width;
    y = sub32(y, e);
    src -= int64_t(int32_t(uint32_t(e) * uint32_t(width)));
  }
  // FIX (bug): a font of no rows, or a character of negative width, draws nothing; the original counts down from 0
  // through 2^32. No shipped font has either (docs/fonts.md).
  if (rows <= 0 || cols <= 0) return width;
  uint8_t* dst = at(c.buffer, c.width, x, y);
  for (; rows; --rows, src += width, dst += c.width) {
    if (!translate) {
      std::memcpy(dst, src, size_t(uint32_t(cols)));
      continue;
    }
    for (int32_t k = 0; k < cols; ++k)
      if (translate[src[k]] != 0xff) dst[k] = translate[src[k]];
  }
  return width;
}

// MCX.EXE 2.99.7.2601 @ 0x0077164e _VFX_string_draw (VFX_string_draw)
// Each character at x, x moved on by what VFX_character_draw returns. Returns the last one's result. The first
// byte is drawn before the end is checked, so an empty string draws character 0 (kept). FIX (bug): it stops there;
// the original goes on to the byte after the string's end, and draws on until a 0 (docs/fonts.md).
int32_t VFX_string_draw(PANE* pane, int32_t x, int32_t y, const uint8_t* font, const char* string,
                        const uint8_t* translate) {
  const auto* s = reinterpret_cast<const uint8_t*>(string);
  int32_t r = VFX_character_draw(pane, x, y, font, *s, translate);
  if (*s == 0) return r;
  for (++s; *s; ++s) {
    x = add32(x, r);
    r = VFX_character_draw(pane, x, y, font, *s, translate);
  }
  return r;
}

// ---- Never called; preserved (docs/vfx.md, "Never called"): the driver table, the hashed rectangle, a shape's
// visible box, the palette list, the fades and the color scan ----

// MCX.EXE 2.99.7.2601 @ 0x007a80cc (VFX_describe_driver to VFX_line_address, 13 entries): the driver's routines,
// set only by VFX_register_driver, which nothing calls; they are all null in the game.
VFX_DRIVER VFX_driver;

namespace {

// The routines' shared scratch (the original's globals after VFX_line_address, from 0x007a8100). In the original,
// pixel_fade's row tables share this memory with the fade's tables; they hold addresses there, which the port can't
// reproduce, so it keeps them apart (FIX (A), docs/vfx.md).
struct Scratch {
  char driverName[0x45];  // 0x007a8100 VFX_driver_name's copy
  uint8_t current[768];   // 0x007a8645 window_fade: the colors as they stand
  uint8_t used[256];      // 0x007a8945 window_fade: the colors the window uses, in the order found
  uint8_t delta[768];     // 0x007a8a45 window_fade: how far each has to go
  uint8_t seen[768];      // 0x007a9345 color_scan's and window_fade's colors seen; then window_fade's directions
  uint8_t accum[768];     // 0x007a9645 window_fade: each component's step counter, kept from call to call
};
Scratch scratch;

// The fade's feedback taps by the number of bits (0x0077213a). Entries 0 and 1, and 33 on, are the code around the
// table, which the original reads as taps when the panes are that small or that wide.
const uint32_t fadeTaps[43] = {
    0x5f07c38b, 0xc3c95b5e, 0x00000003, 0x00000006, 0x0000000c, 0x00000014, 0x00000030, 0x00000060, 0x000000b8,
    0x00000110, 0x00000240, 0x00000500, 0x00000ca0, 0x00001b00, 0x00003500, 0x00006000, 0x0000b400, 0x00012000,
    0x00020400, 0x00072000, 0x00090000, 0x00140000, 0x00300000, 0x00420000, 0x00d80000, 0x01200000, 0x03880000,
    0x07200000, 0x09000000, 0x14000000, 0x32800000, 0x48000000, 0xa3000000, 0x83ec8b55, 0x530690c4, 0x758b5756,
    0x8b1e8b08, 0x89400443, 0x647ebc45, 0x4008438b, 0x5c7ec88b, 0x8904468b, 0xf883b445};

// A pixel of the window, or nothing when it lies outside the window's buffer (FIX (A)).
uint8_t* inWindow(const WINDOW* w, int64_t offset) {
  const int64_t size = (int64_t(w->x_max) + 1) * (int64_t(w->y_max) + 1);
  return offset >= 0 && offset < size ? w->buffer + offset : nullptr;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0076cc2d _VFX_register_driver (VFX_register_driver)
// Never called; preserved. The driver's 13 routines copied into VFX_driver.
void VFX_register_driver(const VFX_DRIVER* driver) { VFX_driver = *driver; }

// MCX.EXE 2.99.7.2601 @ 0x0076cc04 _VFX_driver_name (VFX_driver_name)
// Never called; preserved. The name the driver's first routine gives, copied.
const char* VFX_driver_name(const VFX_DRIVER* driver) {
  const char* name = driver->describe_driver ? driver->describe_driver() : "";
  // FIX (A): at most 0x44 characters; the original copies on over the scratch after it.
  std::strncpy(scratch.driverName, name, sizeof scratch.driverName - 1);
  scratch.driverName[sizeof scratch.driverName - 1] = 0;
  return scratch.driverName;
}

// MCX.EXE 2.99.7.2601 @ 0x0076d7ff _VFX_rectangle_hash (VFX_rectangle_hash)
// Never called; preserved. Every other pixel of the rectangle (from the pane's corner, clipped to it) set to the
// color, the rows staggered counting up from the bottom one. Each row gets at least one pixel, so a row of one that
// starts on its second takes the pixel past the rectangle's right edge. Returns 0, or -4 for an empty rectangle.
int32_t VFX_rectangle_hash(PANE* pane, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color) {
  Clip c;
  if (int32_t r = clipPane(pane, c)) return r;
  x0 = add32(x0, pane->x0);
  x1 = add32(x1, pane->x0);
  y0 = add32(y0, pane->y0);
  y1 = add32(y1, pane->y0);
  if (x0 <= c.x0) x0 = c.x0;
  if (y0 <= c.y0) y0 = c.y0;
  if (x1 >= c.x1) x1 = c.x1;
  if (y1 >= c.y1) y1 = c.y1;
  int32_t width = sub32(x1, x0);
  if (width < 0) return VFX_NO_SHAPE;
  width = add32(width, 1);
  int32_t rows = sub32(y1, y0);
  if (rows < 0) return VFX_NO_SHAPE;
  const WINDOW* w = pane->window;
  int64_t row = int64_t(y0) * c.width + x0;
  for (; rows >= 0; --rows, row += c.width) {
    int64_t p = row;
    int32_t n = width;
    if (rows & 1) {
      ++p;
      --n;
    }
    do {
      if (uint8_t* q = inWindow(w, p)) *q = color;
      p += 2;
      n -= 2;
    } while (n > 0);
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0076efd9 _VFX_shape_visible_rectangle (VFX_shape_visible_rectangle)
// Never called; preserved. The box of the shape's drawn pixels with its origin at (x, y): left, top, then right and
// bottom one past them; mirrored about x (flags bit 0) or y (bit 1). A shape with no drawn pixel gives 0x7fffffff and
// 0x80000000; one of no rows gives 0s. Returns 0.
int32_t VFX_shape_visible_rectangle(const uint8_t* shapeTable, int32_t shapeNumber, int32_t x, int32_t y,
                                    int32_t flags, int32_t* rectangle) {
  const TPtr t = sprites::tableAt(shapeTable);
  const TPtr shape = t + sprites::u32at(t + 8 + 8 * int64_t(uint32_t(shapeNumber)));
  int32_t left = 0, top = 0, right = 0, bottom = 0;
  const int32_t startX = add32(int32_t(sprites::u32at(shape + 8)), x);
  int32_t row = add32(int32_t(sprites::u32at(shape + 0xc)), y);
  const int32_t bottomEdge = add32(int32_t(sprites::u32at(shape + 0x14)), 1);
  const int32_t topEdge = int32_t(sprites::u32at(shape + 0xc));
  // Compared as numbers, then counted as the 32-bit difference (as the original's sub and jle).
  if (bottomEdge > topEdge) {
    const uint32_t rows = uint32_t(bottomEdge) - uint32_t(topEdge);
    TPtr p = shape + 0x18;
    left = top = 0x7fffffff;
    right = bottom = int32_t(0x80000000);
    for (uint32_t n = rows; n != 0; --n, row = add32(row, 1)) {
      if (p.past()) break;  // FIX (A): the rows end with the table (those after would be empty)
      int32_t at = startX;
      for (;;) {
        const uint8_t token = *p++;
        if (token == 0) break;
        if (token == 1) {
          at = add32(at, *p++);
          continue;
        }
        const int32_t count = token >> 1;
        p += (token & 1) ? count : 1;
        if (left >= at) left = at;
        at = add32(at, count);
        if (right <= at) right = at;
        if (top >= row) top = row;
        if (bottom <= row) bottom = row;
      }
    }
  }
  if (flags & 1) {
    const int32_t l = sub32(add32(x, x), right), r = sub32(add32(x, x), left);
    left = l;
    right = r;
  }
  if (flags & 2) {
    const int32_t t = sub32(add32(y, y), bottom), b = sub32(add32(y, y), top);
    top = t;
    bottom = b;
  }
  rectangle[0] = left;
  rectangle[1] = top;
  rectangle[2] = right;
  rectangle[3] = bottom;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x007720e0 _VFX_shape_palette_list (VFX_shape_palette_list)
// Never called; preserved. As VFX_shape_list, for the shapes' palettes (the second offset of each entry): the
// numbers of the shapes whose palette no earlier shape shares (0 always), into the list if given; returns how many.
// An empty table runs on in the original; the port returns 1 (as VFX_shape_list).
int32_t VFX_shape_palette_list(const uint8_t* shapeTable, uint32_t* indexList) {
  const TPtr t = sprites::tableAt(shapeTable);
  // FIX (A): only the entries inside the table, as VFX_shape_list.
  const uint32_t count = uint32_t(std::max<int64_t>(0, std::min<int64_t>(sprites::u32at(t + 4), (t.left() - 8) / 8)));
  int32_t found = 1;
  if (indexList) *indexList++ = 0;
  for (uint32_t i = 1; i < count; ++i) {
    const uint32_t off = sprites::u32at(t + 0xc + 8 * int64_t(i));
    uint32_t j = 0;
    while (j < i && sprites::u32at(t + 0xc + 8 * int64_t(j)) != off) ++j;
    if (j < i) continue;
    if (indexList) *indexList++ = i;
    ++found;
  }
  return found;
}

// MCX.EXE 2.99.7.2601 @ 0x007721be _VFX_pixel_fade (VFX_pixel_fade)
// Never called; preserved. A dissolve: `count` + 1 pixels of the source pane copied to the same places in the target,
// in an order a feedback shift register picks over the smaller of the two, from `seed` (0 starts at the corner).
// Returns the register for the next call; once it comes back to 1 the call ends early, the dissolve done.
uint32_t VFX_pixel_fade(PANE* source, PANE* target, int32_t count, uint32_t seed) {
  Clip s, t;
  if (int32_t r = clipPane(source, s)) return uint32_t(r);
  const int32_t sourceWidth = add32(sub32(source->x1, source->x0), 1);
  const int32_t sourceHeight = add32(sub32(source->y1, source->y0), 1);
  if (int32_t r = clipPane(target, t)) return uint32_t(r);
  const int32_t targetWidth = add32(sub32(target->x1, target->x0), 1);
  const int32_t targetHeight = add32(sub32(target->y1, target->y0), 1);
  // FIX (A): a pane of more than 768 rows draws nothing; the original's row tables (768 each) run on into the scratch
  // after them.
  if (sourceHeight > 768 || targetHeight > 768) return seed;
  const uint32_t height = uint32_t(sourceHeight < targetHeight ? sourceHeight : targetHeight);
  const uint32_t width = uint32_t(targetWidth > sourceWidth ? sourceWidth : targetWidth);
  uint32_t mask = 0, yBits = 0, bits = 0;
  for (uint32_t v = height; ++bits, mask = mask << 1 | 1, v >>= 1;) {}
  yBits = bits;
  for (uint32_t v = width; ++bits, v >>= 1;) {}
  const uint32_t taps = fadeTaps[bits];
  // A pixel (x, y) of the dissolve: copied when it is inside both panes as clipped.
  auto draw = [&](uint32_t x, uint32_t y) {
    const int32_t tx = add32(int32_t(x), target->x0), sx = add32(int32_t(x), source->x0);
    const int32_t ty = add32(int32_t(y), target->y0), sy = add32(int32_t(y), source->y0);
    if (tx < t.x0 || tx > t.x1 || sx < s.x0 || sx > s.x1) return false;
    if (ty < t.y0 || ty > t.y1 || sy < s.y0 || sy > s.y1) return false;
    *(target->window->buffer + int64_t(ty) * t.width + tx) = *(source->window->buffer + int64_t(sy) * s.width + sx);
    return true;
  };
  uint32_t x = 0, y = 0;
  bool step = true;
  if (seed == 0) {
    seed = 1;
    step = false;
  }
  // FIX (A): a whole cycle of the register with nothing drawn ends the call; the original goes round forever when no
  // pixel left lies in both panes.
  const uint64_t period = uint64_t(1) << (bits < 63 ? bits : 63);
  uint64_t idle = 0;
  for (;;) {
    if (step) {
      if (++idle > period) return seed;
      const bool carry = seed & 1;
      seed >>= 1;
      if (carry) seed ^= taps;
      if (seed == 1) count = 0;
      x = (yBits & 31) ? seed >> (yBits & 31) : seed;
      if (x >= width) continue;
      y = seed & mask;
      if (y >= height) continue;
    }
    step = true;
    count = sub32(count, 1);
    if (!draw(x, y)) continue;
    idle = 0;
    if (count < 0) return seed;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00772435 _VFX_window_fade (VFX_window_fade)
// Never called; preserved. The screen's palette, for the colors the window uses, faded to `palette` (RGB, 3 bytes a
// color) in as many steps as the largest difference, through the driver's DAC_read, DAC_write and vertical blank
// waits, `intervals` / 65536 waits a step. The step counters are set only for the first entries (as many as the
// colors used, less 1), the rest kept from the last call (docs/vfx.md).
void VFX_window_fade(WINDOW* window, const uint8_t* palette, int32_t intervals) {
  std::memset(scratch.seen, 0, 256);
  // FIX (A): a window of no pixels fades nothing; the original's count runs from 0 through 2^32 pixels.
  const int64_t pixels = (int64_t(window->x_max) + 1) * (int64_t(window->y_max) + 1);
  if (pixels <= 0 || pixels > 0xffffffffLL) return;
  int32_t last = -1;
  const uint8_t* p = window->buffer;
  for (int64_t i = 0; i < pixels; ++i) {
    const uint8_t c = *p++;
    if (scratch.seen[c]) continue;
    scratch.seen[c] = 1;
    scratch.used[++last] = c;
    // FIX (A): no driver, no read (the game has none; the original calls through a null pointer).
    if (VFX_driver.DAC_read) VFX_driver.DAC_read(c, scratch.current + 3 * c);
  }
  int8_t most = 0;
  for (int32_t k = last; k >= 0; --k) {
    const int32_t at = 3 * scratch.used[k];
    for (int32_t e = 0; e < 3; ++e) {
      const int8_t from = int8_t(scratch.current[at + e]), to = int8_t(palette[at + e]);
      uint8_t d = uint8_t(from - to);
      int8_t direction = -1;
      if (from < to) {
        direction = 1;
        d = uint8_t(-d);
      }
      scratch.seen[at + e] = uint8_t(direction);
      scratch.delta[at + e] = d;
      if (int8_t(d) > most) most = int8_t(d);
    }
  }
  std::memset(scratch.accum, uint8_t(uint8_t(most) >> 1), size_t(last));
  const uint32_t steps = uint8_t(most);
  if (steps == 0) return;
  // FIX (bug): a rate past 32 bits keeps its low 32; the original stops on a divide error.
  const uint32_t rate = uint32_t(((uint64_t(uint32_t(intervals)) << 16) & 0xffffffffffffULL) / steps);
  uint32_t timer = 0x8000;
  for (uint32_t n = steps; n != 0; --n) {
    for (int32_t k = last; k >= 0; --k) {
      const int32_t at = 3 * scratch.used[k];
      for (int32_t e = 2; e >= 0; --e) {
        uint8_t a = uint8_t(scratch.accum[at + e] + scratch.delta[at + e]);
        if (int8_t(a) >= most) {
          a = uint8_t(a - uint8_t(most));
          scratch.current[at + e] = uint8_t(scratch.current[at + e] + scratch.seen[at + e]);
        }
        scratch.accum[at + e] = a;
      }
      if (VFX_driver.DAC_write) VFX_driver.DAC_write(scratch.used[k], scratch.current + at);
    }
    timer += rate;
    int16_t waits = int16_t(timer >> 16);
    if (waits >= 1) {
      do {
        if (VFX_driver.wait_vblank_leading) VFX_driver.wait_vblank_leading();
      } while (--waits != 0);
      timer &= 0xffff;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x007725b9 _VFX_color_scan (VFX_color_scan)
// Never called; preserved. The colors the pane holds (not clipped to its window), each once, in the order met:
// rows from the top, each from the right; into the list (4 bytes a color) if given. Returns how many. A pane whose
// right or bottom edge comes before its left or top reads one pixel of each row, or one row.
int32_t VFX_color_scan(PANE* pane, uint32_t* colors) {
  std::memset(scratch.seen, 0, 256);
  const WINDOW* w = pane->window;
  const int32_t lastColumn = sub32(pane->x1, pane->x0);
  int32_t row = sub32(pane->y1, pane->y0);
  const int32_t stride = add32(w->x_max, 1);
  int64_t at = int64_t(pane->y0) * stride + pane->x0;
  int32_t found = -1;
  do {
    int32_t column = lastColumn;
    do {
      // FIX (A): a pixel outside the window's buffer reads as 0; the original reads whatever memory is there.
      const uint8_t* q = inWindow(w, at + column);
      const uint8_t c = q ? *q : 0;
      if (!scratch.seen[c]) {
        scratch.seen[c] |= 1;
        ++found;
        if (colors) *colors++ = c;
      }
    } while (--column >= 0);
    at += stride;
  } while (--row >= 0);
  return found + 1;
}

// Test hooks: window_fade's step counters (kept between calls) and the driver table.
uint8_t* VFX_window_fade_counters() { return scratch.accum; }

// MCX.EXE 2.99.7.2601 @ 0x0076fc93 _VFX_pane_scroll (VFX_pane_scroll)
// The pane's pixels moved by (dx, dy). Mode 0 (anything but 1): what's uncovered is filled with `parm` (a color, or
// VFX_pane_copy's NO_COLOR to leave it); a move as large as the pane wipes it to the color's low byte and returns
// VFX_pane_wipe's result. Mode 1 wraps the pixels round, through `parm`, a buffer of the pane's size; with no buffer
// it returns the size needed. -2 for a pane of no size (not clipped to the window first).
//
// The original's wipe pushes the color as 16 bits and takes 32 off the stack after, so it comes back with its saved
// registers 2 bytes out: the caller's edi, esi and ebx and es (0) are spoiled. The game's one call never moves a
// pane that far (docs/discoveries.md).
int32_t VFX_pane_scroll(PANE* pane, int32_t dx, int32_t dy, int32_t mode, intptr_t parm) {
  const int32_t width = int32_t(uint32_t(pane->x1) + 1 - uint32_t(pane->x0));
  if (width <= 0) return VFX_BAD_PANE;
  const int32_t height = int32_t(uint32_t(pane->y1) + 1 - uint32_t(pane->y0));
  if (height <= 0) return VFX_BAD_PANE;
  const int32_t negW = int32_t(0u - uint32_t(width)), negH = int32_t(0u - uint32_t(height));
  auto magnitude = [](int32_t v) { return int32_t((uint32_t(v) ^ uint32_t(v >> 31)) - uint32_t(v >> 31)); };
  WINDOW copyWindow{};
  PANE copyPane{};
  PANE* source;
  int32_t fill;
  if (mode != 1) {
    if (!(magnitude(dx) < width && magnitude(dy) < height)) return VFX_pane_wipe(pane, int32_t(uint8_t(parm)));
    source = pane;
    fill = int32_t(parm);
  } else {
    if (parm == 0) return int32_t(uint32_t(width) * uint32_t(height));
    copyWindow = {reinterpret_cast<uint8_t*>(parm), width - 1, height - 1, nullptr, nullptr};
    copyPane = {&copyWindow, 0, 0, width - 1, height - 1};
    source = &copyPane;
    VFX_pane_copy(pane, 0, 0, source, 0, 0, -1);
    dx %= width;
    dy %= height;
    fill = -1;
  }
  if ((dx | dy) == 0) return 0;
  VFX_pane_copy(source, 0, 0, pane, dx, dy, -1);
  const int32_t from[8][2] = {{width, height}, {width, 0},    {width, negH}, {0, height},
                              {0, negH},       {negW, height}, {negW, 0},    {negW, negH}};
  for (const auto& f : from) VFX_pane_copy(source, f[0], f[1], pane, dx, dy, fill);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00771685 _VFX_line_to_pane (VFX_line_to_pane)
// `count` bytes from `source` copied into the pane's row y, from its left edge (not clipped), cut to the window.
// Returns -1 or -2 as the other routines, the (negative) amount left when the row misses the pane, else 0 (the
// original returns the row's address; its callers, the picture readers, don't read it).
int32_t VFX_line_to_pane(PANE* pane, int32_t y, const uint8_t* source, int32_t count) {
  const WINDOW* w = pane->window;
  const int32_t width = int32_t(uint32_t(w->x_max) + 1), height = int32_t(uint32_t(w->y_max) + 1);
  if (width <= 0 || height <= 0) return VFX_BAD_WINDOW;
  const int32_t cx0 = pane->x0 > 0 ? pane->x0 : 0, cy0 = pane->y0 > 0 ? pane->y0 : 0;
  const int32_t cx1 = pane->x1 < width - 1 ? pane->x1 : width - 1;
  const int32_t cy1 = pane->y1 < height - 1 ? pane->y1 : height - 1;
  if (cx1 < cx0 || cy1 < cy0) return VFX_BAD_PANE;
  int32_t x = pane->x0;
  y = int32_t(uint32_t(y) + uint32_t(pane->y0));
  int32_t left = int32_t(uint32_t(cx1) - uint32_t(x) + 1 - uint32_t(count));
  if (left < 0) {
    count = int32_t(uint32_t(count) + uint32_t(left));
    if (count <= 0) return left;
  }
  left = int32_t(uint32_t(x) - uint32_t(cx0));
  if (left < 0) {
    count = int32_t(uint32_t(count) + uint32_t(left));
    if (count <= 0) return left;
    source -= left;
    x = cx0;
  }
  if ((left = int32_t(uint32_t(cy1) - uint32_t(y))) < 0) return left;
  if ((left = int32_t(uint32_t(y) - uint32_t(cy0))) < 0) return left;
  // FIX (A): a count of 0 or less copies nothing; the original's copy runs through 2^32.
  if (count <= 0) return 0;
  std::memcpy(w->buffer + (int64_t(y) * width + x), source, size_t(count));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0076f3d4 _VFX_shape_remap_colors (VFX_shape_remap_colors)
// Never called; preserved. Every color in the shape put through VFX_shape_lookaside's table, in the table itself.
// Returns 0.
int32_t VFX_shape_remap_colors(uint8_t* shapeTable, int32_t shapeNumber) {
  const TPtr t = sprites::tableAt(shapeTable);
  TPtr p = t + sprites::u32at(t + int32_t(uint32_t(shapeNumber) * 8 + 8));
  // FIX (A): read and recolored only inside the table; the rows end with it.
  auto recolor = [](const TPtr& q) {
    if (q.holds(0, 1)) *q.writable(0) = VFX_shape_xlat[*q];
  };
  // The edges compared as signed numbers (ymax + 1 wrapping), then the rows counted as their 32-bit difference.
  const int32_t ymin = int32_t(sprites::u32at(p + 0xc)), end = int32_t(sprites::u32at(p + 0x14) + 1);
  if (end <= ymin) return 0;
  uint32_t rows = uint32_t(end) - uint32_t(ymin);
  p += 0x18;
  // Each row: 0 ends it, 1 and a byte skips, an even byte (n << 1) and a color runs n pixels of it, an odd byte
  // (n << 1 | 1) and n colors are pixels as they are.
  for (; rows; --rows) {
    if (p.past()) break;
    for (;;) {
      const uint8_t token = *p++;
      if (token == 0) break;
      if (token == 1) {
        ++p;
      } else if (!(token & 1)) {
        recolor(p);
        ++p;
      } else {
        for (int n = token >> 1; n; --n, ++p) recolor(p);
      }
    }
  }
  return 0;
}

