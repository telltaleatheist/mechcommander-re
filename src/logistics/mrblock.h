#pragma once
// L:\mcx\logistics\mrblock.cpp (docs/logistics.md, L11: BriefingBox)
#include <cstddef>
#include <cstdint>

#include "gui/scrlpane.h"
#include "logistics/logistics.h"
#include "logistics/lport.h"

// FIX (A): docs/fixes.md (BriefingBoxHooks)
struct BriefingBoxHooks {
  void (*setInventory)(void* repairBlock, ScrollPane* pane) = nullptr;                 // test seam: unset runs MechRepairBlock::setInventory 0x0071c8b0
  void (*mechDrawBackground)(void* repairBlock, int32_t row, lPort* port) = nullptr;  // test seam: unset runs MechRepairBlock::drawBackground 0x007191b0
  void (*vehicleDrawBackground)(void* repairBlock, int32_t row, lPort* port) = nullptr;  // test seam: unset runs VehicleRepairBlock::drawBackground 0x0071df00
};
extern BriefingBoxHooks briefingBoxHooks;

// FIX (A): docs/fixes.md (MechRepairBlock).
class MechRepairBlock;
struct MechRepairHooks {
  void (*setEngineSlider)(MechRepairBlock* block, int32_t value) = nullptr;    // test seam: unset runs MechRepairBlock::setEngineSlider 0x0071b0a0
  void (*setArmorSlider)(MechRepairBlock* block, int32_t value) = nullptr;     // test seam: unset runs MechRepairBlock::setArmorSlider 0x0071b1e0
  void (*setInternalSlider)(MechRepairBlock* block, int32_t value) = nullptr;  // test seam: unset runs MechRepairBlock::setInternalSlider 0x0071b170
  void (*dialog)(int32_t what, int32_t a, const char* text) = nullptr;          // RefitDialog::setText 0x006e0fd0 and the dialog calls after it (test seam: unset runs them)
  void (*removeMechFromList)(LogInvScreen* screen, LogMech* mech) = nullptr;   // test seam: unset runs RepairScreen::removeMechFromList 0x00707cf0
};
extern MechRepairHooks mechRepairHooks;

// The mech repair block's drag state (0x0080868c to 0x008086c0 and 0x0079fff8). FIX (A): docs/fixes.md (MechRepairBlock).
struct MechRepairDrag {
  uint8_t order = 0;       // 0x0080868c
  uint8_t masterId = 0;    // 0x0080868d
  int32_t dragging = 0;    // 0x00808698
  int32_t iconX = 0;       // 0x0080869c
  int32_t iconY = 0;       // 0x008086a0
  int32_t pressed = 0;     // 0x008086a8
  int32_t mechDrag = 0;    // 0x008086ac
  int32_t itemDrag = 0;    // 0x008086b0
  int32_t sliderDrag = 0;  // 0x008086b4
  int32_t selected = 0;    // 0x008086b8
  int32_t refitDown = 0;   // 0x008086bc
  int32_t itemHit = 0;     // 0x008086c0
  int32_t itemIndex = 0;   // 0x0079fff8
};
extern MechRepairDrag mechRepairDrag;

