// Walls, bridges and forests (MiscTerrainObject, docs/bridges.md): where the original reads or writes past the map's
// cells or the long-range map's areas, divides by a terrain of no size, calls through address 0 (no map, terrain,
// camera, draw list, sound system or long-range map), or treats another class as a wall or a fire, the port's
// guards (FIX (A), docs/fixes.md). Each runs a case the original would take out of bounds; under the address
// sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <vector>

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#include <sanitizer/asan_interface.h>
#endif
#endif
#ifndef ASAN_POISON_MEMORY_REGION
#define ASAN_POISON_MEMORY_REGION(addr, size) ((void)(addr), (void)(size))
#define ASAN_UNPOISON_MEMORY_REGION(addr, size) ((void)(addr), (void)(size))
#endif

#include "Camera/camera.h"
#include "Engine/ceglist.h"
#include "Lib/Heap.h"
#include "Lib/writefolder.h"
#include "Object/bldng.h"
#include "Object/bridge.h"
#include "Object/fire.h"
#include "Object/gameobj.h"
#include "Object/team.h"
#include "Object/wchunk.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "check.h"
#include "celltables.h"
#include "main.h"

namespace {

constexpr int32_t kSide = 40;  // the map's tiles a side

std::string asserts;  // the Asserts' and Fatals' texts (each answered "ignore")

// A world with the heaps and a map whose cells are our own: no terrain, sound system, long-range map, camera or
// draw list until a test sets one.
struct World {
  CellTablesGuard cellTables{false};
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  ScenarioMap* savedMap = GameMap;
  GlobalMap* savedGlobal = GlobalMoveMap;
  Terrain* savedLand = land;
  SoundSystem* savedSound = soundSystem;
  ElementBuffer* savedElements = ElementList;
  Camera* savedEye = eye;
  AssertHooks savedAsserts = assertHooks;
  int32_t vbs = Terrain::verticesBlockSide, bms = Terrain::blocksMapSide, redraw = Terrain::forceRedraw;
  float mpv = Terrain::metersPerVertex, mbs = Terrain::metersBlockSide, one = Terrain::OneOvermetersPerVertex;
  float vertices = VerticesMapSideDivTwo, meters = MetersMapSideDivTwo;
  Team* savedHome = homeTeam;
  Team home;  // (a shot's init reads its alignment)
  ScenarioMap* map = nullptr;
  MapTile* mapCells = nullptr;  // (ScenarioMap::init's, put back for its destroy)
  std::vector<MapTile> tiles = std::vector<MapTile>(kSide * kSide, MapTile{0, 0});
  std::vector<GameObject*> objects;

