// vfx.lib's fixed-point helpers (VFX_Cos_Sin, VFX_fixed_mul, VFX_point_transform) and the shape rotation built on
// them (VFX_shape_transform), from vfxa.asm, ported by their behavior. docs/vfx.md, "Rotation and the math".
#include <initializer_list>
#include <utility>

#include "Vfx/canvas.h"
#include "Vfx/vfx.h"

using sprites::Canvas;
using sprites::off32;

namespace {

// MCX.EXE 2.99.7.2601 @ 0x007704cf (VFX_Cos_Sin's table)
const int32_t cosTable[901] = {
#include "Vfx/costable.inc"
};

// The high 32 bits of a 64-bit product rounded at bit 16 (imul, add 0x8000, adc), as fixed_mul's caller uses them.
int32_t high(int32_t a, int32_t b) { return int32_t((int64_t(a) * b + 0x8000) >> 32); }

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x007712e3 _VFX_Cos_Sin (VFX_Cos_Sin)
// The cosine and sine of `angle` in tenths of a degree, in 16.16. The angle is brought into 0 to 3,600 (a
// multiple of 3,600 above it becomes 3,600, which gives the same as 0); returns the cosine.
int32_t VFX_Cos_Sin(int32_t angle, int32_t* cos, int32_t* sin) {
  if (angle < 0) {
    angle %= 3600;
    if (angle < 0) angle += 3600;
  } else if (angle > 3600) {
    angle %= 3600;
    if (angle == 0) angle = 3600;
  }
  int32_t c, s;
  if (angle <= 1800) {
    if (angle <= 900) {
      c = cosTable[angle];
      s = cosTable[900 - angle];
    } else {
      c = -cosTable[1800 - angle];
      s = cosTable[angle - 900];
    }
  } else {
    const int32_t back = 3600 - angle;
    if (back <= 900) {
      c = cosTable[back];
      s = -cosTable[900 - back];
    } else {
      c = -cosTable[1800 - back];
      s = -cosTable[back - 900];
    }
  }
  *cos = c;
  *sin = s;
  return c;
}

// MCX.EXE 2.99.7.2601 @ 0x0077139b _VFX_fixed_mul (VFX_fixed_mul)
// Never called; preserved. a times b in 16.16, rounded (bits 16 to 47 of the product plus 0x8000), into *result;
// returns it too.
int32_t VFX_fixed_mul(int32_t a, int32_t b, int32_t* result) {
  *result = int32_t(uint32_t(uint64_t(int64_t(a) * b + 0x8000) >> 16));
  return *result;
}

// MCX.EXE 2.99.7.2601 @ 0x007713c1 _VFX_point_transform (VFX_point_transform)
// `in` scaled by xScale and yScale (16.16) and turned by `angle` (tenths of a degree) about `origin`, into `out`.
// The offset from the origin is taken to 16.16 in 32 bits, so one past 32,767 pixels wraps (kept). Returns the
// last product it worked out (y's offset times the sine).
int32_t VFX_point_transform(const VFX_POINT* in, VFX_POINT* out, const VFX_POINT* origin, int32_t angle,
                            int32_t xScale, int32_t yScale) {
  int32_t c, s;
  VFX_Cos_Sin(angle, &c, &s);
  int32_t r;
  const int32_t x = high(int32_t((uint32_t(in->x) - uint32_t(origin->x)) << 16), xScale);
  const int32_t xc = VFX_fixed_mul(x, c, &r), xs = VFX_fixed_mul(x, s, &r);
  const int32_t y = high(int32_t((uint32_t(in->y) - uint32_t(origin->y)) << 16), yScale);
  const int32_t yc = VFX_fixed_mul(y, c, &r), ys = VFX_fixed_mul(y, s, &r);
  out->x = int32_t(uint32_t(xc) - uint32_t(ys) + uint32_t(origin->x));
  out->y = int32_t(uint32_t(yc) + uint32_t(xs) + uint32_t(origin->y));
  return ys;
}

namespace {

// idiv as the original's: false where it faults.
bool idiv(int64_t dividend, int32_t divisor, int32_t& q) {
  if (divisor == 0) return false;
  const int64_t r = dividend / divisor;
  if (r < INT32_MIN || r > INT32_MAX) return false;
  q = int32_t(r);
  return true;
}
// Every edge value here is a whole number: its difference cut to 16 bits, over the rows shifted up 16.
bool edgeStep(uint32_t d, uint32_t rows, int32_t& q) {
  return idiv(int64_t(int16_t(d)) * 4294967296LL, int32_t(rows << 16), q);
}
// A span's u or v step: the whole 32-bit difference over the pixels.
bool spanStep(uint32_t d, uint32_t n, int32_t& q) { return idiv(int64_t(int32_t(d)) * 65536, int32_t(n << 16), q); }
uint32_t mulShift(int32_t a, uint32_t b) { return uint32_t(uint64_t(int64_t(a) * int64_t(int32_t(b))) >> 16); }

// A corner of the turned shape (20 bytes in the original, from 0x007a9a5c): its place in the window, and its place
// in the shape's own picture.
struct Corner {
  int32_t x, y, u, v;
};

struct Edge {
  const Corner* start;
  const Corner* next;
  int32_t rows;
  uint32_t x, u, v;
  int32_t dx, du, dv;
};

// The turned shape filled from its picture (the texture): VFX_map_polygon's way, with its own copy of the code.
class Quad {
 public:
  Quad(const PANE* pane, const WINDOW* picture, const Corner* corners, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
      : dst_(pane->window), tex_(picture), first_(corners), end_(corners + 4), x0_(x0), y0_(y0), x1_(x1), y1_(y1),
        stride_(uint32_t(pane->window->x_max) + 1), texStride_(uint32_t(picture->x_max) + 1) {}

  void draw() {
    int32_t minY = 0x7fff, maxY = -0x8000;
    const Corner* top = nullptr;
    uint32_t outside = 0xf;
    for (const Corner* c = first_; c != end_; ++c) {
      const uint32_t sides = (uint32_t(c->x) - uint32_t(x0_)) >> 31 << 3 | (uint32_t(x1_) - uint32_t(c->x)) >> 31 << 2 |
                             (uint32_t(c->y) - uint32_t(y0_)) >> 31 << 1 | (uint32_t(y1_) - uint32_t(c->y)) >> 31;
      if (c->y <= minY) {
        minY = c->y;
        top = c;
      }
      if (c->y >= maxY) maxY = c->y;
      outside &= sides;
    }
    if (outside) return;
    // FIX (A): corners all below row 32,767 leave the top unset; the original uses whatever its stack held.
    if (!top) return;
    if (maxY == minY) return;
    Edge l{}, r{};
    if (!firstEdge(l, true, top) || !firstEdge(r, false, top)) return;
    int32_t rows = int32_t(uint32_t(y1_) - uint32_t(minY));
    const int32_t below = int32_t(uint32_t(maxY) - uint32_t(y1_));
    if (!(below > 0)) rows = int32_t(uint32_t(rows) + uint32_t(below));
    int32_t topY = minY;
    const int32_t cut = int32_t(uint32_t(y0_) - uint32_t(minY));
    if (cut > 0) {
      rows = int32_t(uint32_t(rows) - uint32_t(cut));
      topY = y0_;
      for (Edge* e : {&l, &r}) {
        const uint32_t c = uint32_t(y0_) - uint32_t(e->start->y);
        e->rows = int32_t(uint32_t(e->rows) - c);
        e->x += mulShift(e->dx, c << 16);
        e->u += mulShift(e->du, c << 16);
        e->v += mulShift(e->dv, c << 16);
      }
    }
    uint32_t row = uint32_t(topY) * stride_;
    for (;;) {
      if (!span(row, l, r)) return;
      row += stride_;
      rows = int32_t(uint32_t(rows) - 1);
      if (rows < 0) return;
      if (rows == 0) {
        step(l);
        step(r);
        continue;
      }
      l.rows = int32_t(uint32_t(l.rows) - 1);
      if (l.rows == 0) {
        if (!nextEdge(l, true)) return;
      } else {
        step(l);
      }
      r.rows = int32_t(uint32_t(r.rows) - 1);
      if (r.rows == 0) {
        if (!nextEdge(r, false)) return;
      } else {
        step(r);
      }
    }
  }

 private:
  const Corner* before(const Corner* c) const { return c - 1 < first_ ? end_ - 1 : c - 1; }
  const Corner* after(const Corner* c) const { return c + 1 < end_ ? c + 1 : first_; }
  static void step(Edge& e) {
    e.x += uint32_t(e.dx);
    e.u += uint32_t(e.du);
    e.v += uint32_t(e.dv);
  }
  static bool steps(Edge& e, const Corner* from, const Corner* to, uint32_t rows) {
    if (!edgeStep(uint32_t(to->x) - uint32_t(from->x), rows, e.dx)) return false;
    if (!edgeStep(uint32_t(to->u) - uint32_t(from->u), rows, e.du)) return false;
    if (!edgeStep(uint32_t(to->v) - uint32_t(from->v), rows, e.dv)) return false;
    e.x = (uint32_t(from->x) << 16) + 0x8000;
    e.u = (uint32_t(from->u) << 16) + 0x8000;
    e.v = (uint32_t(from->v) << 16) + 0x8000;
    return true;
  }
  // The first edge on a side: edges above the box's top and flat ones skipped. Unlike the polygons, an edge that
  // runs up is taken (kept).
  bool firstEdge(Edge& e, bool left, const Corner* top) const {
    const Corner* cur = top;
    for (int k = 0; k < 4; ++k) {  // all four skipped can't happen (the box test rejects it)
      const Corner* to = left ? before(cur) : after(cur);
      if (cur->y < y0_ && to->y <= y0_) {
        cur = to;
        continue;
      }
      const uint32_t dy = uint32_t(to->y) - uint32_t(cur->y);
      if (dy == 0) {
        cur = to;
        continue;
      }
      e.start = cur;
      e.next = to;
      e.rows = int32_t(dy);
      return steps(e, cur, to, dy);
    }
    return false;
  }
  bool nextEdge(Edge& e, bool left) const {
    const Corner* cur = e.next;
    const Corner* to = left ? before(cur) : after(cur);
    uint32_t dy = uint32_t(to->y) - uint32_t(cur->y);
    if (dy == 0) dy = 1;
    e.start = cur;
    e.next = to;
    e.rows = int32_t(dy);
    return steps(e, cur, to, dy);
  }

  bool span(uint32_t row, const Edge& l, const Edge& r) {
    uint32_t xa = l.x, xb = r.x, ua = l.u, ub = r.u, va = l.v, vb = r.v;
    if (!(int32_t(xb) > int32_t(xa))) {
      std::swap(xa, xb);
      std::swap(ua, ub);
      std::swap(va, vb);
    }
    int32_t left = int32_t(xa) >> 16;
    if (left > x1_) return true;
    int32_t right = int32_t(xb) >> 16;
    if (right < x0_) return true;
    uint32_t u = ua, v = va;
    const int32_t width = int32_t(uint32_t(right) - uint32_t(left));
    if (width != 0) {
      if (!spanStep(ub - ua, uint32_t(width), du_)) return false;
      uint32_t uWhole = (uint32_t(du_) >> 16) & 0xffff;
      int32_t uCarry = 1;
      if (uWhole & 0x8000) {
        uWhole |= 0xffff0000u;
        uCarry = -1;
        uWhole += (du_ & 0xffff) != 0;
      }
      const uint32_t uWithCarry = uWhole + uint32_t(uCarry);
      if (!spanStep(vb - va, uint32_t(width), dv_)) return false;
      uint32_t vWhole = (uint32_t(dv_) >> 16) & 0xffff;
      uint32_t vCarry = texStride_;
      if (vWhole & 0x8000) {
        vCarry = 0u - texStride_;
        vWhole += (dv_ & 0xffff) != 0;
      }
      const uint32_t vRows = uint32_t(int32_t(int16_t(uint16_t(texStride_ * vWhole))));
      steps_[0] = uWhole + vRows;
      steps_[1] = steps_[0] + vCarry;
      steps_[2] = uWithCarry + vRows;
      steps_[3] = steps_[2] + vCarry;
      const int32_t cut = int32_t(uint32_t(x0_) - uint32_t(left));
      if (cut > 0) {
        left = int32_t(uint32_t(left) + uint32_t(cut));
        u += mulShift(du_, uint32_t(cut) << 16);
        v += mulShift(dv_, uint32_t(cut) << 16);
      }
      const int32_t over = int32_t(uint32_t(right) - uint32_t(x1_));
      if (over > 0) right = int32_t(uint32_t(right) - uint32_t(over));
    }
    // A span of one pixel keeps the last span's steps (they are never used).
    uint32_t at = (v >> 16) * texStride_ + (u >> 16);
    uint32_t uAcc = (du_ < 0 ? ~u : u) << 16, uAdd = (du_ < 0 ? 0u - uint32_t(du_) : uint32_t(du_)) << 16;
    uint32_t vAcc = (dv_ < 0 ? ~v : v) << 16, vAdd = (dv_ < 0 ? 0u - uint32_t(dv_) : uint32_t(dv_)) << 16;
    const uint32_t p = row + uint32_t(left);
    const int32_t n = int32_t(uint32_t(right) - uint32_t(left));
    for (int32_t j = 0; j <= n; ++j) {
      // FIX (A): a texel outside the picture reads as 0; the original reads the memory there.
      const uint8_t t = tex_.get(off32(at));
      if (t != 0xff) dst_.put(off32(p + uint32_t(j)), t);
      const uint32_t u2 = uAcc + uAdd, v2 = vAcc + vAdd;
      const uint32_t carries = uint32_t(u2 < uAcc) << 1 | uint32_t(v2 < vAcc);
      uAcc = u2;
      vAcc = v2;
      at += steps_[carries];
    }
    return true;
  }

  const Canvas dst_, tex_;
  const Corner *first_, *end_;
  int32_t x0_, y0_, x1_, y1_;
  uint32_t stride_, texStride_;
  int32_t du_ = 0, dv_ = 0;      // 0x007a9b..: kept from span to span
  uint32_t steps_[4] = {};       // 0x007a9aac
};

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0076e42d _VFX_shape_transform (VFX_shape_transform)
// Never called; preserved. The shape drawn at (x, y) scaled by xScale and yScale (16.16) and turned by `angle`
// (tenths of a degree) about its origin. Unscaled and unturned, it is VFX_shape_draw (VFX_shape_translate_draw
// with flags bit 0) and returns its result. Otherwise the shape is first drawn into `buffer` (its width by height,
// cleared to 255; through the lookaside with bit 0; not at all with bit 1, the buffer already holding it), its four
// corners turned, and the quad between them filled from the buffer, 255 left clear. Returns -1 or -2 as the other
// routines, else 0 (FIX (A): the original returns whatever its registers held; nothing reads it).
int32_t VFX_shape_transform(PANE* pane, const uint8_t* shapeTable, int32_t shapeNumber, int32_t x, int32_t y,
                            uint8_t* buffer, int32_t angle, int32_t xScale, int32_t yScale, int32_t flags) {
  if (xScale == 0x10000 && yScale == 0x10000 && angle == 0)
    return (flags & 1) ? VFX_shape_translate_draw(pane, shapeTable, shapeNumber, x, y)
                       : VFX_shape_draw(pane, shapeTable, shapeNumber, x, y);
  const uint32_t size = VFX_shape_resolution(shapeTable, shapeNumber);
  const int32_t wLast = int32_t((size >> 16) - 1), hLast = int32_t((size & 0xffff) - 1);
  WINDOW picture{buffer, wLast, hLast, nullptr, nullptr};  // the original's, on its stack
  PANE whole{&picture, 0, 0, wLast, hLast};
  const uint32_t minxy = VFX_shape_minxy(shapeTable, shapeNumber);
  const VFX_POINT origin{int32_t(0u - uint32_t(int32_t(minxy) >> 16)), -int32_t(int16_t(minxy & 0xffff))};
  if (!(flags & 2)) {
    VFX_pane_wipe(&whole, 0xff);
    if (flags & 1)
      VFX_shape_translate_draw(&whole, shapeTable, shapeNumber, origin.x, origin.y);
    else
      VFX_shape_draw(&whole, shapeTable, shapeNumber, origin.x, origin.y);
  }
  const WINDOW* w = pane->window;
  const int32_t width = int32_t(uint32_t(w->x_max) + 1), height = int32_t(uint32_t(w->y_max) + 1);
  if (width <= 0 || height <= 0) return VFX_BAD_WINDOW;
  const int32_t x0 = pane->x0 > 0 ? pane->x0 : 0, y0 = pane->y0 > 0 ? pane->y0 : 0;
  const int32_t x1 = pane->x1 < width - 1 ? pane->x1 : width - 1;
  const int32_t y1 = pane->y1 < height - 1 ? pane->y1 : height - 1;
  if (x1 < x0 || y1 < y0) return VFX_BAD_PANE;
  const uint32_t offX = uint32_t(x) - uint32_t(origin.x), offY = uint32_t(y) - uint32_t(origin.y);
  const VFX_POINT from[4] = {{0, 0}, {wLast, 0}, {wLast, hLast}, {0, hLast}};
  Corner corners[4];
  for (int k = 0; k < 4; ++k) {
    VFX_POINT to;
    VFX_point_transform(&from[k], &to, &origin, angle, xScale, yScale);
    corners[k] = {int32_t(uint32_t(to.x) + offX + uint32_t(pane->x0)), int32_t(uint32_t(to.y) + offY + uint32_t(pane->y0)),
                  from[k].x, from[k].y};
  }
  Quad(pane, &picture, corners, x0, y0, x1, y1).draw();
  return 0;
}
