// The BattleMechs' movement, jumps, mines and collisions (docs/mechs.md, "Movement" and "Jumps, mines and
// collisions"): where the original reads or writes through address 0 or past
// its memory, the port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case
// the original would take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>

#include "Engine/crater.h"
#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/artlry.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/control.h"
#include "Object/elemntl.h"
#include "Object/group.h"
#include "Object/gvehicl.h"
#include "Object/mech.h"
#include "Object/mechctrl.h"
#include "Object/mechdyn.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/team.h"
#include "Object/warrior.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "fixes/fixes.h"
#include "check.h"
#include "celltables.h"
#include "gui/events.h"
#include "main.h"
#include "mission/scenario.h"
#include "sprite/mactor.h"
#include "sprite/spritree.h"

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
  ObjectTypeManager* savedTypes = objectTypeManager;
  CraterManager* savedCraters = craterManager;
  ObjectQueue* savedList = objectList;
  ScenarioMap* savedMap = GameMap;
  UserHeap* savedTypeCache = ObjectTypeManager::objectTypeCache;
  int32_t savedMineExplosion = MineExplosion;
  int32_t savedVertices = Terrain::verticesBlockSide, savedBlocks = Terrain::blocksMapSide;
  float savedMetersPerVertex = Terrain::metersPerVertex, savedMetersMapSide = Terrain::metersMapSide;
  Terrain* savedLand = land;
  Scenario* savedScenario = events.scenario;
  ElementalHooks savedElementalHooks = elementalHooks;
  ObjectTypeHooks savedTypeHooks = objectTypeHooks;
  uint8_t savedPrints = footPrints;
  bool savedFixes = mcfix::options().bugFixes;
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
    battleMechHooks = BattleMechHooks{};
    objectTypeManager = nullptr, craterManager = nullptr, objectList = nullptr, GameMap = nullptr;
    MineExplosion = -1;
  }
  ~World() {
    objectTypeManager = savedTypes, craterManager = savedCraters, objectList = savedList, GameMap = savedMap;
    ObjectTypeManager::objectTypeCache = savedTypeCache;
    MineExplosion = savedMineExplosion;
    Terrain::verticesBlockSide = savedVertices, Terrain::blocksMapSide = savedBlocks;
    Terrain::metersPerVertex = savedMetersPerVertex, Terrain::metersMapSide = savedMetersMapSide;
    land = savedLand, events.scenario = savedScenario;
    elementalHooks = savedElementalHooks, objectTypeHooks = savedTypeHooks;
    footPrints = savedPrints;
    mcfix::options().bugFixes = savedFixes;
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

// A mech whose pilotingCheck (+0x1ec) does nothing: one with no profile has no inventory for the real one to read.
struct NoCheckMech : BattleMech {
  void pilotingCheck(uint32_t, float) override {}
};
template <class M = BattleMech>
M* newMech(BattleMechType* type) {
  auto* m = ::new M;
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

// A sprite tree whose jump gesture (0x14) has frames, in our own memory (its destroy frees through the sprite
// manager: never run).
SpriteTree* jumpTree(uint32_t frames) {
  alignas(SpriteTree) static uint8_t room[sizeof(SpriteTree)];
  static SpriteTreeInfo info{0x1c, 0, 4};
  static SpriteTreeGesture gestures[0x1c] = {};
  gestures[0x14].numFrames = frames;
  auto* tree = ::new (room) SpriteTree;
  tree->info = &info;
  tree->gestures = gestures;
  return tree;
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

// The jumps with no actor, type, jump points, pilot, path, dynamics or orders (the original reads the actor's frame,
// the points, the pilot's path, the yaw rate and the orders through address 0): where it stands, nothing turned or
// asked, the jump still ended or flown.
TEST(mechmove_jumps_with_no_actor_type_points_pilot_or_orders) {
  World world;
  Type t;
  BattleMech* m = newMech<NoCheckMech>(&t.type);
  m->position = vector_3d{100.0f, 200.0f, 5.0f};
  vector_3d at = m->getJumpPosition(1);
  EXPECT(at.x == 100.0f && at.y == 200.0f && at.z == 5.0f);
  m->jumping = 1;
  EXPECT(m->updateJump() == 0 && m->jumping == 1);
  MechActor* actor = bareActor();
  actor->type = jumpTree(10);
  actor->goalSet = 1;  // (the actor's ask for the jump gesture refused: it has no object or transitions)
  m->appearance = actor;
  at = m->getJumpPosition(0);  // (no jump points)
  EXPECT(at.x == 100.0f && at.y == 200.0f && at.z == 5.0f);
  m->objectType = nullptr;
  at = m->getJumpPosition(0);
  EXPECT(at.x == 100.0f && at.y == 200.0f && at.z == 5.0f);
  actor->jumping = actor->jumpReady = 0;  // (landed: the jump ends with no pilot or path)
  EXPECT(m->updateJump() == 1 && m->jumping == 0);
  m->jumping = 1;
  actor->jumping = 1;
  actor->airborne = 1;  // (flying, no type or orders: no turn asked)
  m->jumpGoal = vector_3d{100.0f, 300.0f, 0.0f};
  EXPECT(m->updateJump() == 1);
  actor->airborne = 0;
  actor->inTransition = 0;  // (ready to go, no orders: no throttle)
  EXPECT(m->updateJump() == 1 && actor->jumpReady == 1);
  MechWarrior* pilot = newPilot(m);  // (a pilot with no path)
  pilot->moveOrders.movePath[0]->numStepsWhenNotPaused = 0;
  actor->jumping = actor->jumpReady = 0;
  EXPECT(m->updateJump() == 1 && m->jumping == 0);
  m->objectType = &t.type;
  m->appearance = nullptr;
  m->pilot = nullptr;
  deletePilot(pilot);
  deleteMech(m);
}

// A jump point outside the types' heap (the jump frame past the jump's points, or before them: the original reads
// past the heap): (0, 0, 0), so the point is where it stands; one inside it is read.
TEST(mechmove_jump_point_outside_the_type_heap) {
  World world;
  Type t;
  UserHeap types;
  EXPECT(types.init(0x1000, "mechmove types") == 0);
  ObjectTypeManager::objectTypeCache = &types;
  BattleMech* m = newMech(&t.type);
  m->position = vector_3d{100.0f, 200.0f, 5.0f};
  MechActor* actor = bareActor();
  actor->type = jumpTree(10);
  actor->jumpHeights = nullptr;
  m->appearance = actor;
  uint8_t* last = types.getHeapPtr() + types.totalSize - 12;  // (its memory: tSize, a page more, is committed)
  const float point[3] = {1.0f, 2.0f, 3.0f};
  std::memcpy(last, point, 12);
  t.type.jumpData = last;
  actor->frames[0] = 0;
  vector_3d at = m->getJumpPosition(0);
  EXPECT(at.z == 5.0f + 60.0f);
  for (int32_t frame : {1, 9, 1000, -1, -0x7fffffff}) {
    actor->frames[0] = frame;
    at = m->getJumpPosition(frame & 1);
    EXPECT(at.x == 100.0f && at.y == 200.0f && at.z == 5.0f);
  }
  t.type.jumpData = types.getHeapPtr();
  actor->frames[0] = -1;
  at = m->getJumpPosition(0);
  EXPECT(at.x == 100.0f && at.y == 200.0f && at.z == 5.0f);
  t.type.jumpData = nullptr;
  m->appearance = nullptr;
  ObjectTypeManager::objectTypeCache = nullptr;
  types.destroy();
  deleteMech(m);
}

// The jump jets' effects with no type manager (no jet made: the original sets the owner of address 0) and no crater
// manager (the original adds the crater through address 0): no jets, nothing ended.
TEST(mechmove_jump_effects_with_no_jets_or_craters) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  m->createJumpFX();
  EXPECT(m->jets[0] == nullptr && m->jets[1] == nullptr);
  m->endJumpFX();
  EXPECT(m->jets[0] == nullptr && m->jets[1] == nullptr);
  deleteMech(m);
}

// A static collision with no actor (the original reads its gesture through address 0), no object list or no list
// for its block (it reads the list through address 0), and an object with no type on it, the bug-fix switch on (the
// original's loop never moves on): nothing hit, the walk goes on past it.
TEST(mechmove_static_collision_with_no_actor_or_list) {
  World world;
  Type t;
  mcfix::options().bugFixes = true;
  BattleMech* m = newMech(&t.type);
  m->field24 = 1;
  m->velocity = vector_3d{3.0f, 0.0f, 0.0f};
  m->handleStaticCollision();
  int32_t block = 0, vertex = 0;
  m->getBlockAndVertexNumber(block, vertex);
  char name[16];
  std::snprintf(name, sizeof name, "TBlk%d", block);
  ObjectQueue queue;
  objectList = &queue;
  m->handleStaticCollision();
  auto* node = new ObjectQueueNode(name);
  queue.addList(node);
  BattleMech* other = newMech(&t.type);
  other->objectType = nullptr;
  node->addNode(other);
  m->handleStaticCollision();
  m->field24 = 0;
  m->handleStaticCollision();
  node->head = node->tail = nullptr;
  other->queueNext = nullptr;
  queue.head = queue.tail = nullptr;
  delete node;
  objectList = nullptr;
  other->objectType = &t.type;
  deleteMech(other);
  deleteMech(m);
}

// Crash avoidance with no pilot, path, actor, map or place on the object map, a path step past the list, and no
// control (the original reads them through address 0 or past the list): nothing in the way, or the brake not asked.
TEST(mechmove_crash_avoidance_with_no_pilot_path_actor_or_map) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  EXPECT(m->crashAvoidanceSystem() == 0);
  MechWarrior* pilot = newPilot(m);
  pilot->moveOrders.movePath[0]->numStepsWhenNotPaused = 0;
  EXPECT(m->crashAvoidanceSystem() == 0);
  MovePath* path = pilot->moveOrders.movePath[0];
  for (int32_t step : {0, 1, 250, 1000, -1}) {
    path->numSteps = path->numStepsWhenNotPaused = 300;
    path->curStep = step;
    path->stepList[0].direction = 1;
    pilot->moveOrders.yieldUntil = step & 1 ? 0.0f : -1.0f;
    m->crashAvoidanceSystem();
  }
  MapTile tiles[4] = {};
  for (auto& tile : tiles) tile.word0 = tile.word1 = 0xffffffffu;
  ScenarioMap map;
  map.map = tiles, map.width = 2, map.height = 2;
  GameMap = &map;
  path->curStep = 0;
  path->stepList[0].direction = 0;
  pilot->moveOrders.yieldUntil = -1.0f;
  EXPECT(m->crashAvoidanceSystem() == 1);  // (the step locked, no control: the brake not asked)
  _ObjectPosition position;
  m->objPosition = &position;
  for (int32_t direction : {1, 3, 5, 7}) {
    path->stepList[0].direction = direction;
    m->crashAvoidanceSystem();
  }
  map.map = nullptr;
  m->objPosition = nullptr;
  m->pilot = nullptr;
  deletePilot(pilot);
  deleteMech(m);
}

// A mine check with no map or place on the object map (the original reads them through address 0), on a tile off
// the map, and at the map's far edge (its 3 by 3 count runs past the map's tiles; the original asserts and reads
// past them): nothing read or written outside the tiles.
TEST(mechmove_mine_check_off_the_map_and_at_its_edge) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  m->mineCheck();
  MapTile tiles[4] = {};
  ScenarioMap map;
  map.map = tiles, map.width = 2, map.height = 2;
  GameMap = &map;
  m->mineCheck();
  _ObjectPosition position;
  m->objPosition = &position;
  Terrain::verticesBlockSide = 1, Terrain::blocksMapSide = 2;
  for (int32_t alignment : {-1, 1}) {
    m->alignment = alignment;
    for (int32_t row = -1; row <= 2; ++row)
      for (int32_t col = -1; col <= 2; ++col) {
        position.row = row, position.col = col;
        position.cellRow = position.cellCol = (row + col) & 1 ? 2 : 0;
        for (uint32_t bits : {0u, 0x1800u, 0x6000u, 0x1e7f800u}) {
          for (auto& tile : tiles) tile.word1 = bits;
          m->field948 = (row + col) & 1;
          m->mineCheck();
        }
      }
  }
  m->objPosition = nullptr;
  map.map = nullptr;
  deleteMech(m);
}

