#pragma once
// A gesture's frames held as one block (the original's L:\mcx\sprite\Sprite.cpp). Nothing in the exe calls these
// two; preserved (docs/appearance.md).
#include <cstdint>

struct SpriteGesture {
  uint8_t* data = nullptr;    // +0 a 2-byte gesture number, a 2-byte frame count, 2 bytes, then the shape table
  uint8_t* shapes = nullptr;  // +4 the shape table (data + 6)

  int32_t init(uint8_t* block, int32_t gesture);
  void destroy();
};
