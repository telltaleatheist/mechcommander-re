#include <cstdio>

#include "Lib/Cident.h"
#include "Vfx/vfx.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/scrlpane.h"
#include "logistics/purchase.h"
#include "logistics/mrblock.h"
#include "logistics/invblock.h"
#include "logistics/loggen.h"
#include "logistics/logistics.h"
#include "logistics/purchase.h"

LogInvScreenHooks logInvScreenHooks;

namespace {
LogInvScreen* labScreen() { return static_cast<LogInvScreen*>(logFields.labScreen); }

void freePort(lPort* port) {
  if (port != nullptr) {
    port->destroy();
    delete port;
  }
}

LogPaneBlock* paneBlock(LogInvBlock* block) { return reinterpret_cast<LogPaneBlock*>(block); }
LogPaneBlock* paneBlock(void* block) { return static_cast<LogPaneBlock*>(block); }

void emptyPane(ScrollPane* pane) {
  int32_t n = pane->numberOfChildren();
  while (n > 0) {
    pane->child(0)->ShowGUIWindow(0);
    pane->removeChild(pane->child(0));
    --n;
  }
}

int32_t stockOf(const PurMechData* variant) { return variant != nullptr ? variant->stock : 0; }

void putBackdrop(lPort* picture, const char* name, LogInvScreen* screen, int32_t x, int32_t y) {
  char path[256];
  std::snprintf(path, sizeof path, "%slogart\\%s", artPath, name);
  picture->init(path);
  VFX_pane_copy(picture->frame(), 0, 0, screen->lport()->frame(), x, y, -1);
}
}

