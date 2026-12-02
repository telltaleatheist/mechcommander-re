#pragma once
// The draw list's polygons (the original's L:\mcx\Engine\cepoly.cpp, with Celement.cpp's Element and cepoly.h's
// PolyElementData): a polygon handed to the VFX polygon routines when the list is drawn. docs/vfx.md, "Polygons".
// The rest of the draw list (ElementBuffer, ElementPool, the line, ellipse and pane elements) comes with its own story.
#include <cstdint>

#include "Vfx/vfx.h"
#include "Vfx/vfx3d.h"

// The pane the draw list draws into (vport.obj; the rest of the viewport comes later).
// MCX.EXE 2.99.7.2601 @ 0x007f09c8 ?globalPane@@3PAU_pane@@A
extern PANE* globalPane;
// The texture window a mapped polygon draws from, set before each map.
// MCX.EXE 2.99.7.2601 @ 0x007f0970 ?textureWindow@@3U_window@@A
extern WINDOW textureWindow;

// One entry in the draw list, drawn in depth order.
class Element {
 public:
  float depth;          // +0x04
  int32_t active = 1;   // +0x08 set to 1, read by the list

  // MCX.EXE 2.99.7.2601 @ 0x006b18d0 ??0Element@@QAE@J@Z (Element::Element)
  explicit Element(int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x006b18f0 ??0Element@@QAE@M@Z (Element::Element)
  explicit Element(float depth);
  virtual ~Element() = default;
  virtual void draw() {}
};

// A polygon as the game describes it (0xbc bytes).
struct PolyElementData {
  int32_t numVertices;        // +0x00
  SCRNVERTEX vertices[6];     // +0x04
  int32_t noTexture;          // +0x94 a texture given but not to be mapped: nothing is drawn
  int32_t field98;            // +0x98 not read by the draw
  int32_t translateTexture;   // +0x9c with a texture and a table: translate instead of map
  int32_t statusBar;          // +0xa0 draw AG_StatusBar between the first two vertices instead
  int32_t statusBarFill;      // +0xa4 AG_StatusBar's last argument
  int32_t statusBarColor;     // +0xa8 AG_StatusBar's sixth
  uint8_t* texture;           // +0xac
  int32_t textureWidth;       // +0xb0
  int32_t textureHeight;      // +0xb4
  uint8_t* table;             // +0xb8 the translation or lookaside table, or none

  // MCX.EXE 2.99.7.2601 @ 0x00654610 ?init@PolyElementData@@QAEXXZ (PolyElementData::init)
  void init();
};
static_assert(sizeof(SCRNVERTEX) == 24, "SCRNVERTEX is 24 bytes");

class PolygonElement : public Element {
 public:
  PolyElementData data;  // +0x0c

  // MCX.EXE 2.99.7.2601 @ 0x006b1d40 ??0PolygonElement@@QAE@PAUPolyElementData@@J@Z (PolygonElement::PolygonElement)
  PolygonElement(const PolyElementData* data, int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x006b1db0 ?draw@PolygonElement@@UAEXXZ (PolygonElement::draw)
  void draw() override;
};
