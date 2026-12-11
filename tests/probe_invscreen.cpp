// MC1-247's probe: the mech lab's inventory screen (logistics/logscrn.cpp), on a world the test builds on both sides.
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

#include "Lib/Heap.h"
#include "Vfx/vfx.h"
#include "gui/asystem.h"
#include "gui/scrlpane.h"
#include "logistics/loggen.h"
#include "logistics/logistics.h"

#define PROBE extern "C" __attribute__((visibility("default")))

namespace {
std::vector<int32_t> ivLog;
std::vector<aObject*> ivBlocks;
std::vector<ScrollPane*> ivPanes;  // lab inventory, lab, purchase inventory, purchase
std::vector<uint8_t*> ivBytes;
LogInvScreen* ivLab = nullptr;
LogInvScreen* ivPurchase = nullptr;
LogMechList ivMechs[2];
LogVehicleList ivVehicles[2];
LogWarriorList ivWarriors;
InventoryList ivInventory, ivComponents;
PurMechList ivPurMechs;
PurVehicleList ivPurVehicles;
PurPilotList ivPurPilots;
struct Saved {
  LogMechList* mechsA;
  LogMechList* mechsB;
  LogVehicleList* vehiclesA;
  LogVehicleList* vehiclesB;
  LogWarriorList* warriorsA;
  InventoryList* inventory;
  InventoryList* components;
  PurMechList* purMechs;
  PurVehicleList* purVehicles;
  PurPilotList* purPilots;
  lObject* lab;
  LogInvScreen* purchase;
  aObject* current;
} ivSaved;

int32_t blockId(const aObject* b) {
  for (size_t i = 0; i < ivBlocks.size(); ++i)
    if (ivBlocks[i] == b) return int32_t(i);
  return -1;
}
LogPaneBlock* paneBlock(int32_t id) { return id < 0 ? nullptr : static_cast<LogPaneBlock*>(ivBlocks[size_t(id)]); }
void clearLists() {
  ivMechs[0] = LogMechList();
  ivMechs[1] = LogMechList();
  ivVehicles[0] = LogVehicleList();
  ivVehicles[1] = LogVehicleList();
  ivWarriors = LogWarriorList();
  ivInventory = InventoryList();
  ivComponents = InventoryList();
  ivPurMechs = {};
  ivPurVehicles = {};
  ivPurPilots = {};
}

LogMech* lastMech(LogMechList& l) {
  LogMech* m = l.head;
  while (m != nullptr && m->next != nullptr) m = m->next;
  return m;
}
}  // namespace

PROBE void probe_ivs_hooks() {
  auto& h = logInvScreenHooks;
  h.mechRepairDraw = [](LogPaneBlock* b, int32_t row, lPort* port) { ivLog.insert(ivLog.end(), {1, blockId(b), row, int32_t(port != nullptr)}); };
  h.vehicleRepairDraw = [](LogPaneBlock* b, int32_t row, lPort* port) { ivLog.insert(ivLog.end(), {2, blockId(b), row, int32_t(port != nullptr)}); };
  h.mechPurchaseDraw = [](LogPaneBlock* b, int32_t row) { ivLog.insert(ivLog.end(), {3, blockId(b), row}); };
  h.vehiclePurchaseDraw = [](LogPaneBlock* b, int32_t row) { ivLog.insert(ivLog.end(), {4, blockId(b), row}); };
  h.componentPurchaseDraw = [](CompPurchaseBlock* b, int32_t row, int32_t id) { ivLog.insert(ivLog.end(), {5, blockId(b), row, id}); };
  h.pilotPurchaseDraw = [](LogPaneBlock* b, int32_t row) { ivLog.insert(ivLog.end(), {6, blockId(b), row}); };
  h.mechInventoryDraw = [](LogPaneBlock* b) { ivLog.insert(ivLog.end(), {7, blockId(b)}); };
  h.vehicleInventoryDraw = [](LogPaneBlock* b) { ivLog.insert(ivLog.end(), {8, blockId(b)}); };
  h.pilotInventoryDraw = [](LogPaneBlock* b) { ivLog.insert(ivLog.end(), {9, blockId(b)}); };
  h.componentInventoryDraw = [](CompInventoryBlock* b) { ivLog.insert(ivLog.end(), {10, blockId(b)}); };
}

