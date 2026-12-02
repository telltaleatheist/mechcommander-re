// The VFX library's polygons (the original's vfx3d.asm, in vfx.lib), ported from the assembly by their behavior.
// docs/vfx.md, "Polygons".
//
// All seven share one edge walker: the polygon's top vertex found, then its left and right edges followed down
// row by row in 16.16 fixed point, each row's span handed to the routine's own span drawer. The arithmetic keeps the
// original's widths: x differences cut to 16 bits, divides of 48 bits by 32, values that wrap. A divide whose result
// doesn't fit crashes the original (a divide error); the port stops drawing there (FIX (bug)).
#include "Vfx/vfx3d.h"

#include <cstring>
#include <utility>

#include "Vfx/canvas.h"

namespace {

using sprites::Canvas;
using sprites::off32;

// MCX.EXE 2.99.7.2601 @ 0x007a9b8c (VFX_map_lookaside's table, 256 bytes)
uint8_t mapLookaside[256];

// idiv: a 64-bit dividend over a 32-bit divisor, or false where the original faults (by 0, or a quotient past 32
// bits).
bool idiv(int64_t dividend, int32_t divisor, int32_t& q) {
  if (divisor == 0) return false;
  if (dividend == INT64_MIN && divisor == -1) return false;
  const int64_t r = dividend / divisor;
  if (r < INT32_MIN || r > INT32_MAX) return false;
  q = int32_t(r);
  return true;
}
// An edge's x step: the x difference cut to 16 bits, over the rows (both as the original shifts them).
bool xStep(int32_t dx, uint32_t dy, int32_t& q) {
  return idiv(int64_t(int16_t(dx)) * 4294967296LL, int32_t(dy << 16), q);
}
// A value's step (color, u, v): the whole 32-bit difference over the rows or pixels.
bool valueStep(int32_t d, uint32_t n, int32_t& q) { return idiv(int64_t(d) * 65536, int32_t(n << 16), q); }
// imul then shrd 16: the low 32 bits of a 64-bit product shifted down 16.
uint32_t mulShift(int32_t a, uint32_t b) { return uint32_t(uint64_t(int64_t(a) * int64_t(int32_t(b))) >> 16); }

uint32_t vx(const SCRNVERTEX* v) { return v->vx; }
int32_t vy(const SCRNVERTEX* v) { return int32_t(v->vy); }

// The values each routine carries down its edges besides x (vertex fields after vx and vy, by index: 2 the color,
// 3 u, 4 v).
struct Carried {
  int n;
  int field[2];
};
uint32_t fieldOf(const SCRNVERTEX* v, int f) {
  const uint32_t* p = &v->vx;
  return p[f];
}

// One edge: its rows left, x and the carried values, and their steps.
struct Edge {
  const SCRNVERTEX* start;  // where this edge began (0x007a9aec, 0x007a9af0)
  const SCRNVERTEX* next;   // the vertex it runs to; the next edge starts there (0x007a9af4, 0x007a9af8)
  int32_t rows;             // 0x007a9afc, 0x007a9b00
  uint32_t x;               // 0x007a9b0c, 0x007a9b10
  int32_t xStep;            // 0x007a9b2c, 0x007a9b30
  uint32_t value[2];        // 0x007a9b14.. (color), 0x007a9b1c.. (u, v)
  int32_t valueStep[2];
};

// The span drawer's view of a row: the two edges' x and values, the row's offset in the window's buffer.
struct Row {
  int64_t offset;  // the row's first pixel (the clip box's left edge), from the buffer's start
  uint32_t xa, xb;
  uint32_t va[2], vb[2];
};

// The walk (MCX.EXE 2.99.7.2601 @ 0x00772648 to 0x00772b0e, the same in all seven). Returns false where the original
// stops on a divide error. `span` draws a row and returns false likewise; `newRow` is called after each row.
struct Walker {
  PANE* pane;
  int32_t count;
  const SCRNVERTEX* list;
  Carried carried;
  bool checkFirstEdges = true;  // VFX_dithered_Gouraud_polygon doesn't stop on a first edge that runs up (kept)
  // Set by setup:
  Canvas canvas{nullptr};
  uint32_t stride = 0;            // 0x007a9ac8
  int32_t clipW = 0, clipH = 0;  // 0x007a9abc, 0x007a9ac0: the clip box's last column and row, from its corner
  uint32_t base = 0;              // 0x007a9ac4: the clip box's corner, from the buffer's start
  bool clipSpans = false;         // 0x007a9adc: a vertex past the left or right edge
  const SCRNVERTEX* first = nullptr;
  const SCRNVERTEX* end = nullptr;

