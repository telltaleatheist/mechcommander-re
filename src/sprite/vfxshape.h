#pragma once
#include <cstdint>

#include "Vfx/canvas.h"

class AppearanceType;

class Shape {
 public:
  uint8_t* frameList = nullptr;     // +0x00
  uint8_t* stupidHeader = nullptr;  // +0x04
  uint32_t lastTurnUsed = 0;        // +0x08
  Shape* next = nullptr;            // +0x0c
  AppearanceType* owner = nullptr;  // +0x10
  // FIX (A): docs/fixes.md (Shape).
  sprites::TableHold hold;
  // FIX (A): docs/fixes.md (Shape).
  uint32_t orphanOwner = 0;

  void setOwner(AppearanceType* a) {
    owner = a;
    orphanOwner = 0;
  }

  // MCX.EXE 2.99.7.2601 @ 0x006b4f50 ?init@Shape@@QAEJPAEPAVAppearanceType@@J@Z (Shape::init)
  int32_t init(uint8_t* fileBlock, AppearanceType* appearance, int32_t shapeSize);
  // MCX.EXE 2.99.7.2601 @ 0x006b4f00 ?destroy@Shape@@QAEXXZ (Shape::destroy)
  void destroy();
};
