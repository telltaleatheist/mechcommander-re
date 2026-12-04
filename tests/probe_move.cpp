// The map units move on (MC1-70) for tests/differential/test_move.py: ScenarioMap's cells, ObjectMap, MoveChunk,
// MovePath and MovePathManager called by number, with stand-in movers and pilots whose 16-byte headers hold the
// original's copies' addresses (as an object of a heap's would), so the port's records name the original's
// (docs/pathfinding.md).
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Pqueue.h"
#include "main.h"
#include "Object/gameobj.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "abl/ablgen.h"
#include "ai/move.h"

#define PROBE extern "C" __attribute__((visibility("default")))

extern const char* ExceptionGameMsg;  // abl\ablxstd

namespace {

float fl(uint64_t w) {
  float f;
  const uint32_t u = uint32_t(w);
  std::memcpy(&f, &u, 4);
  return f;
}
uint64_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
vector_3d vec(const uint64_t* a) { return vector_3d{fl(a[0]), fl(a[1]), fl(a[2])}; }

// A mover: what the hooks answer of it, beside BigGameObject's own fields.
class MvObj : public BigGameObject {
 public:
  MechWarrior* pilot = nullptr;
  int32_t weightClass = 0, cantRun = 0, jumping = 0;
  vector_3d jumpGoal{};
  int32_t hasName = 0;
  std::string name;
  int32_t skipsMines = 0, seeksMiddles = 0;  // a vehicle's +0x8d0, and +0x8d8 with its pilot's +0xa3c 1 (MC1-71)
  MechWarrior* getPilot() override { return pilot; }
};

// A pilot: the three fields the hooks read.
struct MvPilot {
  int32_t run = 0;                    // +0x1dd0
  int32_t hasVehicle = 0;             // +0x64
  _PathQueueRec* request = nullptr;   // +0x1e40
  MovePath* path = nullptr;           // getMovePath's (MC1-71)
};

// Each made with a 16-byte header first: the original's address (heapObjectAddress reads it).
void* withHeader(uint32_t address, size_t size) {
  auto* raw = static_cast<uint8_t*>(std::calloc(1, 16 + size));
  std::memcpy(raw, &address, 4);
  return raw + 16;
}
void freeWithHeader(void* p) {
  if (p) std::free(static_cast<uint8_t*>(p) - 16);
}

std::vector<MvObj*> objects;
std::vector<MvPilot*> pilots;
std::vector<ObjectType*> types;
std::string asserts, dumpName, dumpText;
std::vector<int64_t> calls;  // calcMovePath's: pilot (the original's address), selection, params, initPos
ObjectQueueNode clanList("clan"), innerSphereList("is");
GlobalMap globalMap;
std::vector<uint8_t> areaSmall;
std::vector<int16_t> areaBig;
ScenarioMap* realMap = nullptr;

MvPilot* pilotOf(MechWarrior* p) { return reinterpret_cast<MvPilot*>(p); }

UserHeap* reportSystemHeap = nullptr;

}  // namespace