// The screens and their four panes (a pane is w by h at the origin, with no picture).
PROBE void probe_ivs_screens(int32_t sw, int32_t sh, int32_t invW, int32_t invH, int32_t paneW, int32_t paneH) {
  ivSaved = {logFields.mechsA,  logFields.mechsB,  logFields.vehiclesA,  logFields.vehiclesB,       logFields.warriorsA,
             logFields.inventory, logFields.purchaseComponents, logFields.purchaseMechs, logFields.purchaseVehicles,
             logFields.purchasePilots, logFields.labScreen, logFields.purchaseScreen, logFields.currentScreen};
  ivLab = new LogInvScreen;
  ivLab->lObject::init(0, 0, sw, sh, nullptr, nullptr);
  ivPurchase = new LogInvScreen;
  ivPurchase->lObject::init(0, 0, sw, sh, nullptr, nullptr);
  VFX_pane_wipe(ivLab->lport()->frame(), 0);
  VFX_pane_wipe(ivPurchase->lport()->frame(), 0);
  ivPanes.clear();
  const int32_t dims[4][2] = {{invW, invH}, {paneW, paneH}, {invW, invH}, {paneW, paneH}};
  for (int32_t k = 0; k < 4; ++k) {
    auto* pane = new ScrollPane;
    pane->init(dims[k][0], dims[k][1], 0, 0, static_cast<lPort*>(nullptr));
    ivPanes.push_back(pane);
  }
  ivLab->inventoryPane = ivPanes[0];
  ivLab->pane = ivPanes[1];
  ivPurchase->inventoryPane = ivPanes[2];
  ivPurchase->pane = ivPanes[3];
  clearLists();
  ivBlocks.clear();
  ivBytes.clear();
  logFields.mechsA = &ivMechs[0];
  logFields.mechsB = &ivMechs[1];
  logFields.vehiclesA = &ivVehicles[0];
  logFields.vehiclesB = &ivVehicles[1];
  logFields.warriorsA = &ivWarriors;
  logFields.inventory = &ivInventory;
  logFields.purchaseComponents = &ivComponents;
  logFields.purchaseMechs = &ivPurMechs;
  logFields.purchaseVehicles = &ivPurVehicles;
  logFields.purchasePilots = &ivPurPilots;
  logFields.labScreen = ivLab;
  logFields.purchaseScreen = ivPurchase;
  for (auto& p : logFields.blankInfo) p = nullptr;
  for (auto& p : logFields.inventoryPort) p = nullptr;
  logFields.inventoryMode = 0;
  logFields.currentScreen = ivPurchase;
  ivLog.clear();
}

// A block: kind 0 an lObject of the size, 1 a CompInventoryBlock, 2 a CompPurchaseBlock.
PROBE int32_t probe_ivs_block(int32_t kind, int32_t w, int32_t h, int32_t size) {
  lObject* b;
  if (kind == 1) {
    b = new CompInventoryBlock;
  } else if (kind == 2) {
    b = new CompPurchaseBlock;
  } else {
    void* mem = lObject::newBlock(sizeof(LogPaneBlock), uint32_t(size));
    b = ::new (mem) LogPaneBlock;
  }
  b->lObject::init(0, 0, w, h, nullptr, nullptr);
  ivBlocks.push_back(b);
  return int32_t(ivBlocks.size() - 1);
}
PROBE void probe_ivs_setblock(int32_t id, int32_t what, int32_t value) {
  aObject* b = ivBlocks[size_t(id)];
  switch (what) {
    case 0: static_cast<LogPaneBlock*>(b)->row = value; break;
    case 1: static_cast<LogPaneBlock*>(b)->index = value; break;
    case 2: static_cast<LogPaneBlock*>(b)->state = value; break;
    case 3: static_cast<CompInventoryBlock*>(b)->position = value; break;
    case 4: static_cast<CompInventoryBlock*>(b)->index = value; break;
    case 5: static_cast<CompPurchaseBlock*>(b)->row = value; break;
    case 6: static_cast<CompPurchaseBlock*>(b)->index = value; break;
    case 7: {
      auto* byte = new uint8_t(uint8_t(value));
      ivBytes.push_back(byte);
      static_cast<CompPurchaseBlock*>(b)->masterId = byte;
      break;
    }
    default: break;
  }
}

