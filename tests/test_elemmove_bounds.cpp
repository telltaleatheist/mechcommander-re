// The elementals' movement (docs/elementals.md, "Movement"): where the original reads or writes through address 0, the
// port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the original
// would take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>

#include "Engine/crater.h"
#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/control.h"
#include "Object/elemctrl.h"
#include "Object/elemntl.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "Object/warrior.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "check.h"
#include "gui/events.h"
#include "main.h"

namespace {

// The heaps (the pilot and its paths come from them); no land, crater manager or scenario.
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
  Terrain* savedLand = land;
  CraterManager* savedCraters = craterManager;
  Scenario* savedScenario = events.scenario;
  AssertHooks savedAsserts = assertHooks;
  std::string dir;

  World() {
    dir = std::string(MCG_TEST_TMP) + "/elemmove_bounds";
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
    EXPECT(cache.init(0x40000, "elemmove objects") == 0);
    EXPECT(sys.init(0x40000, "elemmove system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    sensorSystemManager = nullptr, potentialContactManager = nullptr;
    MasterComponentList = new MasterComponent[0x40]();
    NumMasterComponents = 0x40;
    Mover::numMovers = 1, Mover::sortList = nullptr;
    land = nullptr, craterManager = nullptr, events.scenario = nullptr;
  }
  ~World() {
    objectCache = savedCache, systemHeap = savedSystem;
    sensorSystemManager = savedSensors, potentialContactManager = savedContacts;
    delete[] MasterComponentList;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    Mover::numMovers = savedNumMovers, Mover::sortList = savedSortList;
    land = savedLand, craterManager = savedCraters, events.scenario = savedScenario;
    assertHooks = savedAsserts;
    cache.destroy();
    sys.destroy();
  }
};

Elemental* newElemental() { return ::new Elemental; }
void deleteElemental(Elemental* e) {
  Mover::numMovers = 1;
  e->control = nullptr;
  e->appearance = nullptr;
  e->pilot = nullptr;
  e->objectType = nullptr;
  e->~Elemental();
  ::operator delete(static_cast<void*>(e));
}
MechWarrior* newPilot(Elemental* e) {
  auto* pilot = ::new MechWarrior;
  pilot->init();
  pilot->vehicle = e;
  e->pilot = pilot;
  return pilot;
}
void deletePilot(MechWarrior* pilot) {
  pilot->~MechWarrior();
  ::operator delete(static_cast<void*>(pilot));
}

// A control with orders, in our own memory.
struct Orders {
  Control control;
  ElementalControlData data;
  Orders() { control.data = &data; }
  ~Orders() { control.data = nullptr; }
};

}  // namespace

// Every movement function with no pilot, no control and no appearance (the original reads the pilot's paths, the
// orders and the actor through address 0): nothing is read or written past the elemental.
TEST(elemmove_functions_with_no_pilot_control_or_actor) {
  World world;
  Elemental* e = newElemental();
  e->jumping = 1;
  EXPECT(e->updateJump() == 0);
  EXPECT(e->pivotTo() == 0);
  e->updateMoveStateGoal();
  int8_t steer = 5, throttle = 40;
  float turn = 2.0f;
  int32_t jump = -1, newMode = -1, low = -100, high = 100;
  EXPECT(e->updateMovePath(steer, throttle, turn, jump, newMode, low, high) == 0);
  EXPECT(steer == 5 && throttle == 40 && jump == -1 && newMode == -1);
  e->setNextMovePath(throttle, jump);
  EXPECT(jump == -1);
  const vector_3d goal = e->jumpGoal;
  jump = 2;
  e->setControlSettings(steer, throttle, turn, jump, low, high);
  EXPECT(throttle == 0 && e->jumping == 1 && e->jumpGoal.x == goal.x);
  jump = 1;
  e->setControlSettings(steer, throttle, turn, jump, low, high);
  EXPECT(throttle == 100);
  e->disableThisFrame = 1;
  e->updateMovement();
  EXPECT(e->disableThisFrame == 0);
  e->updateMovement();
  deleteElemental(e);
}

// A pilot with neither of its paths (the original's getMovePath asserts, then reads through address 0): no steps,
// no wander point, no jump goal from a step.
TEST(elemmove_pilot_with_no_paths) {
  World world;
  Elemental* e = newElemental();
  MechWarrior* pilot = newPilot(e);
  MovePath* saved[2] = {pilot->moveOrders.movePath[0], pilot->moveOrders.movePath[1]};
  pilot->moveOrders.movePath[0] = pilot->moveOrders.movePath[1] = nullptr;
  Orders orders;
  e->control = &orders.control;
  pilot->moveOrders.moveModeGoal = 2;
  e->updateMoveStateGoal();
  EXPECT(pilot->moveOrders.moveModeGoal == 1);
  int8_t steer = 0, throttle = 0;
  float turn = 0.0f;
  int32_t jump = -1, newMode = -1, low = -100, high = 100;
  EXPECT(e->updateMovePath(steer, throttle, turn, jump, newMode, low, high) == 0);
  EXPECT(jump == 0);
  pilot->moveOrders.moveMode = 3, pilot->moveOrders.moveModeGoal = 3;
  EXPECT(e->pivotTo() == 0 && pilot->moveOrders.moveModeGoal == 1);
  pilot->moveOrders.moveMode = 5, pilot->moveOrders.moveModeGoal = 5;
  EXPECT(e->pivotTo() == 0);
  const vector_3d goal = e->jumpGoal;
  e->jumping = 0;
  jump = 2;
  e->setControlSettings(steer, throttle, turn, jump, low, high);
  EXPECT(e->jumping == 1 && e->jumpGoal.x == goal.x && orders.data.throttle == 0);
  e->typeCanJump = 0;
  e->updateMovement();
  pilot->moveOrders.movePath[0] = saved[0], pilot->moveOrders.movePath[1] = saved[1];
  e->control = nullptr;
  deletePilot(pilot);
  deleteElemental(e);
}

// update with no land and no scenario (the original reads the scenario's +0x278 and calls markSeen on address 0),
// then with no control (the original reads its orders through address 0): what it has walked is cleared, it answers
// 1.
TEST(elemmove_update_with_no_land_scenario_or_control) {
  World world;
  Elemental* e = newElemental();
  e->alignment = 1;
  e->field7c8 = 5000.0f;
  EXPECT(e->update() == 1);
  EXPECT(e->field7c8 == 0.0f);
  deleteElemental(e);
}

// A dead one burning out with no crater manager (the original calls addCrater on address 0): its explosion (none
// for a type with no explosion object), no crater, burnt out.
TEST(elemmove_update_burns_out_with_no_crater_manager) {
  World world;
  Elemental* e = newElemental();
  ObjectType type;
  type.explosionObject = -1;
  e->objectType = &type;
  e->status = 2;
  e->field794 = 0.3f;
  EXPECT(e->update() == 1);
  int32_t burning;
  std::memcpy(&burning, e->field798, sizeof burning);
  EXPECT(burning == 1);
  deleteElemental(e);
}
