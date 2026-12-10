// The inventory list's probe (tests/differential/test_logistics_inventory.py, MC1-234): a component table, lists made on
// the logistics heap, and the calls on them, with the list's state dumped as numbers.
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

#include "Lib/Heap.h"
#include "Object/cmponent.h"
#include "Object/objtype.h"
#include "logistics/loggen.h"
#include "logistics/logistics.h"

#define PROBE extern "C" __attribute__((visibility("default")))

namespace {
std::vector<InventoryList*> invLists;
std::vector<LogInventoryStat*> invStats;
std::vector<MasterComponent> invMasters;
std::vector<uint32_t> invIds;

void put(std::vector<int32_t>& out, int32_t v) { out.push_back(v); }
void putText(std::vector<int32_t>& out, const char* s, size_t max) {
  for (size_t i = 0; i < max && s[i] != 0; ++i) out.push_back(uint8_t(s[i]));
  out.push_back(-1);
}

void dumpList(InventoryList* list, std::vector<int32_t>& out) {
  put(out, list->count);
  put(out, list->statCounter);
  for (LogInventoryItem* item = list->head; item != nullptr; item = item->next) {
    put(out, item->masterId);
    put(out, item->count);
    put(out, item->field04);
    put(out, item->field08);
    put(out, item->field30);
    putText(out, item->name, 0x1d);
    put(out, item->description != nullptr);
    if (item->description != nullptr) putText(out, item->description, 0x400);
    put(out, item->purchase != nullptr ? item->purchase->index : -7);
    put(out, item->inventory != nullptr ? item->inventory->index : -7);
    int32_t stats = 0;
    for (LogInventoryStat* s = item->stats; s != nullptr; s = s->next) ++stats;
    put(out, stats);
    for (LogInventoryStat* s = item->stats; s != nullptr; s = s->next) {
      put(out, s->id);
      put(out, s->hit);
      put(out, s->field04);
      put(out, s->field0c);
      put(out, s->field0e);
      put(out, s->field10);
      put(out, s->location);
      put(out, int32_t(s->field14));
    }
  }
}
int32_t item_position(InventoryList* list, int32_t index) {
  LogInventoryItem* item = list->getItemInfo(index);
  return item != nullptr && item->inventory != nullptr ? item->inventory->position : -7;
}
}  // namespace

// masters: n * 4 ints (masterID, form, type, 0); ranges: n floats (the long range); names: n * 30 bytes.
PROBE void probe_inv_setup(int32_t n, const int32_t* masters, const float* ranges, const char* names, int32_t idCount,
                           const uint32_t* idTable, const int32_t* values, const char* path, const char* desc) {
  invMasters.assign(size_t(n), MasterComponent());
  for (int32_t i = 0; i < n; ++i) {
    MasterComponent& mc = invMasters[size_t(i)];
    std::memset(&mc, 0, sizeof mc);
    mc.masterID = masters[i * 4];
    mc.form = masters[i * 4 + 1];
    mc.weapon.type = int16_t(masters[i * 4 + 2]);
    mc.weapon.range[3] = ranges[i];
    std::memcpy(mc.name, names + i * 30, 30);
  }
  MasterComponentList = invMasters.data();
  NumMasterComponents = n;
  invIds.assign(idTable, idTable + idCount);
  logFields.idCount = idCount;
  logFields.idTable = invIds.data();
  for (int32_t i = 0; i < 0x100; ++i) logFields.itemValue[i] = values[i];
  std::strcpy(objectPath, path);
  std::strcpy(objectDesc, desc);
  inventoryHooks.initPurchaseBlock = nullptr;
  inventoryHooks.initInventoryBlock = nullptr;
}

PROBE int32_t probe_inv_new() {
  auto* list = new InventoryList;
  invLists.push_back(list);
  return int32_t(invLists.size()) - 1;
}