// vtable 0x007827dc (0x584 bytes): the mech lab's repair block. FIX (A): docs/fixes.md (MechRepairBlock).
class MechRepairBlock : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x584); }
  static void operator delete(void* p) { lObject::operator delete(p); }

  // MCX.EXE 2.99.7.2601 @ 0x006ed390 ??_EMechRepairBlock@@UAEPAXI@Z (MechRepairBlock::`vector deleting destructor')
  ~MechRepairBlock() override { MechRepairBlock::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x00715f20 ?init@MechRepairBlock@@QAEXPAVLogMech@@@Z
  void init(LogMech* newMech);
  // MCX.EXE 2.99.7.2601 @ 0x00716180 ?destroy@MechRepairBlock@@UAEXXZ
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x007162a0 ?undeployMech@MechRepairBlock@@QAEXXZ
  void undeployMech();
  // MCX.EXE 2.99.7.2601 @ 0x0071a880 ?draw@MechRepairBlock@@UAEXXZ
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00716350 ?handleEvent@MechRepairBlock@@UAEXPAVaEvent@@@Z
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0071ad30 ?setBar@MechRepairBlock@@QAEXPAVlPort@@@Z
  void setBar(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071b0a0 ?setEngineSlider@MechRepairBlock@@QAEXJ@Z
  void setEngineSlider(int32_t value);
  // MCX.EXE 2.99.7.2601 @ 0x0071b170 ?setInternalSlider@MechRepairBlock@@QAEXJ@Z
  void setInternalSlider(int32_t value);
  // MCX.EXE 2.99.7.2601 @ 0x0071b1e0 ?setArmorSlider@MechRepairBlock@@QAEXJ@Z
  void setArmorSlider(int32_t value);
  // MCX.EXE 2.99.7.2601 @ 0x0071b300 ?clearPilot@MechRepairBlock@@QAEXXZ
  void clearPilot();
  // MCX.EXE 2.99.7.2601 @ 0x0071b3e0 ?setPilotStats@MechRepairBlock@@QAEXPAVlPort@@@Z
  void setPilotStats(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071b940 ?setPilotHealth@MechRepairBlock@@QAEXPAVlPort@@@Z
  void setPilotHealth(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071baa0 ?setMechStats@MechRepairBlock@@QAEXPAVlPort@@@Z (does nothing)
  void setMechStats(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071bab0 ?setWeaponLists@MechRepairBlock@@QAEXXZ
  void setWeaponLists();
  // MCX.EXE 2.99.7.2601 @ 0x0071bf50 ?sortWeaponList@MechRepairBlock@@QAEXPAJJ@Z
  void sortWeaponList(int32_t* list, int32_t count);
  // MCX.EXE 2.99.7.2601 @ 0x0071c090 ?getInvItem@MechRepairBlock@@QAEPAU_LogInventoryItem@@PAJJPAE@Z
  LogInventoryItem* getInvItem(int32_t* list, int32_t index, uint8_t* order);
  // MCX.EXE 2.99.7.2601 @ 0x0071c0f0 ?repairArmor@MechRepairBlock@@QAEXJ@Z
  void repairArmor(int32_t points);
  // MCX.EXE 2.99.7.2601 @ 0x0071c510 ?repairInternal@MechRepairBlock@@QAEXJ@Z
  void repairInternal(int32_t points);
  // MCX.EXE 2.99.7.2601 @ 0x0071c8b0 ?setInventory@MechRepairBlock@@QAEXPAVScrollPane@@@Z
  void setInventory(ScrollPane* scroll);
  // MCX.EXE 2.99.7.2601 @ 0x0071ed40 ?getItemFromScrollPane@MechRepairBlock@@QAEPAU_LogInventoryItem@@PAVScrollPane@@JPAE@Z
  LogInventoryItem* getItemFromScrollPane(ScrollPane* scroll, int32_t line, uint8_t* order);
  // MCX.EXE 2.99.7.2601 @ 0x0071ee40 ?setUpItemDragIcon@MechRepairBlock@@QAEXPAU_LogInventoryItem@@EPAVaEvent@@PAJ3@Z
  void setUpItemDragIcon(LogInventoryItem* item, uint8_t order, aEvent* event, int32_t* index, int32_t* count);
  // MCX.EXE 2.99.7.2601 @ 0x0071f3e0 ?DebugFunction1@MechRepairBlock@@QAEJXZ (never called; preserved)
  int32_t DebugFunction1();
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
  int32_t* smallWeapons = nullptr;   // +0x4cc inventory indexes of the weapons under 76 range (setWeaponLists)
  int32_t smallCount = 0;            // +0x4d0
  int32_t* mediumWeapons = nullptr;  // +0x4d4 76 to under 151
  int32_t mediumCount = 0;           // +0x4d8
  int32_t* longWeapons = nullptr;    // +0x4dc 151 and over
  int32_t longCount = 0;             // +0x4e0
  int32_t* otherItems = nullptr;     // +0x4e4 the forms 2, 0x10 and 0x11
  int32_t otherCount = 0;            // +0x4e8
  int32_t* hitFlags = nullptr;       // +0x4ec each listed item's hit byte, the four lists in order
  int32_t hitCount = 0;              // +0x4f0
  lPort* bodyPort = nullptr;         // +0x4f4
  int32_t field4f8 = 0;            // +0x4f8
  lPort* spare = nullptr;          // +0x4fc (lsrupm05.tga)
  int32_t refit = 0;               // +0x500 (drawButtons: the mech has damage to repair)
  int32_t hurt = 0;                // +0x504 (drawButtons: a component of the mech is hit)
  int32_t field508 = 0;            // +0x508
  float armorScale = 0.0f;      // +0x50c
  int32_t armorCur[11] = {};    // +0x510..+0x538
  int32_t field53c = 0;            // +0x53c
  int32_t field540 = 0;            // +0x540
  float internalScale = 0.0f;         // +0x544
  int32_t internalCur[8] = {};        // +0x548..+0x564
  int32_t field568[3] = {};        // +0x568..+0x570
  int32_t field574 = 0;            // +0x574
  int32_t field578 = 0;            // +0x578
  int32_t field57c = 0;            // +0x57c
  LogInventoryStat* engineStats = nullptr;  // +0x580
};

// 0x008086c4 to 0x008086d8 (docs/logistics.md, L22)
struct RepairBlockDrag {
  int32_t dragging = 0;         // 0x008086c4
  int32_t x = 0;                // 0x008086c8
  int32_t y = 0;                // 0x008086cc
  int32_t selling = 0;          // 0x008086d0 (the right button is down)
  int32_t grabbed = 0;          // 0x008086d4
  LogWarrior* pilot = nullptr;  // 0x008086d8 (the pilot being dragged over a block)
};
extern RepairBlockDrag repairBlockDrag;

// MCX.EXE 2.99.7.2601 @ 0x00715d80 ?RefitItemCallback@@YAXXZ
void RefitItemCallback();
extern MechRepairBlock* globalMechPurchaseBlock;  // 0x00808694

// vtable 0x0078351c (0x4e0 bytes): the mech lab's repair block for a vehicle.
class VehicleRepairBlock : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4e0); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  // MCX.EXE 2.99.7.2601 @ 0x006fc2f0 ??_EVehicleRepairBlock@@UAEPAXI@Z (VehicleRepairBlock::`vector deleting destructor')
  ~VehicleRepairBlock() override { VehicleRepairBlock::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x0071d4d0 ?init@VehicleRepairBlock@@QAEXPAVLogVehicle@@@Z (VehicleRepairBlock::init)
  void init(LogVehicle* newVehicle);
  // MCX.EXE 2.99.7.2601 @ 0x0071d520 ?destroy@VehicleRepairBlock@@UAEXXZ (VehicleRepairBlock::destroy: the aObject teardown, inline)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0071d530 ?handleEvent@VehicleRepairBlock@@UAEXPAVaEvent@@@Z (VehicleRepairBlock::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0071ddc0 ?drawDamageDiagram@VehicleRepairBlock@@QAEXPAVlPort@@@Z (VehicleRepairBlock::drawDamageDiagram)
  void drawDamageDiagram(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071df00 ?drawBackground@VehicleRepairBlock@@QAEXJPAVlPort@@@Z (VehicleRepairBlock::drawBackground)
  void drawBackground(int32_t atRow, lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071e410 ?setBar@VehicleRepairBlock@@QAEXPAVlPort@@J@Z (VehicleRepairBlock::setBar)
  void setBar(lPort* port, int32_t x);
  // MCX.EXE 2.99.7.2601 @ 0x0071e690 ?setPilotStats@VehicleRepairBlock@@QAEXXZ (never called; preserved)
  void setPilotStats() {}
  // MCX.EXE 2.99.7.2601 @ 0x0071e6a0 ?setPilotHealth@VehicleRepairBlock@@QAEXJPAVlPort@@@Z (never called; preserved)
  void setPilotHealth(int32_t, lPort*) {}
  // MCX.EXE 2.99.7.2601 @ 0x0071e6b0 ?clearPilot@VehicleRepairBlock@@QAEXXZ (never called; preserved)
  void clearPilot() {}

  int32_t row = 0;                 // +0x4bc
  LogVehicle* vehicle = nullptr;   // +0x4c0
};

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
