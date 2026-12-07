// The BattleMechs (docs/mechs.md): where the original reads or writes through address 0 or past its memory, the
// port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the original
// would take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "Appear/apprtype.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/mech.h"
#include "Object/mechdyn.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "check.h"
#include "gui/aobject.h"
#include "gui/asystem.h"
#include "main.h"

namespace {

std::string asserts;  // the Asserts' and Fatals' texts (each answered "ignore")
int32_t hits = 0;     // hitInventoryItem's calls (HitCountingMech's)

// The heaps, the parts table (0x40 parts, none set) and nothing else the mechs reach until a test sets it.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  SensorSystemManager* savedSensors = sensorSystemManager;
  MasterComponent* savedComponents = MasterComponentList;
  int32_t savedNumComponents = NumMasterComponents;
  int32_t savedClanAms = MasterClanAntiMissileSystemID, savedIsAms = MasterInnerSphereAntiMissileSystemID;
  int32_t savedNumMovers = Mover::numMovers;
  SortList* savedSortList = Mover::sortList;
  ObjectTypeManager* savedTypes = objectTypeManager;
  AppearanceTypeList* savedAppearances = appearanceTypeList;
  AssertHooks savedAsserts = assertHooks;
  BattleMechHooks savedHooks = battleMechHooks;
  int32_t savedSrm = ClusterSizeSRM, savedLrm = ClusterSizeLRM;
  std::string dir;