namespace {
int32_t criticalCalls = 0;
}  // namespace

// netUpdateMovePath with no pilot (the original reads its path through address 0), no orders (their throttle through
// 0), a current step past the path's 200 (read past the list) and no dynamics (the yaw rate through 0): 0, a throttle
// of 0, gesture 1 for the step, the walk asked for with no dynamics.
TEST(mechnet_move_path_with_no_pilot_orders_or_dynamics_and_a_step_past_the_list) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  int8_t steer = 7, throttle = 7;
  float turn = 3.0f;
  int32_t gesture = -1, newMode = -1, low = 0x23, high = 100;
  EXPECT(m->netUpdateMovePath(steer, throttle, turn, gesture, newMode, low, high) == 0);
  EXPECT(steer == 7 && throttle == 7 && gesture == -1);
  MechWarrior* pilot = newPilot(m);
  setPath(pilot, 250, 220, 0.0f, 0.0f);
  EXPECT(m->netUpdateMovePath(steer, throttle, turn, gesture, newMode, low, high) == 0);
  EXPECT(throttle == 0 && turn == 0.0f && gesture == 1);
  setPath(pilot, 2, 0, 500.0f, 300.0f);
  pilot->moveOrders.moveMode = pilot->moveOrders.moveModeGoal = 1;
  t.type.dynamics = nullptr;
  gesture = -1;
  EXPECT(m->netUpdateMovePath(steer, throttle, turn, gesture, newMode, low, high) == 0);
  EXPECT(gesture == 2);
  m->pilot = nullptr;
  deletePilot(pilot);
  deleteMech(m);
}