  World() {
    asserts.clear();
    const std::string dir = std::string(MCG_TEST_TMP) + "/bridges_bounds";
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
    EXPECT(cache.init(0x40000, "bridges objects") == 0);
    EXPECT(sys.init(0x40000, "bridges system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    GlobalMoveMap = nullptr, land = nullptr, soundSystem = nullptr, ElementList = nullptr, eye = nullptr;
    Terrain::verticesBlockSide = 20, Terrain::blocksMapSide = 2, Terrain::metersPerVertex = 128.0f;
    Terrain::metersBlockSide = 20 * 128.0f, Terrain::OneOvermetersPerVertex = 1.0f / 128.0f;
    homeTeam = &home;
    map = new ScenarioMap;
    map->init(kSide, kSide);
    // (after init, which works them out from the terrain's sizes: a meters a side it doesn't have)
    VerticesMapSideDivTwo = float(kSide / 2), MetersMapSideDivTwo = float(kSide / 2) * 128.0f;
    mapCells = map->map;
    map->map = tiles.data();
    GameMap = map;
  }
  ~World() {
    for (GameObject* o : objects) delete o;
    map->map = mapCells;
    map->destroy();
    delete map;
    objectCache = savedCache, systemHeap = savedSystem, GameMap = savedMap, GlobalMoveMap = savedGlobal;
    land = savedLand, soundSystem = savedSound, ElementList = savedElements, eye = savedEye;
    assertHooks = savedAsserts;
    Terrain::verticesBlockSide = vbs, Terrain::blocksMapSide = bms, Terrain::forceRedraw = redraw;
    Terrain::metersPerVertex = mpv, Terrain::metersBlockSide = mbs, Terrain::OneOvermetersPerVertex = one;
    VerticesMapSideDivTwo = vertices, MetersMapSideDivTwo = meters;
    homeTeam = savedHome;
    cache.destroy();
    sys.destroy();
    setWriteFolder("");
  }
  // A wall of the kind, as createInstance and the object block manager leave it (its first update to come).
  MiscTerrainObject* wall(MiscTerrainObjectType* type, int32_t kind, int32_t block, int32_t vertex) {
    auto* o = new (0x58) MiscTerrainObject;
    o->BaseObject::init();
    o->GameObject::init();
    o->objectType = type;
    o->blockNumber = block, o->vertexNumber = vertex, o->kind = kind;
    objects.push_back(o);
    return o;
  }
  // The map tile under a position, -1 off the map.
  int32_t tileOf(const vector_3d& at) {
    int32_t row = 0, col = 0, cellRow = 0, cellCol = 0;
    GameMap->worldToMapPos(at, row, col, cellRow, cellCol);
    return row < 0 || row >= kSide || col < 0 || col >= kSide ? -1 : row * kSide + col;
  }
};

// The levels a test's type has: each kind's DmgLevel 10.
void levels(MiscTerrainObjectType& type) {
  type.wallDmgLevel = type.mediumWallDmgLevel = type.lightWallDmgLevel = 10;
  type.bridgeDmgLevel = type.forestDmgLevel = 10;
}

constexpr uint32_t kAllCells = 0xffffc000u;  // word0's 9 cells crossable and seen across

}  // namespace

// No terrain (its vertices and blocks a side 0): the first update places nothing, with no division by 0 (on arm64
// a division by 0 gives 0: the test sees the wall placed).
TEST(bridges_no_terrain) {
  World world;
  MiscTerrainObjectType type;
  levels(type);
  auto* w = world.wall(&type, 7, 3, 25);
  Terrain::verticesBlockSide = 0;
  EXPECT(w->update() == 1);
  EXPECT(w->justCreated == 0 && w->status != 2);
  EXPECT(w->position.x == 0.0f && w->position.y == 0.0f);  // (not placed)
  auto* b = world.wall(&type, 5, 1, 21);
  Terrain::verticesBlockSide = 20, Terrain::blocksMapSide = 0;
  EXPECT(b->update() == 1);
  EXPECT(b->justCreated == 0 && b->status != 2);
  EXPECT(b->position.x == 0.0f && b->position.y == 0.0f);
  EXPECT(b->isRevealed() == 0);
}

// No map, or a wall whose tile is off it (a block or vertex outside the map, or a position far away): its first
// update, render, setDamage and the line of fire's save and restore touch no cell; the original read and wrote past
// the cells (or through 0). No land: its overlay tile is 0 and setting one does nothing.
TEST(bridges_off_the_map) {
  World world;
  MiscTerrainObjectType type;
  levels(type);
  for (int32_t kind : {5, 6, 7, 9}) {
    auto* w = world.wall(&type, kind, 1000, -500);  // (a block and vertex past the map's)
    EXPECT(w->update() == 1);
    w->position = vector_3d{1.0e7f, -1.0e7f, 0.0f};
    w->clearLineOfFire();
    w->restoreLineOfFire();
    w->setDamage(50.0f);  // (destroyed: its overlay with no land, its tile none)
    EXPECT(w->destroyed == 1 && w->status == 2 && w->overlaySet == 1);
    EXPECT(Terrain::forceRedraw == 1);
    w->render();  // (destroyed with no fire: its tile's cells, none)
  }
  for (const MapTile& t : world.tiles) EXPECT(t.word0 == 0 && t.word1 == 0);
  GameMap = nullptr;
  auto* w = world.wall(&type, 6, 0, 0);
  EXPECT(w->update() == 1);
  w->clearLineOfFire();
  w->restoreLineOfFire();
  w->setDamage(50.0f);
  EXPECT(w->destroyed == 1);
  w->render();
}

// No camera or draw list: render, drawBars and getScreenPos draw nothing and answer the screen's corner; the
// original read through 0.
TEST(bridges_no_camera) {
  World world;
  MiscTerrainObjectType type;
  levels(type);
  auto* w = world.wall(&type, 6, 0, 0);
  w->selected = 1;
  w->render();
  w->drawBars(vector_2d{100.0f, 100.0f});
  const vector_2d at = w->getScreenPos();
  EXPECT(at.x == 0.0f && at.y == 0.0f);
}

// The long-range map's area of a tile: none (-1) off its rows or columns, or with no area arrays; the original read
// past them (or through 0). Its bytes' 0xff and its shorts' negatives are none, as the original's.
TEST(bridges_long_range_area) {
  World world;
  std::vector<uint8_t> small(6, 7);
  std::vector<int16_t> big(6, 300);
  GlobalMap g;
  g.height = 2, g.width = 3;
  EXPECT(g.calcArea(0, 0) == -1);  // (no arrays)
  g.areaMapSmall = small.data();
  small[4] = 0xff;
  EXPECT(g.calcArea(0, 0) == 7 && g.calcArea(1, 1) == -1 && g.calcArea(1, 2) == 7);
  const int32_t past[6][2] = {{-1, 0}, {2, 0}, {0, -1}, {0, 3}, {std::numeric_limits<int32_t>::max(), 0},
                              {0, std::numeric_limits<int32_t>::min()}};
  for (const auto& at : past) EXPECT(g.calcArea(at[0], at[1]) == -1);
  g.areaMapSmall = nullptr, g.areaMap = big.data();
  big[5] = -3;
  EXPECT(g.calcArea(0, 1) == 300 && g.calcArea(1, 2) == -1);
  EXPECT(g.calcArea(2, 2) == -1 && g.calcArea(0, 3) == -1);
}

// A bridge falling: with no long-range map (only in tests) no area closed and its cells closed; on a tile of no
// area the Fatal ("Bad Global Area to close"), and, the Fatal answered (a test's), its cells closed as well. With an
// area: GlobalMap::closeArea closes it (its records in systemHeap, as the game's).
TEST(bridges_falling_without_an_area) {
  World world;
  MiscTerrainObjectType type;
  levels(type);
  auto* b = world.wall(&type, 5, 1, 21);
  EXPECT(b->update() == 1);
  const int32_t k = world.tileOf(b->position);
  EXPECT(k >= 0);
  if (k < 0) return;
  world.tiles[size_t(k)] = MapTile{kAllCells, 0x27};
  EXPECT(b->update() == 1);  // (placed already: nothing)
  b->setDamage(10.0f);
  EXPECT(b->destroyed == 1 && asserts.empty());
  EXPECT((world.tiles[size_t(k)].word0 & 0x55554000u) == 0 && (world.tiles[size_t(k)].word1 & 0x7f) == 0x28);

  std::vector<uint8_t> areas(kSide * kSide, 0xff);
  GlobalMap g;
  g.height = kSide, g.width = kSide, g.areaMapSmall = areas.data();
  constexpr int32_t kAreas = 13;
  g.numAreas = kAreas;
  g.areas = static_cast<GlobalMapArea*>(systemHeap->malloc(kAreas * sizeof(GlobalMapArea)));
  g.pathCostTable = static_cast<uint8_t*>(systemHeap->malloc(kAreas * kAreas));
  EXPECT(g.areas != nullptr && g.pathCostTable != nullptr);
  if (g.areas == nullptr || g.pathCostTable == nullptr) return;
  std::memset(g.areas, 0, kAreas * sizeof(GlobalMapArea));
  std::memset(g.pathCostTable, 7, kAreas * kAreas);
  GlobalMoveMap = &g;
  auto* c = world.wall(&type, 5, 1, 21);
  EXPECT(c->update() == 1);
  world.tiles[size_t(k)] = MapTile{kAllCells, 0x39};
  c->setDamage(10.0f);
  EXPECT(asserts.find("Bad Global Area to close") != std::string::npos);
  for (int32_t a = 0; a < kAreas; a++) EXPECT(g.areas[a].closed == 0);
  EXPECT((world.tiles[size_t(k)].word0 & 0x55554000u) == 0 && (world.tiles[size_t(k)].word1 & 0x7f) == 0x3a);

  areas[size_t(k)] = 12;
  auto* d = world.wall(&type, 5, 1, 21);
  EXPECT(d->update() == 1);
  d->setDamage(10.0f);
  for (int32_t a = 0; a < kAreas; a++) EXPECT(g.areas[a].closed == (a == 12 ? 1 : 0));
  for (int32_t a = 0; a < kAreas; a++) {
    EXPECT(g.pathCostTable[a * kAreas + 12] == 0 && g.pathCostTable[12 * kAreas + a] == 0);
    if (a != 12) EXPECT(g.pathCostTable[a * kAreas + (a + 1) % kAreas] == ((a + 1) % kAreas == 12 ? 0 : 7));
  }
  GlobalMoveMap = nullptr;
}

// A light wall run into by a mech (class 2), with no sound system: destroyed for 250 (its sound not played; the
// original called through 0). Another class of object as the collidee (a building): not taken for a wall, whatever
// its +0x4c holds.
TEST(bridges_collisions_and_no_sound) {
  World world;
  MiscTerrainObjectType type;
  levels(type);
  auto* w = world.wall(&type, 9, 0, 0);
  auto* mech = world.wall(&type, 5, 0, 1);  // (only its class read)
  mech->objectClass = 2;
  EXPECT(type.handleCollision(w, mech) == 1);
  EXPECT(w->status == 2 && w->destroyed == 1 && w->getDamage() == 250.0f);

  BuildingType buildingType;
  auto* b = new (0x100) Building;
  b->BaseObject::init();
  b->GameObject::init();
  b->BigGameObject::init();
  b->Building::init();
  b->objectType = &buildingType;
  world.objects.push_back(b);
  const float before = b->getDamage();
  EXPECT(type.handleCollision(b, mech) == 1);
  EXPECT(b->getDamage() == before && b->status != 2);
}

// A forest whose fire isn't a fire (ForestFireFX naming another type): hit, or lit, it gives that object no time
// to burn (the original took it for a fire: its type's flame count and its time-left array read from fields that are
// something else, and written through). With no ForestFireFX (or no types) a hit makes none.
TEST(bridges_fire_not_a_fire) {
  World world;
  MiscTerrainObjectType type;
  levels(type);
  type.blownEffectId = type.normalEffectId = type.damageEffectId = 2;  // (none read as a flame count of 0 or less)
  type.wallFireFX = type.bridgeFireFX = type.forestFireFX = 2;
  auto* forest = world.wall(&type, 6, 0, 0);
  // Not a fire (class 0x18), in a zeroed block of a fire's size whose bytes past it are poisoned for the sanitizer
  // (and read as no array without it).
  auto raw = std::make_unique<uint8_t[]>(sizeof(Fire));
  auto* other = ::new (raw.get()) MiscTerrainObject;
  ASAN_POISON_MEMORY_REGION(raw.get() + sizeof(MiscTerrainObject), sizeof(Fire) - sizeof(MiscTerrainObject));
  other->objectType = &type;
  const std::vector<uint8_t> image(raw.get(), raw.get() + sizeof(MiscTerrainObject));
  forest->fire = other;
  _WeaponShotInfo shot;
  shot.init(nullptr, -1, 2.0f, 0, 0.0f);
  EXPECT(forest->handleWeaponHit(&shot, 0) == 0);
  forest->lightOnFire(15.0f);
  EXPECT(forest->getDamage() == 3.0f && forest->fire == other);
  EXPECT(std::vector<uint8_t>(raw.get(), raw.get() + sizeof(MiscTerrainObject)) == image);
  forest->fire = nullptr;
  type.forestFireFX = uint32_t(-1);
  EXPECT(forest->handleWeaponHit(&shot, 0) == 0);
  EXPECT(forest->fire == nullptr && forest->getDamage() == 5.0f);
  other->~MiscTerrainObject();
  ASAN_UNPOISON_MEMORY_REGION(raw.get(), sizeof(Fire));
}