  World() {
    asserts.clear();
    hits = 0;
    dir = std::string(MCG_TEST_TMP) + "/mechs_bounds";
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
    EXPECT(cache.init(0x40000, "mechs objects") == 0);
    EXPECT(sys.init(0x40000, "mechs system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    sensorSystemManager = nullptr;
    objectTypeManager = nullptr, appearanceTypeList = nullptr;
    MasterComponentList = new MasterComponent[0x40]();
    NumMasterComponents = 0x40;
    MasterClanAntiMissileSystemID = 0x30, MasterInnerSphereAntiMissileSystemID = 0x31;
    Mover::numMovers = 1, Mover::sortList = nullptr;
  }
  ~World() {
    objectCache = savedCache, systemHeap = savedSystem;
    sensorSystemManager = savedSensors;
    objectTypeManager = savedTypes, appearanceTypeList = savedAppearances;
    delete[] MasterComponentList;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    MasterClanAntiMissileSystemID = savedClanAms, MasterInnerSphereAntiMissileSystemID = savedIsAms;
    Mover::numMovers = savedNumMovers, Mover::sortList = savedSortList;
    assertHooks = savedAsserts;
    battleMechHooks = savedHooks;
    ClusterSizeSRM = savedSrm, ClusterSizeLRM = savedLrm;
    cache.destroy();
    sys.destroy();
  }

  // A profile of these lines (after the header and its FileType) opened as a FIT file, then init(FitIniFile)'s
  // answer for it (`before` run once the file is open).
  int32_t profile(BattleMech* m, const std::string& lines, const std::function<void()>& before = {}) {
    const std::string name = dir + "/profile.fit";
    std::ofstream(name, std::ios::binary) << "FITini\r\n[Header]\r\nst FileType = \"MechProfile\"\r\n" << lines
                                          << "FITend\r\n";
    auto* f = new FitIniFile;
    EXPECT(f->open(name.c_str(), READ) == 0);
    if (before) before();
    const int32_t result = m->init(f);
    f->close();
    f->FitIniFile::~FitIniFile();
    File::operator delete(f);
    return result;
  }

  // write's file, read back.
  std::string written(BattleMech* m) {
    const std::string name = dir + "/mech.bin";
    {
      File f;
      EXPECT(f.create(name.c_str()) == 0);
      EXPECT(m->BattleMech::write(&f) == 0);
      f.close();
    }
    std::ifstream in(name, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
  }
};

const char* const kLocations[8] = {"Head",    "CenterTorso", "LeftTorso", "RightTorso",
                                   "LeftArm", "RightArm",    "LeftLeg",   "RightLeg"};
const char* const kPlates[11] = {"Head",    "CenterTorso", "LeftTorso",       "RightTorso",    "LeftArm",
                                 "RightArm", "LeftLeg",    "RightLeg",        "RearCenterTorso", "RearLeftTorso",
                                 "RearRightTorso"};

// The profile's blocks before the items: General (its Name or none), Engine, Armor, the armor points and the
// inventory's counts.
std::string header(bool named, int32_t others, int32_t weapons, int32_t ammo) {
  std::string s = "[General]\r\n";
  if (named) s += "st Name = \"MCH-1\"\r\n";
  s += "l NameIndex = 2\r\nl NameVariant = 0\r\nf CurTonnage = 30.0\r\nst icon = \"m.tga\"\r\n"
       "[Engine]\r\nf Tonnage = 3.0\r\nul Rating = 150\r\nuc MaxRunSpeed = 20\r\n"
       "[Armor]\r\nuc Type = 0\r\nf Tonnage = 2.0\r\n";
  for (const char* block : {"MaxArmorPoints", "CurArmorPoints"}) {
    s += std::string("[") + block + "]\r\n";
    for (const char* plate : kPlates) s += std::string("uc ") + plate + " = 8\r\n";
  }
  s += "[InventoryInfo]\r\nuc NumOther = " + std::to_string(others) + "\r\nuc NumWeapons = " +
       std::to_string(weapons) + "\r\nuc NumAmmo = " + std::to_string(ammo) + "\r\n";
  return s;
}
std::string item(int32_t i, int32_t id, bool weapon) {
  std::string s = "[Item:" + std::to_string(i) + "]\r\nuc MasterID = " + std::to_string(id) + "\r\n";
  if (weapon) s += "uc FacesForward = 1\r\n";
  return s;
}
// The eight locations' blocks, their critical spaces empty but those given ((location, space) -> (item, number)).
std::string locations(const std::map<std::pair<int32_t, int32_t>, std::pair<int32_t, int32_t>>& spaces = {}) {
  std::string s;
  for (int32_t i = 0; i < 8; ++i) {
    s += std::string("[") + kLocations[i] + "]\r\nuc CASE = 0\r\nuc CurInternalStructure = 3\r\nuc HotSpotNumber = 1\r\n";
    for (int32_t j = 0; j < NumLocationCriticalSpaces[i]; ++j) {
      auto it = spaces.find({i, j});
      const auto v = it != spaces.end() ? it->second : std::pair<int32_t, int32_t>{255, 0};
      s += "uc[2] Component:" + std::to_string(j) + " = " + std::to_string(v.first) + "," + std::to_string(v.second) +
           "\r\n";
    }
  }
  return s;
}

// A mech whose hitInventoryItem (+0x308) counts its calls.
struct HitCountingMech : BattleMech {
  int32_t hitInventoryItem(int32_t, int) override { return ++hits, 0; }
};

// A mech in our own memory (the sanitizer sees past it), constructed and init'd; let go by its destructor.
template <class M = HitCountingMech>
M* newMech(BattleMechType* type) {
  auto* m = ::new M;
  m->objectType = type;
  m->BattleMech::init();
  return m;
}
void deleteMech(BattleMech* m) {
  Mover::numMovers = 1;
  m->~BattleMech();
  ::operator delete(static_cast<void*>(m));
}

// A heap with no room left.
struct FullHeap {
  UserHeap heap;
  FullHeap() {
    EXPECT(heap.init(0x1000, "mechs full") == 0);
    while (heap.malloc(0x10) != nullptr) {
    }
    while (heap.malloc(1) != nullptr) {
    }
  }
  ~FullHeap() { heap.destroy(); }
};

}  // namespace

// init() with no room in objectCache: no body and no armor (the original clears eight locations at address 0 and
// later reads them). Then init(ObjectType)'s structure, a profile, write, damageLoadedComponents and
// getPositionFromHS with neither: the port reads the locations and points into nothing, writes zeros for the
// critical spaces and the armor, hits nothing and answers where the mech stands.
TEST(mechs_with_no_body_or_armor) {
  World world;
  BattleMechType type;
  for (int32_t i = 0; i < 8; ++i) type.internalStructure[i] = 5;
  BattleMech* m;
  {
    FullHeap full;
    objectCache = &full.heap;
    m = newMech(&type);
    objectCache = &world.cache;
  }
  EXPECT(m->body == nullptr && m->armor == nullptr && m->numBodyLocations == 8 && m->numArmorLocations == 0xb);
  EXPECT(type.dynamics == nullptr && m->BattleMech::init(&type) == -0x5fff8);
  EXPECT(world.profile(m, header(true, 1, 0, 0) + item(0, 1, false) + locations({{{1, 0}, {0, 1}}})) == 0);
  const std::string file = world.written(m);
  EXPECT(file.size() == 21 + 5 + 5 + 13 + 5 + 0x58 + 12 + 7 + 28);  // (no locations; one item)
  const size_t armorAt = 21 + 5 + 5 + 13 + 5;
  EXPECT(file.substr(armorAt, 0x58) == std::string(0x58, '\0'));
  m->damageLoadedComponents();
  EXPECT(hits == 0);
  m->objectType = nullptr;
  m->position = {1.0f, 2.0f, 3.0f};
  const vector_3d p = m->BattleMech::getPositionFromHS(0);
  EXPECT(p.x == 1.0f && p.y == 2.0f && p.z == 3.0f);
  m->objectType = &type;
  deleteMech(m);
}

// write before any profile (no critical spaces, no interface name): zeros for each location's spaces and an empty
// name, where the original writes from address 0 (0x6782be, 0x67824d). damageLoadedComponents hits nothing.
TEST(mechs_write_before_a_profile) {
  World world;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  const std::string file = world.written(m);
  EXPECT(file.size() == 21 + 0 + 0 + 13 + 8 * 10 + 78 * 8 + 5 + 0x58 + 12 + 28);
  const size_t first = 21 + 13 + 4;  // the head's spaces, after its CASE word
  EXPECT(file.substr(first, 6 * 8) == std::string(6 * 8, '\0'));
  m->damageLoadedComponents();
  EXPECT(hits == 0);
  deleteMech(m);
}

// init(ObjectType) with a type that has no dynamics (the original calls its createInstance through address 0), and
// with no appearance type list: the errors the original gives its own failures.
TEST(mechs_init_with_no_dynamics_or_no_appearances) {
  World world;
  BattleMechType type;
  type.appearanceType = 0x1000001;
  BattleMech* m = newMech(&type);
  EXPECT(type.dynamics == nullptr && m->BattleMech::init(&type) == -0x5fff8);
  MechDynamicsType dynamicsType;
  type.dynamics = &dynamicsType;
  EXPECT(appearanceTypeList == nullptr && m->BattleMech::init(&type) == -0x5fff7);
  type.dynamics = nullptr;
  deleteMech(m);
}

// A mech with a status window: destroy calls the virtual that closes it once, and the window is let go; with none
// it isn't called. The description is let go either way.
TEST(mechs_destroy_closes_its_status_window) {
  World world;
  struct Closing : BattleMech {
    int32_t closed = 0;
    int32_t closeStatusWindow() override { return ++closed, 0; }
  };
  auto* m = ::new Closing;
  m->ifaceString = static_cast<char*>(systemHeap->malloc(8));
  std::strcpy(m->ifaceString, "Atlas");
  m->BattleMech::destroy();
  EXPECT(m->closed == 0 && m->ifaceString == nullptr);
  if (application == nullptr) application = new aSystem;  // (the window's destructor takes its timers off it)
  aObject window;
  m->statusWindow = &window;
  m->BattleMech::destroy();
  EXPECT(m->closed == 1 && m->statusWindow == nullptr);
  m->~Closing();
  ::operator delete(static_cast<void*>(m));
}

// A profile with no Name: the original copies its buffer's leftovers as the interface name; the port's is empty.
TEST(mechs_profile_without_a_name) {
  World world;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  EXPECT(world.profile(m, header(false, 1, 0, 0) + item(0, 1, false) + locations()) == 0);
  EXPECT(m->ifaceName != nullptr && m->ifaceName[0] == 0);
  deleteMech(m);
}

// A sensor among the items with no free sensor left: the Fatal, and the original sets the sensor's owner and range
// through address 0 (0x677e3e); the port sets none.
TEST(mechs_profile_sensor_with_none_free) {
  World world;
  SensorSystemManager none;
  sensorSystemManager = &none;
  MasterComponentList[5].form = COMPONENT_FORM_SENSOR;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  EXPECT(world.profile(m, header(true, 1, 0, 0) + item(0, 5, false) + locations({{{0, 0}, {0, 0}}})) == 0);
  EXPECT(asserts.find("No More Free Sensors") != std::string::npos);
  EXPECT(m->sensor == nullptr && m->field134[3] == 0);
  sensorSystemManager = nullptr;
  deleteMech(m);
}

// A weapon whose effect number is past the 32-word table (or "negative"): the original reads the type to load past
// it; the port loads nothing.
TEST(mechs_profile_weapon_effect_past_its_table) {
  World world;
  for (int32_t id : {6, 7}) {
    MasterComponent& w = MasterComponentList[id];
    w.form = COMPONENT_FORM_WEAPON_ENERGY;
    w.weapon.damage = 3.0f, w.weapon.recycleTime = 2.0f, w.weapon.range[3] = 240.0f;
    w.weapon.ammoMasterId = 9, w.weapon.missileType = 0;
    w.weapon.field = id == 6 ? 32 : 0xff;
  }
  BattleMechType type;
  BattleMech* m = newMech(&type);
  EXPECT(world.profile(m, header(true, 0, 2, 0) + item(0, 6, true) + item(1, 7, true) + locations()) == 0);
  EXPECT(m->numWeapons == 2 && m->inventory[0].effectiveness == 150 && m->inventory[1].effectiveness == 150);
  deleteMech(m);
}

// A critical space naming an item past the inventory: the original marks that item's location and adds its size
// past the inventory's block (0x677da9); the port skips the space.
TEST(mechs_profile_critical_space_past_the_inventory) {
  World world;
  MasterComponentList[1].size = 2;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  EXPECT(world.profile(m, header(true, 1, 0, 0) + item(0, 1, false) +
                              locations({{{1, 0}, {0, 0}}, {{1, 1}, {5, 0}}, {{1, 2}, {254, 0}}})) == 0);
  const auto* spaces = static_cast<const MechCriticalSpace*>(m->body[1].data);
  EXPECT(spaces[0].item == 0 && spaces[1].item == 5 && spaces[2].item == 254);
  int32_t used;
  std::memcpy(&used, m->body[1].field00 + 4, 4);
  EXPECT(used == 2 && m->inventory[0].field14 == 1);
  deleteMech(m);
}

// The weapons' range ratings with no room in objectCache (the Fatal: the original clears 248 bytes at address 0,
// 0x677a7c), the interface name and description with no room in systemHeap (the original copies both to address 0,
// 0x6771c3 and 0x677282 untested); then the critical spaces with none: -3.
TEST(mechs_profile_with_no_room) {
  World world;
  MasterComponent& w = MasterComponentList[6];
  w.form = COMPONENT_FORM_WEAPON_ENERGY;
  w.weapon.damage = 3.0f, w.weapon.recycleTime = 2.0f, w.weapon.range[3] = 240.0f, w.weapon.field = 0xff;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  // objectCache with room for the inventory (one 0x1c-byte item) and nothing more; systemHeap, once the profile is
  // open, with none.
  UserHeap small;
  EXPECT(small.init(0x1000, "mechs small") == 0);
  void* last = nullptr;
  while (void* p = small.malloc(0x1c)) last = p;
  while (small.malloc(1) != nullptr) {
  }
  small.free(last);
  objectCache = &small;
  std::vector<void*> taken;
  EXPECT(world.profile(m, header(true, 0, 1, 0) + item(0, 6, true) + locations(), [&] {
    while (void* p = world.sys.malloc(0x10)) taken.push_back(p);
    while (void* p = world.sys.malloc(1)) taken.push_back(p);
  }) == -3);
  for (void* p : taken) world.sys.free(p);
  EXPECT(asserts.find("No RAM for Weapon Range Ratings") != std::string::npos);
  EXPECT(m->ifaceName == nullptr && m->ifaceString == nullptr && m->inventory[0].data == nullptr);
  objectCache = &world.cache;
  deleteMech(m);
  small.destroy();
}

// No ammo totals table (calcAmmoTotals with no room; here a mech whose calcAmmoTotals makes none, with ammo types
// counted): the original reads the table at address 0 (0x678029); the port matches no item's ammo type.
TEST(mechs_profile_with_no_ammo_totals) {
  World world;
  struct NoTotals : BattleMech {
    void calcAmmoTotals() override { ammoTypeTotals = nullptr, numAmmoTypes = 3; }
  };
  MasterComponent& w = MasterComponentList[6];
  w.form = COMPONENT_FORM_WEAPON_ENERGY;
  w.weapon.damage = 3.0f, w.weapon.recycleTime = 2.0f, w.weapon.range[3] = 240.0f, w.weapon.field = 0xff;
  w.weapon.ammoMasterId = 9;
  MasterComponentList[9].form = COMPONENT_FORM_AMMO;
  BattleMechType type;
  auto* m = newMech<NoTotals>(&type);
  EXPECT(world.profile(m, header(true, 0, 1, 1) + item(0, 6, true) + item(1, 9, false) + "l Amount = 5\r\n" +
                              locations()) == 0);
  EXPECT(m->inventory[0].ammoType == -1 && m->inventory[1].ammoType == -1 && m->inventory[1].amount == 5);
  deleteMech(m);
}

// A missile weapon with a cluster size of 0: the original divides by it (0x682b4c, a divide fault); the port counts
// the weapon's damage as none. The other cluster size counts as the original's.
TEST(mechs_max_target_damage_with_no_cluster_size) {
  World world;
  for (int32_t id : {6, 7}) {
    MasterComponent& w = MasterComponentList[id];
    w.form = COMPONENT_FORM_WEAPON_MISSILE;
    w.weapon.damage = 2.0f, w.weapon.recycleTime = 4.0f, w.weapon.numMissiles = 6, w.weapon.field = 0xff;
    w.weapon.missileType = id == 6 ? 1 : 2;
  }
  BattleMechType type;
  BattleMech* m = newMech(&type);
  EXPECT(world.profile(m, header(true, 0, 2, 0) + item(0, 6, true) + item(1, 7, true) + locations()) == 0);
  ClusterSizeSRM = 0, ClusterSizeLRM = 5;
  // (the LRM: 6 missiles, 3 a volley, one cluster of 5: 5 * 2 * 10 / 4 * 100)
  EXPECT(m->BattleMech::calcMaxTargetDamage() == 2500.0f && m->maxTargetDamage == 2500.0f);
  ClusterSizeSRM = 2;  // (the SRM: 3 a volley, two clusters of 2: 4 * 2 * 10 / 4 * 100)
  EXPECT(m->BattleMech::calcMaxTargetDamage() == 4500.0f);
  deleteMech(m);
}

// Anti-missile systems past the 16th in the critical spaces: the Fatal at the 16th, and their indices written on
// past the 16-byte list into the fields after it, as the original (a kept quirk, as the elementals'); originalByte
// maps each.
TEST(mechs_profile_with_too_many_anti_missile_systems) {
  World world;
  MasterComponentList[0x30].form = MasterComponentList[0x31].form = COMPONENT_FORM_WEAPON_BALLISTIC;
  std::string lines = header(true, 40, 0, 0);
  std::map<std::pair<int32_t, int32_t>, std::pair<int32_t, int32_t>> spaces;
  int32_t n = 0;
  for (int32_t i = 0; i < 8 && n < 40; ++i)
    for (int32_t j = 0; j < NumLocationCriticalSpaces[i] && n < 40; ++j, ++n) {
      lines += item(n, n % 2 ? 0x30 : 0x31, false);
      spaces[{i, j}] = {n, 0};
    }
  BattleMechType type;
  BattleMech* m = newMech(&type);
  EXPECT(world.profile(m, lines + locations(spaces)) == 0);
  EXPECT(asserts.find("Too many Anti-Missile Systems") != std::string::npos);
  EXPECT(m->field150[0] == 40);
  for (int32_t k = 0; k < 31; ++k) EXPECT(m->field150[1 + k] == k);
  EXPECT(m->originalByte(0x151 + 31) == reinterpret_cast<uint8_t*>(&m->field170));
  EXPECT(*reinterpret_cast<uint8_t*>(&m->field170) == 31);
  deleteMech(m);
}
