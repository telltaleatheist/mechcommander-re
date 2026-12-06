#pragma once
#include <cstdint>

#include "Engine/celement.h"

#include "Vfx/vfx.h"
#include "Vfx/vfx3d.h"

// MCX.EXE 2.99.7.2601 @ 0x007f0970 ?textureWindow@@3U_window@@A
extern WINDOW textureWindow;

struct PolyElementData {
  int32_t numVertices;        // +0x00
  SCRNVERTEX vertices[6];     // +0x04
  int32_t noTexture;          // +0x94
  int32_t field98;            // +0x98
  int32_t translateTexture;   // +0x9c
  int32_t statusBar;          // +0xa0
  int32_t statusBarFill;      // +0xa4
  int32_t statusBarColor;     // +0xa8
  uint8_t* texture;           // +0xac
  int32_t textureWidth;       // +0xb0
  int32_t textureHeight;      // +0xb4
  uint8_t* table;             // +0xb8

  // MCX.EXE 2.99.7.2601 @ 0x00654610 ?init@PolyElementData@@QAEXXZ (PolyElementData::init)
  void init();
};
static_assert(sizeof(SCRNVERTEX) == 24, "SCRNVERTEX is 24 bytes");

class PolygonElement : public Element {
 public:
  PolyElementData data;  // +0x0c
  ELEMENT_SIZE(200)

  // MCX.EXE 2.99.7.2601 @ 0x006b1d40 ??0PolygonElement@@QAE@PAUPolyElementData@@J@Z (PolygonElement::PolygonElement)
  PolygonElement(const PolyElementData* data, int32_t depth);
  // MCX.EXE 2.99.7.2601 @ 0x006b1db0 ?draw@PolygonElement@@UAEXXZ (PolygonElement::draw)
  void draw() override;
};
