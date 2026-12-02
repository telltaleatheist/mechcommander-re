// The draw list's simple elements (the original's L:\mcx\Engine\celine.cpp, cellip.cpp, cepane.cpp, cevfx.cpp) and
// scaleDraw (scale.cpp). docs/drawlist.md.
#include "Engine/elements.h"

#include <cmath>
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Vfx/canvas.h"
#include "Vfx/sprites.h"
#include "crt/ftol.h"

// Each fits in twice its original size, rounded down to 8 bytes (the pool's room, FIX (A)).
static_assert(sizeof(LineElement) + 7 <= 2 * LineElement::ORIGINAL_SIZE, "LineElement fits");
static_assert(sizeof(EllipseElement) + 7 <= 2 * EllipseElement::ORIGINAL_SIZE, "EllipseElement fits");
static_assert(sizeof(PaneElement) + 7 <= 2 * PaneElement::ORIGINAL_SIZE, "PaneElement fits");
static_assert(sizeof(DeltaElement) + 7 <= 2 * DeltaElement::ORIGINAL_SIZE, "DeltaElement fits");
static_assert(sizeof(VFXElement) + 7 <= 2 * VFXElement::ORIGINAL_SIZE, "VFXElement fits");

uint8_t* eye = nullptr;
uint8_t* tempBuffer = nullptr;
char CurrentVFXNames[CURRENT_VFX_BYTES];

