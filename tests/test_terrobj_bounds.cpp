// Trees, terrain objects and fires (docs/fire.md): where the original reads or writes through address 0, past the
// map's cells, past maxFiresList or through a flame it never made, the port's guards (FIX (A), docs/fixes.md). Each
// runs a case the original would take out of bounds; under the address sanitizer, a read or write past our memory
// fails the run.
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Camera/camlist.h"
#include "Color/Color.h"
#include "Engine/ceglist.h"
#include "Lib/Heap.h"
#include "Lib/writefolder.h"
#include "Object/fire.h"
#include "Object/gameobj.h"
#include "Object/objevnt.h"
#include "Object/objque.h"
#include "Object/team.h"
#include "Object/terrobj.h"
#include "Object/tree.h"
#include "Object/wchunk.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "check.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "main.h"
#include "mission/scenario.h"

namespace {

constexpr int32_t kSide = 40;  // the map's vertices a side: 2 blocks of 20

std::string asserts;  // the Asserts' texts (each answered "ignore")

// A world with the heaps and a map whose cells are our own (so the sanitizer sees past them): no terrain, object
// list, home team, mission, camera, palette, draw list or appearances until a test sets one.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  ScenarioMap* savedMap = GameMap;
  Terrain* savedLand = land;
  ObjectQueue* savedList = objectList;
  Team* savedTeam = homeTeam;
  Scenario* savedScenario = events.scenario;
  ElementBuffer* savedElements = ElementList;
  Camera* savedEye = eye;
  CameraList* savedCameras = cameraList;
  Palette* savedPalette = gamePalette;
  AppearanceTypeList* savedAppearances = appearanceTypeList;
  ByteFlag* savedSeen = Terrain::terrainVisibleBits;
  ByteFlag* savedClanSeen = Terrain::ClanVisibleBits;
  int32_t savedExtents = drawExtents, savedMaxFires = maxFiresBurning, savedIndex = currentFireIndex;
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
    const std::string dir = std::string(MCG_TEST_TMP) + "/terrobj_bounds";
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
    EXPECT(cache.init(0x40000, "terrobj objects") == 0);
    EXPECT(sys.init(0x40000, "terrobj system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    land = nullptr, objectList = nullptr, homeTeam = nullptr, events.scenario = nullptr, ElementList = nullptr;
    eye = nullptr, cameraList = nullptr, gamePalette = nullptr, appearanceTypeList = nullptr;
    Terrain::terrainVisibleBits = nullptr, Terrain::ClanVisibleBits = nullptr;
    drawExtents = 0;
    freeMaxFiresList();
    maxFiresBurning = 0, currentFireIndex = 0;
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
    freeMaxFiresList();
    map->map = mapCells;
    map->destroy();
    delete map;
    objectCache = savedCache, systemHeap = savedSystem, GameMap = savedMap, land = savedLand;
    objectList = savedList, homeTeam = savedTeam, events.scenario = savedScenario, ElementList = savedElements;
    eye = savedEye, cameraList = savedCameras, gamePalette = savedPalette, appearanceTypeList = savedAppearances;
    Terrain::terrainVisibleBits = savedSeen, Terrain::ClanVisibleBits = savedClanSeen;
    drawExtents = savedExtents, maxFiresBurning = savedMaxFires, currentFireIndex = savedIndex;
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
    o->objectType = type;
    objects.push_back(o);
    return o;
  }
};

}  // namespace

