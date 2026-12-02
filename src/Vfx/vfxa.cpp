// The VFX library's base routines, ported from the assembly (vfxa.asm) by their behavior. docs/vfx.md.
//
// Every routine starts the same way: the pane clipped to its window, with -1 for a window of no width or height
// and -2 for a pane with nothing inside it. Coordinates are 32-bit and wrap as the original's do.
#include "Vfx/vfx.h"

#include <cstring>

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

const uint8_t* shapeData(const uint8_t* table, int32_t n) {
  return table + u32at(table + 8 + int64_t(n) * 8);
}

SHAPEHEADER header(const uint8_t* shape) {
  SHAPEHEADER h;
  std::memcpy(&h, shape, sizeof h);
  return h;
}

// A shape's rows (docs/vfx.md, Shapes): a byte b, then
//   b = 0: the row ends;  b = 1: skip the next byte's count of pixels;
//   b even: b/2 pixels of the next byte's color;  b odd: the next b/2 bytes are pixels.
template <bool Translate>
inline uint8_t color(uint8_t c) {
  return Translate ? VFX_shape_xlat[c] : c;
}

// MCX.EXE 2.99.7.2601 @ 0x0076dd3c _DrawShapeUnclipped (DrawShapeUnclipped)
// MCX.EXE 2.99.7.2601 @ 0x0076e2fa _XlatShapeUnclipped (XlatShapeUnclipped)
template <bool Translate>
int32_t drawUnclipped(const PANE* pane, const uint8_t* shape, int32_t x, int32_t y) {
  x = add32(x, pane->x0);
  y = add32(y, pane->y0);
  const WINDOW* win = pane->window;
  if (int64_t(win->x_max) + 1 <= 0) return 0;
  const int32_t width = add32(win->x_max, 1);
  const SHAPEHEADER hd = header(shape);
  uint8_t* row = at(win->buffer, width, add32(hd.xmin, x), add32(hd.ymin, y));
  int32_t rows = add32(hd.ymax, 1);
  if (rows <= hd.ymin) return 0;
  rows = sub32(rows, hd.ymin);
  const uint8_t* s = shape + sizeof(SHAPEHEADER);
  for (; rows; --rows, row += width) {
    uint8_t* p = row;
    for (;;) {
      const uint8_t b = *s++, n = b >> 1;
      if (b & 1) {
        if (n == 0) {
          p += *s++;
        } else {
          for (int k = 0; k < n; ++k) p[k] = color<Translate>(s[k]);
          p += n;
          s += n;
        }
      } else {
        if (n == 0) break;
        std::memset(p, color<Translate>(*s++), n);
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
  const uint8_t* shape = shapeData(table, shapeNumber);
  const SHAPEHEADER hd = header(shape);
  const int32_t x0 = add32(hd.xmin, wx), y0 = add32(hd.ymin, wy);
  const int32_t x1 = add32(hd.xmax, wx), y1 = add32(hd.ymax, wy);
  const uint8_t* s = shape + sizeof(SHAPEHEADER);
  if (x1 < x0 || y1 < y0) return VFX_NO_SHAPE;
  const uint32_t dl = below(x0, c.x0) << 3 | below(c.x1, x0) << 2 | below(y0, c.y0) << 1 | below(c.y1, y0);
  const uint32_t dh = below(x1, c.x0) << 3 | below(c.x1, x1) << 2 | below(y1, c.y0) << 1 | below(c.y1, y1);
  if (dl & dh) return VFX_OFF_PANE;
  if ((dl | dh) == 0) {
    drawUnclipped<Translate>(pane, shape, x, y);
    return 0;
  }
  const bool leftCut = dl & 8, rightCut = dh & 4;

  uint8_t* row = at(c.buffer, c.width, x0, y0);
  int32_t line = y0;
  // The rows above the pane are read past.
  for (; line < c.y0; ++line, row += c.width) {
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
  // Pointers to the pane's left and right columns on this row.
  uint8_t* left = row - x0 + c.x0;
  uint8_t* right = row - x0 + c.x1;
  for (; line <= y1; ++line, row += c.width, left += c.width, right += c.width) {
    if (line > c.y1) break;
    uint8_t* p = row;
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
        const int32_t gap = int32_t(left - p);
        if (gap >= n) {  // wholly left of the pane
          p += n;
          s += run ? 1 : n;
          continue;
        }
        if (gap >= 0) {
          p += gap;
          n -= gap;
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
        std::memset(p, color<Translate>(*s++), size_t(n));
      } else {
        for (int32_t k = 0; k < n; ++k) p[k] = color<Translate>(s[k]);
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
  const uint32_t off = u32at(shapeTable + 8 + int64_t(shapeNumber) * 8 + 4);
  if (off == 0) return;
  const uint8_t* p = shapeTable + off;
  for (uint32_t n = u32at(p), i = 0; i < n; ++i) {
    const uint8_t* e = p + 4 + 4 * i;
    std::memcpy(palette + e[0] * 3, e + 1, 3);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00771fd9 _VFX_shape_colors (VFX_shape_colors)
// The shape's color entries (4 bytes each) copied out; returns their count, 0 for none.
int32_t VFX_shape_colors(const uint8_t* shapeTable, int32_t shapeNumber, uint32_t* colors) {
  const uint32_t off = u32at(shapeTable + 8 + int64_t(shapeNumber) * 8 + 4);
  if (off == 0) return 0;
  const uint32_t n = u32at(shapeTable + off);
  if (colors) std::memcpy(colors, shapeTable + off + 4, size_t(n) * 4);
  return int32_t(n);
}

// MCX.EXE 2.99.7.2601 @ 0x00772021 _VFX_shape_set_colors (VFX_shape_set_colors)
int32_t VFX_shape_set_colors(uint8_t* shapeTable, int32_t shapeNumber, const uint32_t* colors) {
  const uint32_t off = u32at(shapeTable + 8 + int64_t(shapeNumber) * 8 + 4);
  if (off == 0) return 0;
  const uint32_t n = u32at(shapeTable + off);
  if (colors) std::memcpy(shapeTable + off + 4, colors, size_t(n) * 4);
  return int32_t(n);
}

// MCX.EXE 2.99.7.2601 @ 0x0077206b _VFX_shape_count (VFX_shape_count)
int32_t VFX_shape_count(const uint8_t* shapeTable) { return int32_t(u32at(shapeTable + 4)); }

// MCX.EXE 2.99.7.2601 @ 0x0077207e _VFX_shape_list (VFX_shape_list)
// The numbers of the shapes whose data no earlier shape shares (0 always), into the list if given; returns how
// many. An empty table runs on in the original; the port returns 1.
int32_t VFX_shape_list(const uint8_t* shapeTable, uint32_t* indexList) {
  const uint32_t count = u32at(shapeTable + 4);
  int32_t found = 1;
  if (indexList) *indexList++ = 0;
  for (uint32_t i = 1; i < count; ++i) {
    const uint32_t off = u32at(shapeTable + 8 + 8 * i);
    uint32_t j = 0;
    while (j < i && u32at(shapeTable + 8 + 8 * j) != off) ++j;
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