PROBE void probe_mv_setup() {
  MoveHooks& h = moveHooks;
  h = MoveHooks{};
  h.moverName = [](GameObject* m) -> const char* {
    auto* o = static_cast<MvObj*>(m);
    return o->hasName ? o->name.c_str() : nullptr;
  };
  h.overlayWeightClass = [](GameObject* m) { return static_cast<MvObj*>(m)->weightClass; };
  h.pilotMoveRun = [](MechWarrior* p) { return pilotOf(p)->run; };
  h.mechCantRun = [](GameObject* m) { return static_cast<MvObj*>(m)->cantRun & 0xff; };
  h.mechJumpGoal = [](GameObject* m, vector_3d& goal) {
    auto* o = static_cast<MvObj*>(m);
    if (o->jumping) goal = o->jumpGoal;
    return o->jumping;
  };
  h.pilotPathRequest = [](MechWarrior* p) { return pilotOf(p)->request; };
  h.setPilotPathRequest = [](MechWarrior* p, _PathQueueRec* r) { pilotOf(p)->request = r; };
  h.pilotHasVehicle = [](MechWarrior* p) { return pilotOf(p)->hasVehicle; };
  h.calcMovePath = [](MechWarrior* p, int32_t sel, uint32_t params, int32_t initPos) {
    calls.insert(calls.end(), {int64_t(heapObjectAddress(systemHeap, p)), sel, int64_t(params), initPos});
    return 0;
  };
  h.writeDebugFile = [](const char* name, const char* text) {
    dumpName = name;
    dumpText = text;
  };
  // The report's files (default.1st, default.err) kept out of systemHeap, from its first hook to the dialog: the
  // original's Assert and Fatal are stood in for, so they make none (their names' blocks reordered the free ring).
  assertHooks.stopMovies = [] {
    reportSystemHeap = systemHeap;
    systemHeap = nullptr;
  };
  assertHooks.symbolFromAddress = [](uint32_t) { return ""; };
  assertHooks.locationFromAddress = [](uint32_t) { return ""; };
  assertHooks.captureAddress = []() -> uint32_t { return 0; };
  assertHooks.initStackWalk = [] {};
  assertHooks.walkStack = []() -> uint32_t { return 0; };
  assertHooks.processorDetails = [](FixedLengthString&) {};
  assertHooks.machineDetails = [](FixedLengthString&) {};
  assertHooks.gameDetails = [](FixedLengthString&) {};
  assertHooks.hideCursor = [] {};
  assertHooks.showDialog = [](const char*, uint32_t flags) {
    asserts += std::to_string(flags) + " " + (assertState.exceptionText ? assertState.exceptionText : "") + "\n";
    assertState.errorReturn = ERROR_RETURN_IGNORE;
    systemHeap = reportSystemHeap;
  };
}

// The world's numbers: meters per world unit and back, the overlay weights.
PROBE void probe_mv_world(float mpwu, float wupm, const int32_t* weightIndex, const int32_t* weightTable) {
  metersPerWorldUnit = mpwu, worldUnitsPerMeter = wupm;
  std::memcpy(OverlayWeightIndex, weightIndex, sizeof OverlayWeightIndex);
  std::memcpy(OverlayWeightTable, weightTable, sizeof OverlayWeightTable);
}

// ---- The stand-ins

PROBE ObjectType* probe_mv_type(int32_t typeNum, float extentRadius) {
  auto* t = ::new ObjectType;
  t->objTypeNum = typeNum;
  t->extentRadius = extentRadius;
  types.push_back(t);
  return t;
}

PROBE MvObj* probe_mv_object(uint32_t address) {
  auto* o = ::new (withHeader(address, sizeof(MvObj))) MvObj;
  o->init();
  objects.push_back(o);
  return o;
}

// An object's fields: ints (class, part id, flags, alignment, weight class, can't run, jumping, has a name), floats
// (position, jump goal), and its type, next in its list and pilot.
PROBE void probe_mv_object_set(MvObj* o, const int32_t* i, const float* f, ObjectType* type, MvObj* next,
                               MechWarrior* pilot, const char* name) {
  o->objectClass = i[0], o->partId = i[1], o->flags = uint8_t(i[2]), o->alignment = i[3];
  o->weightClass = i[4], o->cantRun = i[5], o->jumping = i[6], o->hasName = i[7];
  o->position = {f[0], f[1], f[2]};
  o->jumpGoal = {f[3], f[4], f[5]};
  o->objectType = type;
  o->queueNext = next;
  o->pilot = pilot;
  o->name = name ? name : "";
}

// Its record's block (0 none).
PROBE uint32_t probe_mv_object_record(MvObj* o) { return heapObjectAddress(systemHeap, o->objPosition); }

PROBE MechWarrior* probe_mv_pilot(uint32_t address) {
  auto* p = ::new (withHeader(address, sizeof(MvPilot))) MvPilot;
  pilots.push_back(p);
  return reinterpret_cast<MechWarrior*>(p);
}
PROBE void probe_mv_pilot_set(MechWarrior* p, int32_t run, int32_t hasVehicle) {
  pilotOf(p)->run = run, pilotOf(p)->hasVehicle = hasVehicle;
}
// Its waiting request cleared (as calcPath does after taking it out of the queue).
PROBE void probe_mv_pilot_unrequest(MechWarrior* p) { pilotOf(p)->request = nullptr; }
// Its waiting request, as the original's address in the manager's block (0 none).
PROBE uint32_t probe_mv_pilot_request(MechWarrior* p) {
  const _PathQueueRec* r = pilotOf(p)->request;
  if (r == nullptr || PathManager == nullptr) return 0;
  return heapObjectAddress(systemHeap, PathManager) + uint32_t(r - PathManager->pool) * 0x24;
}

