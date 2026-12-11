#pragma once
// L:\mcx\logistics\logpur.cpp (docs/logistics.md, L25: PurchaseScreen)
#include <cstdint>

#include "logistics/logistics.h"

// vtable 0x00782de0 (0x4ec bytes, allocated by Logistics::init). Its ports are LogInvScreen's: the mechs', pilots',
// components' and vehicles' pictures at +0x4cc to +0x4d8 (zero here) and the four info pictures at +0x4dc to +0x4e8.
class PurchaseScreen : public LogInvScreen {
 public:
  PurchaseScreen() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006f0390 ??_EPurchaseScreen@@UAEPAXI@Z (PurchaseScreen::`vector deleting destructor')
  ~PurchaseScreen() override { PurchaseScreen::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x007064c0 ?init@PurchaseScreen@@QAEXXZ (PurchaseScreen::init)
  void init();
  using LogInvScreen::init;
  // MCX.EXE 2.99.7.2601 @ 0x007068b0 ?destroy@PurchaseScreen@@UAEXXZ (PurchaseScreen::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00706a90 ?drawBackground@PurchaseScreen@@QAEXXZ (PurchaseScreen::drawBackground)
  void drawBackground();
  // MCX.EXE 2.99.7.2601 @ 0x00706b50 ?handleEvent@PurchaseScreen@@UAEXPAVaEvent@@@Z (PurchaseScreen::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x007073d0 ?ShowGUIWindow@PurchaseScreen@@UAEXH@Z (PurchaseScreen::ShowGUIWindow)
  void ShowGUIWindow(int32_t show) override;
};

// FIX (A): docs/fixes.md (PurchaseScreenHooks): the calls handleEvent makes into LogInvScreen (L18), by inventory mode
// 0 to 3: drawBlankInvInfoBlock 0x00709950, setUpMechInv 0x00709b20, setUpPilotInv 0x00709f60, setUpCompInv 0x0070a230,
// setUpVhclInv 0x0070a500 (each with -1, -1) and setUpMechPurchase 0x00709de0, setUpPilotPurchase 0x0070a8f0,
// setUpCompPurchase 0x0070aaa0, setUpVehiclePurchase 0x0070a7c0. The tests stand in for them.
void purBlankInfo(LogInvScreen* screen, int32_t mode);
void purSetUpInventory(LogInvScreen* screen, int32_t mode);
void purSetUpPurchase(LogInvScreen* screen, int32_t mode);
struct PurchaseScreenHooks {
  void (*blankInfo)(LogInvScreen*, int32_t) = purBlankInfo;  // stands for LogInvScreen::drawBlankInvInfoBlock 0x00709950
  void (*setUpInventory)(LogInvScreen*, int32_t mode) = purSetUpInventory;  // stands for 0x00709b20, 0x00709f60, 0x0070a230, 0x0070a500
  void (*setUpPurchase)(LogInvScreen*, int32_t mode) = purSetUpPurchase;    // stands for 0x00709de0, 0x0070a8f0, 0x0070aaa0, 0x0070a7c0
};
extern PurchaseScreenHooks purchaseScreenHooks;

// The two flags handleEvent keeps in logmain's globals.
struct PurchaseScreenState {
  int32_t mouseDown = 0;  // 0x0080866c
  int32_t blink = 0;      // 0x00808670
};
extern PurchaseScreenState purchaseScreenState;

// What Logistics::init (0x006ee564 to 0x006ee58a) and setUpPurchaseScreen (0x006f3780) call, as their hooks' defaults.
aObject* newPurchaseScreen();
