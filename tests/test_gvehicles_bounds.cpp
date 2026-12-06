// The ground vehicles (docs/vehicles.md): where the original reads or writes through address 0 or past its memory,
// the port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the
// original would take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include "Appear/apprtype.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/gvehdyn.h"
#include "Object/gvehicl.h"
#include "gui/aobject.h"
#include "gui/asystem.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/warrior.h"
#include "check.h"
#include "crt/ftol.h"
#include "gui/events.h"
#include "main.h"

namespace {

std::string asserts;  // the Asserts' and Fatals' texts (each answered "ignore")

// The heaps, the parts table (0x40 parts, none set) and nothing else the vehicles reach until a test sets it.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  SensorSystemManager* savedSensors = sensorSystemManager;
  PotentialContactManager* savedContacts = potentialContactManager;
  MasterComponent* savedComponents = MasterComponentList;
  int32_t savedNumComponents = NumMasterComponents;
  int32_t savedClanAms = MasterClanAntiMissileSystemID, savedIsAms = MasterInnerSphereAntiMissileSystemID;
  int32_t savedNumMovers = Mover::numMovers;
  SortList* savedSortList = Mover::sortList;
  ObjectTypeManager* savedTypes = objectTypeManager;
  AppearanceTypeList* savedAppearances = appearanceTypeList;
  AssertHooks savedAsserts = assertHooks;
  std::string dir;

  World() {
    asserts.clear();
    dir = std::string(MCG_TEST_TMP) + "/gvehicles_bounds";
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
    EXPECT(cache.init(0x40000, "gvehicles objects") == 0);
    EXPECT(sys.init(0x40000, "gvehicles system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    sensorSystemManager = nullptr, potentialContactManager = nullptr;
    objectTypeManager = nullptr, appearanceTypeList = nullptr;
    MasterComponentList = new MasterComponent[0x40]();
    NumMasterComponents = 0x40;
    MasterClanAntiMissileSystemID = 0x30, MasterInnerSphereAntiMissileSystemID = 0x31;
    Mover::numMovers = 1, Mover::sortList = nullptr;
  }
  ~World() {
    objectCache = savedCache, systemHeap = savedSystem;
    sensorSystemManager = savedSensors, potentialContactManager = savedContacts;
    objectTypeManager = savedTypes, appearanceTypeList = savedAppearances;
    delete[] MasterComponentList;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    MasterClanAntiMissileSystemID = savedClanAms, MasterInnerSphereAntiMissileSystemID = savedIsAms;
    Mover::numMovers = savedNumMovers, Mover::sortList = savedSortList;
    assertHooks = savedAsserts;
    cache.destroy();
    sys.destroy();
  }

  // A profile of these lines (after the header and its FileType) opened as a FIT file, then init(FitIniFile)'s
  // answer for it (`before` run once the file is open).
  int32_t profile(GroundVehicle* v, const std::string& lines, const std::function<void()>& before = {}) {
    const std::string name = dir + "/profile.fit";
    std::ofstream(name, std::ios::binary) << "FITini\r\n[Header]\r\nst FileType = \"GroundVehicleProfile\"\r\n"
                                          << lines << "FITend\r\n";
    auto* f = new FitIniFile;
    EXPECT(f->open(name.c_str(), READ) == 0);
    if (before) before();
    const int32_t result = v->init(f);
    f->close();
    f->FitIniFile::~FitIniFile();
    File::operator delete(f);
    return result;
  }
};

// The profile's blocks before the items: General, Engine, Armor and the inventory's counts.
std::string header(bool crewed, int32_t others, int32_t weapons, int32_t ammo) {
  std::string s = "[General]\r\n";
  if (crewed) s += "st Crew = \"Marine\"\r\n";
  s += "b NotMineYet = 1\r\nl DescIndex = 4\r\nl NameIndex = 2\r\nf CurTonnage = 20.0\r\nc Status = 0\r\n"
       "st icon = \"v.tga\"\r\n[Engine]\r\nf Tonnage = 3.0\r\nul Rating = 90\r\nuc MaxMoveSpeed = 12\r\n"
       "[Armor]\r\nuc Type = 1\r\nf Tonnage = 2.0\r\n[InventoryInfo]\r\n";
  s += "uc NumOther = " + std::to_string(others) + "\r\nuc NumWeapons = " + std::to_string(weapons) +
       "\r\nuc NumAmmo = " + std::to_string(ammo) + "\r\n";
  return s;
}
std::string item(int32_t i, int32_t id, bool weapon) {
  std::string s = "[Item:" + std::to_string(i) + "]\r\nuc MasterID = " + std::to_string(id) + "\r\n";
  if (weapon) s += "uc FacesForward = 1\r\n";
  return s;
}
// The five locations' blocks.
std::string locations() {
  std::string s;
  for (const char* name : {"Front", "Left", "Right", "Rear", "Turret"})
    s += std::string("[") + name + "]\r\nuc CurInternalStructure = 5\r\nuc MaxArmorPoints = 10\r\nuc CurArmorPoints = 8\r\n";
  return s;
}

// A vehicle in our own memory (the sanitizer sees past it), constructed and init'd; let go by its destructor.
GroundVehicle* newVehicle(GroundVehicleType* type) {
  auto* v = ::new GroundVehicle;
  v->objectType = type;
  v->GroundVehicle::init();
  return v;
}
void deleteVehicle(GroundVehicle* v) {
  Mover::numMovers = 1;
  v->~GroundVehicle();
  ::operator delete(static_cast<void*>(v));
}

}  // namespace

// getTotalEffectiveness with no pilot (the original reads its wounds through address 0), and a pilot whose wounds
// index past the seven-entry table (or below it, or NaN): the port takes the table's ends and no wounds.
TEST(gvehicles_effectiveness_with_no_pilot_or_wounds_past_the_table) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  auto* plates = static_cast<MoverArmorLocation*>(v->armor);
  for (int32_t k = 0; k < 5; ++k) plates[k].cur = 10.0f, plates[k].max = 10;
  EXPECT(v->getPilot() == nullptr && v->getTotalEffectiveness() == 1.0f);
  auto* pilot = ::new MechWarrior;
  pilot->init();
  v->pilot = pilot;
  for (float wounds : {0.0f, -3.0f, std::nanf("")}) {
    pilot->wounds = wounds;
    EXPECT(v->getTotalEffectiveness() == 1.0f);
  }
  for (float wounds : {6.0f, 7.0f, 1e9f}) {
    pilot->wounds = wounds;
    EXPECT(v->getTotalEffectiveness() == 0.0f);
  }
  pilot->wounds = 1.0f;
  EXPECT(std::fabs(v->getTotalEffectiveness() - 0.95f) < 1e-6f);
  v->pilot = nullptr;
  pilot->~MechWarrior();
  ::operator delete(static_cast<void*>(pilot));
  deleteVehicle(v);
}