// The mech lists (heads; nullptr for none made).
PROBE void probe_mv_lists(int32_t made, MvObj* clan, MvObj* innerSphere) {
  clanList.head = clan;
  innerSphereList.head = innerSphere;
  clanMechList = made ? &clanList : nullptr;
  innerSphereMechList = made ? &innerSphereList : nullptr;
}

// The long-range map: none, or its size and areas (small: bytes, else shorts).
PROBE void probe_mv_global(int32_t present, int32_t height, int32_t width, int32_t small, const void* areas) {
  if (!present) {
    GlobalMoveMap = nullptr;
    return;
  }
  globalMap.height = height, globalMap.width = width;
  const size_t n = size_t(height) * size_t(width);
  if (small) {
    areaSmall.assign(static_cast<const uint8_t*>(areas), static_cast<const uint8_t*>(areas) + n);
    globalMap.areaMapSmall = areaSmall.data(), globalMap.areaMap = nullptr;
  } else {
    areaBig.assign(static_cast<const int16_t*>(areas), static_cast<const int16_t*>(areas) + n);
    globalMap.areaMapSmall = nullptr, globalMap.areaMap = areaBig.data();
  }
  GlobalMoveMap = &globalMap;
}

PROBE void probe_mv_clear() {
  for (MvObj* o : objects) freeWithHeader(o);
  for (MvPilot* p : pilots) freeWithHeader(p);
  for (ObjectType* t : types) ::operator delete(static_cast<void*>(t));
  objects.clear(), pilots.clear(), types.clear();
  clanMechList = innerSphereMechList = nullptr;
  GlobalMoveMap = nullptr;
}

// ---- The scenario map

// A made-up map in GameMap's place (the editor's init), or (cols 0) it destroyed and the loaded one back.
PROBE uint32_t probe_mv_editor_map(int32_t cols, int32_t rows) {
  if (cols == 0) {
    GameMap->destroy();
    delete GameMap;
    GameMap = realMap;
    return 0;
  }
  realMap = GameMap;
  GameMap = new ScenarioMap;
  GameMap->init(cols, rows);
  return heapObjectAddress(systemHeap, GameMap);
}

// numPreserved, then the first n saved cells' words.
PROBE void probe_mv_preserved(uint32_t* out, int32_t n) {
  out[0] = uint32_t(GameMap->numPreserved);
  std::memcpy(out + 1, GameMap->preserved, size_t(n) * 8);
}

