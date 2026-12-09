// GroundVehicleType::handleDestruction (docs/vehicles.md, "Destruction"): where the original calls through address 0
// (no pilot after its Fatal) or reads the home team through it, the port's guards (FIX (A), docs/fixes.md), which the
// differential test keeps clear of.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>

#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/artlry.h"
#include "Object/cmponent.h"
#include "Object/gvehicl.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "Object/team.h"
#include "Object/warrior.h"
#include "Object/wchunk.h"
#include "check.h"
#include "Sound/soundsys.h"
#include "gui/events.h"
#include "main.h"

namespace {

std::string asserts;  // the Asserts' and Fatals' texts (each answered "ignore")

struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  MasterComponent* savedComponents = MasterComponentList;
  int32_t savedNumComponents = NumMasterComponents;
  int32_t savedNumMovers = Mover::numMovers;
  Team* savedHome = homeTeam;
  Team* home = ::new Team;
  AssertHooks savedAsserts = assertHooks;
  std::string dir;

  World() {
    asserts.clear();
    dir = std::string(MCG_TEST_TMP) + "/gvdestroy_bounds";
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
    assertHooks.showDialog = [](const char*, uint32_t) {
      asserts += std::string(assertState.exceptionText ? assertState.exceptionText : "") + "\n";
      assertState.errorReturn = ERROR_RETURN_IGNORE;
    };
    EXPECT(cache.init(0x40000, "gvdestroy objects") == 0);
    EXPECT(sys.init(0x40000, "gvdestroy system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    MasterComponentList = new MasterComponent[0x40]();
    NumMasterComponents = 0x40;
    Mover::numMovers = 1;
    events.scenarioTime = 10.0f;
    events.CantTouchThis = 0;
    home->alignment = 1;
    home->id = 0;
    homeTeam = home;
  }
  ~World() {
    objectCache = savedCache, systemHeap = savedSystem;
    delete[] MasterComponentList;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    Mover::numMovers = savedNumMovers;
    assertHooks = savedAsserts;
    homeTeam = savedHome;
    delete home;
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
  v->potentialContact = nullptr;
  v->team = nullptr;
  v->statusWindow = nullptr;
  v->armor = nullptr;
  v->body = nullptr;
  v->inventory = nullptr;
  v->~GroundVehicle();
  ::operator delete(static_cast<void*>(v));
}

}  // namespace

// No pilot: the original's Fatal, then its call through address 0; the port reports it, tells none, and goes on.
TEST(gvdestroy_without_a_pilot) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  v->pilot = nullptr;
  v->checkMapEdge = 0;
  friendlyDestroyed = 0, enemyDestroyed = 0;
  EXPECT(type.handleDestruction(v, nullptr) == 1);
  EXPECT(asserts.find("No Pilot in this vehicle!") != std::string::npos);
  EXPECT(v->status == 2 && friendlyDestroyed == 0 && enemyDestroyed == 1);
  v->checkMapEdge = 1;
  EXPECT(type.handleDestruction(v, nullptr) == 1);
  deleteVehicle(v);
}

// No home team: the original reads its alignment through address 0; the port counts the vehicle as an enemy's.
TEST(gvdestroy_without_a_home_team) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  v->pilot = nullptr;
  v->alignment = 1;
  friendlyDestroyed = 0, enemyDestroyed = 0;
  homeTeam = nullptr;
  EXPECT(type.handleDestruction(v, nullptr) == 1);
  EXPECT(friendlyDestroyed == 0 && enemyDestroyed == 1);
  homeTeam = world.home;
  friendlyDestroyed = 0, enemyDestroyed = 0;
  EXPECT(type.handleDestruction(v, nullptr) == 1);
  EXPECT(friendlyDestroyed == 1 && enemyDestroyed == 0);
  deleteVehicle(v);
}
