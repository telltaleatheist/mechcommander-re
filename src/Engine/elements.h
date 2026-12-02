#pragma once
// The draw list's simple elements: lines (the original's L:\mcx\Engine\celine.cpp), ellipses (cellip.cpp), panes and
// two-shape "delta" sprites (cepane.cpp), and VFX shapes (cevfx.cpp), with scaleDraw (scale.cpp). docs/drawlist.md.
#include <cstdint>

#include "Engine/celement.h"
#include "Lib/cvmath.h"

// The view's camera. Camera isn't ported yet: until it is, scaleDraw reads its one field here, at its original
// offset (+0xe0, 1 when the view is zoomed out).
// MCX.EXE 2.99.7.2601 @ 0x007f0918 ?eye@@3PAVCamera@@A
extern uint8_t* eye;
// The buffer a scaled or mirrored shape is drawn into first (0x1fa40 bytes, from systemHeap when first needed).
// MCX.EXE 2.99.7.2601 @ 0x007f09bc ?tempBuffer@@3PAEA
extern uint8_t* tempBuffer;
// The names of the VFX element being drawn, for the crash report: CurrentVFX (8 bytes) then CurrentVFX2, one block
// as in the exe (0x24 bytes to gamePalette).
// MCX.EXE 2.99.7.2601 @ 0x007f0984 ?CurrentVFX@@3PADA, @ 0x007f098c ?CurrentVFX2@@3PADA
constexpr int32_t CURRENT_VFX_BYTES = 0x24;
extern char CurrentVFXNames[CURRENT_VFX_BYTES];
inline char* CurrentVFX() { return CurrentVFXNames; }
inline char* CurrentVFX2() { return CurrentVFXNames + 8; }

class LineElement : public Element {
 public:
  vector_2d from;    // +0x0c
  vector_2d to;      // +0x14
  int32_t color;     // +0x1c
  int32_t drawn;     // +0x20 the line is drawn only when this is -1
  uint8_t* table;    // +0x24 a translation table: the line is translated, not drawn in `color`
  ELEMENT_SIZE(0x28)

  // MCX.EXE 2.99.7.2601 @ 0x006b1a60 ??0LineElement@@QAE@AAVvector_2d@@0JPAEJJ@Z (LineElement::LineElement)
  LineElement(const vector_2d& from, const vector_2d& to, int32_t color, uint8_t* table, int32_t depth, int32_t drawn);
  // MCX.EXE 2.99.7.2601 @ 0x006b1ab0 ?draw@LineElement@@UAEXXZ (LineElement::draw)
  void draw() override;
};

class EllipseElement : public Element {
 public:
  vector_2d center;  // +0x0c
  vector_2d axes;    // +0x14
  int32_t color;     // +0x1c
  ELEMENT_SIZE(0x20)

  // MCX.EXE 2.99.7.2601 @ 0x006b1b40 ??0EllipseElement@@QAE@AAVvector_2d@@0JJ@Z (EllipseElement::EllipseElement)
  EllipseElement(const vector_2d& center, const vector_2d& axes, int32_t color, int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x006b1b80 ?draw@EllipseElement@@UAEXXZ (EllipseElement::draw)
  void draw() override;
};

// Never made by the game; preserved.
class PaneElement : public Element {
 public:
  PANE* pane;        // +0x0c the pane whose window is drawn
  int32_t x;         // +0x10
  int32_t y;         // +0x14
  int32_t left;      // +0x18 taken from x
  int32_t top;       // +0x1c taken from y
  int32_t width;     // +0x20
  int32_t height;    // +0x24
  ELEMENT_SIZE(0x28)

  // MCX.EXE 2.99.7.2601 @ 0x006b1bc0 ??0PaneElement@@QAE@PAU_pane@@JJJJJJ@Z (PaneElement::PaneElement)
  // Never called; preserved.
  PaneElement(PANE* pane, int32_t x, int32_t y, int32_t left, int32_t top, int32_t width, int32_t height);
  // MCX.EXE 2.99.7.2601 @ 0x006b1c10 ?draw@PaneElement@@UAEXXZ (PaneElement::draw)
  // Never called; preserved.
  void draw() override;
};

class DeltaElement : public Element {
 public:
  uint8_t* shapes;   // +0x0c a shape table
  int32_t frame;     // +0x10 shape frame + 1 is drawn over shape 0
  int32_t x;         // +0x14
  int32_t y;         // +0x18
  int32_t flip;      // +0x1c not read by the draw
  uint8_t* table;    // +0x20 the recolor table, or none
  int32_t field24;   // +0x24 not read by the draw
  int32_t field28;   // +0x28 not read by the draw
  ELEMENT_SIZE(0x2c)

  // MCX.EXE 2.99.7.2601 @ 0x006b1c40 ??0DeltaElement@@QAE@PAEJJJH0HH@Z (DeltaElement::DeltaElement)
  DeltaElement(uint8_t* shapes, int32_t x, int32_t y, int32_t frame, int32_t flip, uint8_t* table, int32_t field24,
               int32_t field28);
  // MCX.EXE 2.99.7.2601 @ 0x006b1c90 ?draw@DeltaElement@@UAEXXZ (DeltaElement::draw)
  void draw() override;
};

class VFXElement : public Element {
 public:
  uint8_t* shapes;   // +0x0c a shape table
  int32_t frame;     // +0x10
  int32_t x;         // +0x14
  int32_t y;         // +0x18
  int32_t flip;      // +0x1c mirrored (drawn through the transform)
  uint8_t* table;    // +0x20 the recolor table, or none
  int32_t direct;    // +0x24 0: through scaleDraw (the view's zoom); else drawn at full size
  int32_t scale;     // +0x28 passed to scaleDraw, which doesn't use it
  char name[8];      // +0x2c the object's name, for the crash report (the caller copies it in)
  char type[8];      // +0x34 its type's
  ELEMENT_SIZE(0x3c)

  // MCX.EXE 2.99.7.2601 @ 0x006b1ee0 ??0VFXElement@@QAE@PAEJJJH0HH@Z (VFXElement::VFXElement)
  VFXElement(uint8_t* shapes, int32_t x, int32_t y, int32_t frame, int32_t flip, uint8_t* table, int32_t direct,
             int32_t scale);
  // MCX.EXE 2.99.7.2601 @ 0x006b1f40 ??0VFXElement@@QAE@PAEMMJH0HH@Z (VFXElement::VFXElement)
  VFXElement(uint8_t* shapes, float x, float y, int32_t frame, int32_t flip, uint8_t* table, int32_t direct,
             int32_t scale);
  // MCX.EXE 2.99.7.2601 @ 0x006b1fd0 ?draw@VFXElement@@UAEXXZ (VFXElement::draw)
  void draw() override;
};

// MCX.EXE 2.99.7.2601 @ 0x006b4bc0 ?scaleDraw@@YAJPAEKJJH0H@Z (scaleDraw)
int32_t scaleDraw(uint8_t* shapes, uint32_t frame, int32_t x, int32_t y, int32_t flip, uint8_t* table, int32_t fullSize);