// The free functions and ScenarioMap's, by number; a: the arguments (ints, float bits, objects); out: what came back.
PROBE int32_t probe_mv_map(int32_t op, const uint64_t* a, uint64_t* out) {
  ScenarioMap* m = GameMap;
  auto obj = [&](int k) { return reinterpret_cast<MvObj*>(a[k]); };
  auto i = [&](int k) { return int32_t(a[k]); };
  switch (op) {
    case 0:
      m->spreadState(i(0), i(1), i(2));
      return 0;
    case 1:
      return m->placeObject(vec(a), fl(a[3]));
    case 2:
      return m->placeObjects(i(0) ? innerSphereMechList : clanMechList);
    case 3:
      m->updateMovingObjects();
      return 0;
    case 4:
      m->restorePreservedMap();
      return 0;
    case 5:
      return m->getLOS(vec(a));
    case 6:
      return m->getLOF(vec(a));
    case 7:
      return int32_t(m->getInnerSphereMine(i(0), i(1), i(2), i(3)));
    case 8:
      return int32_t(m->getClanMine(i(0), i(1), i(2), i(3)));
    case 9:
      return m->lineOfSight(vec(a), vec(a + 3));
    case 10:
      return m->lineOfFire(vec(a), vec(a + 3));
    case 11: {
      int32_t t = 0, o = 0;
      m->lineOfSensor(vec(a), vec(a + 3), t, o);
      out[0] = uint64_t(uint32_t(t)), out[1] = uint64_t(uint32_t(o));
      return 0;
    }
    case 12:
      return m->getOverlayWeight(i(0), i(1), i(2), i(3), obj(4));
    case 13:
      return isLRBlocked(&m->map[m->width * i(0) + i(1)]);
    case 14:
      return calcTileTypeFromIndex(i(0));
    case 15:
      return calcOverlayTypeFromIndex(i(0));
    case 16: {
      int32_t r[4];
      worldCoordToMapCoord(vec(a), r[0], r[1], r[2], r[3]);
      for (int k = 0; k < 4; k++) out[k] = uint64_t(uint32_t(r[k]));
      return 0;
    }
    case 17: {
      int32_t r[2];
      worldCoordToMapTile(vec(a), r[0], r[1]);
      out[0] = uint64_t(uint32_t(r[0])), out[1] = uint64_t(uint32_t(r[1]));
      return 0;
    }
    case 18: {
      vector_3d p{};
      mapTileCellToWorldPos(i(0), i(1), i(2), i(3), p);
      out[0] = bits(p.x), out[1] = bits(p.y), out[2] = bits(p.z);
      return 0;
    }
    case 19: {
      vector_3d p{};
      mapCellToWorldPos(i(0), i(1), p);
      out[0] = bits(p.x), out[1] = bits(p.y), out[2] = bits(p.z);
      return 0;
    }
    case 20: {
      const vector_3d p = relativePositionToPoint(vec(a), fl(a[3]), fl(a[4]), uint32_t(a[5]));
      out[0] = bits(p.x), out[1] = bits(p.y), out[2] = bits(p.z);
      return 0;
    }
    case 21:
      return cellFacing(obj(0));
    case 22:
      PreserveMapTiles = i(0);
      return 0;
    default:
      return -1;
  }
}

// ---- The object map

// 0 made and init'd on GameMap (its block back), 1 addObject, 2 updateObject, 3 removeObject, 4 getNumObjects,
// 5 getNumSensorBlockingObjects, 6 destroyed and deleted.
PROBE int32_t probe_mv_objmap(int32_t op, MvObj* o, int32_t row, int32_t col) {
  switch (op) {
    case 0:
      GameObjectMap = new ObjectMap;
      GameObjectMap->init(GameMap);
      return int32_t(heapObjectAddress(systemHeap, GameObjectMap));
    case 1:
      GameObjectMap->addObject(o);
      return 0;
    case 2:
      return GameObjectMap->updateObject(o, row);
    case 3:
      GameObjectMap->removeObject(o);
      return 0;
    case 4:
      return GameObjectMap->getNumObjects(row, col);
    case 5:
      return GameObjectMap->getNumSensorBlockingObjects(row, col);
    case 6:
      GameObjectMap->destroy();
      delete GameObjectMap;
      GameObjectMap = nullptr;
      return 0;
    default:
      return -1;
  }
}

// ---- Paths and chunks: each lives in its systemHeap block, as the original's.

PROBE void* probe_mv_path_new() { return new MovePath; }
PROBE void probe_mv_path_delete(MovePath* p) { delete p; }
PROBE void* probe_mv_chunk_new() { return new MoveChunk; }
PROBE void probe_mv_chunk_delete(MoveChunk* c) { delete c; }
PROBE uint32_t probe_mv_address(const void* p) { return systemHeap->addressOf(p); }

// MovePath's functions by number on path p (q: a second path or a chunk).
PROBE int32_t probe_mv_path(int32_t op, MovePath* p, void* q, const uint64_t* a, uint64_t* out) {
  auto i = [&](int k) { return int32_t(a[k]); };
  switch (op) {
    case 0:
      return p->init(i(0));
    case 1:
      p->clear();
      return 0;
    case 2:
      p->destroy();
      return 0;
    case 3:
      out[0] = bits(p->getDistanceLeft(vec(a), i(3)));
      return 0;
    case 4:
      p->mark();
      return 0;
    case 5:
      p->unmark();
      return 0;
    case 6:
      p->lock(i(0), i(1), uint32_t(a[2]));
      return 0;
    case 7:
    case 8: {
      int32_t end = 0x5a5a;
      const int32_t r = op == 7 ? p->isLocked(i(0), i(1), i(2) ? &end : nullptr)
                                : p->isBlocked(i(0), i(1), i(2) ? &end : nullptr);
      out[0] = uint64_t(uint32_t(end));
      return r;
    }
    case 9:
      return p->crossesBridge(i(0), i(1));
    case 10:
      return p->crossesTile(i(0), i(1), i(2), i(3));
    case 11:
      return p->crossesClosedClanGate(i(0), i(1));
    case 12:
      return p->crossesClosedISGate(i(0), i(1));
    case 13:
      return p->crossesClosedGate(i(0), i(1));
    case 14:
      p->setMoveChunk(static_cast<MoveChunk*>(q));
      return 0;
    case 15:
      p->getMoveChunk(static_cast<MoveChunk*>(q), i(0), i(1), i(2));
      return 0;
    case 16:
      p->setDestination(i(0), vec(a + 1));
      return 0;
    default:
      return -1;
  }
}

