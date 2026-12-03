// The original's L:\mcx\sprite\vfxshape.cpp. docs/sprites.md.
#include "sprite/vfxshape.h"

#include <cstring>

#include "Appear/apprtype.h"
#include "Vfx/vfx.h"
#include "fixes/fixes.h"
#include "sprite/sprtmgr.h"

// MCX.EXE 2.99.7.2601 @ 0x006b4f50 ?init@Shape@@QAEJPAEPAVAppearanceType@@J@Z (Shape::init)
// The table is the block itself when it starts "1.10", else what follows a 6-byte head. Returns 0; -1 for a table
// of no shapes (the table kept, the owner not set); -3 when the first shape's offset is at the block's size or
// past it, -4 when it isn't just past the offsets (8 bytes for each shape, after the 8-byte head): both drop the
// table.
int32_t Shape::init(uint8_t* fileBlock, AppearanceType* appearance, int32_t shapeSize) {
  uint32_t head;
  std::memcpy(&head, fileBlock, 4);
  if (head == 0x30312e31) {  // "1.10"
    stupidHeader = nullptr;
    frameList = fileBlock;
  } else {
    stupidHeader = fileBlock;
    frameList = fileBlock + 6;
  }
  // FIX (A): the block registered for the draws (released with the Shape, or when it drops the table).
  if (shapeSize > 0) hold.hold(fileBlock, size_t(shapeSize));
  // VFX_shape_count, read straight from the block as the head and first offset are (it is read whatever the size,
  // even 0, when nothing is registered).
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
// Its owner forgets it, then its block goes back to the shape heap: the whole block when a 6-byte head came first.
// Quirk (kept): a table init dropped (-3, -4) frees nothing, its block staying taken.
void Shape::destroy() {
  if (owner != nullptr) owner->removeShape(this);
  // FIX (bug): the frame cleared from every type's table too, so none keeps naming it once it is freed (the
  // original's next destroy of that type writes into the freed block: docs/appearance.md, "Tables naming a frame
  // let go").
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