PROBE int32_t probe_inv_dump(int32_t h, int32_t* out, int32_t room) {
  std::vector<int32_t> v;
  dumpList(invLists[size_t(h)], v);
  if (int32_t(v.size()) > room) return -int32_t(v.size());
  std::memcpy(out, v.data(), v.size() * 4);
  return int32_t(v.size());
}

// The calls. Returns the result; `out` takes arrays and text (the first int32 the length).
PROBE int32_t probe_inv_op(int32_t h, int32_t op, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f,
                           int32_t g, int32_t* out) {
  InventoryList* list = invLists[size_t(h)];
  switch (op) {
    case 0:
      invStats.push_back(list->createStat(uint8_t(a), uint8_t(b), c, uint8_t(d), int16_t(e), int16_t(f), uint8_t(g)));
      return int32_t(invStats.size()) - 1;
    case 1: return list->addItem(uint8_t(a), invStats[size_t(b)], c);
    case 2: return list->removeItem(uint8_t(a), b);
    case 3: {
      LogInventoryItem* item = list->getItemStatIndex(a);
      return item != nullptr ? item->masterId : -1;
    }
    case 4: return list->getItemStatID(uint8_t(a), b);
    case 5: return list->getIndexFromMasterID(uint8_t(a));
    case 6: return list->getMasterIDFromIndex(a);
    case 7: return list->getMasterID(uint8_t(a));
    case 8: return list->getFacing(uint8_t(a));
    case 9: return list->getAmount(uint8_t(a));
    case 10: {
      char* name = list->getItemName(uint8_t(a));
      if (name == nullptr) return -1;
      int32_t n = 0;
      while (n < 0x1d && name[n] != 0) {
        out[n] = uint8_t(name[n]);
        ++n;
      }
      return n;
    }
    case 11: return list->getItemCount(uint8_t(a));
    case 12: return list->hitItem(uint8_t(a), uint8_t(b));
    case 13: return list->setStatLoc(uint8_t(a), b);
    case 14: list->addCountToItem(a, b); return 0;
    case 15: return list->getBinaryData(nullptr);
    case 16: {
      std::vector<uint8_t> buffer(size_t(a), 0);
      const int32_t r = list->getBinaryData(buffer.data());
      std::memcpy(out, buffer.data(), buffer.size());
      return r;
    }
    case 17:
    case 18: {
      int32_t* sorted = op == 17 ? list->sortRange() : list->sortName();
      for (int32_t i = 0; i < a; ++i) out[i] = sorted[i];
      ::operator delete(sorted);
      return a;
    }
    case 19: list->loadDescription(a, b != 0 ? list->getItemInfo(a) : nullptr); return 0;
    case 20: {
      LogInventoryItem* item = list->getItemInfo(a);
      return item != nullptr ? item->masterId : -1;
    }
    case 21: return item_position(list, a);
    case 30: list->destroy(); return 0;
    case 31: delete list; invLists[size_t(h)] = nullptr; return 0;
    default: return -99;
  }
}

// --- the lab's lists, drawing and drag icon (tests/differential/test_logistics_lab.py) ---
#include <cmath>

#include "Object/mover.h"
#include "Vfx/canvas.h"
#include "Vfx/vfx.h"
#include "gui/aport.h"