  explicit Walker(const WINDOW* w) : canvas(w) {}

  const SCRNVERTEX* before(const SCRNVERTEX* v) const { return v - 1 < first ? end - 1 : v - 1; }
  const SCRNVERTEX* after(const SCRNVERTEX* v) const { return v + 1 < end ? v + 1 : first; }

  bool steps(Edge& e, const SCRNVERTEX* from, const SCRNVERTEX* to, uint32_t rows) {
    if (!xStep(int32_t(vx(to) - vx(from)), rows, e.xStep)) return false;
    for (int k = 0; k < carried.n; ++k) {
      const int f = carried.field[k];
      if (!valueStep(int32_t(fieldOf(to, f) - fieldOf(from, f)), rows, e.valueStep[k])) return false;
    }
    e.x = (vx(from) << 16) + 0x8000;
    for (int k = 0; k < carried.n; ++k) e.value[k] = fieldOf(from, carried.field[k]) + 0x8000;
    return true;
  }

  // The first edge on a side: edges wholly above row 0 skipped, flat ones too. 0 stops (an edge that runs up, or a
  // divide error), 1 goes on.
  bool firstEdge(Edge& e, bool left, const SCRNVERTEX* top) {
    const SCRNVERTEX* cur = top;
    for (;;) {
      const SCRNVERTEX* to = left ? before(cur) : after(cur);
      const int32_t y0 = vy(cur), y1 = vy(to);
      if (y0 < 0 && y1 <= 0) {
        cur = to;
        continue;
      }
      const uint32_t dy = uint32_t(y1) - uint32_t(y0);
      if (dy == 0) {
        cur = to;
        continue;
      }
      if ((dy & 0x80000000u) && checkFirstEdges) return false;
      e.start = cur;
      e.next = to;
      e.rows = int32_t(dy);
      return steps(e, cur, to, dy);
    }
  }

  // The next edge on a side, once one runs out: no skipping; a flat one takes a row.
  bool nextEdge(Edge& e, bool left) {
    const SCRNVERTEX* cur = e.next;
    const SCRNVERTEX* to = left ? before(cur) : after(cur);
    uint32_t dy = uint32_t(vy(to)) - uint32_t(vy(cur));
    if (dy & 0x80000000u) return false;
    if (dy == 0) dy = 1;
    e.start = cur;
    e.next = to;
    e.rows = int32_t(dy);
    return steps(e, cur, to, dy);
  }

