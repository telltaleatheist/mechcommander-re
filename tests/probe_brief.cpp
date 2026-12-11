// MC1-238's probe: the briefing screen's mech blocks and briefing boxes (logistics/logbri.cpp, mrblock.cpp).
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

#include "Lib/Heap.h"
#include "Object/cmponent.h"
#include "Vfx/vfx.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/winput.h"
#include "logistics/logbri.h"
#include "logistics/loggen.h"
#include "logistics/logistics.h"
#include "logistics/mrblock.h"
#include "mission/scenario.h"

#define PROBE extern "C" __attribute__((visibility("default")))

namespace {
std::vector<int32_t> bsLog;
BriefingScreen* bsScreen = nullptr;
ScrollPane* bsPane = nullptr;
std::vector<BriefingBox*> bsBoxes;

LogMech* mechAt(int32_t i) {
  LogMech* m = logFields.mechsB != nullptr ? logFields.mechsB->head : nullptr;
  for (; i > 0 && m != nullptr; --i) m = m->next;
  return m;
}
LogVehicle* vehicleAt(int32_t i) {
  LogVehicle* v = logFields.vehiclesB != nullptr ? logFields.vehiclesB->head : nullptr;
  for (; i > 0 && v != nullptr; --i) v = v->next;
  return v;
}
int32_t mechNo(LogMech* m) {
  int32_t i = 0;
  for (LogMech* p = logFields.mechsB->head; p != nullptr; p = p->next, ++i)
    if (p == m) return i;
  return -1;
}
int32_t vehicleNo(LogVehicle* v) {
  int32_t i = 0;
  for (LogVehicle* p = logFields.vehiclesB->head; p != nullptr; p = p->next, ++i)
    if (p == v) return i;
  return -1;
}
int32_t parentKind(aObject* o) {
  if (o == nullptr) return 0;
  if (o == static_cast<aObject*>(bsScreen)) return 1;
  if (o == static_cast<aObject*>(bsPane)) return 2;
  return 3;
}
}  // namespace

// The screen (a 0x380 by 0x1e0 port; 0x5c8 bytes), its slot picture (0x34 by 0x2e, one color), the 12 slot rectangles
// (left, top, right, bottom), the mech pane; the hooks logged. The sounds are logged by the caller's hooks.
PROBE void probe_bs_setup(const int32_t* rects, int32_t slotColor) {
  bsLog.clear();
  bsBoxes.clear();
  void* mem = lObject::newBlock(sizeof(BriefingScreen), 0x5c8);
  bsScreen = ::new (mem) BriefingScreen();
  bsScreen->lObject::init(0, 0, 0x380, 0x1e0, nullptr, nullptr);
  auto* slot = new lPort;
  slot->init(0x34, 0x2e, -1);
  VFX_pane_wipe(slot->frame(), slotColor);
  bsScreen->slotPort = slot;
  for (int32_t i = 0; i < 12; ++i)
    bsScreen->slots[i] = GuiRect{rects[4 * i], rects[4 * i + 1], rects[4 * i + 2], rects[4 * i + 3]};
  bsPane = new ScrollPane;
  bsPane->init(0xd0, 0x100, 0x10, 0x20, static_cast<lPort*>(nullptr));
  bsScreen->addChild(bsPane);
  bsScreen->mechPane = bsPane;
  logFields.briefingScreen = bsScreen;
  briefingHooks.setUpDeploy = []() { bsLog.insert(bsLog.end(), {50}); };
  briefingHooks.drawTonnageBar = []() { bsLog.insert(bsLog.end(), {51}); };
  briefingHooks.calcTonnages = []() { bsLog.insert(bsLog.end(), {52}); };
  briefingHooks.sendAddMech = [](LogMech* m, int32_t r, int32_t c) { bsLog.insert(bsLog.end(), {53, mechNo(m), r, c}); };
  briefingHooks.sendAddVehicle = [](LogVehicle* v, int32_t r, int32_t c) {
    bsLog.insert(bsLog.end(), {54, vehicleNo(v), r, c});
  };
  briefingHooks.sendRemoveForce = [](int32_t r, int32_t c) { bsLog.insert(bsLog.end(), {55, r, c}); };
  briefingBoxHooks.setInventory = [](void*, ScrollPane*) { bsLog.insert(bsLog.end(), {56}); };
  briefingBoxHooks.mechDrawBackground = [](void*, int32_t row, lPort*) { bsLog.insert(bsLog.end(), {57, row}); };
  briefingBoxHooks.vehicleDrawBackground = [](void*, int32_t row, lPort*) { bsLog.insert(bsLog.end(), {58, row}); };
  logGenHooks.playSample = [](uint32_t bite) {
    bsLog.insert(bsLog.end(), {7, int32_t(bite)});
    return int32_t(-1);
  };
  eventHooks.playBettySample = [](int32_t sample) { bsLog.insert(bsLog.end(), {59, sample}); };
}

