// The probe's pilots (MC1-96): MechWarrior made in systemHeap, its fields set and read in the original's layout
// (0x1e5c bytes), its functions called by number, and the hooks to its parts 2 and 3 logged. For
// tests/differential/warrior.py (test_mover, test_mover_paths, test_move, test_warrior).
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

#include "Lib/Heap.h"
#include "Object/mover.h"
#include "Object/warrior.h"
#include "ai/move.h"

#define PROBE extern "C" __attribute__((visibility("default")))

extern "C" void probe_go_log_entry(const uint64_t* words, int32_t n);

namespace {

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
// The original's runs of plain data between its pointers are the port's, byte for byte (the port's pointers are
// wider, so each run starts at its own member).
#define RUN(from, last, a, b) static_assert(offsetof(MechWarrior, last) - offsetof(MechWarrior, from) == (b) - (a))
RUN(field18, notMineYet, 0x018, 0x05c);
RUN(alignment, field468, 0x068, 0x468);
RUN(curTacOrder.id, curTacOrder.field118, 0x94c, 0xa64);
RUN(curTacOrder.field120, curTacOrder.field134, 0xa6c, 0xa80);
RUN(fielda84, fieldd8c, 0xa84, 0xd8c);
RUN(moveOrders.time, moveOrders.goalType, 0xd90, 0xda4);
RUN(moveOrders.goalObjectPosition, moveOrders.pad_1daa, 0xdac, 0x1daa);
RUN(moveOrders.timeOfLastStep, moveOrders.run, 0x1db4, 0x1dd0);
RUN(attackOrders, field1e3c, 0x1dd4, 0x1e3c);
RUN(debugFlag, field1e48, 0x1e44, 0x1e48);
RUN(oldPilot, field1e58, 0x1e50, 0x1e58);
#undef RUN
#pragma clang diagnostic pop

constexpr int32_t SIZE = 0x1e5c;
static_assert(sizeof(GlobalPathStep) == 0x30, "a long-range step is copied whole");

// A run of the original's layout: its offset and length (4 for a pointer), and where it starts in the port's.
struct Run {
  int32_t off;
  int32_t len;
  bool pointer;
  void* (*at)(MechWarrior*);
};
#define DATA(a, b, member) Run{a, (b) - (a), false, [](MechWarrior* p) -> void* { return &p->member; }}
#define PTR(a, member) Run{a, 4, true, [](MechWarrior* p) -> void* { return &p->member; }}
#define ORDER(base, t)                                                                               \
  DATA(base, (base) + 0x11c, t.id), PTR((base) + 0x11c, t.target), DATA((base) + 0x120, (base) + 0x138, t.field120)
const Run RUNS[] = {
    PTR(0x000, name), PTR(0x004, callsign), PTR(0x008, photo), PTR(0x00c, videoName), PTR(0x010, audioName),
    PTR(0x014, brainName), DATA(0x018, 0x060, field18), PTR(0x060, team), PTR(0x064, vehicle),
    DATA(0x068, 0x46c, alignment), ORDER(0x46c, tacOrder[0]), ORDER(0x5a4, tacOrder[1]), ORDER(0x6dc, tacOrder[2]),
    ORDER(0x814, lastTacOrder), ORDER(0x94c, curTacOrder), DATA(0xa84, 0xd90, fielda84),
    DATA(0xd90, 0xda8, moveOrders.time), PTR(0xda8, moveOrders.goalObject),
    DATA(0xdac, 0x1dac, moveOrders.goalObjectPosition), PTR(0x1dac, moveOrders.path[0]),
    PTR(0x1db0, moveOrders.path[1]), DATA(0x1db4, 0x1dd4, moveOrders.timeOfLastStep),
    DATA(0x1dd4, 0x1e40, attackOrders), PTR(0x1e40, pathRequest), DATA(0x1e44, 0x1e4c, debugFlag),
    PTR(0x1e4c, radio), DATA(0x1e50, 0x1e5c, oldPilot),
};
#undef DATA
#undef PTR
#undef ORDER

uint64_t w(const void* p) { return reinterpret_cast<uint64_t>(p); }
uint64_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
float fl(uint64_t v) {
  float f;
  const uint32_t u = uint32_t(v);
  std::memcpy(&f, &u, 4);
  return f;
}
void log(std::initializer_list<uint64_t> words) {
  std::vector<uint64_t> v(words);
  probe_go_log_entry(v.data(), int32_t(v.size()));
}

// The test's answers for the hooks that answer: each pilot's last target and queued order (0 none).
std::map<MechWarrior*, GameObject*> lastTargets;
struct Queued {
  int32_t answer = 1;
  int32_t code = 0;
  vector_3d point{};
};
std::map<MechWarrior*, Queued> queued;
// The long-range map's stand-ins (MC1-72's): the route calcPath answers (its steps, then -1 or the count), each
// area's closed flag and type, each door's open flag, the door cell's world point; the vehicle's long-way path.
std::vector<GlobalPathStep> route;
int32_t routeAnswer = 0;
std::vector<int32_t> areaClosedTable, areaTypeTable, doorOpenTable;
vector_3d doorPoint{};
int32_t stepPathAnswer = 0;
vector_3d stepPathGoal{};
int32_t stepPathCell[2] = {};

int32_t tableAt(const std::vector<int32_t>& t, int32_t i) {
  return i >= 0 && size_t(i) < t.size() ? t[size_t(i)] : 0;
}

}  // namespace

