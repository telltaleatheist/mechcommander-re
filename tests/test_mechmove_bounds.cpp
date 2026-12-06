// The BattleMechs' movement (docs/mechs.md, "Movement"): where the original reads or writes through address 0 or past
// its memory, the port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case
// the original would take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <filesystem>
#include <new>
#include <string>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/control.h"
#include "Object/group.h"
#include "Object/mech.h"
#include "Object/mechctrl.h"
#include "Object/mechdyn.h"
#include "Object/mover.h"
#include "Object/warrior.h"
#include "Sound/soundsys.h"
#include "ai/move.h"
#include "check.h"
#include "gui/events.h"
#include "main.h"
#include "sprite/mactor.h"

namespace {

// The heaps (objectCache and systemHeap, the paths and the pilot come from them), a frame of 0.1 seconds, no sound
// system and nothing else.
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
  SoundSystem* savedSound = soundSystem;
  float savedFrame = shell.frameLength;
  AssertHooks savedAsserts = assertHooks;
  BattleMechHooks savedHooks = battleMechHooks;
  std::string dir;

  World() {
    dir = std::string(MCG_TEST_TMP) + "/mechmove_bounds";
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
    EXPECT(cache.init(0x40000, "mechmove objects") == 0);
    EXPECT(sys.init(0x40000, "mechmove system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    sensorSystemManager = nullptr, potentialContactManager = nullptr;
    MasterComponentList = new MasterComponent[0x40]();
    NumMasterComponents = 0x40;
    Mover::numMovers = 1, Mover::sortList = nullptr;
    soundSystem = nullptr;
    shell.frameLength = 0.1f;
    battleMechHooks.updateJump = nullptr;
  }
  ~World() {
    objectCache = savedCache, systemHeap = savedSystem;
    sensorSystemManager = savedSensors, potentialContactManager = savedContacts;
    delete[] MasterComponentList;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    Mover::numMovers = savedNumMovers, Mover::sortList = savedSortList;
    soundSystem = savedSound;
    shell.frameLength = savedFrame;
    assertHooks = savedAsserts;
    battleMechHooks = savedHooks;
    cache.destroy();
    sys.destroy();
  }
};

// A type whose dynamics turn 90 degrees a second (legs, torso and pivot), the torso 120 degrees at most.
struct Type {
  MechDynamicsType dynamics;
  BattleMechType type;
  Type() {
    dynamics.maxTorsoYawRate = dynamics.maxMechYawRate = dynamics.maxMechPivotRate = 90;
    dynamics.maxTorsoYaw = 120;
    type.dynamics = &dynamics;
  }
  ~Type() { type.dynamics = nullptr; }
};

BattleMech* newMech(BattleMechType* type) {
  auto* m = ::new BattleMech;
  m->objectType = type;
  m->BattleMech::init();
  m->field170 = -1.0f;
  return m;
}
void deleteMech(BattleMech* m) {
  Mover::numMovers = 1;
  m->control = nullptr;
  m->appearance = nullptr;
  m->pilot = nullptr;
  m->group = nullptr;
  m->~BattleMech();
  ::operator delete(static_cast<void*>(m));
}
MechWarrior* newPilot(BattleMech* m) {
  auto* pilot = ::new MechWarrior;
  pilot->init();
  pilot->vehicle = m;
  m->pilot = pilot;
  return pilot;
}
void deletePilot(MechWarrior* pilot) {
  pilot->~MechWarrior();
  ::operator delete(static_cast<void*>(pilot));
}

// The pilot's current path: its steps, the current one, the first step at (x, y, 0).
void setPath(MechWarrior* pilot, int32_t numSteps, int32_t current, float x, float y) {
  MovePath* path = pilot->moveOrders.movePath[0];
  path->numSteps = path->numStepsWhenNotPaused = numSteps;
  path->curStep = current;
  path->stepList[0].destination = vector_3d{x, y, 0.0f};
}

// A control with orders, in our own memory.
struct Orders {
  Control control;
  MechControlData data;
  Orders() { control.data = &data; }
  ~Orders() { control.data = nullptr; }
};

// A MechActor with no type, in our own memory (its destroy needs a type: never run).
MechActor* bareActor() {
  alignas(MechActor) static uint8_t room[sizeof(MechActor)];
  return ::new (room) MechActor;
}

}  // namespace

// getSpeedState, getBodyState and the speeds with no appearance (the original reads the actor's gesture and its
// gestures' velocities through address 0), and the two states for a gesture past their 28-entry tables (the original
// reads past them): 0, the speeds 0.
TEST(mechmove_states_with_no_actor_or_a_gesture_past_the_tables) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  EXPECT(m->appearance == nullptr && m->getSpeedState() == 0 && m->getBodyState() == 0);
  EXPECT(m->legStatus == 0 && m->calcMaxSpeed() == 0.0f);
  int32_t state = 0, percent = 0;
  EXPECT(m->calcSpriteSpeed(5.0f, 0, state, percent) == 3 && state == 3 && percent == 100);
  EXPECT(m->calcSpriteSpeed(0.0f, 0, state, percent) == 0 && state == 1);
  MechActor* actor = bareActor();
  m->appearance = actor;
  actor->gesture = 3;
  EXPECT(m->getSpeedState() == 1 && m->getBodyState() == 2);
  actor->gesture = 28;
  EXPECT(m->getSpeedState() == 0 && m->getBodyState() == 0);
  actor->gesture = -1;
  EXPECT(m->getSpeedState() == 0 && m->getBodyState() == 0);
  actor->gesture = 0x7fffffff;
  EXPECT(m->getSpeedState() == 0 && m->getBodyState() == 0);
  deleteMech(m);
}