namespace {
struct LabWorld {
  std::vector<LogMech*> mechs;
  std::vector<LogVehicle*> vehicles;
  std::vector<LogWarrior*> warriors;
  std::vector<LogInvBlock*> blocks;
  std::vector<int32_t> repairIds;  // a mech's repair block: its number
  std::vector<std::vector<uint8_t>> repairBlocks;
  LogMechList mechList[2] = {};
  LogVehicleList vehicleList[2] = {};
  LogWarriorList warriorList[2] = {};
  std::vector<std::vector<uint8_t>> names;
  std::vector<int32_t> log;
} lab;

int32_t mechNumber(const LogMech* m) {
  for (size_t i = 0; i < lab.mechs.size(); ++i)
    if (lab.mechs[i] == m) return int32_t(i);
  return -1;
}

void freeWorld() {
  for (auto* m : lab.mechs) delete m;
  for (auto* v : lab.vehicles) delete v;
  for (auto* w : lab.warriors) delete w;
  for (auto* b : lab.blocks) delete b;
  lab.mechs.clear(), lab.vehicles.clear(), lab.warriors.clear(), lab.blocks.clear();
  lab.repairBlocks.clear();
  lab.names.clear();
  lab.log.clear();
  lab.mechList[0] = lab.mechList[1] = {};
  lab.vehicleList[0] = lab.vehicleList[1] = {};
  lab.warriorList[0] = lab.warriorList[1] = {};
}

int32_t labMechCount(LogMechList* list) { return list->count; }
void labMechInfo(LogMechList* list, int32_t index, LogMech** out) {
  *out = nullptr;
  if (index < list->count) {
    LogMech* m = list->head;
    for (; index > 0; --index) m = m->next;
    *out = m;
  }
}
void labWarriorInfo(LogWarriorList* list, int32_t index, LogWarrior** out) {
  *out = nullptr;
  if (index < list->count) {
    LogWarrior* w = list->head;
    for (; index > 0; --index) w = w->next;
    *out = w;
  }
}
int32_t repairNumber(void* repair) {
  for (size_t i = 0; i < lab.repairBlocks.size(); ++i)
    if (lab.repairBlocks[i].data() == repair) return int32_t(i);
  return -1;
}
void labPilotStats(void* repair, lPort*) { lab.log.push_back(1), lab.log.push_back(repairNumber(repair)); }
void labPilotHealth(void* repair, lPort*) { lab.log.push_back(2), lab.log.push_back(repairNumber(repair)); }
void labClearPilot(void* repair) { lab.log.push_back(3), lab.log.push_back(repairNumber(repair)); }
void labCalc(LogMech* mech) { lab.log.push_back(4), lab.log.push_back(mechNumber(mech)); }
}  // namespace

