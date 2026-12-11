#pragma once
// L:\mcx\logistics\mrblock.cpp (docs/logistics.md, L11: BriefingBox)
#include <cstddef>
#include <cstdint>

#include "gui/scrlpane.h"
#include "logistics/logistics.h"
#include "logistics/lport.h"

// FIX (A): docs/fixes.md (BriefingBoxHooks)
struct BriefingBoxHooks {
  void (*setInventory)(void* repairBlock, ScrollPane* pane) = nullptr;                 // stands for MechRepairBlock::setInventory 0x0071c8b0
  void (*mechDrawBackground)(void* repairBlock, int32_t row, lPort* port) = nullptr;  // test seam: unset runs MechRepairBlock::drawBackground 0x007191b0
  void (*vehicleDrawBackground)(void* repairBlock, int32_t row, lPort* port) = nullptr;  // stands for VehicleRepairBlock::drawBackground 0x0071df00
};
extern BriefingBoxHooks briefingBoxHooks;

// FIX (A): docs/fixes.md (MechRepairBlock).
class MechRepairBlock;
struct MechRepairHooks {
  void (*setEngineSlider)(MechRepairBlock* block, int32_t value) = nullptr;    // MechRepairBlock::setEngineSlider 0x0071b0a0
  void (*setArmorSlider)(MechRepairBlock* block, int32_t value) = nullptr;     // MechRepairBlock::setArmorSlider 0x0071b1e0
  void (*setInternalSlider)(MechRepairBlock* block, int32_t value) = nullptr;  // MechRepairBlock::setInternalSlider 0x0071b170
};
extern MechRepairHooks mechRepairHooks;

// vtable 0x007827dc (0x584 bytes): the mech lab's repair block. FIX (A): docs/fixes.md (MechRepairBlock).
class MechRepairBlock : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x584); }
  static void operator delete(void* p) { lObject::operator delete(p); }

  // MCX.EXE 2.99.7.2601 @ 0x00715f20 ?init@MechRepairBlock@@QAEXPAVLogMech@@@Z
  void init(LogMech* newMech);
  // MCX.EXE 2.99.7.2601 @ 0x007191b0 ?drawBackground@MechRepairBlock@@QAEXJPAVlPort@@@Z
  void drawBackground(int32_t atRow, lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x00719630 ?drawButtons@MechRepairBlock@@QAEXPAVlPort@@@Z
  void drawButtons(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x00719a50 ?drawDamageDiagram@MechRepairBlock@@QAEXPAVlPort@@@Z
  void drawDamageDiagram(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x00719db0 ?drawBR@MechRepairBlock@@QAEXPAVlPort@@@Z
  void drawBR(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071a370 ?drawArmorSlider@MechRepairBlock@@QAEXPAVlPort@@@Z
  void drawArmorSlider(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071a390 ?drawSlider@MechRepairBlock@@QAEXPAVlPort@@J@Z
  void drawSlider(lPort* port, int32_t which);
  // MCX.EXE 2.99.7.2601 @ 0x0071a840 ?drawInternalSlider@MechRepairBlock@@QAEXPAVlPort@@@Z
  void drawInternalSlider(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071a860 ?drawEngineSlider@MechRepairBlock@@QAEXPAVlPort@@@Z
  void drawEngineSlider(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071a8b0 ?drawInventory@MechRepairBlock@@QAEXPAVlPort@@@Z
  void drawInventory(lPort* port);

  int32_t row = 0;                 // +0x4bc
  LogMech* mech = nullptr;         // +0x4c0
  ScrollPane* pane = nullptr;      // +0x4c4
  int32_t nameIndex = 0;           // +0x4c8
  int32_t field4cc[11] = {};       // +0x4cc..+0x4f4
  int32_t field4f8 = 0;            // +0x4f8
  lPort* spare = nullptr;          // +0x4fc (lsrupm05.tga)
  int32_t refit = 0;               // +0x500 (drawButtons: the mech has damage to repair)
  int32_t hurt = 0;                // +0x504 (drawButtons: a component of the mech is hit)
  int32_t field508 = 0;            // +0x508
  float internalScale = 0.0f;      // +0x50c
  int32_t internalCur[11] = {};    // +0x510..+0x538
  int32_t field53c = 0;            // +0x53c
  int32_t field540 = 0;            // +0x540
  float armorScale = 0.0f;         // +0x544
  int32_t armorCur[8] = {};        // +0x548..+0x564
  int32_t field568[3] = {};        // +0x568..+0x570
  int32_t field574 = 0;            // +0x574
  int32_t field578 = 0;            // +0x578
  int32_t field57c = 0;            // +0x57c
  LogInventoryStat* engineStats = nullptr;  // +0x580
};

// MCX.EXE 2.99.7.2601 @ 0x00715d80 ?RefitItemCallback@@YAXXZ
void RefitItemCallback();
extern MechRepairBlock* globalMechPurchaseBlock;  // 0x00808694

// vtable 0x00782574 (0x4c8 bytes). The constructor is inline in LogMechList::addMech and LogVehicleList::addVehicle.
class BriefingBox : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c8); }
  static void operator delete(void* p) { lObject::operator delete(p); }

  BriefingBox() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006ed3d0 ??_EBriefingBox@@UAEPAXI@Z (BriefingBox::`vector deleting destructor')
  ~BriefingBox() override { BriefingBox::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x0071e6c0 ?init@BriefingBox@@QAEXPAVLogMech@@PAVLogVehicle@@@Z (BriefingBox::init)
  void init(LogMech* newMech, LogVehicle* newVehicle);
  // MCX.EXE 2.99.7.2601 @ 0x0071e780 ?destroy@BriefingBox@@UAEXXZ (BriefingBox::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0071e7b0 ?drawBackground@BriefingBox@@QAEXXZ (BriefingBox::drawBackground)
  void drawBackground();
  // MCX.EXE 2.99.7.2601 @ 0x0071eba0 ?drawVehicleBackground@BriefingBox@@QAEXXZ (BriefingBox::drawVehicleBackground)
  void drawVehicleBackground();
  // MCX.EXE 2.99.7.2601 @ 0x0071ebb0 ?display@BriefingBox@@UAEXXZ (BriefingBox::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x0071ebc0 ?handleEvent@BriefingBox@@UAEXPAVaEvent@@@Z (BriefingBox::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0071ec10 ?draw@BriefingBox@@UAEXXZ (BriefingBox::draw)
  void draw() override;

  LogMech* mech = nullptr;        // +0x4bc
  LogVehicle* vehicle = nullptr;  // +0x4c0
  ScrollPane* pane = nullptr;     // +0x4c4
};