namespace {

constexpr uint32_t SHAPE_TABLE = 0x30312e31;  // "1.10"

// Whether a shape table starts "1.10" (read inside its registered block, Vfx/canvas.h: an unregistered one doesn't).
bool isShapeTable(const uint8_t* shapes) { return sprites::u32at(sprites::tableAt(shapes)) == SHAPE_TABLE; }

// A coordinate as the float constructors keep it: rounded down, cut to 16 bits.
int32_t short16(float v) { return int16_t(crt_ftol(std::floor(double(v)))); }

// strcpy from `from` (at most `room` bytes readable) to `to` (at most `space` writable). FIX (A): the original's
// copy reads on until a 0, past the element, and writes on past the names (docs/drawlist.md).
void copyName(char* to, int32_t space, const char* from, int32_t room) {
  int32_t k = 0;
  for (; k < room && k < space; ++k) {
    to[k] = from[k];
    if (from[k] == 0) return;
  }
  if (k < space) to[k] = 0;
}

void allocTemp() {
  if (!tempBuffer) tempBuffer = static_cast<uint8_t*>(systemHeap->malloc(0x1fa40));
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006b1a60 ??0LineElement@@QAE@AAVvector_2d@@0JPAEJJ@Z (LineElement::LineElement)
LineElement::LineElement(const vector_2d& f, const vector_2d& t, int32_t c, uint8_t* tbl, int32_t d, int32_t dr)
    : Element(d), from(f), to(t), color(c), drawn(dr), table(tbl) {}

// MCX.EXE 2.99.7.2601 @ 0x006b1ab0 ?draw@LineElement@@UAEXXZ (LineElement::draw)
// Only with `drawn` at -1: translated through the table if there is one, else in its color.
void LineElement::draw() {
  if (drawn != -1) return;
  const int32_t x0 = crt_ftol(from.x), y0 = crt_ftol(from.y), x1 = crt_ftol(to.x), y1 = crt_ftol(to.y);
  if (table)
    VFX_line_draw(globalPane, x0, y0, x1, y1, 1, reinterpret_cast<intptr_t>(table));
  else
    VFX_line_draw(globalPane, x0, y0, x1, y1, 0, color);
}

// MCX.EXE 2.99.7.2601 @ 0x006b1b40 ??0EllipseElement@@QAE@AAVvector_2d@@0JJ@Z (EllipseElement::EllipseElement)
EllipseElement::EllipseElement(const vector_2d& c, const vector_2d& a, int32_t col, int32_t d)
    : Element(d), center(c), axes(a), color(col) {}

// MCX.EXE 2.99.7.2601 @ 0x006b1b80 ?draw@EllipseElement@@UAEXXZ (EllipseElement::draw)
void EllipseElement::draw() {
  AG_ellipse_draw(globalPane, crt_ftol(center.x), crt_ftol(center.y), crt_ftol(axes.x), crt_ftol(axes.y), color);
}

// MCX.EXE 2.99.7.2601 @ 0x006b1bc0 ??0PaneElement@@QAE@PAU_pane@@JJJJJJ@Z (PaneElement::PaneElement)
// Never called; preserved. Its depth is -y.
PaneElement::PaneElement(PANE* p, int32_t x_, int32_t y_, int32_t l, int32_t t, int32_t w, int32_t h)
    : Element(int32_t(0u - uint32_t(y_))), pane(p), x(x_), y(y_), left(l), top(t), width(w), height(h) {}

// MCX.EXE 2.99.7.2601 @ 0x006b1c10 ?draw@PaneElement@@UAEXXZ (PaneElement::draw)
// Never called; preserved. The pane's window blended in at (x - left, y - top).
void PaneElement::draw() {
  DrawTransparent(globalPane, pane->window, int32_t(uint32_t(x) - uint32_t(left)), int32_t(uint32_t(y) - uint32_t(top)),
                  width, height);
}

// MCX.EXE 2.99.7.2601 @ 0x006b1c40 ??0DeltaElement@@QAE@PAEJJJH0HH@Z (DeltaElement::DeltaElement)
// Its depth is -y.
DeltaElement::DeltaElement(uint8_t* s, int32_t x_, int32_t y_, int32_t f, int32_t fl, uint8_t* t, int32_t a,
                           int32_t b)
    : Element(int32_t(0u - uint32_t(y_))), shapes(s), frame(f), x(x_), y(y_), flip(fl), table(t), field24(a),
      field28(b) {}

// MCX.EXE 2.99.7.2601 @ 0x006b1c90 ?draw@DeltaElement@@UAEXXZ (DeltaElement::draw)
// Shape 0, then shape frame + 1 over it, both at (x, y), recolored through the table if there is one. A frame past
// the table's last but one becomes the table's count less 2 (kept in the element).
void DeltaElement::draw() {
  if (!isShapeTable(shapes)) return;
  const int32_t n = VFX_shape_count(shapes);
  if (n <= frame + 1) frame = n - 2;
  if (!table) {
    AG_shape_draw(globalPane, shapes, 0, x, y);
    AG_shape_draw(globalPane, shapes, frame + 1, x, y);
    return;
  }
  AG_shape_lookaside(table);
  AG_shape_translate_draw(globalPane, shapes, 0, x, y);
  AG_shape_translate_draw(globalPane, shapes, frame + 1, x, y);
}

// MCX.EXE 2.99.7.2601 @ 0x006b1ee0 ??0VFXElement@@QAE@PAEJJJH0HH@Z (VFXElement::VFXElement)
// Its depth is -y. A frame at the table's count or past it becomes the last. The names are left as they were (the
// caller copies them in).
VFXElement::VFXElement(uint8_t* s, int32_t x_, int32_t y_, int32_t f, int32_t fl, uint8_t* t, int32_t d, int32_t sc)
    : Element(int32_t(0u - uint32_t(y_))), shapes(s), frame(f), x(x_), y(y_), flip(fl), table(t), direct(d),
      scale(sc) {
  const int32_t n = VFX_shape_count(s);
  if (n <= f) frame = n - 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006b1f40 ??0VFXElement@@QAE@PAEMMJH0HH@Z (VFXElement::VFXElement)
// As above, from floats: the depth -y, x and y each rounded down and cut to 16 bits.
VFXElement::VFXElement(uint8_t* s, float x_, float y_, int32_t f, int32_t fl, uint8_t* t, int32_t d, int32_t sc)
    : Element(-y_), shapes(s), frame(f), x(short16(x_)), y(short16(y_)), flip(fl), table(t), direct(d), scale(sc) {
  const int32_t n = VFX_shape_count(s);
  if (n <= f) frame = n - 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006b1fd0 ?draw@VFXElement@@UAEXXZ (VFXElement::draw)
// The names copied out for the crash report; then through scaleDraw, or (direct) drawn at full size, mirrored
// through the transform when flip is set.
void VFXElement::draw() {
  // The name may run on into the type (as the original's strcpy), no further than the element.
  copyName(CurrentVFX(), CURRENT_VFX_BYTES, name, int32_t(sizeof name + sizeof type));
  copyName(CurrentVFX2(), CURRENT_VFX_BYTES - 8, type, int32_t(sizeof type));
  if (direct == 0) {
    scaleDraw(shapes, uint32_t(frame), x, y, flip, table, scale);
    return;
  }
  if (!isShapeTable(shapes)) return;
  if (flip == 0) {
    if (!table) {
      AG_shape_draw(globalPane, shapes, frame, x, y);
      return;
    }
    AG_shape_lookaside(table);
    AG_shape_translate_draw(globalPane, shapes, frame, x, y);
    return;
  }
  allocTemp();
  if (table) {
    AG_shape_lookaside(table);
    AG_shape_translate_transform(globalPane, shapes, frame, x, y, tempBuffer, flip, 1);
    return;
  }
  AG_shape_transform(globalPane, shapes, frame, x, y, tempBuffer, flip, 1);
}

// MCX.EXE 2.99.7.2601 @ 0x006b4bc0 ?scaleDraw@@YAJPAEKJJH0H@Z (scaleDraw)
// A shape at half size when the view is zoomed out (eye+0xe0 is 1), else full; plain draws at full size unmirrored,
// through the transform otherwise. The last argument is replaced by that. Only shapes of width and height 1 to 400
// whose width and height differ by 256 at most (the width taken signed, so a negative one passes); "Sprite too
// damned big" past 0x1fa3f pixels. Returns the shape's bounds (width << 16 | height), or -1 when nothing is drawn.
int32_t scaleDraw(uint8_t* shapes, uint32_t frame, int32_t x, int32_t y, int32_t flip, uint8_t* table, int32_t) {
  int32_t zoom;
  std::memcpy(&zoom, eye + 0xe0, 4);
  const int32_t fullSize = zoom == 1 ? 0 : 1;
  if (!isShapeTable(shapes)) return -1;
  const int32_t n = VFX_shape_count(shapes);
  if (n <= int32_t(frame)) frame = uint32_t(n - 1);
  const uint32_t bounds = VFX_shape_bounds(shapes, int32_t(frame));
  const int32_t w = int32_t(bounds) >> 16;
  const uint32_t h = bounds & 0xffff;
  const uint32_t diff = uint32_t(w) - h, sign = uint32_t(int32_t(diff) >> 31);
  const int32_t apart = int32_t((diff ^ sign) - sign);  // as the original's, in 32 bits
  if (w == 0 || h == 0 || apart >= 0x101 || w >= 0x191 || h >= 0x191) return -1;
  allocTemp();
  if (int32_t(h * uint32_t(w)) > 0x1fa3f) Fatal(0xffffffff, " Sprite too damned big ", nullptr);
  if (table) {
    AG_shape_lookaside(table);
    if (fullSize && flip == 0) {
      AG_shape_translate_draw(globalPane, shapes, int32_t(frame), x, y);
      return int32_t(bounds);
    }
    AG_shape_translate_transform(globalPane, shapes, int32_t(frame), x, y, tempBuffer, flip, fullSize);
    return int32_t(bounds);
  }
  if (fullSize && flip == 0) {
    AG_shape_draw(globalPane, shapes, int32_t(frame), x, y);
    return int32_t(bounds);
  }
  AG_shape_transform(globalPane, shapes, int32_t(frame), x, y, tempBuffer, flip, fullSize);
  return int32_t(bounds);
}
