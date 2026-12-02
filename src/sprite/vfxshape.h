#pragma once
// A sprite's frames: one VFX shape table, from a sprite file (the original's L:\mcx\sprite\vfxshape.cpp).
// docs/sprites.md.
#include <cstdint>

#include "Vfx/canvas.h"

class AppearanceType;

// 0x14 bytes. The field names are MechCommander 2's (Code/vfxshape.h), the same layout.
class Shape {
 public:
  uint8_t* frameList = nullptr;     // +0x00 the shape table
  uint8_t* stupidHeader = nullptr;  // +0x04 the file's own start when a 6-byte head comes before the table
  uint32_t lastTurnUsed = 0;        // +0x08
  Shape* next = nullptr;            // +0x0c
  AppearanceType* owner = nullptr;  // +0x10
  // Not the original's: the file block's registration as a shape table, held while the Shape lives (FIX (A), the
  // draws read a table only inside its block, docs/sprites.md "Damaged shapes").
  sprites::TableHold hold;

  // MCX.EXE 2.99.7.2601 @ 0x006b4f50 ?init@Shape@@QAEJPAEPAVAppearanceType@@J@Z (Shape::init)
  int32_t init(uint8_t* fileBlock, AppearanceType* appearance, int32_t shapeSize);
};