// MoveChunk's functions by number on chunk c, for a mover (paths p1 and p2, or the other chunk in p1).
PROBE int32_t probe_mv_chunk(int32_t op, MoveChunk* c, MvObj* mover, void* p1, void* p2, const uint64_t* a) {
  switch (op) {
    case 0:
      c->init();
      return 0;
    case 1:
      c->build(mover, static_cast<MovePath*>(p1), static_cast<MovePath*>(p2));
      return 0;
    case 2:
      c->build(mover, vec(a));
      return 0;
    case 3:
      c->pack(mover);
      return 0;
    case 4:
      c->unpack(mover);
      return 0;
    case 5:
      return c->equalTo(mover, static_cast<MoveChunk*>(p1));
    case 6:
      DebugMoveChunk(mover, c, static_cast<MoveChunk*>(p1));
      return 0;
    default:
      return -1;
  }
}

// ---- The path manager

// 0 made and init'd (its block back), 1 request, 2 remove(pilot) (the record's address back), 3 remove the record
// at index, 4 calcPath, 5 update, 6 destroyed and deleted.
PROBE int32_t probe_mv_manager(int32_t op, MechWarrior* pilot, int32_t sel, uint32_t params, float priority,
                               int32_t initPos) {
  MovePathManager* m = PathManager;
  switch (op) {
    case 0:
      PathManager = new MovePathManager;
      return PathManager->init() == 0 ? int32_t(heapObjectAddress(systemHeap, PathManager)) : -1;
    case 1:
      m->request(pilot, sel, params, priority, initPos);
      return 0;
    case 2: {
      const _PathQueueRec* r = m->remove(pilot);
      return r ? int32_t(heapObjectAddress(systemHeap, m) + uint32_t(r - m->pool) * 0x24) : 0;
    }
    case 3:
      m->remove(&m->pool[sel]);
      return 0;
    case 4:
      m->calcPath();
      return 0;
    case 5:
      m->update();
      return 0;
    case 6:
      m->destroy();
      delete m;
      PathManager = nullptr;
      return 0;
    default:
      return -1;
  }
}

// ---- What happened

// MoveChunkUnpackErr, NumPathsInQueue, MaxMovePathSteps, PreserveMapTiles.
PROBE void probe_mv_globals(int32_t* out) {
  out[0] = MoveChunkUnpackErr, out[1] = NumPathsInQueue, out[2] = MaxMovePathSteps, out[3] = PreserveMapTiles;
}
PROBE void probe_mv_set_globals(const int32_t* in) {
  MoveChunkUnpackErr = in[0], NumPathsInQueue = in[1], MaxMovePathSteps = in[2], PreserveMapTiles = in[3];
}

// The size probe_mv_take's assertsOut needs (a long sweep asserts hundreds of thousands of times).
PROBE int32_t probe_mv_asserts_size() { return int32_t(asserts.size() + 1); }

// What was reported since the last call (and cleared): the asserts, the dump's file and text, calcMovePath's calls;
// whether ExceptionGameMsg is ChunkDebugMsg.
PROBE int32_t probe_mv_take(char* assertsOut, char* nameOut, char* textOut, int64_t* callsOut, int32_t* numCalls) {
  std::strcpy(assertsOut, asserts.c_str());
  std::strcpy(nameOut, dumpName.c_str());
  std::strcpy(textOut, dumpText.c_str());
  *numCalls = int32_t(calls.size());
  for (size_t k = 0; k < calls.size() && k < 256; ++k) callsOut[k] = calls[k];
  asserts.clear(), dumpName.clear(), dumpText.clear(), calls.clear();
  return ExceptionGameMsg == ChunkDebugMsg;
}

