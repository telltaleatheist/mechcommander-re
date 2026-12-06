#pragma once
#include <cstdint>

#include "Engine/celement.h"
#include "Lib/cvmath.h"

// MCX.EXE 2.99.7.2601 @ 0x007f09bc ?tempBuffer@@3PAEA
extern uint8_t* tempBuffer;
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
  int32_t drawn;     // +0x20
  uint8_t* table;    // +0x24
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

class PaneElement : public Element {
 public:
  PANE* pane;        // +0x0c
  int32_t x;         // +0x10
  int32_t y;         // +0x14
  int32_t left;      // +0x18
  int32_t top;       // +0x1c
  int32_t width;     // +0x20
  int32_t height;    // +0x24
  ELEMENT_SIZE(0x28)

  // MCX.EXE 2.99.7.2601 @ 0x006b1bc0 ??0PaneElement@@QAE@PAU_pane@@JJJJJJ@Z (PaneElement::PaneElement)
  PaneElement(PANE* pane, int32_t x, int32_t y, int32_t left, int32_t top, int32_t width, int32_t height);
  // MCX.EXE 2.99.7.2601 @ 0x006b1c10 ?draw@PaneElement@@UAEXXZ (PaneElement::draw)
  void draw() override;
};

class DeltaElement : public Element {
 public:
  uint8_t* shapes;   // +0x0c
  int32_t frame;     // +0x10
  int32_t x;         // +0x14
  int32_t y;         // +0x18
  int32_t flip;      // +0x1c
  uint8_t* table;    // +0x20
  int32_t field24;   // +0x24
  int32_t field28;   // +0x28
  ELEMENT_SIZE(0x2c)

  // MCX.EXE 2.99.7.2601 @ 0x006b1c40 ??0DeltaElement@@QAE@PAEJJJH0HH@Z (DeltaElement::DeltaElement)
  DeltaElement(uint8_t* shapes, int32_t x, int32_t y, int32_t frame, int32_t flip, uint8_t* table, int32_t field24,
               int32_t field28);
  // MCX.EXE 2.99.7.2601 @ 0x006b1c90 ?draw@DeltaElement@@UAEXXZ (DeltaElement::draw)
  void draw() override;
};

class VFXElement : public Element {
 public:
  uint8_t* shapes;   // +0x0c
  int32_t frame;     // +0x10
  int32_t x;         // +0x14
  int32_t y;         // +0x18
  int32_t flip;      // +0x1c
  uint8_t* table;    // +0x20
  int32_t direct;    // +0x24
  int32_t scale;     // +0x28
  char name[8];      // +0x2c
  char type[8];      // +0x34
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