// ---- Made and let go

// A pilot as `new MechWarrior` makes it (its block in systemHeap), not yet init'd.
PROBE MechWarrior* probe_mw_new() { return new MechWarrior; }
PROBE void probe_mw_delete(MechWarrior* p) { delete p; }
// Its block's 32-bit address in systemHeap.
PROBE uint32_t probe_mw_block(const MechWarrior* p) { return heapObjectAddress(systemHeap, p); }
PROBE int32_t probe_mw_size() { return SIZE; }
// The runs: offsets, lengths and pointer flags (the test's copy of the layout). The count.
PROBE int32_t probe_mw_layout(int32_t* offs, int32_t* lens, int32_t* pointers) {
  int32_t n = 0;
  for (const Run& r : RUNS) offs[n] = r.off, lens[n] = r.len, pointers[n] = r.pointer ? 1 : 0, ++n;
  return n;
}

// The pilot's image in the original's layout (SIZE bytes); its pointers apart, in the runs' order (18).
PROBE void probe_mw_set(MechWarrior* p, const uint8_t* img, const uint64_t* ptrs) {
  int32_t k = 0;
  for (const Run& r : RUNS) {
    if (r.pointer)
      std::memcpy(r.at(p), &ptrs[k++], sizeof(void*));
    else
      std::memcpy(r.at(p), img + r.off, size_t(r.len));
  }
}
PROBE void probe_mw_get(MechWarrior* p, uint8_t* img, uint64_t* ptrs) {
  std::memset(img, 0, SIZE);
  int32_t k = 0;
  for (const Run& r : RUNS) {
    if (r.pointer) {
      ptrs[k] = 0;
      std::memcpy(&ptrs[k++], r.at(p), sizeof(void*));
    } else {
      std::memcpy(img + r.off, r.at(p), size_t(r.len));
    }
  }
}

