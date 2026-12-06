// Scenario's parts (docs/scenario.md, "Parts") and Mover::calcWeaponRangeRatings where the original reads or writes
// through address 0 (FIX (A), docs/fixes.md). Each runs a case the original takes out of bounds; under the address
// sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Camera/camlist.h"
#include "Engine/ceglist.h"
#include "Engine/crater.h"
#include "Engine/elements.h"
#include "Lib/Heap.h"
#include "Lib/Pqueue.h"
#include "Lib/aError.h"
#include "Object/cmponent.h"
#include "Object/collsn.h"
#include "Object/comndr.h"
#include "Object/contact.h"
#include "Object/fire.h"
#include "Object/gvehicl.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/objwtch.h"
#include "Object/smokmgr.h"
#include "Object/team.h"
#include "Object/train.h"
#include "Object/warrior.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "check.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "main.h"
#include "mission/scenario.h"
#include "sprite/sprtmgr.h"

namespace {

std::string reports;  // the Asserts' and Fatals' texts (each answered "ignore")

// The Assert and Fatal dialogs stood in for, and the heaps the parts and pilots tables come from.
struct World {
  UserHeap sys, cache;
  UserHeap* savedSystem = systemHeap;
  UserHeap* savedCache = objectCache;
  AssertHooks savedAsserts = assertHooks;
  std::vector<std::pair<void**, void*>> nulled;

  World() {
    reports.clear();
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
    assertHooks.showDialog = [](const char*, uint32_t) {
      reports += std::string(assertState.exceptionText ? assertState.exceptionText : "") + "\n";
      assertState.errorReturn = ERROR_RETURN_IGNORE;
    };
    EXPECT(sys.init(0x40000, "parts system") == 0);
    EXPECT(cache.init(0x40000, "parts objects") == 0);
    systemHeap = &sys;
    objectCache = &cache;
  }
  ~World() {
    for (auto& [at, value] : nulled) *at = value;
    systemHeap = savedSystem, objectCache = savedCache;
    assertHooks = savedAsserts;
    cache.destroy();
    sys.destroy();
  }
  template <typename T>
  void null(T& global) {
    nulled.emplace_back(reinterpret_cast<void**>(&global), reinterpret_cast<void*>(global));
    global = nullptr;
  }
};

}  // namespace

// createPartObject for an object number no type answers (no type manager): the original's Fatal, then the part has
// no object (the original's Fatal ends the game; here it returns).
TEST(scenario_part_object_not_made) {
  World world;
  world.null(objectTypeManager);
  ScenarioPart part[1] = {};
  part[0].objectNumber = 5;
  std::strcpy(part[0].profile, "NONE");
  Scenario s;
  s.parts = part;
  s.createPartObject(0);
  EXPECT(part[0].object == nullptr);
  EXPECT(reports.find("Couldnt create object number 5  which is part Number 0") != std::string::npos);
  s.parts = nullptr;
}

// A part with no object isn't destroyed, and one marked destroyed or already made is left as it is.
TEST(scenario_part_with_no_object_to_destroy_or_make) {
  World world;
  ScenarioPart part[2] = {};
  part[1].destroyed = 1;
  Scenario s;
  s.parts = part;
  s.destroyPartObject(0);
  EXPECT(part[0].destroyed == 0 && part[0].onMap == 0);
  s.createPartObject(1);
  EXPECT(part[1].object == nullptr && reports.empty());
  s.parts = nullptr;
}

// destroyWarriors with no table, and with a table that has empty slots.
TEST(scenario_destroy_warriors_with_no_table_or_empty_slots) {
  World world;
  Scenario s;
  s.numWarriors = 3;
  s.destroyWarriors();
  EXPECT(s.numWarriors == 3 && s.warriors == nullptr);
  s.warriors = static_cast<MechWarrior**>(heapObjectNew(systemHeap, 4 * sizeof(MechWarrior*), 16));
  for (int32_t i = 0; i < 4; ++i) s.warriors[i] = nullptr;
  s.destroyWarriors();
  EXPECT(s.numWarriors == 0 && s.warriors == nullptr);
}

// calcWeaponRangeRatings for a weapon with no ratings block and a mover with no pilot (the original writes through 0
// and reads the pilot's gunnery through 0).
TEST(scenario_range_ratings_with_no_block_or_pilot) {
  World world;
  MasterComponent components[4] = {};
  MasterComponent* savedComponents = MasterComponentList;
  MasterComponentList = components;
  auto* v = ::new GroundVehicle;
  v->GroundVehicle::init();
  MoverInventoryItem items[2] = {};
  items[0].masterId = items[1].masterId = 1;
  static float ratings[64 * 2];
  std::memset(ratings, 0, sizeof ratings);
  items[1].data = ratings;
  v->numOther = 0, v->numWeapons = 2;
  MoverInventoryItem* savedItems = v->inventory;
  v->inventory = items;
  v->pilot = nullptr;
  v->calcWeaponRangeRatings();
  EXPECT(ratings[0] == -1000.0f);
  v->inventory = savedItems;
  MasterComponentList = savedComponents;
  v->~GroundVehicle();
  ::operator delete(static_cast<void*>(v));
}

// destroy with none of the world there: each sub-system the original reports ("already NULL") is let be, and nothing
// is read through 0.
TEST(scenario_destroy_with_none_of_the_world) {
  World world;
  world.null(collisionSystem), world.null(ElementList), world.null(craterManager), world.null(land);
  world.null(sensorSystemManager), world.null(potentialContactManager), world.null(objectTypeManager);
  world.null(trainManager), world.null(smokeManager), world.null(appearanceTypeList), world.null(spriteManager);
  world.null(cameraList), world.null(eye), world.null(GameMap), world.null(GameObjectMap);
  world.null(GlobalMoveMap), world.null(PathFindMap), world.null(PathManager), world.null(openList);
  world.null(objectList), world.null(clanMechList), world.null(innerSphereMechList), world.null(iconList);
  world.null(weaponList), world.null(objectWatchers);
  Scenario s;
  s.destroy();
  for (const char* name : {"collisionSystem", "ElementList", "land", "appearanceTypeList", "spriteManager", "cameraList",
                           "scenarioParams"})
    EXPECT(reports.find(std::string(name) + " already NULL") != std::string::npos);
}