// netUpdateMovement with no pilot, orders, actor or sound system (the original reads and writes through address 0),
// then at its path's last point with the chunk asking to stand up, and with a current step past the list: nothing
// asked of what isn't there, the start-up cleared, the step not read.
TEST(mechnet_movement_with_no_pilot_orders_actor_or_sound_and_a_step_past_the_list) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  m->netUpdateMovement();
  MechWarrior* pilot = newPilot(m);
  setPath(pilot, 1, 0, 0.0f, 0.0f);
  m->statusChunk.field04 = 1;
  m->netUpdateMovement();
  EXPECT(m->startUpThisFrame == 0);
  setPath(pilot, 250, 220, 0.0f, 0.0f);
  m->statusChunk.field04 = 0;
  m->netUpdateMovement();
  m->pilot = nullptr;
  deletePilot(pilot);
  deleteMech(m);
}

// buildStatusChunk with no actor (the original reads its gesture through address 0): the body state's, 0, sent as 2.
// updateCriticalHitChunks with a count past the chunks' 0x100 bytes (the original reads past them): the second
// list's 0x80 handled, the first's 0x100 (both lists, inside the mech). handleMoveChunk with no pilot (its path
// through 0): nothing set, the status chunk's word marked.
TEST(mechnet_chunks_with_no_actor_or_pilot_and_critical_hits_past_their_list) {
  World world;
  Type t;
  struct CriticalCountingMech : BattleMech {
    void handleCriticalHit(int32_t, int32_t) override { criticalCalls++; }
  };
  BattleMech* m = newMech<CriticalCountingMech>(&t.type);
  EXPECT(m->buildStatusChunk() == 0);
  EXPECT(m->statusChunk.field04 == 2);
  criticalCalls = 0;
  m->numCriticalHitChunks[1] = 0x200;
  EXPECT(m->updateCriticalHitChunks(1) == 0);
  EXPECT(criticalCalls == 0x80 && m->numCriticalHitChunks[1] == 0);
  criticalCalls = 0;
  m->numCriticalHitChunks[0] = 0x100;
  EXPECT(m->updateCriticalHitChunks(0) == 0);
  EXPECT(criticalCalls == 0x100 && m->numCriticalHitChunks[0] == 0);
  m->statusChunk.data = 0;
  EXPECT(m->handleMoveChunk(0) == 0);
  EXPECT(m->statusChunk.data == 1);
  deleteMech(m);
}