// ---- The functions, by number. a: the arguments (floats as their bits, pointers as the port's); out[0] the
// answer (a float's bits), out[1..3] a vector answered or written.
PROBE void probe_mw_call(MechWarrior* p, int32_t fn, const uint64_t* a, uint64_t* out) {
  out[0] = out[1] = out[2] = out[3] = 0;
  const auto vec = [&](int32_t i) { return vector_3d{fl(a[i]), fl(a[i + 1]), fl(a[i + 2])}; };
  const auto put = [&](const vector_3d& v) { out[1] = bits(v.x), out[2] = bits(v.y), out[3] = bits(v.z); };
  switch (fn) {
    case 0: p->lobotomy(); break;
    case 1: p->init(); break;
    case 2: out[0] = uint32_t(p->init(reinterpret_cast<FitIniFile*>(a[0]))); break;
    case 3: p->destroy(); break;
    case 4: out[0] = w(p->getGroup()); break;
    case 5: out[0] = w(p->getPoint()); break;
    case 6: out[0] = uint32_t(p->onHomeTeam()); break;
    case 7: out[0] = uint32_t(p->underHomeCommand()); break;
    case 8: p->setTeam(reinterpret_cast<Team*>(a[0])); break;
    case 9: p->setVehicle(reinterpret_cast<GameObject*>(a[0])); break;
    case 10: out[0] = uint32_t(p->getVehicleStatus()); break;
    case 11: {
      vector_3d v = vec(0);
      out[0] = uint32_t(p->isJumping(a[3] != 0 ? &v : nullptr));
      put(v);
      break;
    }
    case 12: p->clearMoveOrders(); break;
    case 13: {
      vector_3d v = vec(1);
      out[0] = uint32_t(p->setMoveGoal(int32_t(a[0]), a[5] != 0 ? &v : nullptr, reinterpret_cast<GameObject*>(a[4])));
      break;
    }
    case 14: p->pausePath(); break;
    case 15: p->resumePath(); break;
    case 16: p->rethinkPath(uint32_t(a[0])); break;
    case 17: out[0] = bits(p->getMoveDistanceLeft()); break;
    case 18: out[0] = w(p->getMovePath()); break;
    case 19: p->setMoveWayPath(reinterpret_cast<MoveWayPath*>(a[0]), int32_t(a[1])); break;
    case 20: p->addMoveWayPoint(vec(0), int32_t(a[3])); break;
    case 21: p->setMoveGlobalPath(reinterpret_cast<GlobalPathStep*>(a[0]), int32_t(a[1])); break;
    case 22: p->requestMovePath(int32_t(a[0]), uint32_t(a[1]), int32_t(a[2])); break;
    case 23: out[0] = uint32_t(p->calcMovePath(int32_t(a[0]), uint32_t(a[1]), int32_t(a[2]))); break;
    case 24: {
      vector_3d v = vec(0);
      out[0] = uint32_t(p->getNextWayPoint(v, int32_t(a[3])));
      put(v);
      break;
    }
    case 25: put(p->calcWithdrawGoal(fl(a[0]))); break;
    case 26: out[0] = uint32_t(p->movingOverBlownBridge()); break;
    case 27: p->setMoveSpeedType(int32_t(a[0])); break;
    case 28: p->setMoveSpeedVelocity(fl(a[0])); break;
    case 29: out[0] = w(p->getVehicle()); break;
    default: break;
  }
}
// vectorOffset(from, to, reverse).
PROBE void probe_mw_vector_offset(const float* from, const float* to, int32_t reverse, float* out) {
  const vector_3d v = vectorOffset({from[0], from[1], from[2]}, {to[0], to[1], to[2]}, reverse);
  out[0] = v.x, out[1] = v.y, out[2] = v.z;
}
// A tactical order's functions on order k (0..2 tacOrder, 3 lastTacOrder, 4 curTacOrder): 0 init(), 1 init(origin,
// code, unitOrder), 2 getWayPoint(i), 3 setWayPoint(i, v), 4 isMoveOrder, 5 isWayPathOrder, 6 the copy into order
// a[0], 7 destroy.
PROBE void probe_mw_order(MechWarrior* p, int32_t k, int32_t fn, const uint64_t* a, uint64_t* out) {
  TacticalOrder* orders[5] = {&p->tacOrder[0], &p->tacOrder[1], &p->tacOrder[2], &p->lastTacOrder, &p->curTacOrder};
  TacticalOrder& t = *orders[k];
  out[0] = out[1] = out[2] = out[3] = 0;
  switch (fn) {
    case 0: t.init(); break;
    case 1: t.init(int32_t(a[0]), int32_t(a[1]), int32_t(a[2])); break;
    case 2: {
      const vector_3d v = t.getWayPoint(int32_t(a[0]));
      out[1] = bits(v.x), out[2] = bits(v.y), out[3] = bits(v.z);
      break;
    }
    case 3: t.setWayPoint(int32_t(a[0]), {fl(a[1]), fl(a[2]), fl(a[3])}); break;
    case 4: out[0] = uint32_t(t.isMoveOrder()); break;
    case 5: out[0] = uint32_t(t.isWayPathOrder()); break;
    case 6: *orders[a[0]] = t; break;
    case 7: t.destroy(); break;
    default: break;
  }
}