// A terrain object and a tree on a vertex off the map (a block past the map's, or a negative vertex): the Asserts
// report it, and the cell is read as 0 (the original read past the map's cells); with no terrain the place's
// elevation is 0.
TEST(terrobj_vertex_off_the_map) {
  World world;
  TerrainObjectType tobjType;
  tobjType.extentRadius = 5.0f;  // (has one: the appearance isn't measured)
  TreeType treeType;
  for (auto [block, vertex] : {std::pair{7, 0}, std::pair{3, 399}, std::pair{0, -25}, std::pair{-1, 3}}) {
    auto* t = world.object<TerrainObject>(&tobjType, 0xd0);
    t->justCreated = 1, t->blockNumber = block, t->vertexNumber = vertex;
    EXPECT(t->update() == 1);
    EXPECT(t->justCreated == 0);
    auto* tree = world.object<Tree>(&treeType, 0x100);
    tree->justCreated = 1, tree->blockNumber = block, tree->vertexNumber = vertex;
    EXPECT(tree->update() == 1);
    EXPECT(tree->position.z == 0.0f);
    const bool off = block * 20 + vertex < 0 || block > 3;
    if (off) EXPECT(t->tileElevation == 0.0f && tree->tileElevation == 0.0f);
  }
  EXPECT(asserts.find(" terrobj MapTile Out of Bounds ") != std::string::npos);
  EXPECT(asserts.find(" tree MapTile Out of Bounds ") != std::string::npos);
  // (block 3, vertex 399: the map's last vertex, on it)
  world.tiles[kSide * kSide - 1].word0 = 5u << 7;
  asserts.clear();
  auto* last = world.object<TerrainObject>(&tobjType, 0xd0);
  last->justCreated = 1, last->blockNumber = 3, last->vertexNumber = 399;
  last->update();
  EXPECT(asserts.empty());
  EXPECT(last->tileElevation == 10.0f);
  // No map at all: nothing read (the original read its size through 0).
  GameMap = nullptr;
  auto* none = world.object<Tree>(&treeType, 0x100);
  none->justCreated = 1;
  none->update();
  EXPECT(none->tileElevation == 0.0f);
  GameMap = world.map;
}

// No terrain (its vertices and blocks a side 0): no place worked out, no division by 0; a tree with no terrain isn't
// revealed and renders nothing.
TEST(terrobj_no_terrain) {
  World world;
  Terrain::verticesBlockSide = 0, Terrain::blocksMapSide = 0;
  TerrainObjectType tobjType;
  TreeType treeType;
  auto* t = world.object<TerrainObject>(&tobjType, 0xd0);
  t->justCreated = 1, t->position = {1, 2, 3};
  EXPECT(t->update() == 1);
  EXPECT(t->position.x == 1.0f && t->position.y == 2.0f && t->position.z == 3.0f);
  auto* tree = world.object<Tree>(&treeType, 0x100);
  tree->justCreated = 0, tree->windowsVisible = events.turn;
  EXPECT(tree->isRevealed() == 0);
  tree->render();
}

// Objects with no appearance (their init never reached it): the original read and wrote through address 0 in
// update, render, the type's handleCollision and handleWeaponHit; here they go on without it.
TEST(terrobj_no_appearance) {
  World world;
  TerrainObjectType tobjType;
  tobjType.extentRadius = -1.0f;  // (none: update would measure the appearance)
  tobjType.dmgLevel = 20;
  TreeType treeType;
  drawExtents = 1;
  auto* t = world.object<TerrainObject>(&tobjType, 0xd0);
  t->justCreated = 1, t->blockNumber = 1, t->vertexNumber = 21;
  EXPECT(t->update() == 1);
  EXPECT(tobjType.extentRadius == -1.0f);
  t->windowsVisible = events.turn;
  t->render();  // (no camera, home team, visibility map or palette either)
  _WeaponShotInfo shot;
  shot.init(nullptr, -1, 7.0f, 0, 0.0f);
  EXPECT(t->handleWeaponHit(&shot, 0) == 0);
  EXPECT(t->getDamage() == 7.0f);
  auto* tree = world.object<Tree>(&treeType, 0x100);
  tree->justCreated = 1, tree->blockNumber = 2, tree->vertexNumber = 40;
  EXPECT(tree->update() == 1);
  tree->windowsVisible = events.turn;
  tree->render();
  auto* walker = world.object<TerrainObject>(&tobjType, 0xd0);
  walker->objectClass = 2;  // (a mech walking into it)
  walker->position = {300, 0, 0};
  EXPECT(treeType.handleCollision(tree, walker) == 1);
  EXPECT(tree->falling == 1);
  EXPECT(tree->handleWeaponHit(&shot, 0) == 0);
  EXPECT(tree->hit == 1 && tree->status == 2 && tree->onFire == 1);
  EXPECT(tree->getDamage() == 1.0f);  // (any shot counts as 1)
}