namespace {
int32_t fatals = 0;
GameObject* pieces[2] = {};
int32_t piecesMade = 0;

// The update's world: blocks of 20 vertices 10 meters each, 8 blocks a side (1600 meters), no terrain, scenario or anything else;
// a Fatal counted.
void updateWorld() {
  Terrain::verticesBlockSide = 20, Terrain::blocksMapSide = 8, Terrain::metersPerVertex = 10.0f;
  Terrain::metersMapSide = 1600.0f;
  land = nullptr, events.scenario = nullptr;
  fatals = 0;
  assertHooks.showDialog = [](const char*, uint32_t) {
    fatals++;
    assertState.errorReturn = ERROR_RETURN_IGNORE;
  };
}

// An actor whose own update does nothing (its gestures a sprite tree with no frames), in our own memory.
struct StillActor : MechActor {
  int32_t update() override { return 1; }
};
StillActor* stillActor() {
  alignas(StillActor) static uint8_t room[sizeof(StillActor)];
  auto* actor = ::new (room) StillActor;
  actor->type = jumpTree(0);
  return actor;
}

// A piece of no class the arms know (no Debris), in our own memory.
struct Piece : GameObject {};

// A control that lets the mech on (its update 1), with orders.
struct IdleOrders {
  struct Idle : Control {
    int32_t update() override { return 1; }
  } control;
  MechControlData data;
  IdleOrders() { control.data = &data; }
  ~IdleOrders() { control.data = nullptr; }
};

// A mech that is on screen and seen.
struct RevealedMech : BattleMech {
  int32_t isRevealed() override { return 1; }
  int32_t onScreen() override { return 1; }
};
}  // namespace

