// The ground vehicles' fire (docs/vehicles.md, "Firing"): where the original reads or writes
// through address 0 or past its memory, the port's guards (FIX (A), docs/fixes.md), which the differential test
// keeps clear of. Each runs a case the original would take out of bounds; under the address sanitizer, a read or
// write past our memory fails the run.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/artlry.h"
#include "Object/cmponent.h"
#include "Object/gvehicl.h"
#include "Object/Sortlist.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "Object/team.h"
#include "Object/warrior.h"
#include "Object/wchunk.h"
#include "check.h"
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
    dir = std::string(MCG_TEST_TMP) + "/gvfire_bounds";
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
    EXPECT(cache.init(0x40000, "gvfire objects") == 0);
    EXPECT(sys.init(0x40000, "gvfire system") == 0);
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
    warriorHooks.injure = nullptr;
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

// The two queues of weapon fire chunks: a queue that is not 0 or 1 is left alone (the original indexes past them),
// a full one reports it and keeps its entries (the original writes past its end).
TEST(gvfire_chunk_queue_bounds) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  WeaponFireChunk chunk;
  chunk.init();
  std::vector<char> before(sizeof(GroundVehicle));
  std::memcpy(before.data(), static_cast<void*>(v), before.size());
  for (int32_t which : {-1, 2, 99}) {
    v->addWeaponFireChunk(which, &chunk);
    EXPECT(std::memcmp(before.data(), static_cast<void*>(v), before.size()) == 0);  // (nothing in the vehicle changed)
  }
  v->addWeaponFireChunk(1, &chunk);
  EXPECT(v->numWeaponFireChunks[1] == 1);
  v->numWeaponFireChunks[0] = 0x80;
  v->addWeaponFireChunk(0, &chunk);
  EXPECT(asserts.find("Too many weaponfire chunks") != std::string::npos);
  EXPECT(v->numWeaponFireChunks[0] == 0x80);
  deleteVehicle(v);
}

// The range re-rated when an ammunition total runs out, with weapons that have no range ratings (the original reads
// them through address 0): they add nothing.
TEST(gvfire_range_rating_with_no_ratings) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  if (Mover::sortList == nullptr) {
    Mover::sortList = new SortList;
    Mover::sortList->init(0x64);
  }
  MoverInventoryItem items[3] = {};
  v->inventory = items;
  v->numOther = 0;
  v->numWeapons = 2;
  v->numAmmos = 1;
  int32_t totals[3] = {5, 1, 0};
  v->ammoTypeTotals = totals;
  v->numAmmoTypes = 1;
  items[2].masterId = 5;
  items[2].amount = 1;
  EXPECT(v->reduceAmmo(5, 1) == 1);
  EXPECT(totals[1] == 0);
  v->ammoTypeTotals = nullptr;
  v->numAmmoTypes = 0;
  v->inventory = nullptr;
  deleteVehicle(v);
}

// A hit shot with neither a target nor a point, and one whose effect cannot be made (the weapon's effect number past
// the table): reported, nothing is connected (the original reads the point through address 0 and calls through the
// missing effect). The weapon's own item is the one fired.
TEST(gvfire_handled_hit_with_no_target_point_or_effect) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  MoverInventoryItem items[1] = {};
  v->inventory = items;
  v->numOther = 0;
  v->numWeapons = 1;
  items[0].masterId = 2;
  MasterComponentList[2].form = 7;
  MasterComponentList[2].weapon.damage = 3.0f;
  MasterComponentList[2].weapon.field = 99;  // (no effect for it)
  EXPECT(v->handleWeaponFire(0, nullptr, nullptr, 1, 0.0f, 1, 1, 0, -1) == 0);
  EXPECT(asserts.find("couldnt create weapon FX") != std::string::npos);
  asserts.clear();
  MasterComponentList[2].form = 9;
  EXPECT(v->handleWeaponFire(0, nullptr, nullptr, 1, 0.0f, 3, 3, 2, -1) == 0);
  EXPECT(asserts.find("couldnt create weapon FX") != std::string::npos);
  vector_3d point = {1.0f, 2.0f, 3.0f};  // (a point, or a target, with no effect to connect to it)
  GroundVehicle* other = newVehicle(&type);
  for (int32_t form : {7, 9}) {
    MasterComponentList[2].form = form;
    EXPECT(v->handleWeaponFire(0, nullptr, &point, 1, 0.0f, 1, 1, 0, -1) == 0);
    EXPECT(v->handleWeaponFire(0, other, nullptr, 1, 0.0f, 1, 1, 0, 0) == 0);
  }
  deleteVehicle(other);
  v->inventory = nullptr;
  deleteVehicle(v);
}

// A network miss with a target, with no point, and of a streak (each reported; the original goes on through the
// missing point).
TEST(gvfire_handled_miss_reports_what_is_wrong) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  MoverInventoryItem items[1] = {};
  v->inventory = items;
  v->numOther = 0;
  v->numWeapons = 1;
  items[0].masterId = 2;
  MasterComponentList[2].form = 7;
  MasterComponentList[2].weapon.field = 99;
  vector_3d point = {1.0f, 2.0f, 3.0f};
  GroundVehicle* other = newVehicle(&type);
  EXPECT(v->handleWeaponFire(0, other, &point, 0, 0.0f, 1, 0, 0, -1) == 0);
  EXPECT(asserts.find("target should be NULL with network miss") != std::string::npos);
  asserts.clear();
  EXPECT(v->handleWeaponFire(0, nullptr, nullptr, 0, 0.0f, 1, 0, 0, -1) == 0);
  EXPECT(asserts.find("MUST have targetpoint with network miss") != std::string::npos);
  v->inventory = nullptr;
  deleteVehicle(other);
  deleteVehicle(v);
}
