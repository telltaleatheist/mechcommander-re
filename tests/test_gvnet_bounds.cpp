// The ground vehicles' collisions, mines, crash avoidance and network paths (docs/vehicles.md): where the original reads or writes through address 0 or past its
// memory, the port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the
// original would take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>

#include "network/multplyr.h"
#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/control.h"
#include "Object/group.h"
#include "Object/gvehctrl.h"
#include "Object/gvehdyn.h"
#include "Object/gvehicl.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/warrior.h"
#include "Object/wchunk.h"
#include "fixes/fixes.h"
#include "Object/objtype.h"
#include "ai/move.h"
#include "check.h"
#include "gui/events.h"
#include "main.h"
#include "sprite/gvactor.h"

namespace {

// The heaps (objectCache and systemHeap, the paths and the pilot come from them) and nothing else.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  SensorSystemManager* savedSensors = sensorSystemManager;
  PotentialContactManager* savedContacts = potentialContactManager;
  MasterComponent* savedComponents = MasterComponentList;
  int32_t savedNumComponents = NumMasterComponents;
  int32_t savedNumMovers = Mover::numMovers;
  SortList* savedSortList = Mover::sortList;
  ScenarioMap* savedMap = GameMap;
  AssertHooks savedAsserts = assertHooks;
  std::string dir;

  World() {
    dir = std::string(MCG_TEST_TMP) + "/gvnet_bounds";
    std::filesystem::create_directories(dir);
    setWriteFolder(dir);
    assertHooks.stopMovies = [] {};
    assertHooks.symbolFromAddress = [](uint32_t) { return ""; };
    assertHooks.locationFromAddress = [](uint32_t) { return ""; };
    assertHooks.captureAddress = []() -> uint32_t { return 0; };
    assertHooks.initStackWalk = [] {};
    assertHooks.walkStack = []() -> uint32_t { return 0; };
    assertHooks.processorDetails = [](FixedLengthString&) {};
    assertHooks.machineDetails = [](FixedLengthString&) {};
    assertHooks.gameDetails = [](FixedLengthString&) {};
    assertHooks.hideCursor = [] {};
    assertHooks.showDialog = [](const char*, uint32_t) { assertState.errorReturn = ERROR_RETURN_IGNORE; };
    EXPECT(cache.init(0x40000, "gvnet objects") == 0);
    EXPECT(sys.init(0x40000, "gvnet system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    sensorSystemManager = nullptr, potentialContactManager = nullptr;
    MasterComponentList = new MasterComponent[0x40]();
    NumMasterComponents = 0x40;
    Mover::numMovers = 1, Mover::sortList = nullptr;
  }
  ~World() {
    objectCache = savedCache, systemHeap = savedSystem;
    sensorSystemManager = savedSensors, potentialContactManager = savedContacts;
    delete[] MasterComponentList;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    Mover::numMovers = savedNumMovers, Mover::sortList = savedSortList;
    GameMap = savedMap;
    assertHooks = savedAsserts;
    cache.destroy();
    sys.destroy();
  }
};

GroundVehicle* newVehicle(GroundVehicleType* type) {
  auto* v = ::new GroundVehicle;
  v->objectType = type;
  v->GroundVehicle::init();
  return v;
}
void deleteVehicle(GroundVehicle* v) {
  Mover::numMovers = 1;
  v->control = nullptr;
  v->appearance = nullptr;
  v->pilot = nullptr;
  v->group = nullptr;
  v->~GroundVehicle();
  ::operator delete(static_cast<void*>(v));
}
MechWarrior* newPilot(GroundVehicle* v) {
  auto* pilot = ::new MechWarrior;
  pilot->init();
  pilot->vehicle = v;
  v->pilot = pilot;
  return pilot;
}
void deletePilot(MechWarrior* pilot) {
  pilot->~MechWarrior();
  ::operator delete(static_cast<void*>(pilot));
}

// A path of one step at (x, y, 0), the pilot's current one.
void setPath(MechWarrior* pilot, int32_t numSteps, int32_t current, float x, float y) {
  MovePath* path = pilot->moveOrders.movePath[0];
  path->numSteps = path->numStepsWhenNotPaused = numSteps;
  path->curStep = current;
  path->stepList[0].destination = vector_3d{x, y, 0.0f};
}

// A control with orders, in our own memory.
struct Orders {
  Control control;
  GroundVehicleControlData data;
  Orders() { control.data = &data; }
  ~Orders() { control.data = nullptr; }
};

}  // namespace

// Every function with nothing the original reads through address 0 for: no pilot, no control, no dynamics, no map, no
// position, no list of objects. The answers are the ones the guards give; under the address sanitizer none touches
// memory it doesn't own.
TEST(gvnet_bare_vehicle_runs_every_function) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  GameMap = nullptr;
  v->field24 = 1;
  v->handleStaticCollision();
  EXPECT(v->crashAvoidanceSystem() == 0);
  v->mineCheck();
  v->netUpdateMovement();
  int8_t steer = 0, throttle = 0;
  float turn = 0;
  int32_t mode = -1, low = 0, high = 0;
  EXPECT(v->netUpdateMovePath(steer, throttle, turn, mode, low, high) == 0);
  EXPECT(v->getBodyState() == -1);
  v->buildStatusChunk();
  EXPECT(v->handleStatusChunk(0, 0) == 0);
  v->buildMoveChunk();
  v->handleMoveChunk(0);
  v->handleMoveChunk(0xffffffffu);
  deleteVehicle(v);
}