// MCX.EXE 2.99.7.2601 @ 0x00708e40 ?createVehiclePane@LogInvScreen@@QAEXXZ (LogInvScreen::createVehiclePane)
void LogInvScreen::createVehiclePane() {
  int32_t row = 0;
  LogInvScreen* lab = labScreen();
  auto* port = new lPort;
  const int32_t count = (logFields.vehiclesB != nullptr ? logFields.vehiclesB->getVehicleCount() : 0) +
                        (logFields.mechsB != nullptr ? logFields.mechsB->getMechCount() : 0);
  int32_t height = count * 0x70;
  if (height < lab->pane->height()) height = lab->pane->height();
  port->init(lab->pane->width() - 0xd, height, -1);
  VFX_pane_wipe(port->frame(), 0xff);
  lab->pane->setDisplayPort(port, -1, -1);
  if (logFields.mechsB != nullptr) {
    int32_t y = 0;
    for (LogMech* mech = logFields.mechsB->head; mech != nullptr; mech = mech->next) {
      auto* block = paneBlock(mech->repairBlock);
      if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
      pane->addChild(block);
      block->row = row;
      block->moveTo(0, y, 0);
      block->ShowGUIWindow(-1);
      block->setDepth(100);
      if (logInvScreenHooks.mechRepairDraw != nullptr) logInvScreenHooks.mechRepairDraw(block, row, nullptr);
      else static_cast<MechRepairBlock*>(mech->repairBlock)->drawBackground(row, nullptr);
      ++row;
      y += 0x70;
    }
  }
  if (logFields.vehiclesB != nullptr) {
    int32_t y = row * 0x70;
    for (LogVehicle* vehicle = logFields.vehiclesB->head; vehicle != nullptr; vehicle = vehicle->next) {
      auto* block = paneBlock(vehicle->repairBlock);
      if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
      pane->addChild(block);
      block->row = row;
      block->moveTo(0, y, 0);
      block->ShowGUIWindow(-1);
      block->setDepth(100);
      if (logInvScreenHooks.vehicleRepairDraw != nullptr) logInvScreenHooks.vehicleRepairDraw(block, row, nullptr);
      else static_cast<VehicleRepairBlock*>(vehicle->repairBlock)->drawBackground(row, nullptr);
      ++row;
      y += 0x70;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00709040 ?createPurVehiclePane@LogInvScreen@@QAEXH@Z (LogInvScreen::createPurVehiclePane)
void LogInvScreen::createPurVehiclePane(int32_t rebuild) {
  LogInvScreen* purchase = logFields.purchaseScreen;
  PurMechList* mechs = logFields.purchaseMechs;
  PurVehicleList* vehicles = logFields.purchaseVehicles;
  PurPilotList* pilots = logFields.purchasePilots;
  InventoryList* components = logFields.purchaseComponents;
  if (purchase == nullptr || purchase->pane == nullptr || mechs == nullptr || vehicles == nullptr || pilots == nullptr ||
      components == nullptr)
    return;  // FIX (A): docs/fixes.md (LogInvScreen)
  int32_t row = 0;
  if (rebuild == 0) {
    freePort(purchase->componentPort);
    freePort(purchase->mechPort);
    freePort(purchase->pilotPort);
    freePort(purchase->vehiclePort);
    purchase->componentPort = nullptr;
    purchase->mechPort = nullptr;
    purchase->pilotPort = nullptr;
    purchase->vehiclePort = nullptr;
    auto* port = new lPort;
    int32_t height = mechs->count * 0x70;
    if (height < purchase->pane->height()) height = purchase->pane->height();
    port->init(purchase->pane->width() - 0xd, height, -1);
    VFX_pane_wipe(port->frame(), 0x10);
    purchase->pane->setDisplayPort(port, 0, -1);
    purchase->mechPort = port;
    PurMechNode* node = mechs->head;
    if (mechs->count > 0) {
      int32_t y = 0;
      do {
        if (node == nullptr || node->block == nullptr) break;  // FIX (A): docs/fixes.md (LogInvScreen)
        LogPaneBlock* block = node->block;
        block->row = row;
        block->moveTo(0, y, 0);
        block->ShowGUIWindow(-1);
        block->setDepth(100);
        if (logInvScreenHooks.mechPurchaseDraw != nullptr) logInvScreenHooks.mechPurchaseDraw(block, row);
        else static_cast<MechPurchaseBlock*>(block)->drawBackground(row);
        node = node->next;
        y += 0x70;
        ++row;
      } while (row < mechs->count);
    }
    port = new lPort;
    height = vehicles->count * 0x70;
    if (height < purchase->pane->height()) height = purchase->pane->height();
    port->init(purchase->pane->width() - 0xd, height, -1);
    VFX_pane_wipe(port->frame(), 0x10);
    purchase->vehiclePort = port;
    row = 0;
    int32_t y = 0;
    for (PurVehicleNode* vehicle = vehicles->head; vehicle != nullptr; vehicle = vehicle->next) {
      LogPaneBlock* block = vehicle->block;
      if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
      block->row = row;
      block->moveTo(0, y, 0);
      block->ShowGUIWindow(-1);
      block->setDepth(100);
      if (logInvScreenHooks.vehiclePurchaseDraw != nullptr) logInvScreenHooks.vehiclePurchaseDraw(block, row);
      else static_cast<VehiclePurchaseBlock*>(block)->drawBackground(row);
      ++row;
      y += 0x70;
    }
    port = new lPort;
    height = components->count * 0x70;
    if (height < purchase->pane->height()) height = purchase->pane->height();
    freePort(purchase->componentPort);
    port->init(purchase->pane->width() - 0xd, height, -1);
    VFX_pane_wipe(port->frame(), 0x10);
    purchase->componentPort = port;
    reIndexComponents();
    for (LogInventoryItem* item = components->head; item != nullptr; item = item->next) {
      CompPurchaseBlock* block = item->purchase;
      if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
      block->moveTo(0, block->row * 0x70, 0);
      block->ShowGUIWindow(-1);
      block->setDepth(100);
      if (logInvScreenHooks.componentPurchaseDraw != nullptr)
        logInvScreenHooks.componentPurchaseDraw(block, block->row, block->item != nullptr ? block->item->masterId : 0);
      else
        block->drawBackground(block->row, block->item->masterId);
    }
  }
  auto* port = new lPort;
  int32_t visible = 0;
  for (PurPilotNode* pilot = pilots->head; pilot != nullptr; pilot = pilot->next)
    if (pilot->status == 0) ++visible;
  int32_t height = visible * 0x70;
  if (height < purchase->pane->height()) height = purchase->pane->height();
  port->init(purchase->pane->width() - 0xd, height, -1);
  VFX_pane_wipe(port->frame(), 0xff);
  purchase->pilotPort = port;
  row = 0;
  int32_t y = 0;
  for (PurPilotNode* pilot = pilots->head; pilot != nullptr; pilot = pilot->next) {
    if (pilot->status != 0) continue;
    LogPaneBlock* block = pilot->block;
    if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    block->row = row;
    block->moveTo(0, y, 0);
    block->ShowGUIWindow(-1);
    block->setDepth(100);
    if (logInvScreenHooks.pilotPurchaseDraw != nullptr)
      logInvScreenHooks.pilotPurchaseDraw(block, row);
    else
      static_cast<PilotPurchaseBlock*>(block)->drawBackground(row);
    ++row;
    y += 0x70;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00709660 ?createMechInvBlock@LogInvScreen@@QAEXXZ (LogInvScreen::createMechInvBlock)
void LogInvScreen::createMechInvBlock() {
  freePort(logFields.inventoryPort[0]);
  auto* port = new lPort;
  int32_t height = (logFields.mechsA != nullptr ? logFields.mechsA->getMechCount() : 0) * 0x2b;
  if (height < 0x10d) height = 0x10d;
  port->init(0xab, height, -1);
  VFX_pane_wipe(port->frame(), 0x10);
  logFields.inventoryPort[0] = port;
  int32_t index = 0;
  if (logFields.mechsA == nullptr) return;
  for (LogMech* mech = logFields.mechsA->head; mech != nullptr; mech = mech->next) {
    LogPaneBlock* block = paneBlock(mech->block);
    if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    block->index = index;
    if (logInvScreenHooks.mechInventoryDraw != nullptr) logInvScreenHooks.mechInventoryDraw(block);
    else reinterpret_cast<MechInventoryBlock*>(block)->drawBackground();
    ++index;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00709750 ?createVhclInvBlock@LogInvScreen@@QAEXXZ (LogInvScreen::createVhclInvBlock)
void LogInvScreen::createVhclInvBlock() {
  auto* port = new lPort;
  int32_t height = (logFields.vehiclesA != nullptr ? logFields.vehiclesA->getVehicleCount() : 0) * 0x2b;
  if (height < 0x10d) height = 0x10d;
  port->init(0xab, height, -1);
  VFX_pane_wipe(port->frame(), 0x10);
  freePort(logFields.inventoryPort[3]);
  logFields.inventoryPort[3] = port;
  int32_t index = 0;
  if (logFields.vehiclesA == nullptr) return;
  for (LogVehicle* vehicle = logFields.vehiclesA->head; vehicle != nullptr; vehicle = vehicle->next) {
    LogPaneBlock* block = paneBlock(vehicle->block);
    if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    block->index = index;
    if (logInvScreenHooks.vehicleInventoryDraw != nullptr) logInvScreenHooks.vehicleInventoryDraw(block);
    else reinterpret_cast<VehicleInventoryBlock*>(block)->drawBackground();
    ++index;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00709840 ?createPilotInvBlock@LogInvScreen@@QAEXXZ (LogInvScreen::createPilotInvBlock)
void LogInvScreen::createPilotInvBlock() {
  auto* port = new lPort;
  int32_t height = 0;
  LogWarrior* first = logFields.warriorsA != nullptr ? logFields.warriorsA->head : nullptr;
  if (first != nullptr && first->block != nullptr) height = paneBlock(first->block)->height() * logFields.warriorsA->count;
  if (height < inventoryPane->height()) height = inventoryPane->height();
  port->init(inventoryPane->width() - 0xd, height, -1);
  VFX_pane_wipe(port->frame(), 0x10);
  freePort(logFields.inventoryPort[1]);
  logFields.inventoryPort[1] = port;
  int32_t index = 0;
  for (LogWarrior* warrior = first; warrior != nullptr; warrior = warrior->next) {
    LogPaneBlock* block = paneBlock(warrior->block);
    if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    block->index = index;
    ++index;
    if (logInvScreenHooks.pilotInventoryDraw != nullptr) logInvScreenHooks.pilotInventoryDraw(block);
    else reinterpret_cast<PilotInventoryBlock*>(block)->drawBackground();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00709950 ?drawBlankInvInfoBlock@LogInvScreen@@QAEXJ@Z (LogInvScreen::drawBlankInvInfoBlock)
void LogInvScreen::drawBlankInvInfoBlock(int32_t mode) {
  if (mode < 0) mode = logFields.inventoryMode;
  if (mode < 0 || mode > 3) return;
  lPort* picture = logFields.blankInfo[mode];
  if (picture == nullptr || logFields.currentScreen == nullptr) return;  // FIX (A): docs/fixes.md (LogInvScreen)
  picture->copyTo(static_cast<lObject*>(logFields.currentScreen)->lport()->frame(), 2, 0x18a, 0);
}

// MCX.EXE 2.99.7.2601 @ 0x00709a50 ?createCompInvBlock@LogInvScreen@@QAEXXZ (LogInvScreen::createCompInvBlock)
void LogInvScreen::createCompInvBlock() {
  auto* port = new lPort;
  Logistics log;
  int32_t height = log.reIndexInventory() * 0x2b;
  if (height < 0x10d) height = 0x10d;
  port->init(0xab, height, -1);
  VFX_pane_wipe(port->frame(), 0x10);
  freePort(logFields.inventoryPort[2]);
  logFields.inventoryPort[2] = port;
  for (LogInventoryItem* item = logFields.inventory->head; item != nullptr; item = item->next) {
    if (item->inventory == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    if (logInvScreenHooks.componentInventoryDraw != nullptr) logInvScreenHooks.componentInventoryDraw(item->inventory);
    else item->inventory->drawBackground();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00709b20 ?setUpMechInv@LogInvScreen@@QAEXHH@Z (LogInvScreen::setUpMechInv)
void LogInvScreen::setUpMechInv(int32_t scroll, int32_t background) {
  logFields.inventoryMode = 0;
  auto* picture = new lPort;
  if (background != 0) {
    putBackdrop(picture, "lsciim.tga", this, 2, 0x18a);
    picture->destroy();
  }
  putBackdrop(picture, "lscdwm.tga", this, 0xc4, 0x65);
  freePort(picture);
  emptyPane(labScreen()->inventoryPane);
  emptyPane(logFields.purchaseScreen->inventoryPane);
  if (logFields.mechsA != nullptr) {
    for (LogMech* mech = logFields.mechsA->head; mech != nullptr; mech = mech->next) {
      LogPaneBlock* block = paneBlock(mech->block);
      if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
      inventoryPane->addChild(block);
      block->ShowGUIWindow(-1);
      block->bringToFront(0);
      block->moveTo(0, block->index * 0x2b, 0);
    }
  }
  logFields.purchaseScreen->inventoryPane->setDisplayPort(logFields.inventoryPort[0], 0, scroll);
  labScreen()->inventoryPane->setDisplayPort(logFields.inventoryPort[0], 0, scroll);
}

// MCX.EXE 2.99.7.2601 @ 0x00709de0 ?setUpMechPurchase@LogInvScreen@@QAEXXZ (LogInvScreen::setUpMechPurchase)
void LogInvScreen::setUpMechPurchase() {
  if (logFields.currentScreen != logFields.purchaseScreen) return;
  LogInvScreen* purchase = logFields.purchaseScreen;
  emptyPane(purchase->pane);
  purchase->pane->setDisplayPort(purchase->mechPort, 0, -1);
  int32_t row = 0;
  for (PurMechNode* node = logFields.purchaseMechs->head; node != nullptr; node = node->next) {
    LogPaneBlock* block = node->block;
    if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    pane->addChild(block);
    block->ShowGUIWindow(-1);
    block->moveTo(0, block->height() * row, 0);
    block->bringToFront(0);
    int32_t state = 0;
    if (stockOf(node->variant[0]) == 0) state = stockOf(node->variant[1]) != 0 ? 1 : (stockOf(node->variant[2]) != 0 ? 2 : 0);
    if (state != block->state) {
      block->state = state;
      if (logInvScreenHooks.mechPurchaseDraw != nullptr) logInvScreenHooks.mechPurchaseDraw(block, row);
      else static_cast<MechPurchaseBlock*>(block)->drawBackground(row);
    }
    ++row;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00709f60 ?setUpPilotInv@LogInvScreen@@QAEXHH@Z (LogInvScreen::setUpPilotInv)
void LogInvScreen::setUpPilotInv(int32_t scroll, int32_t background) {
  logFields.inventoryMode = 1;
  auto* picture = new lPort;
  if (background != 0) {
    putBackdrop(picture, "lsciip.tga", this, 2, 0x18a);
    picture->destroy();
  }
  putBackdrop(picture, "lscdwp.tga", this, 0xc4, 0x65);
  freePort(picture);
  emptyPane(labScreen()->inventoryPane);
  emptyPane(logFields.purchaseScreen->inventoryPane);
  int32_t y = 0;
  for (LogWarrior* warrior = logFields.warriorsA != nullptr ? logFields.warriorsA->head : nullptr; warrior != nullptr;
       warrior = warrior->next) {
    if (warrior->assigned != 0) break;
    LogPaneBlock* block = paneBlock(warrior->block);
    if (block != nullptr) {  // FIX (A): docs/fixes.md (LogInvScreen)
      inventoryPane->addChild(block);
      block->ShowGUIWindow(-1);
      block->bringToFront(0);
      if (logInvScreenHooks.pilotInventoryDraw != nullptr) logInvScreenHooks.pilotInventoryDraw(block);
    else reinterpret_cast<PilotInventoryBlock*>(block)->drawBackground();
      if (scroll != 0) block->moveTo(0, y, 0);
    }
    y += 0x2b;
  }
  logFields.purchaseScreen->inventoryPane->setDisplayPort(logFields.inventoryPort[1], 0, scroll);
  labScreen()->inventoryPane->setDisplayPort(logFields.inventoryPort[1], 0, scroll);
}

// MCX.EXE 2.99.7.2601 @ 0x0070a230 ?setUpCompInv@LogInvScreen@@QAEXHH@Z (LogInvScreen::setUpCompInv)
void LogInvScreen::setUpCompInv(int32_t scroll, int32_t background) {
  logFields.inventoryMode = 2;
  auto* picture = new lPort;
  if (background != 0) {
    putBackdrop(picture, "lsciic.tga", this, 2, 0x18a);
    picture->destroy();
  }
  putBackdrop(picture, "lscdwc.tga", this, 0xc4, 0x65);
  freePort(picture);
  emptyPane(labScreen()->inventoryPane);
  emptyPane(logFields.purchaseScreen->inventoryPane);
  for (LogInventoryItem* item = logFields.inventory->head; item != nullptr; item = item->next) {
    CompInventoryBlock* block = item->inventory;
    if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    if (block->index > -1) {
      inventoryPane->addChild(block);
      block->ShowGUIWindow(-1);
      block->bringToFront(0);
      block->moveTo(0, block->index * 0x2b, 0);
      if (logInvScreenHooks.componentInventoryDraw != nullptr) logInvScreenHooks.componentInventoryDraw(block);
      else block->drawBackground();
    }
  }
  logFields.purchaseScreen->inventoryPane->setDisplayPort(logFields.inventoryPort[2], 0, scroll);
  labScreen()->inventoryPane->setDisplayPort(logFields.inventoryPort[2], 0, scroll);
}

// MCX.EXE 2.99.7.2601 @ 0x0070a500 ?setUpVhclInv@LogInvScreen@@QAEXHH@Z (LogInvScreen::setUpVhclInv)
void LogInvScreen::setUpVhclInv(int32_t scroll, int32_t background) {
  logFields.inventoryMode = 3;
  auto* picture = new lPort;
  if (background != 0) {
    putBackdrop(picture, "lsciiv.tga", this, 2, 0x18a);
    picture->destroy();
  }
  putBackdrop(picture, "lscdwv.tga", this, 0xc4, 0x65);
  freePort(picture);
  emptyPane(labScreen()->inventoryPane);
  emptyPane(logFields.purchaseScreen->inventoryPane);
  int32_t y = 0;
  if (logFields.vehiclesA != nullptr) {
    for (LogVehicle* vehicle = logFields.vehiclesA->head; vehicle != nullptr; vehicle = vehicle->next) {
      LogPaneBlock* block = paneBlock(vehicle->block);
      if (block != nullptr) {  // FIX (A): docs/fixes.md (LogInvScreen)
        inventoryPane->addChild(block);
        block->ShowGUIWindow(-1);
        block->bringToFront(0);
        block->moveTo(0, y, 0);
      }
      y += 0x2b;
    }
  }
  logFields.purchaseScreen->inventoryPane->setDisplayPort(logFields.inventoryPort[3], 0, scroll);
  labScreen()->inventoryPane->setDisplayPort(logFields.inventoryPort[3], 0, scroll);
}

// MCX.EXE 2.99.7.2601 @ 0x0070a7c0 ?setUpVehiclePurchase@LogInvScreen@@QAEXXZ (LogInvScreen::setUpVehiclePurchase)
void LogInvScreen::setUpVehiclePurchase() {
  if (logFields.currentScreen != logFields.purchaseScreen) return;
  LogInvScreen* purchase = logFields.purchaseScreen;
  emptyPane(purchase->pane);
  int32_t row = 0;
  for (PurVehicleNode* node = logFields.purchaseVehicles->head; node != nullptr; node = node->next) {
    LogPaneBlock* block = node->block;
    if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    pane->addChild(block);
    block->ShowGUIWindow(-1);
    block->moveTo(0, block->height() * row, 0);
    block->bringToFront(0);
    ++row;
  }
  purchase->pane->setDisplayPort(purchase->vehiclePort, 0, -1);
}

// MCX.EXE 2.99.7.2601 @ 0x0070a8f0 ?setUpPilotPurchase@LogInvScreen@@QAEXXZ (LogInvScreen::setUpPilotPurchase)
void LogInvScreen::setUpPilotPurchase() {
  if (logFields.currentScreen != logFields.purchaseScreen) return;
  LogInvScreen* purchase = logFields.purchaseScreen;
  emptyPane(purchase->pane);
  int32_t row = 0;
  for (PurPilotNode* node = logFields.purchasePilots->head; node != nullptr; node = node->next) {
    if (node->status != 0) continue;
    LogPaneBlock* block = node->block;
    if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    pane->addChild(block);
    block->ShowGUIWindow(-1);
    block->moveTo(0, block->height() * row, 0);
    block->bringToFront(0);
    ++row;
  }
  purchase->pane->setDisplayPort(purchase->pilotPort, 0, -1);
}

// MCX.EXE 2.99.7.2601 @ 0x0070aa20 ?reIndexComponents@LogInvScreen@@QAEXXZ (LogInvScreen::reIndexComponents)
void LogInvScreen::reIndexComponents() {
  InventoryList* list = logFields.purchaseComponents;
  for (int32_t pass = 0; pass < 2; ++pass) {
    int32_t next = 0;
    for (int32_t place = 0; place < 0x32; ++place) {
      LogInventoryItem* item = list->head;
      while (item != nullptr && (item->purchase == nullptr || item->purchase->index != place)) item = item->next;
      if (item != nullptr) item->purchase->row = next++;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0070aaa0 ?setUpCompPurchase@LogInvScreen@@QAEXXZ (LogInvScreen::setUpCompPurchase)
void LogInvScreen::setUpCompPurchase() {
  if (logFields.currentScreen != logFields.purchaseScreen) return;
  LogInvScreen* purchase = logFields.purchaseScreen;
  emptyPane(purchase->pane);
  reIndexComponents();
  for (LogInventoryItem* item = logFields.purchaseComponents->head; item != nullptr; item = item->next) {
    CompPurchaseBlock* block = item->purchase;
    if (block == nullptr) continue;  // FIX (A): docs/fixes.md (LogInvScreen)
    pane->addChild(block);
    block->ShowGUIWindow(-1);
    block->moveTo(0, block->height() * block->row, 0);
    block->bringToFront(0);
  }
  purchase->pane->setDisplayPort(purchase->componentPort, 0, -1);
}

// MCX.EXE 2.99.7.2601 @ 0x0070abc0 ?removePilot@LogInvScreen@@QAEXJ@Z (LogInvScreen::removePilot)
void LogInvScreen::removePilot(int32_t index) {
  LogInvScreen* purchase = logFields.purchaseScreen;
  if (purchase == nullptr || purchase->pane == nullptr || purchase->pilotPort == nullptr || logFields.purchasePilots == nullptr)
    return;  // FIX (A): docs/fixes.md (LogInvScreen)
  auto* shown = new lPort;
  auto* spare = new lPort;
  const int32_t visible = logFields.purchasePilots->getVisiblePilotCount();
  const int32_t rows = visible * 0x70;
  int32_t height = rows;
  if (rows < purchase->pane->height()) height = purchase->pane->height();
  shown->init(purchase->pane->width() - 0x10, height, -1);
  spare->init(purchase->pane->width() - 0x10, height, -1);
  if (height == purchase->pane->height()) VFX_pane_wipe(spare->frame(), 0xff);
  VFX_pane_copy(purchase->pilotPort->frame(), 0, 0, shown->frame(), 0, 0, -1);
  if (index < visible) {
    VFX_pane_copy(purchase->pilotPort->frame(), 0, (index + 1) * 0x70, spare->frame(), 0, 0, -1);
    VFX_pane_copy(spare->frame(), 0, 0, shown->frame(), 0, index * 0x70, -1);
  }
  if (visible < 5) {
    VFX_pane_wipe(spare->frame(), 0xff);
    VFX_pane_copy(spare->frame(), 0, 0, shown->frame(), 0, rows, -1);
  }
  purchase->pilotPort = shown;
  purchase->pane->setDisplayPort(shown, -1, -1);
  PurPilotNode* node = logFields.purchasePilots->head;
  while (node != nullptr && node->block != nullptr && node->block->row < index) node = node->next;  // FIX (A): docs/fixes.md (LogInvScreen)
  if (node != nullptr && node->block != nullptr) {  // FIX (A): docs/fixes.md (LogInvScreen)
    int32_t y = index * 0x70;
    for (; node != nullptr && node->block != nullptr; node = node->next) {  // FIX (A): docs/fixes.md (LogInvScreen)
      LogPaneBlock* block = node->block;
      y += 0x70;
      block->row = index;
      ++index;
      block->moveTo(0, y, 0);
    }
  }
  freePort(spare);
  int32_t row = 0;
  for (PurPilotNode* pilot = logFields.purchasePilots->head; pilot != nullptr; pilot = pilot->next) {
    if (pilot->status == 0 && pilot->block != nullptr) pilot->block->row = row++;  // FIX (A): docs/fixes.md (LogInvScreen)
  }
}

// The calls of Logistics::setUpPurchaseScreen (0x006f38a7 on) and setUpRepairScreen (0x006f4503 on), by the inventory mode.
void logSetUpInventory(LogInvScreen* screen, int32_t mode) {
  switch (mode) {
    case 0: screen->setUpMechInv(1, 1); break;
    case 1: screen->setUpPilotInv(1, 1); break;
    case 2: screen->setUpCompInv(1, 1); break;
    case 3: screen->setUpVhclInv(1, 1); break;
    default: break;
  }
}
void logSetUpPurchase(LogInvScreen* screen, int32_t mode) {
  switch (mode) {
    case 0: screen->setUpMechPurchase(); break;
    case 1: screen->setUpPilotPurchase(); break;
    case 2: screen->setUpCompPurchase(); break;
    case 3: screen->setUpVehiclePurchase(); break;
    default: break;
  }
}
