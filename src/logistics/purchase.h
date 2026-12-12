#pragma once
// MCX.EXE 2.99.7.2601 @ 0x0071faf0..0x00727140 (L:\mcx\logistics\purchase.cpp): the purchase screen's mech list and blocks (L23).
#include <cstddef>
#include <cstdint>

#include "gui/events.h"
#include "logistics/logistics.h"
#include "logistics/lport.h"

// The mech purchase block's globals (0x008086e0 is MechPurchaseCallback's too; 0x008086f0 to 0x008086fc are this block's only).
struct MechPurchaseDrag {
  int32_t dragging = 0;  // 0x008086f0
  int32_t x = 0;         // 0x008086f4
  int32_t y = 0;         // 0x008086f8
  int32_t pressed = 0;   // 0x008086fc
};
extern MechPurchaseDrag mechPurchaseDrag;

// What the mech purchase block calls that belongs to L24b (checkMaxUnits 0x0071f3f0, MechPurchaseCallback 0x0071f670).
// FIX (A): docs/fixes.md (MechPurchaseBlock).
struct PurchaseBlockHooks {
  int32_t (*checkMaxUnits)() = nullptr;                 // checkMaxUnits 0x0071f3f0 (unset: 0)
  void (*mechPurchaseCallback)(int32_t, int32_t) = nullptr;  // MechPurchaseCallback 0x0071f670
};
extern PurchaseBlockHooks purchaseBlockHooks;

// vtable 0x00783ca8 (0x4e0 bytes).
class MechPurchaseBlock : public LogPaneBlock {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4e0); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  // MCX.EXE 2.99.7.2601 @ 0x00720b00 ??_EMechPurchaseBlock@@UAEPAXI@Z
  ~MechPurchaseBlock() override { MechPurchaseBlock::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x00720c90 ?init@MechPurchaseBlock@@QAEXPAVPurMech@@@Z
  void init(PurMechNode* node);
  // MCX.EXE 2.99.7.2601 @ 0x00720d00 ?destroy@MechPurchaseBlock@@UAEXXZ
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00720dd0 ?handleEvent@MechPurchaseBlock@@UAEXPAVaEvent@@@Z
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00721800 ?draw@MechPurchaseBlock@@UAEXXZ (empty)
  void draw() override {}
  // MCX.EXE 2.99.7.2601 @ 0x00721810 ?drawBackground@MechPurchaseBlock@@QAEXJ@Z
  void drawBackground(int32_t atRow);
  // MCX.EXE 2.99.7.2601 @ 0x00722d50 ?setBar@MechPurchaseBlock@@QAEXXZ (empty)
  void setBar() {}

  PurMechNode* mech = nullptr;  // +0x4c0
  int32_t nameIndex = 0;        // +0x4c4 (the variant's name index)
  lPort* picture = nullptr;     // +0x4cc the mech's picture, made once
  lPort* mask = nullptr;        // +0x4d0 the body's picture, made once
  char* weightClass = nullptr;  // +0x4d4
  char* armorClass = nullptr;   // +0x4d8
  char* speedClass = nullptr;   // +0x4dc
};
extern MechPurchaseBlock* globalPurchaseMechBlock;  // 0x008086e0
