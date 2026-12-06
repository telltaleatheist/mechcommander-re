// The ground vehicles' movement (docs/vehicles.md): where the original reads or writes through address 0 or past its
// memory, the port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the
// original would take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>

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
    dir = std::string(MCG_TEST_TMP) + "/gvmove_bounds";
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
    EXPECT(cache.init(0x40000, "gvmove objects") == 0);
    EXPECT(sys.init(0x40000, "gvmove system") == 0);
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

// getSpeedState with no appearance (the original reads its +0x74 through address 0), and what it answers for a
// GVAppearance's states; getThrottle with no control or no orders (through address 0), and its sign.
TEST(gvmove_slots_with_no_appearance_or_orders) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  EXPECT(v->appearance == nullptr && v->getSpeedState() == 0);
  alignas(GVAppearance) static uint8_t room[sizeof(GVAppearance)];  // (its destroy needs a type: never run)
  auto* appearance = ::new (room) GVAppearance;
  v->appearance = appearance;
  v->field8b8 = 1;
  appearance->state = 1;
  EXPECT(v->getSpeedState() == 2);
  appearance->state = 0;
  EXPECT(v->getSpeedState() == 0);
  v->appearance = nullptr;
  EXPECT(v->control == nullptr && v->getThrottle() == 0);
  Orders orders;
  v->control = &orders.control;
  orders.control.data = nullptr;
  EXPECT(v->getThrottle() == 0);
  orders.control.data = &orders.data;
  orders.data.throttle = -37;
  EXPECT(v->getThrottle() == -37);
  v->field8a4 = 0;
  EXPECT(v->canMove() == 0);
  deleteVehicle(v);
}

// calcThrottleLimits with no position or map (the original reads them through address 0), a cell off the map, and a
// chassis or tile past the throttle tables: the limits stay, or the entry is 1.0.
TEST(gvmove_throttle_limits_off_the_map_and_past_the_tables) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  int32_t low = -100, high = 70000;
  v->calcThrottleLimits(low, high);
  EXPECT(low == -100 && high == 70000);
  _ObjectPosition position;
  v->objPosition = &position;
  GameMap = nullptr;
  v->calcThrottleLimits(low, high);
  EXPECT(low == -100 && high == 70000);
  MapTile tiles[4] = {};
  ScenarioMap map;
  map.map = tiles, map.width = 2, map.height = 2;
  GameMap = &map;
  position.row = 5, position.col = 1;
  v->calcThrottleLimits(low, high);
  EXPECT(low == -100 && high == 70000);
  position.row = -1, position.col = 0;
  v->calcThrottleLimits(low, high);
  EXPECT(low == -100 && high == 70000);
  position.row = 1, position.col = 1;
  v->calcThrottleLimits(low, high);  // (cut to 16 bits, as the original's)
  EXPECT(low == -100 && high == 4464);
  const float saved = TileThrottleMultiplier[0];
  TileThrottleMultiplier[0] = 0.5f;
  low = -100, high = 100;
  v->calcThrottleLimits(low, high);
  EXPECT(low == -50 && high == 50);
  *(reinterpret_cast<uint8_t*>(v->name) + (0xdc - 0xc8)) = 200;  // (a chassis past the three the tables have)
  low = -100, high = 100;
  v->calcThrottleLimits(low, high);
  EXPECT(low == -100 && high == 100);
  tiles[3].word0 = 0x7f, tiles[3].word1 = 0x7f;
  *(reinterpret_cast<uint8_t*>(v->name) + (0xdc - 0xc8)) = 0;
  v->calcThrottleLimits(low, high);
  EXPECT(low == -100 && high == 100);
  TileThrottleMultiplier[0] = saved;
  v->objPosition = nullptr;
  deleteVehicle(v);
}

// Every movement function with no pilot (the original reads the pilot's orders through address 0): nothing is
// chosen, the throttle is 0, and the turret turns for the vehicle's own bearing.
TEST(gvmove_functions_with_no_pilot) {
  World world;
  GroundVehicleDynamicsType dynamics;
  dynamics.maxTurretYawRate = 90;
  GroundVehicleType type;
  type.dynamics = &dynamics;
  GroundVehicle* v = newVehicle(&type);
  v->updateMoveStateGoal();
  EXPECT(v->pivotTo() == 0);
  int8_t steer = 3, throttle = 40;
  float turn = 5.0f;
  int32_t newMode = -1, low = -100, high = 100;
  EXPECT(v->updateMovePath(steer, throttle, turn, newMode, low, high) == 0);
  EXPECT(steer == 3 && newMode == -1);
  v->setNextMovePath(throttle);
  EXPECT(throttle == 40);
  v->updateMovement();  // (no control: nothing)
  v->turretRotation = 90.0f;
  v->updateTurret(0.0f);  // (no control: nothing)
  Orders orders;
  v->control = &orders.control;
  v->updateTurret(0.0f);
  EXPECT(orders.data.field08 == -64);
  v->setControlSettings(steer, throttle, turn, low, high);  // (no pilot: no path, not running)
  EXPECT(throttle == 0 && orders.data.throttle == 0 && orders.data.field0a == 3 && orders.data.field14 == 1);
  orders.data.throttle = 50;
  v->updateMovement();
  EXPECT(orders.data.throttle == 0);
  type.dynamics = nullptr;
  deleteVehicle(v);
}

