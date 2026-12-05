// Buildings and tree buildings (docs/buildings.md): where the original reads past TeamTable into globals that are
// no team, or reads, writes or calls through address 0 (no appearance, sound system, sensor manager, camera, palette,
// mission or terrain), the port's guards (FIX (A), docs/fixes.md). Each runs a case the original would take out of
// bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>

#include "Camera/camera.h"
#include "Color/Color.h"
#include "Engine/ceglist.h"
#include "Lib/Heap.h"
#include "Lib/writefolder.h"
#include "Object/bldng.h"
#include "Object/contact.h"
#include "Object/gameobj.h"
#include "Object/gvehicl.h"
#include "Object/warrior.h"
#include "mission/scenario.h"
#include "Object/objque.h"
#include "Object/tbldng.h"
#include "Object/team.h"
#include "Object/wchunk.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "check.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "main.h"

namespace {

constexpr int32_t kSide = 40;  // the map's vertices a side: 2 blocks of 20

std::string asserts;  // the Asserts' and Fatals' texts (each answered "ignore")

// A world with the heaps and a map whose cells are our own: no sound system, sensor manager, home team, mission,
// camera, palette, draw list or appearances until a test sets one.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  ScenarioMap* savedMap = GameMap;
  SoundSystem* savedSound = soundSystem;
  SensorSystemManager* savedSensors = sensorSystemManager;
  ObjectQueue* savedList = objectList;
  Team* savedTeams[7] = {homeTeam, innerSphereTeam, alliedTeam, clanTeam, TeamTable[0], TeamTable[1], TeamTable[2]};
  ScenarioStandIn* savedScenario = events.scenario;
  ElementBuffer* savedElements = ElementList;
  Camera* savedEye = eye;
  Palette* savedPalette = gamePalette;
  int32_t savedExtents = drawExtents, savedTurn = events.turn;
  AssertHooks savedAsserts = assertHooks;
  int32_t vbs = Terrain::verticesBlockSide, bms = Terrain::blocksMapSide;
  float mpv = Terrain::metersPerVertex, mbs = Terrain::metersBlockSide, mpe = Terrain::metersPerElevLevel;
  float frame = shell.frameLength;
  ScenarioMap* map = nullptr;
  MapTile* mapCells = nullptr;  // (ScenarioMap::init's, put back for its destroy)
  std::vector<MapTile> tiles = std::vector<MapTile>(kSide * kSide, MapTile{0, 0});
  std::vector<GameObject*> objects;