// ---- MoveMap, the short-range search (MC1-71, tests/differential/test_movemap.py)

namespace {
std::vector<int32_t> pathCosts;   // getPathCost's answers, by (from * 7 + to * 13) mod their count
std::vector<int64_t> costCalls;   // getPathCost's calls: from, to
std::vector<uint8_t> doorBytes;
int32_t pathCost(int32_t from, int32_t to) {
  costCalls.insert(costCalls.end(), {from, to});
  if (pathCosts.empty()) return 0;
  return pathCosts[(uint32_t(from) * 7u + uint32_t(to) * 13u) % pathCosts.size()];
}
}  // namespace

// The hooks MoveMap reads, on the stand-ins; getPathCost's answers.
PROBE void probe_mm_setup(const int32_t* costs, int32_t n) {
  pathCosts.assign(costs, costs + n);
  moveHooks.pilotMovePath = [](MechWarrior* p) { return p ? pilotOf(p)->path : nullptr; };
  moveHooks.globalPathCost = pathCost;
  moveHooks.vehicleSkipsMines = [](GameObject* m) { return static_cast<MvObj*>(m)->skipsMines; };
  moveHooks.vehicleSeeksMiddles = [](GameObject* m) { return static_cast<MvObj*>(m)->seeksMiddles; };
}
PROBE void probe_mm_vehicle(MvObj* o, int32_t skipsMines, int32_t seeksMiddles, int32_t status) {
  o->skipsMines = skipsMines, o->seeksMiddles = seeksMiddles, o->status = status;
}
PROBE void probe_mm_pilot_path(MechWarrior* p, MovePath* path) { pilotOf(p)->path = path; }
// The long-range map's doors (records of 0x3b bytes).
PROBE void probe_mm_doors(int32_t n, const uint8_t* records) {
  doorBytes.assign(records, records + size_t(n) * 0x3b);
  globalMap.numDoors = n;
  globalMap.doors = n ? doorBytes.data() : nullptr;
}
// getPathCost's calls since the last (cleared): their count back, the areas into out.
PROBE int32_t probe_mm_cost_calls(int64_t* out, int32_t room) {
  const int32_t n = int32_t(costCalls.size());
  for (int32_t k = 0; k < n && k < room; k++) out[k] = costCalls[size_t(k)];
  costCalls.clear();
  return n;
}

// The module's globals: MovingObject, RamObject (objects), then ClearBridgeTiles, JumpOnBlocked, FindingEscapePath,
// DebugMovePathType, GoalIsDoor, MaxHPrime.
PROBE void probe_mm_set_globals(MvObj* moving, MvObj* ram, const int32_t* in) {
  MovingObject = moving, RamObject = ram;
  ClearBridgeTiles = in[0], JumpOnBlocked = in[1], FindingEscapePath = in[2], DebugMovePathType = in[3];
  GoalIsDoor = in[4], MaxHPrime = in[5];
}
// Those six, cellShiftDistance's 104 floats' bits, doorCellState's 0x400 bytes, the open list's count and size.
PROBE void probe_mm_globals(int32_t* out, uint32_t* distances, uint8_t* doorState) {
  out[0] = ClearBridgeTiles, out[1] = JumpOnBlocked, out[2] = FindingEscapePath, out[3] = DebugMovePathType;
  out[4] = GoalIsDoor, out[5] = MaxHPrime;
  out[6] = openList ? openList->numItems : -1, out[7] = openList ? openList->maxItems : -1;
  std::memcpy(distances, cellShiftDistance, sizeof cellShiftDistance);
  std::memcpy(doorState, doorCellState, sizeof doorCellState);
}

// The open list let go (the game keeps it for good; the test gives systemHeap back before the next map).
PROBE void probe_mm_drop_open_list() {
  if (openList == nullptr) return;
  openList->destroy();
  delete openList;
  openList = nullptr;
}
PROBE const int32_t* probe_mm_weights() { return OverlayWeightTable; }
PROBE MoveMap* probe_mm_new() { return new MoveMap; }
PROBE void probe_mm_delete(MoveMap* m) { delete m; }
// The MoveMap's block (the original's words) and its nodes.
PROBE uint32_t probe_mm_block(MoveMap* m) { return heapObjectAddress(systemHeap, m); }
PROBE const void* probe_mm_nodes(MoveMap* m) { return m->map; }