// init(ObjectType) with a type that has no dynamics (the original calls its createInstance through address 0), and
// with no appearance type list: the errors the original gives its own failures.
TEST(gvehicles_init_with_no_dynamics_or_no_appearances) {
  World world;
  GroundVehicleType type;
  type.appearanceType = 0x5000001;  // (a GVAppearance's number: the list is asked)
  auto* v = ::new GroundVehicle;
  v->GroundVehicle::init();
  EXPECT(type.dynamics == nullptr && v->GroundVehicle::init(&type) == -0x5fff8);
  GroundVehicleDynamicsType dynamicsType;
  type.dynamics = &dynamicsType;
  EXPECT(appearanceTypeList == nullptr && v->GroundVehicle::init(&type) == -0x2fff7);
  type.dynamics = nullptr;
  deleteVehicle(v);
}

// A vehicle with a status window: destroy calls the virtual that closes it once, and the window is let go; with
// none it isn't called. The crew's name is let go either way.
TEST(gvehicles_destroy_closes_its_status_window) {
  World world;
  struct Closing : GroundVehicle {
    int32_t closed = 0;
    int32_t closeStatusWindow() override { return ++closed, 0; }
  };
  auto* v = ::new Closing;
  v->crew = static_cast<char*>(systemHeap->malloc(8));
  std::strcpy(v->crew, "Marine");
  v->GroundVehicle::destroy();
  EXPECT(v->closed == 0 && v->crew == nullptr);
  if (application == nullptr) application = new aSystem;  // (the window's destructor takes its timers off it)
  aObject window;
  v->statusWindow = &window;
  v->GroundVehicle::destroy();
  EXPECT(v->closed == 1 && v->statusWindow == nullptr);
  v->~Closing();
  ::operator delete(static_cast<void*>(v));
}

// calcCV with a speed past the table's last row, and NaN: the original reads the word after it (the next global).
TEST(gvehicles_combat_value_past_the_speed_table) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  auto* plates = static_cast<MoverArmorLocation*>(v->armor);
  v->battleRating = -1;
  for (int32_t k = 0; k < 5; ++k) plates[k].max = 0, v->body[k].maxStructure = 1;
  int32_t weight;
  std::memcpy(&weight, &MechClassWeights[1], 4);
  const double expected = 5.0 + double(int32_t(uint32_t(weight) * 10u));
  for (float speed : {1000.0f, 5000.0f}) {
    v->maxMoveSpeed = speed;
    EXPECT(v->calcCV(1) == crt_ftol(expected));
  }
  v->maxMoveSpeed = std::nanf("");  // (the speed factor is NaN, and so the sum)
  EXPECT(v->calcCV(1) == crt_ftol(double(std::nanf(""))));
  v->maxMoveSpeed = 999.0f;  // (the last row: its modifier is 4)
  EXPECT(v->calcCV(1) == 5 + 40);
  deleteVehicle(v);
}