  World() {
    asserts.clear();
    const std::string dir = std::string(MCG_TEST_TMP) + "/buildings_bounds";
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
    EXPECT(cache.init(0x40000, "buildings objects") == 0);
    EXPECT(sys.init(0x40000, "buildings system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    soundSystem = nullptr, sensorSystemManager = nullptr, objectList = nullptr;
    homeTeam = innerSphereTeam = alliedTeam = clanTeam = nullptr;
    TeamTable[0] = TeamTable[1] = TeamTable[2] = nullptr;
    events.scenario = nullptr, ElementList = nullptr, eye = nullptr, gamePalette = nullptr;
    drawExtents = 0;
    events.turn = 10;
    shell.frameLength = 0.05f;
    Terrain::verticesBlockSide = 20, Terrain::blocksMapSide = 2, Terrain::metersPerVertex = 128.0f;
    Terrain::metersBlockSide = 20 * 128.0f, Terrain::metersPerElevLevel = 2.0f;
    map = new ScenarioMap;
    map->init(kSide, kSide);
    mapCells = map->map;
    map->map = tiles.data();
    GameMap = map;
  }
  ~World() {
    for (GameObject* o : objects) delete o;
    map->map = mapCells;
    map->destroy();
    delete map;
    objectCache = savedCache, systemHeap = savedSystem, GameMap = savedMap, soundSystem = savedSound;
    sensorSystemManager = savedSensors, objectList = savedList;
    homeTeam = savedTeams[0], innerSphereTeam = savedTeams[1], alliedTeam = savedTeams[2], clanTeam = savedTeams[3];
    TeamTable[0] = savedTeams[4], TeamTable[1] = savedTeams[5], TeamTable[2] = savedTeams[6];
    events.scenario = savedScenario, ElementList = savedElements, eye = savedEye, gamePalette = savedPalette;
    drawExtents = savedExtents, events.turn = savedTurn;
    assertHooks = savedAsserts;
    Terrain::verticesBlockSide = vbs, Terrain::blocksMapSide = bms, Terrain::metersPerVertex = mpv;
    Terrain::metersBlockSide = mbs, Terrain::metersPerElevLevel = mpe;
    shell.frameLength = frame;
    cache.destroy();
    sys.destroy();
    setWriteFolder("");
  }
  // An object as createInstance leaves it but with no appearance (its init never run), of the given type.
  template <class T>
  T* object(ObjectType* type, uint32_t originalSize) {
    auto* o = new (originalSize) T;
    o->BaseObject::init();
    o->GameObject::init();
    o->BigGameObject::init();
    o->T::init();
    o->objectType = type;
    objects.push_back(o);
    return o;
  }
};

}  // namespace

// TeamID: 0 to 2 TeamTable's; -1 to -4 the team globals before the table, as the original read them (homeTeam,
// innerSphereTeam, alliedTeam, clanTeam); past those (the original read ContactSortList, trainManager and other
// globals as a team) none.
TEST(buildings_team_past_the_table) {
  World world;
  int32_t words[7] = {};  // (stand-ins: only compared, never read)
  Team* teams[7];
  for (int32_t i = 0; i < 7; i++) teams[i] = reinterpret_cast<Team*>(&words[i]);
  TeamTable[0] = teams[0], TeamTable[1] = teams[1], TeamTable[2] = teams[2];
  homeTeam = teams[3], innerSphereTeam = teams[4], alliedTeam = teams[5], clanTeam = teams[6];
  EXPECT(buildingTeam(0) == teams[0] && buildingTeam(1) == teams[1] && buildingTeam(2) == teams[2]);
  EXPECT(buildingTeam(-1) == homeTeam);
  EXPECT(buildingTeam(-2) == innerSphereTeam);
  EXPECT(buildingTeam(-3) == alliedTeam);
  EXPECT(buildingTeam(-4) == clanTeam);
  for (int32_t id : {3, 4, 5, 100, -5, -6, -100, std::numeric_limits<int32_t>::max(),
                     std::numeric_limits<int32_t>::min()})
    EXPECT(buildingTeam(id) == nullptr);
}

// A building and a tree building with no appearance (their init failed before it), and no sound system, sensor
// manager, home team, mission, camera, palette or draw list: the original read, wrote or called through address 0
// in update, render, setDamage, handleWeaponHit, lightOnFire, setSensorData and destroy; here each goes on without.
TEST(buildings_no_appearance) {
  World world;
  BuildingType type;
  type.extentRadius = -1.0f;  // (none: update would measure the appearance)
  type.dmgLevel = 20, type.normalEffectId = 5, type.damageEffectId = 6;
  TreeBuildingType treeType;
  treeType.extentRadius = -1.0f;
  treeType.dmgLevel = 20, treeType.normalEffectId = 5, treeType.damageEffectId = 6;
  drawExtents = 1;
  auto* b = world.object<Building>(&type, 0x100);
  b->blockNumber = 1, b->vertexNumber = 21;
  EXPECT(b->update() == 1);
  EXPECT(type.extentRadius == -1.0f && b->justCreated == 0);
  b->sound = 3;  // (playing: the sound system's stop)
  b->render();   // (not on screen: its sound taken as stopped)
  EXPECT(b->sound == -1);
  b->windowsVisible = events.turn;
  b->render();  // (seen: no corners, no camera; its sound would start)
  EXPECT(b->sound == -1);
  b->setDamage(9.0f);
  _WeaponShotInfo shot;
  shot.init(nullptr, -1, 30.0f, 0, 0.0f);
  EXPECT(b->handleWeaponHit(&shot, 0) == 0);
  EXPECT(b->status == 2 && b->getDamage() == 20.0f);  // (destroyed, its damage cut to its DmgLevel)
  b->lightOnFire(5.0f);  // (no BlownEffectId: nothing)
  EXPECT(b->fire == nullptr);
  EXPECT(b->isRevealed() == 0);

  auto* t = world.object<TreeBuilding>(&treeType, 0x138);
  t->blockNumber = 2, t->vertexNumber = 40, t->canRefit = 1;
  EXPECT(t->update() == 1);
  t->sound = 4;
  t->render();
  EXPECT(t->sound == -1);
  t->windowsVisible = events.turn;
  t->render();
  t->lightOnFire(5.0f);  // (no BlownEffectId: a hit of 1)
  EXPECT(t->getDamage() == 1.0f && t->hit == 1);
  EXPECT(t->handleWeaponHit(&shot, 0) == 0);  // (its fall: its DamageEffectId with no sound system)
  EXPECT(t->status == 2 && t->falling == 1 && t->getDamage() == 31.0f);
  EXPECT(t->isRevealed() == 0);
}

// No sensor manager: setSensorData's range makes none (the Fatal; the original went on through address 0), and a
// building with a sensor let go doesn't give it back.
TEST(buildings_no_sensor_manager) {
  World world;
  BuildingType type;
  TreeBuildingType treeType;
  auto* b = world.object<Building>(&type, 0x100);
  b->setSensorData(nullptr, 150.0f, 1);
  EXPECT(b->sensor == nullptr);
  EXPECT(asserts.find(" No RAM for Sensor System ") != std::string::npos);
  asserts.clear();
  b->setSensorData(nullptr, -1.0f, 1);  // (no range: nothing asked)
  EXPECT(asserts.empty());
  auto* t = world.object<TreeBuilding>(&treeType, 0x138);
  t->setSensorData(nullptr, 0.0f, 0);
  EXPECT(t->sensor == nullptr);
  EXPECT(asserts.find(" No RAM for Sensor System ") != std::string::npos);
  SensorSystem* never = reinterpret_cast<SensorSystem*>(&type);  // (not read: only handed back)
  b->sensor = never, t->sensor = never;
  b->destroy();
  t->destroy();
  EXPECT(b->sensor == nullptr && t->sensor == nullptr);
}

// No terrain (its vertices and blocks a side 0): a building's map vertex is 0, with no division by 0.
TEST(buildings_no_terrain) {
  World world;
  Terrain::verticesBlockSide = 0, Terrain::blocksMapSide = 0;
  EXPECT(vertexRow(3, 25) == 0 && vertexCol(3, 25) == 0);
  Terrain::verticesBlockSide = 20;
  EXPECT(vertexRow(3, 25) == 0 && vertexCol(3, 25) == 0);
  Terrain::verticesBlockSide = 20, Terrain::blocksMapSide = 2;
  EXPECT(vertexRow(3, 25) == 21 && vertexCol(3, 25) == 25);
  BuildingType type;
  auto* b = world.object<Building>(&type, 0x100);
  Terrain::verticesBlockSide = 0;
  EXPECT(b->isRevealed() == 0);
}

// systemHeap full: a building's name is none (the original copied its text to address 0).
TEST(buildings_name_heap_full) {
  World world;
  std::vector<void*> taken;
  for (void* p = systemHeapMalloc(0x1000); p != nullptr; p = systemHeapMalloc(0x1000)) taken.push_back(p);
  for (void* p = systemHeapMalloc(0x10); p != nullptr; p = systemHeapMalloc(0x10)) taken.push_back(p);
  asserts.clear();
  EXPECT(buildingNameCopy(163) == nullptr);
  for (void* p : taken) systemHeapFree(p);
  char* name = buildingNameCopy(163);
  EXPECT(name != nullptr);
  systemHeapFree(name);
}

// A building's marines when none can be made: createObject answers none (here no type manager; in play objectCache
// full or the type's init failing). The Fatal once, then no more; the original went on through address 0 (setAwake,
// its profile, its pilot) and on to the next pilot. With no scenario none are looked for; the original read its pilot
// count through 0. And a tree building's alarm for an attacker with no pilot: none; the original called
// MechWarrior::triggerAlarm on 0.
TEST(buildings_marines_none_made) {
  World world;
  ScenarioHooks savedScenario = scenarioHooks;
  BuildingHooks savedHooks = buildingHooks;
  buildingHooks = BuildingHooks{};
  Team home;
  home.alignment = -1;
  homeTeam = &home;
  static MechWarrior* list[4];
  std::vector<MechWarrior*> pilots;
  for (MechWarrior*& m : list) {
    m = ::new MechWarrior;
    m->init();
    m->alignment = 1;  // (not the home side's, no vehicle: each can be taken)
    pilots.push_back(m);
  }
  BuildingType type;
  type.extentRadius = 10.0f, type.dmgLevel = 20, type.numMarines = 3;
  TreeBuildingType treeType;
  treeType.extentRadius = 10.0f, treeType.dmgLevel = 20, treeType.numMarines = -1;
  auto* b = world.object<Building>(&type, 0x100);
  auto* t = world.object<TreeBuilding>(&treeType, 0x138);
  t->objectClass = 0x1b;

  scenarioHooks.warriors = nullptr;  // no scenario: nothing
  createMarines(b);
  createMarines(t);
  EXPECT(asserts.empty());
  scenarioHooks.warriors = [](int32_t* count) -> MechWarrior** { return *count = 3, list; };
  createMarines(b);
  EXPECT(asserts.find("Couldnt create Marine") != std::string::npos);
  EXPECT(asserts.find("Couldnt create Marine") == asserts.rfind("Couldnt create Marine"));  // once
  asserts.clear();
  createMarines(t);
  EXPECT(asserts.find("Couldnt create Marine") != std::string::npos);
  EXPECT(asserts.find("Couldnt create Marine") == asserts.rfind("Couldnt create Marine"));
  EXPECT(NumMarines == 0);
  for (MechWarrior* m : pilots) EXPECT(m->vehicle == nullptr);

  // The alarm: a tree building felled by an attacker of a mover's class with no pilot.
  buildingHooks.triggerAlarm = triggerPilotAlarm;
  auto* attacker = world.object<Building>(&type, 0x100);
  attacker->objectClass = 4;
  _WeaponShotInfo shot;
  shot.init(attacker, -1, 30.0f, 0, 0.0f);
  EXPECT(t->handleWeaponHit(&shot, 0) == 0);
  EXPECT(t->status == 2);

  for (MechWarrior* m : pilots) {
    m->~MechWarrior();
    ::operator delete(static_cast<void*>(m));
  }
  scenarioHooks = savedScenario;
  buildingHooks = savedHooks;
}
