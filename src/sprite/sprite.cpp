// The original's L:\mcx\sprite\Sprite.cpp: SpriteGesture. docs/appearance.md.
#include "sprite/sprite.h"

#include <cstring>

#include "Vfx/vfx.h"

// MCX.EXE 2.99.7.2601 @ 0x00641620 ?init@SpriteGesture@@QAEJPAEH@Z (SpriteGesture::init)
// Never called; preserved. The block's frame count must match its shape table's (else -0x4110fffb); its first
// two bytes then take the gesture's number.
int32_t SpriteGesture::init(uint8_t* block, int32_t gesture) {
  data = block;
  uint16_t count;
  std::memcpy(&count, block + 2, 2);
  shapes = block + 6;
  if (int32_t(count) != VFX_shape_count(shapes)) return -0x4110fffb;
  const uint16_t number = uint16_t(gesture);
  std::memcpy(block, &number, 2);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00641610 ?destroy@SpriteGesture@@QAEXXZ (SpriteGesture::destroy)
// Never called; preserved.
void SpriteGesture::destroy() {
  data = nullptr;
  shapes = nullptr;
}