// update with no pilot, appearance, control, dynamics, terrain, scenario, orders or map (the original reads or calls
// through address 0 for each), its network step waiting: live, the step's Fatal (no map to be on) and the step
// cleared; destroyed, burned out with no actor, crater manager or interface: 1 each time, the burn-out marked done.
TEST(mechupdate_with_no_pilot_actor_control_dynamics_terrain_scenario_orders_or_map) {
  World world;
  Type t;
  updateWorld();
  CellTablesGuard noMap{true};
  BattleMech* m = newMech(&t.type);
  m->alignment = 1;
  m->field7c8 = 1000.0f;
  m->statusChunk.data = 1, m->statusChunk.field24 = 0;
  EXPECT(m->update() == 1);
  EXPECT(fatals == 1 && m->statusChunk.data == 0 && m->field7c8 == 0.0f);
  m->status = 2;
  m->field8ec = 1, m->field794 = -1.0f;
  const int32_t exploded = 1;
  std::memcpy(m->field798, &exploded, sizeof exploded);
  EXPECT(m->update() == 1);
  EXPECT(m->field8f0 == 1);
  EXPECT(m->update() == 1);  // (burned out: the smoke and the block list only)
  deleteMech(m);
}

// update throwing both arms (the orders' flags) as pieces that are no Debris, with no appearance and no object list
// (the original sets a Debris' angle and paint in a piece of another class, reads the paint through address 0 and adds
// the piece through it): both pieces made, put where the mech stands, kept off the list.
TEST(mechupdate_arms_thrown_as_pieces_that_are_no_debris_with_no_actor_or_list) {
  World world;
  Type t;
  updateWorld();
  auto* types = ::new ObjectTypeManager;  // (left undeleted: its destructor takes its types' heap)
  for (int32_t n : {455, 456}) {
    auto* type = ::new ObjectType;
    type->objTypeNum = n;
    types->add(type);
  }
  objectTypeManager = types;
  piecesMade = 0;
  objectTypeHooks.createInstance = [](ObjectType*) -> GameObject* {
    return pieces[piecesMade++ & 1] = ::new Piece;
  };
  t.type.rightArmPiece = 455, t.type.leftArmPiece = 456;
  BattleMech* m = newMech(&t.type);
  m->position = vector_3d{100.0f, -50.0f, 3.0f};
  m->statusChunk.data = 0;
  IdleOrders orders;
  m->control = &orders.control;
  orders.data.field14 = orders.data.field18 = 1;
  EXPECT(m->update() == 1);
  EXPECT(piecesMade == 2 && fatals == 0);
  for (GameObject* piece : pieces) {
    EXPECT(piece->position.x == 100.0f && piece->position.y == -50.0f && piece->position.z == 3.0f);
    piece->~GameObject();
    ::operator delete(static_cast<void*>(piece));
  }
  deleteMech(m);
}