  template <class Span, class NewRow>
  void run(Span span, NewRow newRow, int32_t* topClip = nullptr) {
    const WINDOW* w = pane->window;
    stride = uint32_t(w->x_max) + 1;
    const int32_t x1 = w->x_max < pane->x1 ? w->x_max : pane->x1;
    const int32_t x0 = 0 > pane->x0 ? 0 : pane->x0;
    if (x1 < x0) return;
    clipW = int32_t(uint32_t(x1) - uint32_t(x0));
    const int32_t y1 = w->y_max < pane->y1 ? w->y_max : pane->y1;
    const int32_t y0 = 0 > pane->y0 ? 0 : pane->y0;
    if (y1 < y0) return;
    clipH = int32_t(uint32_t(y1) - uint32_t(y0));
    base = uint32_t(y0) * stride + uint32_t(x0);
    // FIX (A): no vertices draws nothing; the original's scan runs on through memory until it comes round.
    if (count <= 0) return;
    first = list;
    end = list + count;
    // Which side each vertex lies past; the top and bottom.
    int32_t minY = 0x7fff, maxY = -0x8000;
    const SCRNVERTEX* top = nullptr;
    uint32_t outside = 0xf;
    clipSpans = false;
    for (const SCRNVERTEX* v = first; v != end; ++v) {
      const uint32_t x = vx(v), y = uint32_t(vy(v));
      const uint32_t sides = (x >> 31) << 3 | ((uint32_t(clipW) - x) >> 31) << 2 | (y >> 31) << 1 |
                             ((uint32_t(clipH) - y) >> 31);
      if (sides & 0xc) clipSpans = true;
      if (vy(v) <= minY) {
        minY = vy(v);
        top = v;
      }
      if (vy(v) >= maxY) maxY = vy(v);
      outside &= sides;
    }
    if (outside) return;
    // FIX (A): every vertex below row 32767 leaves the top vertex unset; the original uses the last call's.
    if (!top) return;
    if (maxY == minY) return;
    Edge l{}, r{};
    if (!firstEdge(l, true, top)) return;
    if (!firstEdge(r, false, top)) return;
    int32_t rows = int32_t(uint32_t(clipH) - uint32_t(minY));
    const int32_t below = int32_t(uint32_t(maxY) - uint32_t(clipH));
    if (!(maxY > clipH)) rows = int32_t(uint32_t(rows) + uint32_t(below));
    int32_t topY = minY;
    if (0 > minY) {
      const int32_t cut = int32_t(0u - uint32_t(minY));
      rows = int32_t(uint32_t(rows) - uint32_t(cut));
      topY = 0;
      if (topClip) *topClip = cut;
      for (Edge* e : {&l, &r}) {
        const uint32_t c = 0u - uint32_t(vy(e->start));
        e->rows = int32_t(uint32_t(e->rows) - c);
        e->x += mulShift(e->xStep, c << 16);
        for (int k = 0; k < carried.n; ++k) e->value[k] += mulShift(e->valueStep[k], c << 16);
      }
    }
    uint32_t row = base + uint32_t(topY) * stride;
    for (;;) {
      Row rw{off32(row), l.x, r.x, {l.value[0], l.value[1]}, {r.value[0], r.value[1]}};
      if (!span(rw)) return;
      newRow();
      row += stride;
      rows = int32_t(uint32_t(rows) - 1);
      if (rows < 0) return;
      auto stepLeft = [&] {
        l.x += uint32_t(l.xStep);
        for (int k = 0; k < carried.n; ++k) l.value[k] += uint32_t(l.valueStep[k]);
      };
      auto stepRight = [&] {
        r.x += uint32_t(r.xStep);
        for (int k = 0; k < carried.n; ++k) r.value[k] += uint32_t(r.valueStep[k]);
      };
      if (rows == 0) {
        stepLeft();
        stepRight();
        continue;
      }
      l.rows = int32_t(uint32_t(l.rows) - 1);
      if (l.rows == 0) {
        if (!nextEdge(l, true)) return;
      } else {
        stepLeft();
      }
      r.rows = int32_t(uint32_t(r.rows) - 1);
      if (r.rows == 0) {
        if (!nextEdge(r, false)) return;
      } else {
        stepRight();
      }
    }
  }
};

// A row's two edges in order, left first (the original swaps them unless the second is further right).
void order(Row& rw) {
  if (!(int32_t(rw.xb) > int32_t(rw.xa))) {
    std::swap(rw.xa, rw.xb);
    std::swap(rw.va, rw.vb);
  }
}

// The span's columns, clipped to the box: false when it lies wholly outside.
struct Columns {
  int32_t left, right;  // as found
  int32_t from, to;     // clipped
};
bool clipColumns(const Row& rw, int32_t clipW, Columns& c) {
  c.left = int32_t(rw.xa) >> 16;
  if (c.left > clipW) return false;
  c.right = int32_t(rw.xb) >> 16;
  if (c.right < 0) return false;
  c.from = c.left < 0 ? 0 : c.left;
  c.to = c.right > clipW ? clipW : c.right;
  return true;
}

void noRow() {}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00772648 _VFX_flat_polygon (VFX_flat_polygon)
// The polygon filled with the first vertex's color (16.16, rounded). Spans are clipped only when some vertex lies
// past the box's left or right edge.
void VFX_flat_polygon(PANE* pane, int32_t count, const SCRNVERTEX* list) {
  Walker w(pane->window);
  w.pane = pane;
  w.count = count;
  w.list = list;
  w.carried = {0, {0, 0}};
  // FIX (A): the color is read only when there are vertices (the original reads the first entry regardless).
  const uint8_t color = count > 0 ? uint8_t((list[0].vc + 0x8000) >> 16) : 0;
  w.run(
      [&](Row rw) {
        order(rw);
        int32_t from = int32_t(rw.xa) >> 16, to = int32_t(rw.xb) >> 16;
        if (w.clipSpans) {
          Columns c;
          if (!clipColumns(rw, w.clipW, c)) return true;
          from = c.from;
          to = c.to;
        }
        for (int32_t x = from; x <= to; ++x) w.canvas.put(rw.offset + x, color);
        return true;
      },
      noRow);
}

// MCX.EXE 2.99.7.2601 @ 0x00773c30 _VFX_translate_polygon (VFX_translate_polygon)
// Every pixel the polygon covers looked up in the 256-byte table (a shadow, a tint).
void VFX_translate_polygon(PANE* pane, int32_t count, const SCRNVERTEX* list, const uint8_t* table) {
  Walker w(pane->window);
  w.pane = pane;
  w.count = count;
  w.list = list;
  w.carried = {0, {0, 0}};
  w.run(
      [&](Row rw) {
        order(rw);
        Columns c;
        if (!clipColumns(rw, w.clipW, c)) return true;
        for (int32_t x = c.from; x <= c.to; ++x) {
          const int64_t p = rw.offset + x;
          if (w.canvas.inside(p)) w.canvas.put(p, table[w.canvas.get(p)]);
        }
        return true;
      },
      noRow);
}

namespace {

// A Gouraud span's colors: the color steps in 24 bits (an 8-bit color and a 16-bit fraction), so it wraps.
uint8_t shade(uint32_t color) { return uint8_t(color >> 16); }

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00772b0e _VFX_Gouraud_polygon (VFX_Gouraud_polygon)
// The polygon shaded between its vertices' colors (16.16), each row's color stepped evenly from edge to edge.
void VFX_Gouraud_polygon(PANE* pane, int32_t count, const SCRNVERTEX* list) {
  Walker w(pane->window);
  w.pane = pane;
  w.count = count;
  w.list = list;
  w.carried = {1, {2, 0}};
  w.run(
      [&](Row rw) {
        order(rw);
        int32_t from, to, left;
        if (w.clipSpans) {
          Columns c;
          if (!clipColumns(rw, w.clipW, c)) return true;
          from = c.from;
          to = c.to;
          left = c.left;
        } else {
          from = left = int32_t(rw.xa) >> 16;
          to = int32_t(rw.xb) >> 16;
        }
        const int32_t width = int32_t(uint32_t(int32_t(rw.xb) >> 16) - uint32_t(left));
        int32_t step = 0;
        if (width != 0 && !valueStep(int32_t(rw.vb[0] - rw.va[0]), uint32_t(width), step)) return false;
        uint32_t color = rw.va[0];
        if (from != left) color += mulShift(step, uint32_t(from - left) << 16);
        for (int32_t x = from; x <= to; ++x, color += uint32_t(step)) w.canvas.put(rw.offset + x, shade(color));
        return true;
      },
      noRow);
}

namespace {

// The dithered routines' spans: two colors stepping by the pair, the dither added to the even pixels' (as the row
// started) and swapped with the odd ones' each row.
struct Dither {
  uint32_t even, odd;  // 0x007a9b6c, 0x007a9b70
};

template <class Put>
void ditheredPolygon(PANE* pane, int32_t dither, int32_t count, const SCRNVERTEX* list, bool checkFirstEdges,
                     Put put) {
  Walker w(pane->window);
  w.pane = pane;
  w.count = count;
  w.list = list;
  w.carried = {1, {2, 0}};
  w.checkFirstEdges = checkFirstEdges;
  Dither d{uint32_t(dither), 0};
  bool started = false;
  int32_t cut = 0;
  w.run(
      [&](Row rw) {
        if (!started) {
          // The top clip's rows: an odd number starts on the other dither.
          if (cut & 1) std::swap(d.even, d.odd);
          started = true;
        }
        order(rw);
        int32_t from, to, left;
        if (w.clipSpans) {
          Columns c;
          if (!clipColumns(rw, w.clipW, c)) return true;
          from = c.from;
          to = c.to;
          left = c.left;
        } else {
          from = left = int32_t(rw.xa) >> 16;
          to = int32_t(rw.xb) >> 16;
        }
        const int32_t width = int32_t(uint32_t(int32_t(rw.xb) >> 16) - uint32_t(left));
        int32_t step = 0;
        if (width != 0) {
          int32_t pairs = width >> 1;
          if (pairs == 0) pairs = 1;
          if (!valueStep(int32_t(rw.vb[0] - rw.va[0]), uint32_t(pairs), step)) return false;
        }
        // The clipped span starts its colors past the pixels cut off, a pair at a time, on the cut's parity.
        const uint32_t skipped = uint32_t(from - left);
        uint32_t color = rw.va[0];
        if (skipped) color += mulShift(step, (skipped & ~1u) << 15);
        const uint32_t parity = skipped & 1;
        const int32_t n = to - from + 1;
        auto colorAt = [&](int32_t j) {
          const uint32_t i = parity + uint32_t(j);
          return shade(color + ((i & 1) ? d.odd : d.even) + (i >> 1) * uint32_t(step));
        };
        put(w.canvas, rw.offset + from, n, colorAt, parity != 0);
        return true;
      },
      [&] { std::swap(d.even, d.odd); }, &cut);
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00773372 _VFX_dithered_Gouraud_polygon (VFX_dithered_Gouraud_polygon)
// Never called; preserved. VFX_Gouraud_polygon with a dither: `dither` (16.16) added to every other pixel's color,
// alternating each row.
void VFX_dithered_Gouraud_polygon(PANE* pane, int32_t dither, int32_t count, const SCRNVERTEX* list) {
  // Unlike the others, it doesn't stop on a first edge that runs up (kept).
  ditheredPolygon(pane, dither, count, list, false, [](const Canvas& c, int64_t p, int32_t n, auto colorAt, bool) {
    for (int32_t j = 0; j < n; ++j) c.put(p + j, colorAt(j));
  });
}

// MCX.EXE 2.99.7.2601 @ 0x0077419e _VFX_illuminate_polygon (VFX_illuminate_polygon)
// Never called; preserved. As VFX_dithered_Gouraud_polygon, but each color is added to the pixel already there. The
// original adds two pixels at a time as one 16-bit number, so an even pixel that passes 255 carries 1 into the pixel
// after it (kept). The pairs start on an even address (the buffer's start taken as even), or straight away on a
// span whose clip cut an odd number of pixels.
void VFX_illuminate_polygon(PANE* pane, int32_t dither, int32_t count, const SCRNVERTEX* list) {
  ditheredPolygon(pane, dither, count, list, true, [](const Canvas& c, int64_t p, int32_t n, auto colorAt, bool odd) {
    auto add = [&](int64_t at, uint8_t v) {
      if (c.inside(at)) c.put(at, uint8_t(c.get(at) + v));
    };
    const int64_t last = p + n - 1;
    int32_t j = 0;
    if (!odd && (p & 1)) {
      add(p, colorAt(0));
      if (--n == 0) return;
      ++p;
      j = 1;
    }
    if (n == 1) {
      add(last, colorAt(j));
      return;
    }
    for (; n >= 2; n -= 2, p += 2, j += 2) {
      // FIX (A): a pair whose first pixel lies in the buffer and second past it adds only the first.
      const uint32_t lo = uint32_t(c.get(p)) + colorAt(j);
      c.put(p, uint8_t(lo));
      add(p + 1, uint8_t(colorAt(j + 1) + (lo >> 8)));
    }
    if (n == 1) add(last, colorAt(j));
  });
}

// MCX.EXE 2.99.7.2601 @ 0x00774a68 _VFX_map_lookaside (VFX_map_lookaside)
// The 256-byte table VFX_map_polygon's modes 1 and 3 look each texel up in.
void VFX_map_lookaside(const uint8_t* table) { std::memcpy(mapLookaside, table, sizeof mapLookaside); }

// MCX.EXE 2.99.7.2601 @ 0x00774a88 _VFX_map_polygon (VFX_map_polygon)
// The polygon textured from `texture` by its vertices' u and v (16.16). Mode 0 copies the texels, 1 looks them up in
// the lookaside table, 2 copies all but 0xff, 3 looks them up and skips what comes out 0xff. Each pixel steps through
// the texture by a table of four steps, picked by whether u's and v's fractions carried (docs/vfx.md).
void VFX_map_polygon(PANE* pane, int32_t count, const SCRNVERTEX* list, const WINDOW* texture, int32_t mode) {
  // FIX (A): a mode past 3 draws nothing; the original jumps through the code after its four-entry table.
  if (mode < 0 || mode > 3) return;
  Walker w(pane->window);
  w.pane = pane;
  w.count = count;
  w.list = list;
  w.carried = {2, {3, 4}};
  const Canvas tex(texture);
  const uint32_t texStride = uint32_t(texture->x_max) + 1;  // 0x007a9acc
  w.run(
      [&](Row rw) {
        if (!(int32_t(rw.xb) > int32_t(rw.xa))) {
          std::swap(rw.xa, rw.xb);
          std::swap(rw.va, rw.vb);
        }
        int32_t left = int32_t(rw.xa) >> 16;
        if (left > w.clipW) return true;
        int32_t right = int32_t(rw.xb) >> 16;
        if (right < 0) return true;
        uint32_t u = rw.va[0], v = rw.va[1];
        int32_t du = 0, dv = 0;
        uint32_t steps[4] = {0, 0, 0, 0};
        const int32_t width = int32_t(uint32_t(right) - uint32_t(left));
        if (width != 0) {
          if (!valueStep(int32_t(rw.vb[0] - u), uint32_t(width), du)) return false;
          uint32_t uWhole = (uint32_t(du) >> 16) & 0xffff;
          int32_t uCarry = 1;
          if (uWhole & 0x8000) {
            uWhole |= 0xffff0000u;
            uCarry = -1;
            uWhole += (du & 0xffff) != 0;
          }
          const uint32_t uWithCarry = uWhole + uint32_t(uCarry);
          if (!valueStep(int32_t(rw.vb[1] - v), uint32_t(width), dv)) return false;
          uint32_t vWhole = (uint32_t(dv) >> 16) & 0xffff;
          uint32_t vCarry = texStride;
          if (vWhole & 0x8000) {
            vCarry = 0u - texStride;
            vWhole += (dv & 0xffff) != 0;
          }
          // The rows v steps, as a 16-bit product (kept).
          const uint32_t vRows = uint32_t(int32_t(int16_t(uint16_t(texStride * vWhole))));
          steps[0] = uWhole + vRows;
          steps[1] = steps[0] + vCarry;
          steps[2] = uWithCarry + vRows;
          steps[3] = steps[2] + vCarry;
          const int32_t cut = int32_t(0u - uint32_t(left));
          if (cut > 0) {
            left = 0;
            u += uint32_t(cut) * uint32_t(du);
            v += uint32_t(cut) * uint32_t(dv);
          }
          const int32_t over = int32_t(uint32_t(right) - uint32_t(w.clipW));
          if (over > 0) right = int32_t(uint32_t(right) - uint32_t(over));
        }
        uint32_t at = (v >> 16) * texStride + (u >> 16);
        uint32_t uAcc = (du < 0 ? ~u : u) << 16, uAdd = (du < 0 ? 0u - uint32_t(du) : uint32_t(du)) << 16;
        uint32_t vAcc = (dv < 0 ? ~v : v) << 16, vAdd = (dv < 0 ? 0u - uint32_t(dv) : uint32_t(dv)) << 16;
        const int64_t p = rw.offset + left;
        const int32_t n = int32_t(uint32_t(right) - uint32_t(left)) + 1;
        for (int32_t j = 0; j < n; ++j) {
          // FIX (A): a texel outside the texture reads as 0; the original reads whatever memory is there.
          uint8_t t = tex.get(off32(at));
          if (mode & 1) t = mapLookaside[t];
          if (!((mode & 2) && t == 0xff)) w.canvas.put(p + j, t);
          const uint32_t u2 = uAcc + uAdd, v2 = vAcc + vAdd;
          const uint32_t carries = uint32_t(u2 < uAcc) << 1 | uint32_t(v2 < vAcc);
          uAcc = u2;
          vAcc = v2;
          at += steps[carries];
        }
        return true;
      },
      noRow);
}