// maxFiresList's slots: with MaxFiresBurning 0 its block has none, and a fire's slot (the first fire takes slot 1)
// is past it; with MaxFiresBurning grown after the list was made, the slots past its first count. The original
// wrote past the block; here the fire takes no slot.
TEST(terrobj_fire_slots_past_the_list) {
  World world;
  FireType type;
  type.totalFireShapes = 0;  // (no flames: no appearances to make)
  type.lightObjectId = uint32_t(-1);
  auto fire = [&] {
    auto* f = world.object<Fire>(&type, 0xb4);
    f->Fire::init();
    EXPECT(f->init(&type) == 0);
    return f;
  };
  maxFiresBurning = 0;
  Fire* none = fire();
  EXPECT(currentFireIndex == 1);
  EXPECT(Fire::maxFiresList == nullptr && none->done == 0);
  freeMaxFiresList();
  maxFiresBurning = 2, currentFireIndex = 0;
  Fire* a = fire();
  Fire* b = fire();
  EXPECT(Fire::maxFiresList[1] == a && Fire::maxFiresList[0] == b && currentFireIndex == 0);
  maxFiresBurning = 4;
  Fire* c = fire();
  EXPECT(Fire::maxFiresList[1] == c && a->done == 1);  // (c's slot finishes a)
  Fire* d = fire();
  EXPECT(currentFireIndex == 2);
  EXPECT(Fire::maxFiresList[0] == b && Fire::maxFiresList[1] == c);
  // Done, each clears its slot: only the list's own looked at.
  for (Fire* f : {a, b, c, d}) {
    f->done = 1;
    f->justCreated = 0;
    EXPECT(f->update() == 0);
  }
  EXPECT(Fire::maxFiresList[0] == nullptr && Fire::maxFiresList[1] == nullptr);
}

// A fire whose flames have no appearance (its init failed after making the arrays), one with no arrays at all, and
// a burning object whose fire isn't a fire: update, render and destroy go on without them (the original
// read and wrote through address 0, or treated the object as a fire).
TEST(terrobj_fire_without_flames) {
  World world;
  FireType type;
  type.totalFireShapes = 2;
  type.lightObjectId = uint32_t(-1);
  type.numLoops = 3;
  auto* f = world.object<Fire>(&type, 0xb4);
  f->Fire::init();
  EXPECT(f->init(&type) == int32_t(0xdcdc0003));  // (no appearance list: its first flame's appearance fails)
  EXPECT(f->appearances != nullptr && f->appearances[0] == nullptr && f->appearances[1] == nullptr);
  for (int32_t i = 0; i < 2; i++) f->states[i] = 5, f->timeLeft[i] = 0.01f, f->delays[i] = 0.0f, f->offsets[i] = {};
  f->justCreated = 0;
  EXPECT(f->update() == 1);  // (burnt out, but with no appearance it isn't looked at)
  f->render();               // (no owner, map or team: not revealed, not a contact)
  weaponChunkHooks.isMultiplayer = [] { return int32_t(1); };
  weaponChunkHooks.isServer = [] { return int32_t(1); };
  f->render();  // (a network game: each flame looked at, none there; no camera: none seen)
  weaponChunkHooks.isMultiplayer = nullptr;
  weaponChunkHooks.isServer = nullptr;
  EXPECT(f->isRevealed() == 0);
  GameMap = nullptr;
  EXPECT(f->isRevealed() == 0);  // (no map: the original read through 0)
  GameMap = world.map;
  f->destroy();
  f->destroy();  // (twice: its arrays already let go)
  // A tree whose fire is a terrain object (the type's explosion object made something else): not a fire, left alone.
  TreeType treeType;
  TerrainObjectType tobjType;
  auto* tree = world.object<Tree>(&treeType, 0x100);
  auto* notFire = world.object<TerrainObject>(&tobjType, 0xd0);
  notFire->objectClass = 0x16;
  tree->fire = notFire, tree->onFire = 1;
  EXPECT(asFire(notFire) == nullptr);
  tree->lightOnFire(5.0f);
  tree->fire = nullptr;
}