// A vehicle that is moving with no list of objects for its block (the original asserts, then reads through address
// 0), and with the list's objects, one of them with no type (the original's loop never moves on).
TEST(gvnet_static_collision_with_no_list_or_an_object_with_no_type) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  GroundVehicleDynamics dynamics;
  dynamics.velocity = 5.0f;
  v->dynamics = &dynamics;
  v->field24 = 1;
  ObjectQueue* saved = objectList;
  objectList = nullptr;
  v->handleStaticCollision();
  int32_t block = 0, vertex = 0;
  v->getBlockAndVertexNumber(block, vertex);
  char name[16];
  std::snprintf(name, sizeof name, "TBlk%d", block);
  ObjectQueue queue;
  objectList = &queue;
  v->handleStaticCollision();
  auto* node = new ObjectQueueNode(name);
  queue.addList(node);
  v->handleStaticCollision();
  GroundVehicle* other = newVehicle(&type);
  other->objectType = nullptr;
  node->addNode(other);
  v->handleStaticCollision();
  node->head = node->tail = nullptr;
  other->queueNext = nullptr;
  queue.head = queue.tail = nullptr;
  delete node;
  objectList = saved;
  v->dynamics = nullptr;
  deleteVehicle(other);
  deleteVehicle(v);
}

// A mine check on a tile at the map's edge or off it, with no armor block, and a vehicle at a corner of a one-tile
// map (the 3 by 3 count reaches tiles outside).
TEST(gvnet_mine_check_at_the_map_edge_and_off_it) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  MapTile tiles[4] = {};
  ScenarioMap map;
  map.map = tiles, map.width = 2, map.height = 2;
  GameMap = &map;
  _ObjectPosition position;
  v->objPosition = &position;
  for (int32_t row = -1; row <= 2; ++row)
    for (int32_t col = -1; col <= 2; ++col) {
      position.row = row, position.col = col;
      position.cellRow = position.cellCol = (row + col) & 1 ? 2 : 0;
      for (uint32_t bits : {0u, 0x1800u, 0x6000u, 0x1e7f800u}) {
        for (auto& t : tiles) t.word1 = bits;
        v->field934 = (row + col) & 1;
        v->mineCheck();
      }
    }
  v->objPosition = nullptr;
  GameMap = nullptr;
  deleteVehicle(v);
}