// What is set before a call: 0 curDeployTonnage, 1 maxDeployTonnage, 2 noTonnageLimit, 3 a slot flag (i), 4 a slot's mech,
// 5 its vehicle, 6 field4c8, 7 the drag state (i: 0 dragging, 1 pressed, 2 fromSlot), 8 a key held (i: the vk).
PROBE void probe_bs_set(int32_t what, int32_t i, int32_t value) {
  switch (what) {
    case 0: curDeployTonnage = value; break;
    case 1: maxDeployTonnage = value; break;
    case 2: logFields.noTonnageLimit = value; break;
    case 3: logFields.deploySlot[i] = value; break;
    case 4: logFields.deployedMech[i][0] = value; break;
    case 5: logFields.deployedMech[i][1] = value; break;
    case 6: bsScreen->field4c8 = value; break;
    case 7:
      (&mechBriefDrag.dragging)[i] = value;
      break;
    case 8: winput::key(uint8_t(i), 0, false, value != 0); break;
    default: break;
  }
}

// A mech's (kind 0) or vehicle's (1) field by the original's offset (the port's structures are laid out for 64 bits).
PROBE void probe_bs_poke(int32_t kind, int32_t index, int32_t offset, int32_t value, int32_t) {
  float f;
  std::memcpy(&f, &value, 4);
  if (kind == 0) {
    LogMech* m = mechAt(index);
    switch (offset) {
      case 0x84: m->field84 = value; break;
      case 0xb4: m->pilot = value; break;
      case 0x24: m->curTonnage = f; break;
      case 0x240: m->condition = f; break;
      case 0xac: m->freeTonnage = f; break;
      case 0xb0: m->weaponTonnage = f; break;
      case 0x78: m->deployed = value; break;
      default: m->part[offset - 0xc8] = uint8_t(value); break;
    }
  } else {
    LogVehicle* v = vehicleAt(index);
    if (offset == 0x84) v->field84 = value;
    if (offset == 0x24) v->curTonnage = f;
    if (offset == 0x78) v->deployed = value;
  }
}

// A briefing box for a mech (index) or a vehicle (index), kept in the mech's or vehicle's +0x90.
PROBE void probe_bs_box(int32_t mech, int32_t vehicle) {
  auto* box = new BriefingBox;
  LogMech* m = mech >= 0 ? mechAt(mech) : nullptr;
  LogVehicle* v = vehicle >= 0 ? vehicleAt(vehicle) : nullptr;
  box->init(m, v);
  (m != nullptr ? m->briefingBox : v->briefingBox) = box;
  bsBoxes.push_back(box);
}

// A block for a mech or a vehicle in the screen (owner 0) or the mech pane (1) at (x, y).
PROBE void probe_bs_block(int32_t mech, int32_t vehicle, int32_t owner, int32_t x, int32_t y) {
  auto* block = new MechBriefBlock;
  lObject* parent = owner == 0 ? static_cast<lObject*>(bsScreen) : static_cast<lObject*>(bsPane);
  if (mech >= 0)
    block->init(mechAt(mech), parent, x, y);
  else
    block->init(vehicleAt(vehicle), parent, x, y);
}