namespace {
// A weight table argument: -1 none (OverlayWeightTable), else that index of it.
int32_t* weightsArg(uint64_t w) { return int32_t(w) < 0 ? nullptr : OverlayWeightTable + int32_t(w); }
}  // namespace

// MoveMap's functions by number. a: the arguments (ints, float bits); path: the MovePath; out: what came back.
//  0 init(w, h)          1 clear              2 placeMovers        3 setTarget(v)      4 setStart(v or none, r, c)
//  5 setGoal(v, r, c)    6 setGoal(area, door) 7 setUp(vector)     8 setUp(door)       9 markEscapeGoalCells(v)
// 10 markGoalCells(v)   11 calcPath          12 adjacentCellOpen  13 propogateCost    14 calcEscapePath
// 15 writeDebug(file)   16 destroy
PROBE int32_t probe_mm(int32_t op, MoveMap* m, MovePath* path, const uint64_t* a, uint64_t* out, const char* file) {
  auto i = [&](int k) { return int32_t(a[k]); };
  switch (op) {
    case 0:
      m->init(i(0), i(1));
      return 0;
    case 1:
      m->clear();
      return 0;
    case 2:
      m->placeMovers(i(0));
      return 0;
    case 3:
      m->setTarget(vec(a));
      return 0;
    case 4: {
      vector_3d v = vec(a);
      m->setStart(i(3) ? &v : nullptr, i(4), i(5));
      return 0;
    }
    case 5:
      m->setGoal(vec(a), i(3), i(4));
      return 0;
    case 6:
      m->setGoal(i(0), i(1));
      return 0;
    case 7:
    case 8: {
      // ulRow, ulCol, rows, cols, start (3 floats, given), startRow, startCol, then the vector's goal (3 floats, row,
      // col) or the door's (area, door, 3 floats); weights, clearCost, jumpCost, offsets, params.
      vector_3d start = vector_3d{fl(a[4]), fl(a[5]), fl(a[6])};
      vector_3d* sp = i(7) ? &start : nullptr;
      if (op == 7)
        return m->setUp(GameMap, i(0), i(1), i(2), i(3), sp, i(8), i(9), vec(a + 10), i(13), i(14),
                        weightsArg(a[15]), i(16), i(17), i(18), uint32_t(a[19]));
      return m->setUp(GameMap, i(0), i(1), i(2), i(3), sp, i(8), i(9), i(10), i(11), vec(a + 12),
                      weightsArg(a[15]), i(16), i(17), i(18), uint32_t(a[19]));
    }
    case 9:
      return m->markEscapeGoalCells(vec(a));
    case 10:
      return m->markGoalCells(vec(a));
    case 11:
    case 14: {
      vector_3d goal{fl(a[1]), fl(a[2]), fl(a[3])};
      int32_t cell[2] = {i(5), i(6)};
      const int32_t r = op == 11 ? m->calcPath(path, i(0) ? &goal : nullptr, i(4) ? cell : nullptr)
                                 : m->calcEscapePath(path, i(0) ? &goal : nullptr, i(4) ? cell : nullptr);
      out[0] = bits(goal.x), out[1] = bits(goal.y), out[2] = bits(goal.z);
      out[3] = uint32_t(cell[0]), out[4] = uint32_t(cell[1]);
      return r;
    }
    case 12:
      return m->adjacentCellOpen(i(0), i(1), i(2));
    case 13:
      m->propogateCost(i(0), i(1), i(2), i(3));
      return 0;
    case 15: {
      // The file's name and children from the C library, as the original's stand-in File takes nothing of
      // systemHeap (its free blocks stay the original's).
      UserHeap* heap = systemHeap;
      systemHeap = nullptr;
      int32_t r = -1;
      {
        File f;
        if (f.create(file) == 0) {
          systemHeap = heap;
          m->writeDebug(&f);
          systemHeap = nullptr;
          f.close();
          r = 0;
        }
      }
      systemHeap = heap;
      return r;
    }
    case 16:
      m->destroy();
      return 0;
    default:
      return -1;
  }
}
