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
  void (*mechDrawBackground)(void* repairBlock, int32_t row, lPort* port) = nullptr;  // stands for MechRepairBlock::drawBackground 0x007191b0
  void (*vehicleDrawBackground)(void* repairBlock, int32_t row, lPort* port) = nullptr;  // stands for VehicleRepairBlock::drawBackground 0x0071df00
};
extern BriefingBoxHooks briefingBoxHooks;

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