// ---- MechWarrior's globals and the manager
PROBE void probe_mw_globals(int32_t* out) {
  out[0] = MechWarrior::numWarriors, out[1] = LastMoveCalcErr, out[2] = int32_t(bits(MoveMarginOfError));
  out[3] = int32_t(bits(MovementUpdateFrequency)), out[4] = GroupMoveTrailLenMultiplier;
  out[5] = GroupMoveTrailLenDivisor, out[6] = int32_t(bits(DefaultAttackRadius)), out[7] = InitWayPath;
}
PROBE void probe_mw_set_globals(const int32_t* in) {
  MechWarrior::numWarriors = in[0], LastMoveCalcErr = in[1], MoveMarginOfError = fl(uint32_t(in[2]));
  MovementUpdateFrequency = fl(uint32_t(in[3])), GroupMoveTrailLenMultiplier = in[4];
  GroupMoveTrailLenDivisor = in[5], DefaultAttackRadius = fl(uint32_t(in[6])), InitWayPath = in[7];
}
PROBE SortList* probe_mw_sort_list() { return MechWarrior::sortList; }
PROBE void probe_mw_set_sort_list(SortList* s) { MechWarrior::sortList = s; }

// ---- The hooks, logged in probe_gameobj's log: 29 orderPowerUp (pilot), 31 clearCurTacOrder (pilot, set, mode),
// 33 handleAlarm (pilot, alarm, cause), 50 triggerAlarm (pilot, alarm, cause), 51 enableTacOrderQueue, 52
// clearAlarm (pilot, alarm), 53 calcRank, 54 _AttackOrders::init, 55 peekQueuedTacOrder, 56 setAlarmTacOrder
// (pilot, code, priority), 57 radioMessage (pilot, message, propagate), 58 calcPath (start, goal), 59
// getDoorWorldPos (row, col), 60 the vehicle's long-way path (vehicle, path, area, door, params).
PROBE void probe_mw_hooks() {
  WarriorHooks& h = warriorHooks;
  h = WarriorHooks{};
  h.orderPowerUp = [](MechWarrior* p) { log({29, w(p)}); };
  h.clearCurTacOrder = [](MechWarrior* p, int32_t set, int32_t mode) {
    log({31, w(p), uint32_t(set), uint32_t(mode)});
  };
  h.handleAlarm = [](MechWarrior* p, int32_t alarm, int32_t cause) {
    log({33, w(p), uint32_t(alarm), uint32_t(cause)});
  };
  h.triggerAlarm = [](MechWarrior* p, int32_t alarm, int32_t cause) {
    log({50, w(p), uint32_t(alarm), uint32_t(cause)});
  };
  h.enableTacOrderQueue = [](MechWarrior* p) { log({51, w(p)}); };
  h.clearAlarm = [](MechWarrior* p, int32_t alarm) { log({52, w(p), uint32_t(alarm)}); };
  h.calcRank = [](MechWarrior* p) { log({53, w(p)}); };
  h.initAttackOrders = [](MechWarrior* p) { log({54, w(p)}); };
  h.getLastTarget = [](MechWarrior* p) -> GameObject* {
    auto it = lastTargets.find(p);
    return it != lastTargets.end() ? it->second : nullptr;
  };
  h.peekQueuedTacOrder = [](MechWarrior* p, TacticalOrder* t) -> int32_t {
    log({55, w(p)});
    auto it = queued.find(p);
    if (it == queued.end()) return 1;
    if (it->second.answer == 0) t->code = it->second.code, t->wayPoints[0] = it->second.point;
    return it->second.answer;
  };
  h.setAlarmTacOrder = [](MechWarrior* p, const TacticalOrder* t, int32_t priority) {
    log({56, w(p), uint32_t(t->code), uint32_t(priority)});
  };
  h.radioMessage = [](MechWarrior* p, int32_t message, int32_t propagate) {
    log({57, w(p), uint32_t(message), uint32_t(propagate)});
  };
  h.globalCalcPath = [](int32_t start, int32_t goal, GlobalPathStep* path) -> int32_t {
    log({58, uint32_t(start), uint32_t(goal)});
    if (routeAnswer > 0) std::memcpy(path, route.data(), route.size() * sizeof(GlobalPathStep));
    return routeAnswer;
  };
  h.globalDoorWorldPos = [](int32_t row, int32_t col, int32_t*) -> vector_3d {
    log({59, uint32_t(row), uint32_t(col)});
    return doorPoint;
  };
  h.areaClosed = [](int32_t area) { return tableAt(areaClosedTable, area); };
  h.areaType = [](int32_t area) { return tableAt(areaTypeTable, area); };
  h.doorOpen = [](int32_t door) { return tableAt(doorOpenTable, door); };
  h.calcGlobalStepPath = [](Mover* vehicle, MovePath* path, vector_3d, int32_t area, int32_t door, vector_3d,
                            vector_3d* goal, int32_t* goalCell, uint32_t params) -> int32_t {
    log({60, w(vehicle), w(path), uint32_t(area), uint32_t(door), params});
    if (goal) *goal = stepPathGoal;
    if (goalCell) goalCell[0] = stepPathCell[0], goalCell[1] = stepPathCell[1];
    return stepPathAnswer;
  };
}
PROBE void probe_mw_unhook() {
  warriorHooks = WarriorHooks{};
  lastTargets.clear(), queued.clear(), route.clear(), routeAnswer = 0;
  areaClosedTable.clear(), areaTypeTable.clear(), doorOpenTable.clear();
}
PROBE void probe_mw_last_target(MechWarrior* p, GameObject* target) { lastTargets[p] = target; }
// The queued order's peek: its answer (0 one is queued) and, when one is, the order's code and first way point.
PROBE void probe_mw_queued(MechWarrior* p, int32_t answer, int32_t code, float x, float y, float z) {
  queued[p] = Queued{answer, code, {x, y, z}};
}
// calcPath's answer: n steps of 0x30 bytes in the original's layout (no pointers), then the answer.
PROBE void probe_mw_route(const uint8_t* steps, int32_t n, int32_t answer) {
  route.assign(size_t(n > 0 ? n : 0), GlobalPathStep{});
  for (int32_t i = 0; i < n; ++i) std::memcpy(&route[size_t(i)], steps + 0x30 * i, 0x30);
  routeAnswer = answer;
}
PROBE void probe_mw_areas(const int32_t* closed, const int32_t* type, int32_t n) {
  areaClosedTable.assign(closed, closed + n), areaTypeTable.assign(type, type + n);
}
PROBE void probe_mw_doors(const int32_t* open, int32_t n) { doorOpenTable.assign(open, open + n); }
PROBE void probe_mw_door_point(float x, float y, float z) { doorPoint = {x, y, z}; }
PROBE void probe_mw_step_path(int32_t answer, float x, float y, float z, int32_t row, int32_t col) {
  stepPathAnswer = answer, stepPathGoal = {x, y, z}, stepPathCell[0] = row, stepPathCell[1] = col;
}
// A plain block of systemHeap's (a path, a name), or a request in PathManager's pool (the manager's block plus its
// record's 0x24 bytes): its 32-bit address. 0 for none.
PROBE uint32_t probe_mw_system_address(const void* p) {
  if (p == nullptr) return 0;
  const auto* rec = static_cast<const _PathQueueRec*>(p);
  if (PathManager && rec >= PathManager->pool && rec < PathManager->pool + MAX_PATH_REQUESTS)
    return heapObjectAddress(systemHeap, PathManager) + uint32_t(rec - PathManager->pool) * 0x24;
  return systemHeap->addressOf(p);
}
// LongRangeMovementEnabled, the three teams'.
PROBE void probe_mw_long_range(const int32_t* three) { std::memcpy(LongRangeMovementEnabled, three, 12); }
// A MechWarriorManager's functions: 0 new (answers it), 1 init(i), 2 destroy, 3 set(i, pilot), 4 get(i), 5 its
// list's block (systemHeap's address), 6 delete, 7 numWarriors.
PROBE uint64_t probe_mw_manager(MechWarriorManager* m, int32_t fn, int32_t i, MechWarrior* p) {
  switch (fn) {
    case 0: return uint64_t(reinterpret_cast<uintptr_t>(new MechWarriorManager));
    case 1: m->init(i); break;
    case 2: m->destroy(); break;
    case 3: m->set(i, p); break;
    case 4: return uint64_t(reinterpret_cast<uintptr_t>(m->get(i)));
    case 5: return m->warriorBlocks ? systemHeap->addressOf(m->warriorBlocks) : 0;
    case 6: delete m; break;
    case 7: return uint32_t(m->numWarriors);
    default: break;
  }
  return 0;
}