PROBE void probe_ivs_mech(int32_t list, int32_t block, int32_t repair) {
  auto* m = new LogMech{};
  m->block = block < 0 ? nullptr : reinterpret_cast<LogInvBlock*>(ivBlocks[size_t(block)]);
  m->repairBlock = repair < 0 ? nullptr : ivBlocks[size_t(repair)];
  LogMechList& l = ivMechs[list];
  if (l.head == nullptr) l.head = m; else lastMech(l)->next = m;
  ++l.count;
}
PROBE void probe_ivs_vehicle(int32_t list, int32_t block, int32_t repair) {
  auto* v = new LogVehicle{};
  v->block = block < 0 ? nullptr : reinterpret_cast<LogInvBlock*>(ivBlocks[size_t(block)]);
  v->repairBlock = repair < 0 ? nullptr : ivBlocks[size_t(repair)];
  LogVehicleList& l = ivVehicles[list];
  if (l.head == nullptr) {
    l.head = v;
  } else {
    LogVehicle* t = l.head;
    while (t->next != nullptr) t = t->next;
    t->next = v;
  }
  ++l.count;
}
PROBE void probe_ivs_warrior(int32_t assigned, int32_t block) {
  auto* w = new LogWarrior{};
  w->assigned = assigned;
  w->block = block < 0 ? nullptr : reinterpret_cast<LogInvBlock*>(ivBlocks[size_t(block)]);
  if (ivWarriors.head == nullptr) {
    ivWarriors.head = w;
  } else {
    LogWarrior* t = ivWarriors.head;
    while (t->next != nullptr) t = t->next;
    t->next = w;
  }
  ++ivWarriors.count;
}
PROBE void probe_ivs_item(int32_t which, int32_t purchase, int32_t inventory, int32_t count) {
  auto* item = new LogInventoryItem{};
  item->purchase = purchase < 0 ? nullptr : static_cast<CompPurchaseBlock*>(ivBlocks[size_t(purchase)]);
  item->inventory = inventory < 0 ? nullptr : static_cast<CompInventoryBlock*>(ivBlocks[size_t(inventory)]);
  item->count = count;
  InventoryList& l = which == 0 ? ivInventory : ivComponents;
  if (l.head == nullptr) {
    l.head = item;
  } else {
    LogInventoryItem* t = l.head;
    while (t->next != nullptr) t = t->next;
    t->next = item;
  }
  ++l.count;
}
PROBE void probe_ivs_purmech(int32_t s0, int32_t s1, int32_t s2, int32_t block) {
  auto* n = new PurMechNode{};
  for (int32_t k = 0; k < 3; ++k) n->variant[k] = new PurMechVariant{k == 0 ? s0 : k == 1 ? s1 : s2};
  n->block = paneBlock(block);
  if (ivPurMechs.head == nullptr) {
    ivPurMechs.head = n;
  } else {
    PurMechNode* t = ivPurMechs.head;
    while (t->next != nullptr) t = t->next;
    t->next = n;
  }
  ++ivPurMechs.count;
}
PROBE void probe_ivs_purvehicle(int32_t block) {
  auto* n = new PurVehicleNode{};
  n->block = paneBlock(block);
  if (ivPurVehicles.head == nullptr) {
    ivPurVehicles.head = n;
  } else {
    PurVehicleNode* t = ivPurVehicles.head;
    while (t->next != nullptr) t = t->next;
    t->next = n;
  }
  ++ivPurVehicles.count;
}
PROBE void probe_ivs_purpilot(int32_t hired, int32_t block) {
  auto* n = new PurPilotNode{};
  n->hired = hired;
  n->block = paneBlock(block);
  if (ivPurPilots.head == nullptr) {
    ivPurPilots.head = n;
  } else {
    PurPilotNode* t = ivPurPilots.head;
    while (t->next != nullptr) t = t->next;
    t->next = n;
  }
  ++ivPurPilots.count;
}
PROBE void probe_ivs_blank(int32_t k, int32_t w, int32_t h, const uint8_t* pixels) {
  auto* port = new lPort;
  port->init(w, h, -1);
  std::memcpy(port->bitmap()->buffer, pixels, size_t(w) * size_t(h));
  logFields.blankInfo[k] = port;
}
PROBE void probe_ivs_set(int32_t what, int32_t value) {
  switch (what) {
    case 0: logFields.currentScreen = value == 0 ? static_cast<aObject*>(ivPurchase) : value == 1 ? static_cast<aObject*>(ivLab) : nullptr; break;
    case 1: logFields.inventoryMode = value; break;
    default: break;
  }
}
PROBE void probe_ivs_call(int32_t op, int32_t which, int32_t a, int32_t b) {
  LogInvScreen* s = which == 0 ? ivPurchase : ivLab;
  switch (op) {
    case 0: s->createVehiclePane(); break;
    case 1: s->createPurVehiclePane(a); break;
    case 2: s->createMechInvBlock(); break;
    case 3: s->createVhclInvBlock(); break;
    case 4: s->createPilotInvBlock(); break;
    case 5: s->drawBlankInvInfoBlock(a); break;
    case 6: s->createCompInvBlock(); break;
    case 7: s->setUpMechInv(a, b); break;
    case 8: s->setUpMechPurchase(); break;
    case 9: s->setUpPilotInv(a, b); break;
    case 10: s->setUpCompInv(a, b); break;
    case 11: s->setUpVhclInv(a, b); break;
    case 12: s->setUpVehiclePurchase(); break;
    case 13: s->setUpPilotPurchase(); break;
    case 14: s->reIndexComponents(); break;
    case 15: s->setUpCompPurchase(); break;
    case 16: s->removePilot(a); break;
    default: break;
  }
}