// A pilot's pivot with no control and no type (the original writes the steering through address 0 and reads the
// rates from the type's dynamics through address 0): it still pivots, and the rates are 0.
TEST(gvmove_pivot_with_no_orders_or_type) {
  World world;
  GroundVehicle* v = newVehicle(nullptr);
  MechWarrior* pilot = newPilot(v);
  setPath(pilot, 1, 0, -100.0f, 0.0f);
  pilot->moveOrders.moveMode = 3, pilot->moveOrders.moveModeGoal = 3;
  EXPECT(v->objectType == nullptr && v->pivotTo() == 1);
  pilot->moveOrders.moveMode = 4, pilot->moveOrders.moveModeGoal = 4;
  EXPECT(v->pivotTo() == 0 && pilot->moveOrders.moveModeGoal == 1);  // (the point is behind: out of mode 4's range)
  Orders orders;
  v->control = &orders.control;
  pilot->moveOrders.moveMode = 3, pilot->moveOrders.moveModeGoal = 3;
  EXPECT(v->pivotTo() == 1 && orders.data.field10 == 1);
  v->pilot = nullptr;
  deletePilot(pilot);
  deleteVehicle(v);
}

// A path whose current step is past its list of steps (the original reads the step through its index): no step.
TEST(gvmove_path_step_past_the_list) {
  World world;
  GroundVehicleType type;
  GroundVehicleDynamicsType dynamics;
  type.dynamics = &dynamics;
  GroundVehicle* v = newVehicle(&type);
  MechWarrior* pilot = newPilot(v);
  Orders orders;
  v->control = &orders.control;
  MovePath* path = pilot->moveOrders.movePath[0];
  path->numSteps = path->numStepsWhenNotPaused = 300;
  path->curStep = 250;
  pilot->moveOrders.yieldUntil = 0.0f;  // (not yielding: no resumePath at the end of pivotTo)
  pilot->moveOrders.moveMode = 3, pilot->moveOrders.moveModeGoal = 3;
  EXPECT(v->pivotTo() == 0 && pilot->moveOrders.moveModeGoal == 1);
  pilot->curTacOrder.code = 0x11;
  pilot->moveOrders.moveModeGoal = 1;
  v->updateMoveStateGoal();
  EXPECT(pilot->moveOrders.moveModeGoal == 1);
  int8_t steer = 0, throttle = 60;
  float turn = 0.0f;
  int32_t newMode = -1, low = -100, high = 100;
  EXPECT(v->updateMovePath(steer, throttle, turn, newMode, low, high) == 0 && throttle == 0 && newMode == -1);
  path->curStep = -5;
  throttle = 60;
  EXPECT(v->updateMovePath(steer, throttle, turn, newMode, low, high) == 0 && throttle == 0);
  v->pilot = nullptr;
  type.dynamics = nullptr;
  deletePilot(pilot);
  deleteVehicle(v);
}

// A group's point that has no pilot (the original asks its path and distance through address 0): nobody to yield
// to, the pilot's wait is cleared.
TEST(gvmove_yield_to_a_point_with_no_pilot) {
  World world;
  GroundVehicleType type;
  GroundVehicleDynamicsType dynamics;
  type.dynamics = &dynamics;
  GroundVehicle* v = newVehicle(&type);
  GroundVehicle* point = newVehicle(&type);
  MechWarrior* pilot = newPilot(v);
  MoverGroup group;
  group.point = point;
  v->group = &group;
  pilot->curTacOrder.unitOrder = 1;
  pilot->curTacOrder.code = 2;
  pilot->moveOrders.waitUntil = 3.0f;
  v->lastHustleTime = -999.0f;
  setPath(pilot, 1, 0, 5000.0f, 5000.0f);
  int8_t steer = 0, throttle = 0;
  float turn = 0.0f;
  int32_t newMode = -1, low = -100, high = 100;
  EXPECT(point->getPilot() == nullptr);
  v->updateMovePath(steer, throttle, turn, newMode, low, high);
  EXPECT(pilot->moveOrders.waitUntil == -1.0f);
  v->pilot = nullptr;
  v->group = nullptr;
  type.dynamics = nullptr;
  deletePilot(pilot);
  deleteVehicle(point);
  deleteVehicle(v);
}