// createVehiclePilot with no marine type to make: the Fatal (0x66dc6d, after which the original goes on) and no
// marine.
TEST(gvehicles_marine_not_made) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  v->createVehiclePilot();
  EXPECT(asserts.find("Couldnt create Marine") != std::string::npos && v->marine == nullptr);
  deleteVehicle(v);
}

// A profile with no Crew: the original copies its buffer's leftovers as the crew's name; the port's is empty.
TEST(gvehicles_profile_without_a_crew) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  EXPECT(world.profile(v, header(false, 1, 0, 0) + item(0, 1, false) + locations()) == 0);
  EXPECT(v->crew != nullptr && v->crew[0] == 0);
  deleteVehicle(v);
}

// A sensor among the items with no free sensor left: the Fatal, and the original sets the sensor's owner and range
// through address 0; the port sets none.
TEST(gvehicles_profile_sensor_with_none_free) {
  World world;
  SensorSystemManager none;
  sensorSystemManager = &none;
  MasterComponentList[5].form = COMPONENT_FORM_SENSOR;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  EXPECT(world.profile(v, header(true, 1, 0, 0) + item(0, 5, false) + locations()) == 0);
  EXPECT(asserts.find("No More Free Sensors") != std::string::npos);
  EXPECT(v->sensor == nullptr && v->field134[3] == 0);
  sensorSystemManager = nullptr;
  deleteVehicle(v);
}

// A weapon whose effect number is past the 32-word table (or "negative"): the original reads the type to load past
// it; the port loads nothing.
TEST(gvehicles_profile_weapon_effect_past_its_table) {
  World world;
  for (int32_t id : {6, 7}) {
    MasterComponent& w = MasterComponentList[id];
    w.form = COMPONENT_FORM_WEAPON_ENERGY;
    w.weapon.damage = 3.0f, w.weapon.recycleTime = 2.0f, w.weapon.range[3] = 240.0f;
    w.weapon.ammoMasterId = 9, w.weapon.missileType = 0;
    w.weapon.field = id == 6 ? 32 : 0xff;
  }
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  EXPECT(world.profile(v, header(true, 0, 2, 0) + item(0, 6, true) + item(1, 7, true) + locations()) == 0);
  EXPECT(v->numWeapons == 2 && v->inventory[0].effectiveness == 150 && v->inventory[1].effectiveness == 150);
  deleteVehicle(v);
}

// The weapons' range ratings and the ammo totals with no room in objectCache (the Fatals), the crew's and the
// interface name with no room in systemHeap (the original copies both to address 0, 0x66ac6e and 0x66ad13 untested):
// the port writes none, and init matches no ammo type.
TEST(gvehicles_profile_with_no_room) {
  World world;
  MasterComponent& w = MasterComponentList[6];
  w.form = COMPONENT_FORM_WEAPON_ENERGY;
  w.weapon.damage = 3.0f, w.weapon.recycleTime = 2.0f, w.weapon.range[3] = 240.0f, w.weapon.field = 0xff;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  // objectCache with room for the inventory (one 0x1c-byte item) and nothing more; systemHeap, once the profile is
  // open, with none.
  UserHeap small;
  EXPECT(small.init(0x1000, "gvehicles small") == 0);
  void* last = nullptr;
  while (void* p = small.malloc(0x1c)) last = p;
  while (small.malloc(1) != nullptr) {
  }
  small.free(last);
  objectCache = &small;
  std::vector<void*> taken;
  EXPECT(world.profile(v, header(true, 0, 1, 0) + item(0, 6, true) + locations(), [&] {
    while (void* p = world.sys.malloc(0x10)) taken.push_back(p);
    while (void* p = world.sys.malloc(1)) taken.push_back(p);
  }) == 0);
  for (void* p : taken) world.sys.free(p);
  EXPECT(asserts.find("No RAM for Weapon Range Ratings") != std::string::npos);
  EXPECT(asserts.find("No RAM for ammo type list") != std::string::npos);
  EXPECT(v->crew == nullptr && v->ifaceName == nullptr && v->inventory[0].data == nullptr);
  EXPECT(v->ammoTypeTotals == nullptr && v->inventory[0].ammoType == -1);
  deleteVehicle(v);
  objectCache = &world.cache;
  small.destroy();
}
