#include "sprite/vfxshape.h"

#include <cstring>

#include "Appear/apprtype.h"
#include "Vfx/vfx.h"
#include "fixes/fixes.h"
#include "sprite/sprtmgr.h"

// MCX.EXE 2.99.7.2601 @ 0x006b4f50 ?init@Shape@@QAEJPAEPAVAppearanceType@@J@Z (Shape::init)
int32_t Shape::init(uint8_t* fileBlock, AppearanceType* appearance, int32_t shapeSize) {
  uint32_t head;
  std::memcpy(&head, fileBlock, 4);
  if (head == 0x30312e31) {
    stupidHeader = nullptr;
    frameList = fileBlock;
  } else {
    stupidHeader = fileBlock;
    frameList = fileBlock + 6;
  }
  // FIX (A): docs/fixes.md (Shape::init).
  if (shapeSize > 0) hold.hold(fileBlock, size_t(shapeSize));
  int32_t count;
  std::memcpy(&count, frameList + 4, 4);
  if (count == 0) return -1;
  int32_t first;
  std::memcpy(&first, frameList + 8, 4);
  setOwner(appearance);
  if (first >= shapeSize) {
    frameList = nullptr;
    hold.release();
    return -3;
  }
  if (int32_t(uint32_t(count) * 8 + 8) != first) {
    frameList = nullptr;
    hold.release();
    return -4;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006b4f00 ?destroy@Shape@@QAEXXZ (Shape::destroy)
void Shape::destroy() {
  if (owner != nullptr) owner->removeShape(this);
  // FIX (bug): docs/fixes.md (Shape::destroy).
  if (mcfix::bugFixes()) spriteManager->dropFromTables(this);
  hold.release();
  if (stupidHeader != nullptr) {
    spriteManager->freeShapeRAM(stupidHeader);
    frameList = nullptr;
    return;
  }
  spriteManager->freeShapeRAM(frameList);
  frameList = nullptr;
}