// An event to the block of mech m (or vehicle v).
PROBE void probe_bs_event(int32_t mech, int32_t vehicle, int32_t type, int32_t x, int32_t y, int32_t key) {
  aEvent e;
  e.type = type, e.x = x, e.y = y, e.key = uint8_t(key);
  aObject* block = mech >= 0 ? static_cast<aObject*>(static_cast<MechBriefBlock*>(mechAt(mech)->field24c))
                             : static_cast<aObject*>(static_cast<MechBriefBlock*>(vehicleAt(vehicle)->field0c8));
  block->handleEvent(&e);
}

// The box of mech m (or vehicle v): 0 drawBackground, 1 draw, 2 handleEvent (type, x, y).
PROBE void probe_bs_boxcall(int32_t mech, int32_t vehicle, int32_t call, int32_t type, int32_t x, int32_t y) {
  auto* box = static_cast<BriefingBox*>(mech >= 0 ? mechAt(mech)->briefingBox : vehicleAt(vehicle)->briefingBox);
  if (call == 0) box->drawBackground();
  if (call == 1) box->draw();
  if (call == 2) {
    aEvent e;
    e.type = type, e.x = x, e.y = y;
    box->handleEvent(&e);
  }
}

PROBE int32_t probe_bs_log(int32_t* out, int32_t cap, int32_t clear) {
  const auto n = int32_t(bsLog.size());
  for (int32_t i = 0; i < n && i < cap; ++i) out[i] = bsLog[size_t(i)];
  if (clear) bsLog.clear();
  return n;
}

// The state: the drag globals, the tonnages, the slots, the drag icon, the screen's and pane's children; per mech and
// vehicle the flags and where its blocks are; per pilot the deployed flag.
PROBE int32_t probe_bs_dump(int32_t* out, int32_t cap) {
  std::vector<int32_t> v;
  for (int32_t x : {mechBriefDrag.dragging, mechBriefDrag.pressed, mechBriefDrag.dragX, mechBriefDrag.dragY,
                    mechBriefDrag.fromSlot, curDeployTonnage, maxDeployTonnage})
    v.push_back(x);
  for (int32_t i = 0; i < 12; ++i) v.push_back(logFields.deployedMech[i][0]), v.push_back(logFields.deployedMech[i][1]);
  v.push_back(logFields.dragIcon != nullptr);
  if (logFields.dragIcon != nullptr) {
    v.push_back(logFields.dragIcon->x()), v.push_back(logFields.dragIcon->y());
    v.push_back(parentKind(logFields.dragIcon->parent));
  }
  v.push_back(bsScreen->shownBox != nullptr);
  v.push_back(bsScreen->numberOfChildren());
  v.push_back(bsPane->numberOfChildren());
  auto block = [&](aObject* b) {
    v.push_back(b != nullptr);
    if (b != nullptr) v.push_back(parentKind(b->parent)), v.push_back(b->x()), v.push_back(b->y());
  };
  for (LogMech* m = logFields.mechsB->head; m != nullptr; m = m->next) {
    v.push_back(m->deployed), v.push_back(m->briefingBox != nullptr);
    block(static_cast<MechBriefBlock*>(m->field24c));
  }
  for (LogVehicle* x = logFields.vehiclesB->head; x != nullptr; x = x->next) {
    v.push_back(x->deployed), v.push_back(x->briefingBox != nullptr);
    block(static_cast<MechBriefBlock*>(x->field0c8));
  }
  for (LogWarrior* w = logFields.warriorsB->head; w != nullptr; w = w->next) v.push_back(w->deployed);
  const auto n = int32_t(v.size());
  for (int32_t i = 0; i < n && i < cap; ++i) out[i] = v[size_t(i)];
  return n;
}

// The screen's pixels (0), the drag icon's (1); how many bytes (-1: none).
PROBE int32_t probe_bs_pixels(int32_t which, uint8_t* out) {
  aPort* port = which == 0 ? static_cast<aPort*>(bsScreen->lport())
                           : logFields.dragIcon != nullptr ? static_cast<aPort*>(logFields.dragIcon->lport()) : nullptr;
  if (port == nullptr || port->bitmap() == nullptr || port->bitmap()->buffer == nullptr) return -1;
  const int32_t n = port->width() * port->height();
  std::memcpy(out, port->bitmap()->buffer, size_t(n));
  return n;
}