// Every movement function with no pilot, appearance, control or sound system (the original reads the pilot's orders,
// the actor's gestures and the orders through address 0, and plays the shutdown and startup samples through it):
// nothing is chosen or asked, the throttle and steering written only once there are orders.
TEST(mechmove_functions_with_no_pilot_actor_orders_or_sound) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  m->updateMoveStateGoal();
  EXPECT(m->pivotTo() == 0);
  int8_t steer = 3, throttle = 40;
  float turn = 5.0f;
  int32_t gesture = 2, newMode = -1, low = 0x23, high = 100;
  EXPECT(m->updateMovePath(steer, throttle, turn, gesture, newMode, low, high) == 0);
  EXPECT(steer == 3 && throttle == 40 && turn == 5.0f && gesture == 2 && newMode == -1);
  m->setNextMovePath(throttle, gesture);
  EXPECT(throttle == 40 && gesture == 2);
  gesture = 6;
  m->jumping = 1;
  m->setControlSettings(steer, throttle, turn, gesture, low, high);
  EXPECT(m->jumping == 1 && gesture == 6);
  m->jumping = 0;
  m->torsoRotation = 30.0f;
  m->updateTorso(0.0f);
  m->updateMovement();
  m->shutDownThisFrame = 1;
  m->updateMovement();
  EXPECT(m->shutDownThisFrame == 0 && m->status == 0);
  m->startUpThisFrame = 1;
  m->updateMovement();
  EXPECT(m->startUpThisFrame == 0);
  m->disableThisFrame = 1;
  m->updateMovement();
  EXPECT(m->disableThisFrame == 0);
  Orders orders;
  m->control = &orders.control;
  m->updateTorso(0.0f);  // (torso 30: the most 9 a frame, all of it to the left)
  EXPECT(orders.data.field08 == -64);
  m->setControlSettings(steer, throttle, turn, gesture, low, high);
  EXPECT(orders.data.field0a == 3);
  orders.data.throttle = 7;
  m->shutDownThisFrame = 1;
  m->updateMovement();
  EXPECT(orders.data.throttle == 100);
  orders.data.throttle = 7;
  m->updateMovement();  // (the frame: no pilot, nothing asked of the throttle)
  EXPECT(orders.data.throttle == 7);
  deleteMech(m);
}

