#pragma once
// MCX.EXE 2.99.7.2601 @ 0x006d4150..0x006da2c0 (L:\mcx\logistics\invblock.cpp)
#include <cstddef>
#include <cstdint>

#include "logistics/logistics.h"
#include "logistics/lport.h"

// The globals of the mech and pilot blocks' dragging. FIX (A): docs/fixes.md (InventoryBlock).
struct InvBlockDrag {
  int32_t mechDragging = 0;  // 0x00808060
  int32_t mechX = 0;         // 0x00808064
  int32_t mechY = 0;         // 0x00808068
  int32_t mechSelling = 0;   // 0x0080806c
  int32_t pilotCounter = 0;  // 0x00808070
  int32_t pilotDragging = 0; // 0x00808074
  int32_t pilotX = 0;        // 0x00808078
  int32_t pilotY = 0;        // 0x0080807c
  int32_t pilotSelling = 0;  // 0x00808080
  LogMech* globalMech = nullptr;       // 0x00808050 (globalMechPtr)
  LogWarrior* globalPilot = nullptr;   // 0x00808054 (globalPilotPtr)
  LogInventoryItem* globalComp = nullptr;  // 0x00808058 (globalCompPtr)
  LogVehicle* globalVehicle = nullptr;     // 0x0080805c
  int32_t vehicleDragging = 0;  // 0x00808084
  int32_t vehicleX = 0;         // 0x00808088
  int32_t vehicleY = 0;         // 0x0080808c
  int32_t vehicleSelling = 0;   // 0x00808090
  int32_t compDragging = 0;     // 0x00808094
  int32_t compSelling = 0;      // 0x00808098
  int32_t compX = 0;            // 0x0080809c
  int32_t compY = 0;            // 0x008080a0
};
extern InvBlockDrag invBlockDrag;

void invAddMechToList(LogInvScreen* lab, LogMech* mech);          // RepairScreen::addMechToList 0x007077d0
void invAddVehicleToList(LogInvScreen* lab, LogVehicle* vehicle);  // RepairScreen::addVehicleToList 0x007079d0
// What the mech and pilot blocks call that belongs to later stories. FIX (A): docs/fixes.md (InventoryBlock).
struct InvBlockHooks {
  void (*addMechToList)(LogInvScreen* lab, LogMech* mech) = invAddMechToList;       // stands for RepairScreen::addMechToList 0x007077d0
  void (*drawBR)(void* repairBlock, lPort* port) = nullptr;                          // test seam: unset runs MechRepairBlock::drawBR 0x00719db0
  void (*setPilotStatus)(PurPilotList* list, int32_t pilot, int32_t status) = nullptr;  // test seam: unset runs PurPilotList::setPilotStatus 0x00726f00
  void (*addVehicleToList)(LogInvScreen* lab, LogVehicle* vehicle) = invAddVehicleToList;  // stands for RepairScreen::addVehicleToList 0x007079d0
  void (*selectVehicle)(LogInvScreen* lab, LogVehicle* vehicle) = logSelectVehicle;  // stands for RepairScreen::selectVehicle 0x00707710
  void (*undeployMech)(void* repairBlock) = nullptr;                                // test seam: unset runs MechRepairBlock::undeployMech 0x007162a0
  void (*setInventory)(void* repairBlock, ScrollPane* pane) = nullptr;              // test seam: unset runs MechRepairBlock::setInventory 0x0071c8b0
  int32_t (*playPilotSpeech)(const char* audio, int32_t packet) = nullptr;                // test seam: unset runs SoundSystem::playPilotSpeech 0x0073adc0
  // Test seam: unset runs the sell dialogs' calls (PurchaseDlg::init 0x006df800, setCallback, setPort, activate; ReusableDialog setText,
  // setTwoButton, its routine cleared, the OK button's pictures, activate); the codes are in invblock.cpp.
  void (*dialog)(int32_t what, int32_t a, int32_t b, int32_t c, const char* s1, const char* s2, lPort* port) = nullptr;
};
extern InvBlockHooks invBlockHooks;
namespace InvDialog {
enum { kPurchaseInit = 1, kSetCallback, kSetPort, kActivate, kText, kTwoButton, kClearRoutine, kOkButton, kReusableActivate };
enum { kMechPurchaseCallback = 5, kVehiclePurchaseCallback = 6 };
}  // namespace InvDialog
void invBlockDialog(int32_t what, int32_t a = 0, int32_t b = 0, int32_t c = 0, const char* s1 = nullptr, const char* s2 = nullptr,
                    lPort* port = nullptr);