// Whether a drag of mech i from the pane is refused (the dialog's cases) or runs past what the original can do: 0 no, 1 an
// item of form 4 is hit, 2 a part byte is 0, 3 no item of form 4 (the original reads address 0x38).
PROBE int32_t probe_bs_refusal(int32_t mech) {
  LogMech* m = mechAt(mech);
  LogInventoryItem* item = m->inventory->head;
  while (item != nullptr && MasterComponentList[item->masterId].form != 4) item = item->next;
  if (item == nullptr) return 3;
  if (item->stats->hit != 0) return 1;
  for (int32_t off : {0x101, 0x103, 0x105, 0x107, 0x109, 0x10b, 0x10d, 0x10f})
    if (m->part[off - 0xc8] == 0) return 2;
  return 0;
}

LogWarrior* warriorAtIndex(int32_t i) {
  LogWarrior* w = logFields.warriorsB != nullptr ? logFields.warriorsB->head : nullptr;
  for (; i > 0 && w != nullptr; --i) w = w->next;
  return w;
}

// Warrior i's health (what 0: the float's bits), picture (1: pane0.tga) and callsign (2: value picks the text); a mech's
// warrior (3: mech i, warrior value; -1 none) and name (4: vehicle i's name, value picks the text).
PROBE void probe_bs_warrior(int32_t what, int32_t i, int32_t value) {
  static const char* texts[] = {"Ace", "Bear", "Cat", "Zed", "Fox", "Z"};
  if (what == 0) std::memcpy(&warriorAtIndex(i)->health, &value, 4);
  if (what == 1) warriorAtIndex(i)->picture = const_cast<char*>("pane0.tga");
  if (what == 2) warriorAtIndex(i)->callsign = const_cast<char*>(texts[value % 6]);
  if (what == 3) mechAt(i)->warrior = value < 0 ? nullptr : warriorAtIndex(value);
  if (what == 4) vehicleAt(i)->name = const_cast<char*>(texts[value % 6]);
}

PROBE void probe_bs_free() {
  auto drop = [](aObject* o) {
    if (o == nullptr) return;
    if (o->parent != nullptr) o->parent->removeChild(o);
    delete o;
  };
  for (LogMech* m = logFields.mechsB->head; m != nullptr; m = m->next) {
    drop(static_cast<MechBriefBlock*>(m->field24c));
    m->field24c = nullptr;
    drop(static_cast<BriefingBox*>(m->briefingBox));
    m->briefingBox = nullptr;
  }
  for (LogVehicle* v = logFields.vehiclesB->head; v != nullptr; v = v->next) {
    drop(static_cast<MechBriefBlock*>(v->field0c8));
    v->field0c8 = nullptr;
    drop(static_cast<BriefingBox*>(v->briefingBox));
    v->briefingBox = nullptr;
  }
  bsScreen->shownBox = nullptr;
}

PROBE int32_t probe_bs_kids() { return bsScreen->numberOfChildren() * 100 + bsPane->numberOfChildren(); }

// A new content port for the scroll pane of mech i's briefing box (the repair block's setInventory makes it in the game).
PROBE void probe_bs_content(int32_t mech, int32_t w, int32_t h, const uint8_t* pixels) {
  auto* box = static_cast<BriefingBox*>(mechAt(mech)->briefingBox);
  auto* port = new lPort;
  port->init(w, h, -1);
  std::memcpy(port->bitmap()->buffer, pixels, size_t(w) * size_t(h));
  box->pane->setDisplayPort(port, 1, 0);
}

// Logistics::init's fade table (0x00794738): 256 bytes the shading maps the colors through.
PROBE void probe_bs_fade(const uint8_t* table) {
  static uint8_t kept[256];
  std::memcpy(kept, table, 256);
  logisticFadeTable = kept;
}

// The mech pane's full port (width, height) and its children.
PROBE void probe_bs_paneinfo(int32_t* out) {
  lPort* full = bsPane->fullPort;
  out[0] = full != nullptr ? full->width() : -1;
  out[1] = full != nullptr ? full->height() : -1;
  out[2] = bsPane->numberOfChildren();
  out[3] = int32_t(bsPane->scrollPos * 1000);
}
