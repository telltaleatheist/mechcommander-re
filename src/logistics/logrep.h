#pragma once
// L:\mcx\logistics\logrep.cpp (docs/logistics.md, L22: RepairScreen)
#include <cstdint>

#include "logistics/logistics.h"

// vtable 0x00783048 (0x4d4 bytes, allocated by Logistics::init).
class RepairScreen : public LogInvScreen {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4d4); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  RepairScreen() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006f0350 ??_ERepairScreen@@UAEPAXI@Z (RepairScreen::`vector deleting destructor')
  ~RepairScreen() override { RepairScreen::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x00707410 ?init@RepairScreen@@QAEXXZ (RepairScreen::init)
  void init();
  using LogInvScreen::init;
  // MCX.EXE 2.99.7.2601 @ 0x007075e0 ?destroy@RepairScreen@@UAEXXZ (RepairScreen::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00707650 ?selectMech@RepairScreen@@QAEXPAVLogMech@@@Z (RepairScreen::selectMech)
  void selectMech(LogMech* mech);
  // MCX.EXE 2.99.7.2601 @ 0x00707710 ?selectVehicle@RepairScreen@@QAEXPAVLogVehicle@@@Z (RepairScreen::selectVehicle)
  void selectVehicle(LogVehicle* vehicle);
  // MCX.EXE 2.99.7.2601 @ 0x007077d0 ?addMechToList@RepairScreen@@QAEXPAVLogMech@@@Z (RepairScreen::addMechToList)
  void addMechToList(LogMech* mech);
  // MCX.EXE 2.99.7.2601 @ 0x007079d0 ?addVehicleToList@RepairScreen@@QAEXPAVLogVehicle@@@Z (RepairScreen::addVehicleToList)
  void addVehicleToList(LogVehicle* vehicle);
  // MCX.EXE 2.99.7.2601 @ 0x00707cf0 ?removeMechFromList@RepairScreen@@QAEXPAVLogMech@@@Z (RepairScreen::removeMechFromList)
  void removeMechFromList(LogMech* mech);
  // MCX.EXE 2.99.7.2601 @ 0x00707fe0 ?removeVehicleFromList@RepairScreen@@QAEXPAVLogVehicle@@@Z (RepairScreen::removeVehicleFromList)
  void removeVehicleFromList(LogVehicle* vehicle);
  // MCX.EXE 2.99.7.2601 @ 0x007082d0 ?drawBackground@RepairScreen@@QAEXXZ (RepairScreen::drawBackground)
  void drawBackground();
  // MCX.EXE 2.99.7.2601 @ 0x007083a0 ?handleEvent@RepairScreen@@UAEXPAVaEvent@@@Z (RepairScreen::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00708c60 ?ShowGUIWindow@RepairScreen@@UAEXH@Z (RepairScreen::ShowGUIWindow)
  void ShowGUIWindow(int32_t show) override;
  // MCX.EXE 2.99.7.2601 @ 0x00708ca0 ?display@RepairScreen@@UAEXXZ (RepairScreen::display)
  void display() override;
};

// 0x00808678 and 0x0080867c (docs/logistics.md, L22), and resourceDisplayState 0x007ab1e0.
struct RepairScreenState {
  int32_t blink = 0;      // 0x00808678
  int32_t mouseDown = 0;  // 0x0080867c
};
extern RepairScreenState repairScreenState;
extern int32_t resourceDisplayState;  // 0x007ab1e0

// FIX (A): docs/fixes.md (RepairScreenHooks): __strtime 0x00761fe8 (the C runtime's clock, "hh:mm:ss" into the buffer).
struct RepairScreenHooks {
  void (*strtime)(char* out) = nullptr;
};
extern RepairScreenHooks repairScreenHooks;

// What Logistics::init (0x006ee5xx) calls, as the newRepairScreen hook's default.
aObject* newRepairScreen();