// update's footprints on screen, seen, its actor walking, whose hot spot (0) equals the count of the type's footprint
// frames (0: the original's check lets it through and reads past the table), and a smoke puff's hot spot read for a gesture past the
// type's hot spots (getPositionFromHS reads the table's slack, then through it): no footprint, the puff where the
// mech stands.
TEST(mechupdate_footprint_and_hot_spot_past_the_type_tables) {
  World world;
  Type t;
  updateWorld();
  footPrints = 1;
  uint8_t table[0x20] = {};
  uint32_t frames[0x20], spots[0x20] = {};
  for (uint32_t& f : frames) f = 4;
  t.type.hotSpotTable = table, t.type.numHotSpotPackets = 0;
  t.type.numFramesPerHotSpot = frames, t.type.hotSpots = spots;
  auto* m = ::new RevealedMech;
  m->objectType = &t.type;
  m->BattleMech::init();
  m->field170 = -1.0f;
  m->position = vector_3d{30.0f, 40.0f, 5.0f};
  m->statusChunk.data = 0;
  StillActor* actor = stillActor();
  m->appearance = actor;
  actor->gesture = 2, actor->frames[0] = 0;
  EXPECT(m->update() == 1);
  EXPECT(m->field8d8 == 0 && m->field8dc == 0 && fatals == 0);
  const vector_3d at = m->getPositionFromHS(0);
  EXPECT(at.x == 30.0f && at.y == 40.0f && at.z == 5.0f);
  t.type.numHotSpotPackets = 0x20;  // (inside the count, its packet empty)
  const vector_3d empty = m->getPositionFromHS(0);
  EXPECT(empty.x == 30.0f && empty.y == 40.0f && empty.z == 5.0f);
  t.type.hotSpotTable = nullptr, t.type.numFramesPerHotSpot = nullptr, t.type.hotSpots = nullptr;
  deleteMech(m);
}

// MC1-174. The hooks that stand for the mover's, pilot's and scenario's own fields default to reading them: the
// contact slots, the group and local id, the mech's +0x8d0..+0x8e8, the scenario's pilots and part records.
TEST(hook_defaults_read_the_mover_and_scenario) {
  World world;
  Type t;
  BattleMech* m = newMech(&t.type);
  MoverInventoryItem items[3];
  items[1].broken = 1, items[2].masterId = 7;
  m->inventory = items;
  m->field134[3] = 2, m->field139 = 1;
  m->group = reinterpret_cast<MoverGroup*>(0x1000);
  EXPECT(ContactHooks{}.sensorSlot == moverSensorSlot && ContactHooks{}.ecmSlot == moverEcmSlot);
  EXPECT(ContactHooks{}.slotBroken == moverSlotBroken && ContactHooks{}.slotMasterId == moverSlotMasterId);
  EXPECT(MoverGroupHooks{}.moverGroup == moverOwnGroup && MoverGroupHooks{}.setLocalMoverId == setMoverLocalId);
  EXPECT(TeamHooks{}.lastTarget == pilotLastTarget && TeamHooks{}.moverFromPartId == partIdMover);
  EXPECT(MoverHooks{}.field == mechField && MoverHooks{}.call == mechCall);
  EXPECT(WarriorHooks{}.calcOptimalRange == vehicleCalcOptimalRange);
  EXPECT(moverSensorSlot(m) == 2 && moverEcmSlot(m) == 1);
  EXPECT(moverSlotBroken(m, 1) == 1 && moverSlotBroken(m, 0) == 0 && moverSlotMasterId(m, 2) == 7);
  EXPECT(moverOwnGroup(m) == m->group);
  setMoverLocalId(m, 5);
  EXPECT(m->localMoverId == 5);
  GroundVehicle* gv = ::new GroundVehicle;
  setMechField(gv, 0x8d0, 3), setMechFieldFloat(gv, 0x8e0, 1.5f), mechCall(gv, 0x374, 0);
  EXPECT(mechField(gv, 0x8d0) == 0 && mechField(gv, 0x8d4) == 0 && mechFieldFloat(gv, 0x8e0) == 0.0f);
  EXPECT(gv->mineSweeper == 0 && gv->field8d4 == -1.0f);
  ::delete gv;

  Scenario* const saved = events.scenario;
  events.scenario = nullptr;
  int32_t count = -1;
  EXPECT(scenarioWarriors(&count) == nullptr && count == 0);
  Scenario scenario;
  MechWarrior* pilots[2] = {};
  scenario.numWarriors = 2, scenario.warriors = pilots;
  scenario.numParts = 2;
  ScenarioPart parts[3] = {};
  parts[2].object = m, parts[2].team = 1;
  scenario.parts = parts;
  events.scenario = &scenario;
  EXPECT(scenarioWarriors(&count) == pilots && count == 2);
  EXPECT(scenarioParts(&scenario) == 2 && scenarioPartObjectOf(&scenario, 2) == m && scenarioPartTeamOf(&scenario, 2) == 1);
  events.scenario = saved;
  m->inventory = nullptr;
  m->group = nullptr;
}