// A pilot's pivots and walks with no orders, appearance or type (the original writes the steering through address 0,
// asks the actor to stand through it, reads the ordered throttle and the rates from the type's dynamics through it):
// it still pivots and walks, at rate 0, from a throttle of 0.
TEST(mechmove_pivot_with_no_orders_actor_or_type) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  m->objectType = nullptr;
  MechWarrior* pilot = newPilot(m);
  setPath(pilot, 1, 0, -100.0f, 0.0f);
  pilot->moveOrders.moveMode = 3, pilot->moveOrders.moveModeGoal = 3;
  EXPECT(m->pivotTo() == 1);
  pilot->moveOrders.moveMode = 4, pilot->moveOrders.moveModeGoal = 4;
  m->pivotTo();
  m->updateMoveStateGoal();
  int8_t steer = 0, throttle = 60;
  float turn = 0.0f;
  int32_t gesture = -1, newMode = -1, low = 0x23, high = 100;
  pilot->moveOrders.moveMode = pilot->moveOrders.moveModeGoal = 1;
  m->updateMovePath(steer, throttle, turn, gesture, newMode, low, high);
  EXPECT(gesture == 2 && throttle == 0);  // (a walk; no orders, the throttle 0)
  pilot->moveOrders.moveMode = pilot->moveOrders.moveModeGoal = 2;
  m->updateMovePath(steer, throttle, turn, gesture, newMode, low, high);
  EXPECT(gesture == 4 && throttle == -10);  // (backward, cut short at rate 0: the ordered throttle, 0, less 10)
  m->objectType = &t.type;
  m->pilot = nullptr;
  deletePilot(pilot);
  deleteMech(m);
}

// A path whose current step is past its list of steps, or before it (the original reads the step through its
// index): no step. The move path stands the mech still, the jump keeps its goal, the pivot and the goal have no
// point to turn to.
TEST(mechmove_path_step_past_the_list) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  MechWarrior* pilot = newPilot(m);
  Orders orders;
  m->control = &orders.control;
  MovePath* path = pilot->moveOrders.movePath[0];
  path->numSteps = path->numStepsWhenNotPaused = 300;
  path->curStep = 250;
  pilot->moveOrders.yieldUntil = 0.0f;  // (not yielding: no resumePath at the end of pivotTo)
  pilot->moveOrders.moveMode = 3, pilot->moveOrders.moveModeGoal = 3;
  EXPECT(m->pivotTo() == 0 && pilot->moveOrders.moveModeGoal == 1);
  pilot->curTacOrder.code = 0x11;
  pilot->moveOrders.moveModeGoal = 2;
  m->updateMoveStateGoal();
  EXPECT(pilot->moveOrders.moveModeGoal == 2);
  int8_t steer = 0, throttle = 60;
  float turn = 0.0f;
  int32_t gesture = -1, newMode = -1, low = 0x23, high = 100;
  EXPECT(m->updateMovePath(steer, throttle, turn, gesture, newMode, low, high) == 0 && gesture == 1);
  path->curStep = -5;
  gesture = -1;
  EXPECT(m->updateMovePath(steer, throttle, turn, gesture, newMode, low, high) == 0 && gesture == 1);
  m->jumpGoal = vector_3d{1.0f, 2.0f, 3.0f};
  gesture = 6;
  m->setControlSettings(steer, throttle, turn, gesture, low, high);
  EXPECT(m->jumpGoal.x == 1.0f && m->jumpGoal.y == 2.0f && m->jumpGoal.z == 3.0f);
  m->pilot = nullptr;
  deletePilot(pilot);
  deleteMech(m);
}

// A group's point that has no pilot (the original asks its path and distance through address 0): nobody to wait
// for, the pilot's wait is cleared.
TEST(mechmove_wait_for_a_point_with_no_pilot) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  BattleMech* point = newMech(&t.type);
  MechWarrior* pilot = newPilot(m);
  MoverGroup group;
  group.point = point;
  m->group = &group;
  pilot->curTacOrder.unitOrder = 1;
  pilot->curTacOrder.code = 2;
  pilot->moveOrders.waitUntil = 3.0f;
  m->lastHustleTime = -999.0f;
  setPath(pilot, 1, 0, 5000.0f, 5000.0f);
  int8_t steer = 0, throttle = 0;
  float turn = 0.0f;
  int32_t gesture = -1, newMode = -1, low = 0x23, high = 100;
  EXPECT(point->getPilot() == nullptr);
  m->updateMovePath(steer, throttle, turn, gesture, newMode, low, high);
  EXPECT(pilot->moveOrders.waitUntil == -1.0f);
  m->pilot = nullptr;
  m->group = nullptr;
  deletePilot(pilot);
  deleteMech(point);
  deleteMech(m);
}
