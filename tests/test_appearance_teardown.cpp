// A frame let go while a type's table still names it (docs/appearance.md, "Tables naming a frame let go"): a frame
// read from an empty shape table keeps the owner field of the frame before it in its block, so when it is let go the
// type holding it isn't told. With the bug-fix switch off the entry stays, and the type's destroy writes its 0 into
// the data heap's bytes at the old block (the original's write, kept inside our heap); with it on the entry is
// cleared and the destroy writes nothing there. Under the address sanitizer, neither reads a freed Shape.
#include <cstdint>
#include <cstring>

#include "Appear/apprtype.h"
#include "Lib/Heap.h"
#include "check.h"
#include "fixes/fixes.h"
#include "sprite/actor.h"
#include "sprite/armactor.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

namespace {

// A frame of one shape table (`empty`: a table of no shapes) at the LRU list's end, as readShape leaves it.
Shape* makeShape(AppearanceType* owner, bool empty) {
  Shape* s = spriteManager->newShape();
  auto* block = spriteManager->mallocShapeRAM(24);
  uint8_t table[24] = {'1', '.', '1', '0'};
  const uint32_t count = empty ? 0 : 1, first = 16;
  std::memcpy(table + 4, &count, 4);
  std::memcpy(table + 8, &first, 4);
  std::memcpy(block, table, sizeof table);
  s->init(block, owner, int32_t(sizeof table));
  if (spriteManager->lruHead == nullptr) {
    spriteManager->lruHead = s;
  } else {
    spriteManager->lruTail->next = s;
  }
  spriteManager->lruTail = s;
  s->next = nullptr;
  return s;
}

template <class T>
void makeTable(T* type, uint32_t count) {
  type->shapes.make(spriteManager->dataHeap, count * 4);
  std::memset(type->shapes.words, 0, count * 4);
  type->numShapes = decltype(type->numShapes)(count);
}

}  // namespace

TEST(appearance_frame_let_go_leaves_no_table_naming_it) {
  const bool savedFixes = mcfix::options().bugFixes;
  for (bool fixes : {false, true}) {
    mcfix::options().bugFixes = fixes;
    UserHeap types, shapeHeap, dataHeap;
    EXPECT(types.init(0x10000, "types") == 0);
    EXPECT(shapeHeap.init(0x10000, "shapes") == 0);
    EXPECT(dataHeap.init(0x10000, "data") == 0);
    AppearanceTypeList::appearanceHeap = &types;
    SpriteManager sm;
    sm.shapeHeap = &shapeHeap;
    sm.dataHeap = &dataHeap;
    spriteManager = &sm;
    AppearanceTypeList list;
    appearanceTypeList = &list;

    auto* vfx = new VFXAppearanceType;
    auto* arm = new ArmAppearanceType;
    list.head = vfx;
    vfx->next = arm;
    list.tail = arm;
    makeTable(vfx, 4);
    vfx->states = static_cast<ActorData*>(sm.mallocDataRAM(0x78));
    makeTable(arm, 4);

    // The arm's frame, let go: its block keeps the arm as its owner field.
    Shape* first = makeShape(arm, false);
    arm->shapes.set(0, first);
    const uint32_t block = heapBlockOf(first);
    sm.dumpALL();
    EXPECT(arm->shapes.words[0] == 0);

    // The tree's empty frame in the same block: init returns before setting the owner, so the field still names
    // the arm, which is told when it is let go; the tree's table isn't.
    Shape* empty = makeShape(vfx, true);
    EXPECT(heapBlockOf(empty) == block);
    EXPECT(empty->owner == nullptr);
    EXPECT(empty->orphanOwner == AppearanceType::blockOf(arm));
    vfx->shapes.set(1, empty);
    sm.dumpALL();
    EXPECT(vfx->shapes.words[1] == (fixes ? 0u : block));
    EXPECT(vfx->shapes[1] == nullptr);

    // The block given to something else, marked; the tree's destroy writes the original's 0 at its +0x10 only
    // when its table still names the block.
    auto* reuse = static_cast<uint8_t*>(sm.mallocDataRAM(0x14));
    EXPECT(dataHeap.addressOf(reuse) == block);
    std::memset(reuse, 0xab, 0x14);
    delete vfx;
    uint32_t at10;
    std::memcpy(&at10, reuse + 0x10, 4);
    EXPECT(at10 == (fixes ? 0xababababu : 0u));
    EXPECT(reuse[0xf] == 0xab);

    sm.freeDataRAM(reuse);
    list.head = arm;
    delete arm;
    dataHeap.walkHeap();
    EXPECT(dataHeap.heapState == 0);
    sm.shapeHeap = sm.dataHeap = nullptr;
    sm.shapeBlocks.clear();
    spriteManager = nullptr;
    appearanceTypeList = nullptr;
    AppearanceTypeList::appearanceHeap = nullptr;
  }
  mcfix::options().bugFixes = savedFixes;
}