// The world: nMechs, nVehicles, nWarriors, then each mech (id, type, field30, deployed, field78, required, pilot, sortKey,
// list, block index, 0x50 part bytes), each vehicle (id, type, tonnage bits, field30, deployed, field78, required, list,
// block index, 0x20 part bytes), each warrior (rank, name, field8c, list, block index, 16 skills).
// names: the strings by number (NUL-separated).
PROBE void probe_lab_world(const int32_t* n, const char* names, int32_t nameBytes) {
  freeWorld();
  size_t at = 0;
  lab.names.clear();
  for (int32_t i = 0; i < nameBytes;) {
    const size_t len = std::strlen(names + i) + 1;
    lab.names.emplace_back(reinterpret_cast<const uint8_t*>(names + i), reinterpret_cast<const uint8_t*>(names + i) + len);
    i += int32_t(len);
  }
  const int32_t nm = n[0], nv = n[1], nw = n[2];
  at = 3;
  LogMech* tailMech[2] = {nullptr, nullptr};
  for (int32_t i = 0; i < nm; ++i) {
    auto* m = new LogMech();
    std::memset(m, 0, sizeof *m);
    const int32_t* v = n + at;
    m->id = v[0], m->type = v[1], m->field30 = v[2], m->deployed = v[3], m->field78 = v[4], m->required = v[5];
    m->pilot = v[6], m->sortKey = v[7];
    const int32_t list = v[8];
    auto* block = new LogInvBlock();
    block->index = v[9];
    block->mech = nullptr;
    lab.blocks.push_back(block);
    m->block = block;
    for (int32_t k = 0; k < 0x50; ++k) m->part[k] = uint8_t(v[10 + k]);
    lab.repairBlocks.emplace_back(16, uint8_t(0));
    m->repairBlock = lab.repairBlocks.back().data();
    m->next = nullptr;
    (tailMech[list] != nullptr ? tailMech[list]->next : lab.mechList[list].head) = m;
    tailMech[list] = m;
    ++lab.mechList[list].count;
    lab.mechs.push_back(m);
    at += 10 + 0x50;
  }
  LogVehicle* tailVehicle[2] = {nullptr, nullptr};
  for (int32_t i = 0; i < nv; ++i) {
    auto* m = new LogVehicle();
    std::memset(m, 0, sizeof *m);
    const int32_t* v = n + at;
    m->id = v[0], m->type = v[1];
    std::memcpy(&m->tonnage, &v[2], 4);
    m->field30 = v[3], m->deployed = v[4], m->field78 = v[5], m->required = v[6];
    const int32_t list = v[7];
    auto* block = new LogInvBlock();
    block->index = v[8];
    block->mech = nullptr;
    lab.blocks.push_back(block);
    m->block = block;
    for (int32_t k = 0; k < 0x20; ++k) m->part[k] = uint8_t(v[9 + k]);
    (tailVehicle[list] != nullptr ? tailVehicle[list]->next : lab.vehicleList[list].head) = m;
    tailVehicle[list] = m;
    ++lab.vehicleList[list].count;
    lab.vehicles.push_back(m);
    at += 9 + 0x20;
  }
  LogWarrior* tailWarrior[2] = {nullptr, nullptr};
  for (int32_t i = 0; i < nw; ++i) {
    auto* w = new LogWarrior();
    std::memset(w, 0, sizeof *w);
    const int32_t* v = n + at;
    w->rank = v[0];
    w->name = lab.names[size_t(v[1])].data();
    w->field8c = v[2];
    const int32_t list = v[3];
    auto* block = new LogInvBlock();
    block->index = v[4];
    block->mech = nullptr;
    lab.blocks.push_back(block);
    w->block = block;
    for (int32_t k = 0; k < 16; ++k) w->skills[k] = int8_t(v[5 + k]);
    (tailWarrior[list] != nullptr ? tailWarrior[list]->next : lab.warriorList[list].head) = w;
    tailWarrior[list] = w;
    ++lab.warriorList[list].count;
    lab.warriors.push_back(w);
    at += 5 + 16;
  }
  logFields.warriorsA = &lab.warriorList[0];
  logFields.warriorsB = &lab.warriorList[1];
  logFields.mechsA = &lab.mechList[0];
  logFields.mechsB = &lab.mechList[1];
  logFields.vehiclesA = &lab.vehicleList[0];
  logFields.vehiclesB = &lab.vehicleList[1];
  logisticsHooks.mechCount = labMechCount;
  logisticsHooks.mechInfo = labMechInfo;
  logisticsHooks.warriorInfo = labWarriorInfo;
  logisticsHooks.setPilotStats = labPilotStats;
  logisticsHooks.setPilotHealth = labPilotHealth;
  logisticsHooks.clearPilot = labClearPilot;
  logisticsHooks.calcPilotModifier = labCalc;
}

// The state: each list's node numbers and counts, each node's changing fields, and the hooks' log.
PROBE int32_t probe_lab_dump(int32_t* out, int32_t room) {
  std::vector<int32_t> v;
  auto warriorNumber = [](const LogWarrior* w) {
    for (size_t i = 0; i < lab.warriors.size(); ++i)
      if (lab.warriors[i] == w) return int32_t(i);
    return int32_t(-1);
  };
  for (int32_t l = 0; l < 2; ++l) {
    v.push_back(lab.mechList[l].count);
    for (LogMech* m = lab.mechList[l].head; m != nullptr && v.size() < 4000; m = m->next) v.push_back(mechNumber(m));
    v.push_back(-1);
    v.push_back(lab.vehicleList[l].count);
    for (LogVehicle* m = lab.vehicleList[l].head; m != nullptr && v.size() < 4000; m = m->next) {
      for (size_t i = 0; i < lab.vehicles.size(); ++i)
        if (lab.vehicles[i] == m) v.push_back(int32_t(i));
    }
    v.push_back(-1);
    v.push_back(lab.warriorList[l].count);
    for (LogWarrior* w = lab.warriorList[l].head; w != nullptr && v.size() < 4000; w = w->next) v.push_back(warriorNumber(w));
    v.push_back(-1);
  }
  for (LogMech* m : lab.mechs) v.push_back(m->pilot), v.push_back(m->block->index);
  for (LogVehicle* m : lab.vehicles) v.push_back(m->block->index);
  for (LogWarrior* w : lab.warriors) {
    v.push_back(w->block->index);
    v.push_back(mechNumber(static_cast<LogMech*>(w->block->mech)));
  }
  v.push_back(-2);
  v.insert(v.end(), lab.log.begin(), lab.log.end());
  lab.log.clear();
  if (int32_t(v.size()) > room) return -int32_t(v.size());
  std::memcpy(out, v.data(), v.size() * 4);
  return int32_t(v.size());
}