namespace {
int32_t paneKind(const aObject* p) {
  if (p == nullptr) return 0;
  for (size_t i = 0; i < ivPanes.size(); ++i)
    if (p == ivPanes[i]) return int32_t(i) + 1;
  if (p == ivPurchase) return 5;
  if (p == ivLab) return 6;
  return 7;
}
lPort* knownPort(int32_t k) {
  switch (k) {
    case 0: case 1: case 2: case 3: return logFields.inventoryPort[k];
    case 4: return ivPurchase->mechPort;
    case 5: return ivPurchase->pilotPort;
    case 6: return ivPurchase->componentPort;
    case 7: return ivPurchase->vehiclePort;
    default: return nullptr;
  }
}
int32_t portKind(const lPort* p) {
  if (p == nullptr) return 0;
  for (int32_t k = 0; k < 8; ++k)
    if (knownPort(k) == p) return k + 1;
  return 99;
}
}  // namespace

// The state: the mode, each pane's display port (which of the known ones), each block's place, and the pane's children.
PROBE int32_t probe_ivs_dump(int32_t* out, int32_t stale) {
  int32_t n = 0;
  out[n++] = logFields.inventoryMode;
  int32_t index = 0;
  for (ScrollPane* pane : ivPanes) {
    out[n++] = (stale >> index++ & 1) != 0 ? 98 : portKind(pane->fullPort);
    out[n++] = pane->numberOfChildren();
    for (int32_t i = 0; i < pane->numberOfChildren(); ++i) out[n++] = blockId(pane->child(i));
  }
  for (size_t i = 0; i < ivBlocks.size(); ++i) {
    aObject* b = ivBlocks[i];
    out[n++] = paneKind(b->parent);
    out[n++] = b->xValue;
    out[n++] = b->yValue;
    out[n++] = b->showing;
    out[n++] = b->depthValue;
  }
  return n;
}
PROBE int32_t probe_ivs_blockfields(int32_t id, int32_t kind, int32_t* out) {
  aObject* b = ivBlocks[size_t(id)];
  if (kind == 1) {
    out[0] = static_cast<CompInventoryBlock*>(b)->position;
    out[1] = static_cast<CompInventoryBlock*>(b)->index;
    return 2;
  }
  if (kind == 2) {
    out[0] = static_cast<CompPurchaseBlock*>(b)->row;
    out[1] = static_cast<CompPurchaseBlock*>(b)->index;
    return 2;
  }
  out[0] = static_cast<LogPaneBlock*>(b)->row;
  out[1] = static_cast<LogPaneBlock*>(b)->index;
  out[2] = static_cast<LogPaneBlock*>(b)->state;
  return 3;
}
PROBE void probe_ivs_addresses(uint32_t* out) {
  for (int32_t k = 0; k < 8; ++k) out[k] = uint32_t(reinterpret_cast<uintptr_t>(knownPort(k)));
  for (int32_t k = 0; k < 4; ++k) out[8 + k] = uint32_t(reinterpret_cast<uintptr_t>(ivPanes[size_t(k)]->fullPort));
}
PROBE int32_t probe_ivs_pixels(int32_t k, uint8_t* out, int32_t* dims) {
  lPort* port = knownPort(k);
  if (port == nullptr) return -1;
  dims[0] = port->width();
  dims[1] = port->height();
  const size_t n = size_t(port->width()) * size_t(port->height());
  if (port->bitmap() == nullptr || port->bitmap()->buffer == nullptr) return -1;
  std::memcpy(out, port->bitmap()->buffer, n);
  return int32_t(n);
}
PROBE int32_t probe_ivs_screen_pixels(int32_t which, uint8_t* out) {
  lObject* s = which == 0 ? static_cast<lObject*>(ivPurchase) : static_cast<lObject*>(ivLab);
  aPort* port = s->lport();
  const size_t n = size_t(port->width()) * size_t(port->height());
  std::memcpy(out, port->bitmap()->buffer, n);
  return int32_t(n);
}
PROBE int32_t probe_ivs_log(int32_t* out, int32_t max) {
  int32_t n = int32_t(ivLog.size());
  if (n > max) n = max;
  for (int32_t i = 0; i < n; ++i) out[i] = ivLog[size_t(i)];
  ivLog.clear();
  return n;
}