// A status word that names the roster by an index past its 24 places, or a part no list holds, and a move word with
// no path: no mover and no path are set (the original reads them through address 0 or past its table).
TEST(gvnet_status_and_move_words_past_the_tables) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  MechWarrior* pilot = newPilot(v);
  // A roster of 24 movers on a network game, its table exactly that long: an index past it must not be read.
  static Mover* roster[24];
  WarriorHooks savedWarrior = warriorHooks;
  WeaponChunkHooks savedChunks = weaponChunkHooks;
  static MultiPlayer player;
  player.isServer = 1;
  for (int32_t i = 0; i < 24; i++) player.roster[i] = roster[i];
  void* const savedPlayer = events.MPlayer;
  events.MPlayer = &player;
  weaponChunkHooks.numMovers = [] { return 24; };
  for (uint32_t index : {0u, 23u, 24u, 31u, 1023u}) {
    for (uint32_t kind : {1u, 2u, 3u, 4u, 5u, 7u}) {
      v->handleStatusChunk(0, kind << 5 | index << 8);
      v->handleStatusChunk(0, kind << 5 | index << 8 | 8);
    }
  }
  warriorHooks = savedWarrior;
  events.MPlayer = savedPlayer;
  weaponChunkHooks = savedChunks;
  v->handleMoveChunk(0x12345678u);
  v->buildMoveChunk();
  v->buildStatusChunk();
  setPath(pilot, 1, 0, 10.0f, 20.0f);  // (a path to follow, and no dynamics, control, position or map)
  GameMap = nullptr;
  v->crashAvoidanceSystem();
  v->netUpdateMovement();
  int8_t steer = 0, throttle = 0;
  float turn = 0;
  int32_t mode = -1, low = 0, high = 0;
  v->netUpdateMovePath(steer, throttle, turn, mode, low, high);
  v->buildMoveChunk();
  v->handleMoveChunk(0x12345678u);
  deletePilot(pilot);
  v->pilot = nullptr;
  deleteVehicle(v);
}

namespace {
struct CountingType : ObjectType {
  int32_t struck = 0;
  int32_t handleCollision(GameObject*, GameObject*) override {
    ++struck;
    return 0;
  }
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
}  // namespace

// FIX (bug), the bug-fix switch on: an object with no type at the head of the block's list is stepped past, and the
// object after it is reached (the original's loop stays on the typeless one for good; with the switch off the port
// does too, which this test doesn't run).
TEST(gvnet_static_collision_steps_past_an_object_with_no_type) {
  World world;
  const bool savedSwitch = mcfix::options().bugFixes;
  mcfix::options().bugFixes = true;
  GroundVehicleType type;
  type.extentRadius = 5.0f;
  GroundVehicle* v = newVehicle(&type);
  GroundVehicleDynamics dynamics;
  dynamics.velocity = 5.0f;
  v->dynamics = &dynamics;
  v->field24 = 1;
  int32_t block = 0, vertex = 0;
  v->getBlockAndVertexNumber(block, vertex);
  char name[16];
  std::snprintf(name, sizeof name, "TBlk%d", block);
  ObjectQueue* saved = objectList;
  ObjectQueue queue;
  objectList = &queue;
  auto* node = new ObjectQueueNode(name);
  queue.addList(node);
  alignas(CountingType) static unsigned char room[sizeof(CountingType)];
  auto* counting = ::new (static_cast<void*>(room)) CountingType;
  counting->extentRadius = 5.0f;
  GroundVehicle* typeless = newVehicle(&type);
  typeless->objectType = nullptr;
  GroundVehicle* real = newVehicle(&type);
  real->objectType = counting;
  real->objectClass = 0x10;
  real->field24 = 1;
  node->addNode(typeless);
  node->addNode(real);
  v->handleStaticCollision();
  EXPECT(counting->struck == 1);
  node->head = node->tail = nullptr;
  typeless->queueNext = real->queueNext = nullptr;
  queue.head = queue.tail = nullptr;
  delete node;
  objectList = saved;
  v->dynamics = nullptr;
  mcfix::options().bugFixes = savedSwitch;
  deleteVehicle(real);
  deleteVehicle(typeless);
  deleteVehicle(v);
}