// FIX (A): docs/fixes.md (InventoryBlock).
void crtTonFormat(char* out, size_t size, const char* format, double tons, const char* text);

// vtable 0x00781074 (0x4bc bytes plus the two numbers; the subclasses add their own).
class InventoryBlock : public lObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c4); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  InventoryBlock() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006d4400 ??_EInventoryBlock@@UAEPAXI@Z
  ~InventoryBlock() override { InventoryBlock::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x006d4660 ?init@InventoryBlock@@QAEXJJPAVlPort@@@Z
  void init(int32_t atX, int32_t atY, lPort* displayPort);
  // MCX.EXE 2.99.7.2601 @ 0x006d46a0 ?destroy@InventoryBlock@@UAEXXZ
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006d46b0 ?drawBackground@InventoryBlock@@QAEXPAVlPort@@@Z
  void drawBackground(lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x006d46f0 ?drawDisabled@InventoryBlock@@QAEXXZ
  void drawDisabled();
  // MCX.EXE 2.99.7.2601 @ 0x006d4700 ?enableBlock@InventoryBlock@@QAEXH@Z
  void enableBlock(int32_t enable);

  int32_t enabled = 0;  // +0x4bc
  int32_t index = 0;    // +0x4c0
};

// vtable 0x007826a8 (0x4cc bytes)
class MechInventoryBlock : public InventoryBlock {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4cc); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  ~MechInventoryBlock() override { MechInventoryBlock::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x006d4720 ?init@MechInventoryBlock@@QAEXPAVLogMech@@@Z
  void init(LogMech* newMech);
  // MCX.EXE 2.99.7.2601 @ 0x006d4770 ?destroy@MechInventoryBlock@@UAEXXZ
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006d47c0 ?draw@MechInventoryBlock@@UAEXXZ
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006d47d0 ?drawBackground@MechInventoryBlock@@QAEXXZ
  void drawBackground();
  // MCX.EXE 2.99.7.2601 @ 0x006d49a0 ?deleteDiagram@MechInventoryBlock@@QAEXXZ
  void deleteDiagram();
  // MCX.EXE 2.99.7.2601 @ 0x006d4ba0 ?handleEvent@MechInventoryBlock@@UAEXPAVaEvent@@@Z
  void handleEvent(aEvent* event) override;
  using InventoryBlock::drawBackground;

  lPort* diagram = nullptr;  // +0x4c4
  LogMech* mech = nullptr;   // +0x4c8
};

// vtable 0x00782440 (0x4d8 bytes)
class PilotInventoryBlock : public InventoryBlock {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4d8); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  ~PilotInventoryBlock() override { PilotInventoryBlock::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x006d5f60 ?init@PilotInventoryBlock@@QAEXPAVLogWarrior@@@Z
  void init(LogWarrior* newWarrior);
  // MCX.EXE 2.99.7.2601 @ 0x006d6020 ?destroy@PilotInventoryBlock@@UAEXXZ
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006d6070 ?draw@PilotInventoryBlock@@UAEXXZ
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006d6080 ?drawBackground@PilotInventoryBlock@@QAEXXZ
  void drawBackground();
  // MCX.EXE 2.99.7.2601 @ 0x006d6340 ?handleEvent@PilotInventoryBlock@@UAEXPAVaEvent@@@Z
  void handleEvent(aEvent* event) override;
  using InventoryBlock::drawBackground;

  LogWarrior* warrior = nullptr;  // +0x4c4
  int32_t assigned = 0;           // +0x4c8 (set by drawBackground: the pilot flies a mech and is not for sale)
  lPort* picture = nullptr;       // +0x4cc
  void* mech = nullptr;           // +0x4d0 (the mech it flies)
  LogVehicle* vehicle = nullptr;  // +0x4d4 (the vehicle the pilot crews: VehicleRepairBlock::handleEvent)
};

// vtable 0x00783650 (0x4d4 bytes)
class VehicleInventoryBlock : public InventoryBlock {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4d4); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  ~VehicleInventoryBlock() override { VehicleInventoryBlock::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x006d7410 ?init@VehicleInventoryBlock@@QAEXPAVLogVehicle@@@Z
  void init(LogVehicle* newVehicle);
  // MCX.EXE 2.99.7.2601 @ 0x006d7620 ?destroy@VehicleInventoryBlock@@UAEXXZ
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006d85a0 ?draw@VehicleInventoryBlock@@UAEXXZ
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x006d85b0 ?drawBackground@VehicleInventoryBlock@@QAEXXZ
  void drawBackground();
  // MCX.EXE 2.99.7.2601 @ 0x006d7680 ?handleEvent@VehicleInventoryBlock@@UAEXPAVaEvent@@@Z
  void handleEvent(aEvent* event) override;
  using InventoryBlock::drawBackground;

  lPort* diagram = nullptr;      // +0x4c4
  LogVehicle* vehicle = nullptr; // +0x4c8
  char* weightText = nullptr;    // +0x4cc
  char* speedText = nullptr;     // +0x4d0
};

// vtable 0x00780e0c (0x508 bytes)
class CompInventoryBlock : public InventoryBlock {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x508); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  ~CompInventoryBlock() override { CompInventoryBlock::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x006d8920 ?init@CompInventoryBlock@@QAEXPAU_LogInventoryItem@@@Z
  void init(LogInventoryItem* newItem);
  // MCX.EXE 2.99.7.2601 @ 0x006d8f30 ?destroy@CompInventoryBlock@@UAEXXZ
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006da2c0 ?drawBackground@CompInventoryBlock@@QAEXXZ
  void drawBackground();
  // MCX.EXE 2.99.7.2601 @ 0x006d8fb0 ?handleEvent@CompInventoryBlock@@UAEXPAVaEvent@@@Z
  void handleEvent(aEvent* event) override;
  using InventoryBlock::drawBackground;

  char label[0x30] = {};              // +0x4c4 (the texts at +0x4c4, +0x4d0, +0x4dc and +0x4e8, twelve bytes apart)
  int32_t disabled = 0;               // +0x4f4
  LogInventoryItem* item = nullptr;   // +0x4f8
  lPort* spare = nullptr;             // +0x4fc (the picture the drawing starts from)
  float tonnage = 0.0f;               // +0x500
  int32_t listIndex = 0;              // +0x504
};

// MCX.EXE 2.99.7.2601 @ 0x006d4150 ?MechSellCallback@@YAXHJ@Z
void MechSellCallback(int32_t sold, int32_t unused);
// MCX.EXE 2.99.7.2601 @ 0x006d4440 ?PilotSellCallback@@YAXHJ@Z
void PilotSellCallback(int32_t sold, int32_t unused);

// MCX.EXE 2.99.7.2601 @ 0x006d4550 ?CompSellCallback@@YAXHJ@Z
void CompSellCallback(int32_t sold, int32_t count);
// MCX.EXE 2.99.7.2601 @ 0x006d45c0 ?VehicleSellCallback@@YAXHJ@Z
void VehicleSellCallback(int32_t sold, int32_t unused);

// The factories Logistics' lists use: lObject::operator new, then init (MechInventoryBlock 0x006d4720, PilotInventoryBlock 0x006d5f60).
InventoryBlock* newMechInventoryBlock(LogMech* mech);
InventoryBlock* newPilotInventoryBlock(LogWarrior* warrior);
InventoryBlock* newVehicleInventoryBlock(LogVehicle* vehicle);