PROBE int32_t probe_lab_op(int32_t op, int32_t a, int32_t b, int32_t c) {
  Logistics logistics;
  switch (op) {
    case 0: logistics.setPilot(a, b); return 0;
    case 1: logistics.reorderMechs(); return 0;
    case 2: logistics.reorderVehicles(); return 0;
    case 3: logistics.reorderWarriors(); return 0;
    case 4: logistics.shiftPilots(a, b); return 0;
    case 5: return logistics.requiredAssigned();
    case 6: logFields.requiredAssigned = a; return 0;
    case 7: logistics.addReorderPilotIndexes(logFields.mechsA->head); return 0;
    case 8: logistics.removeReorderPilotIndexes(logFields.mechsA->head, a); return 0;
    default: return -99;
  }
}

// The drawing: ports, shape tables, the recolor.
namespace {
std::vector<lPort*> labPorts;
std::vector<std::vector<uint8_t>> labTables(48);
sprites::TableHold labHolds[48];
}  // namespace

PROBE int32_t probe_lab_port(int32_t w, int32_t h, const uint8_t* pixels) {
  auto* port = new lPort;
  port->init(w, h, 1);
  std::memcpy(port->frame()->window->buffer, pixels, size_t(w) * size_t(h));
  labPorts.push_back(port);
  return int32_t(labPorts.size()) - 1;
}
PROBE int32_t probe_lab_port_read(int32_t p, uint8_t* out, int32_t room) {
  lPort* port = labPorts[size_t(p)];
  const int32_t n = port->width() * port->height();
  if (n > room) return -n;
  std::memcpy(out, port->frame()->window->buffer, size_t(n));
  return n;
}
PROBE void probe_lab_shapes(int32_t kind, int32_t index, const uint8_t* data, int32_t size) {
  const size_t slot = size_t(kind * 24 + index);
  labHolds[slot].release();
  labTables[slot].assign(data, data + size);
  labHolds[slot].hold(labTables[slot].data(), labTables[slot].size());
  (kind == 0 ? logFields.mechShapes : logFields.vehicleShapes)[index] = labTables[slot].data();
}
PROBE void probe_lab_skill_range(float lo, float hi) {
  MinPilotSkill = lo;
  MaxPilotSkill = hi;
}
PROBE int32_t probe_lab_draw(int32_t op, int32_t port, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f, int32_t g,
                             const uint8_t* table) {
  Logistics logistics;
  lPort* target = labPorts[size_t(port)];
  switch (op) {
    case 0: logistics.darken(a, table, target); return 0;
    case 1: logistics.drawPilotSkillBar(a, b, c, d, e, f, target); return 0;
    case 2: logistics.drawPilotSkillBar(lab.warriors[size_t(a)], b, c, d, e, f, g, target); return 0;
    case 3: logistics.drawMechBodyLoc(lab.mechs[size_t(a)], b, target, c, d); return 0;
    case 4: logistics.drawVehicleBodyLoc(lab.vehicles[size_t(a)], b, target, c, d); return 0;
    default: return -99;
  }
}
