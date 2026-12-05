// Gates (docs/gates.md): where the original reads or writes past the map's cells, calls through address 0 (no
// appearance, sound system or camera), or writes a gate's fields into an object that isn't one, the port's guards
// (FIX (A), docs/fixes.md). Each runs a case the original would take out of bounds; under the address sanitizer, a
// read or write past our memory fails the run.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>
#include <vector>

#include "Camera/camera.h"
#include "Engine/ceglist.h"
#include "Lib/Heap.h"
#include "Lib/writefolder.h"
#include "Object/bldng.h"
#include "Object/gameobj.h"
#include "Object/gate.h"
#include "Object/mover.h"
#include "Object/team.h"
#include "Object/wchunk.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "check.h"
#include "gui/events.h"
#include "main.h"
#include "sprite/puactor.h"

namespace {

constexpr int32_t kSide = 40;  // the map's vertices a side: 2 blocks of 20

std::string asserts;  // the Asserts' and Fatals' texts (each answered "ignore")

// A world with the heaps and a map whose cells are our own: no sound system, camera, palette, draw list, terrain
// or home team until a test sets one.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  ScenarioMap* savedMap = GameMap;
  Terrain* savedLand = land;
  SoundSystem* savedSound = soundSystem;
  ElementBuffer* savedElements = ElementList;
  Camera* savedEye = eye;
  Team* savedHome = homeTeam;
  AssertHooks savedAsserts = assertHooks;
  int32_t savedExtents = drawExtents, savedTurn = events.turn, savedForced = events.forceGatesClosed;
  int32_t vbs = Terrain::verticesBlockSide, bms = Terrain::blocksMapSide;
  float mpv = Terrain::metersPerVertex, mbs = Terrain::metersBlockSide, mpe = Terrain::metersPerElevLevel;
  ScenarioMap* map = nullptr;
  MapTile* mapCells = nullptr;  // (ScenarioMap::init's, put back for its destroy)
  std::vector<MapTile> tiles = std::vector<MapTile>(kSide * kSide, MapTile{0, 0});
  std::vector<GameObject*> objects;

  World() {
    asserts.clear();
    const std::string dir = std::string(MCG_TEST_TMP) + "/gates_bounds";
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
    EXPECT(cache.init(0x40000, "gates objects") == 0);
    EXPECT(sys.init(0x40000, "gates system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    land = nullptr, soundSystem = nullptr, ElementList = nullptr, eye = nullptr, homeTeam = nullptr;
    drawExtents = 0;
    events.turn = 10;
    events.forceGatesClosed = 0;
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
    objectCache = savedCache, systemHeap = savedSystem, GameMap = savedMap, land = savedLand;
    soundSystem = savedSound, ElementList = savedElements, eye = savedEye, homeTeam = savedHome;
    assertHooks = savedAsserts;
    drawExtents = savedExtents, events.turn = savedTurn, events.forceGatesClosed = savedForced;
    Terrain::verticesBlockSide = vbs, Terrain::blocksMapSide = bms, Terrain::metersPerVertex = mpv;
    Terrain::metersBlockSide = mbs, Terrain::metersPerElevLevel = mpe;
    cache.destroy();
    sys.destroy();
    setWriteFolder("");
  }
  // A gate as createInstance leaves it with no appearance (its init failed before it), on a block and vertex.
  Gate* gate(GateType* type, int32_t block, int32_t vertex) {
    auto* g = new (0x100) Gate;
    g->BaseObject::init();
    g->GameObject::init();
    g->BigGameObject::init();
    g->objectType = type;
    g->alignment = -1;
    g->blockNumber = block, g->vertexNumber = vertex;
    objects.push_back(g);
    return g;
  }
};

// A gate type of the first kind of tile (0x284), DmgLevel 20, no effects.
void gateType(GateType& type) {
  type.objTypeNum = 0x284;
  type.dmgLevel = 20;
  type.openRadius = 300.0f;
  type.littleExtent = 20.0f;
}

}  // namespace

// No map, or a gate whose vertex is off it (a block and vertex past the map's): its first update, openGate (shut and
// open, locked shut, forced shut) and destroyGate touch no cell (the original read and wrote past the cells, or
// through 0). On the map, its tile is set: the guard lets the cells it should reach through.
TEST(gates_off_the_map) {
  World world;
  GateType type;
  gateType(type);
  const int32_t places[4][2] = {{1000, -500}, {-3, 0}, {4, 0}, {1, 820}};  // (block, vertex): rows 9975, -20, 40, 41
  for (const auto& at : places) {
    auto* g = world.gate(&type, at[0], at[1]);
    EXPECT(g->update() == 1);
    g->open = 1;
    g->openGate();
    g->open = 0, g->lockedClosed = 1;
    g->openGate();
    g->lockedClosed = 0, events.forceGatesClosed = 1;
    g->openGate();
    events.forceGatesClosed = 0;
    g->destroyGate(0);
    EXPECT(g->destroyed == 1 && g->status == 2 && g->lockedOpen == 1);
    EXPECT(g->isRevealed() == 0);
  }
  for (const MapTile& t : world.tiles) EXPECT(t.word0 == 0 && t.word1 == 0);
  EXPECT(asserts.find("tbldg MapTile Out of Bounds") != std::string::npos);

  auto* on = world.gate(&type, 1, 21);  // (row 1, column 21)
  EXPECT(on->update() == 1);
  EXPECT((world.tiles[size_t(kSide + 21)].word1 & 0x7f) == 0x46);  // (shut, no appearance: its side's shut overlay)

  GameMap = nullptr;
  auto* g = world.gate(&type, 1, 21);
  EXPECT(g->update() == 1);
  g->openGate();
  g->destroyGate(0);
  EXPECT(g->destroyed == 1);
}

// No appearance (its init failed before it), no camera, palette, draw list or home team: update, render (seen, with
// the extent's circle asked for), isVisible, openGate and destroyGate go on without; the original wrote or called
// through 0. Its state stays as it was (shut).
TEST(gates_no_appearance) {
  World world;
  GateType type;
  gateType(type);
  drawExtents = 1;
  auto* g = world.gate(&type, 0, 0);
  EXPECT(g->update() == 1);
  EXPECT(g->justCreated == 0 && g->closed == 1 && g->open == 0 && g->wantOpen == 0);
  g->render();  // (not on screen)
  g->windowsVisible = events.turn;
  g->render();  // (seen: no corners, no appearance)
  EXPECT(g->isVisible(nullptr) == 0);
  g->wantOpen = 1;
  g->openGate();
  EXPECT(g->closed == 1 && g->opening == 0);
  _WeaponShotInfo shot;
  shot.init(nullptr, -1, 25.0f, 0, 0.0f);
  EXPECT(g->handleWeaponHit(&shot, 0) == 0);  // (past its DmgLevel: destroyGate)
  EXPECT(g->destroyed == 1 && g->status == 2 && g->getDamage() == 25.0f);
  g->render();
  g->destroyGate(1);
  EXPECT(g->getAppearance() == nullptr);
}

// No sound system: a gate starting to open (shut before) and starting to shut (open before) plays its sound with
// none; the original called through 0. Its appearance is a pop-up's of a hand-made type (4 frames opening and
// closing), let go before the gate is deleted.
TEST(gates_no_sound) {
  World world;
  GateType type;
  gateType(type);
  PUActorData states[6] = {};
  for (PUActorData& s : states) s.numFrames = 4;
  alignas(PUAppearanceType) unsigned char typeBytes[sizeof(PUAppearanceType)];
  auto* puType = ::new (typeBytes) PUAppearanceType;
  puType->states = states;
  alignas(PUAppearance) unsigned char appBytes[sizeof(PUAppearance)];
  auto* pu = ::new (appBytes) PUAppearance;
  pu->type = puType;

  auto* g = world.gate(&type, 0, 0);
  g->justCreated = 0;
  g->appearance = pu;
  g->wantOpen = 1;
  g->openGate();  // (shut to opening: sample 0x2a)
  EXPECT(pu->state == 1 && g->opening == 1 && g->closed == 0);
  pu->state = 2;
  g->wantOpen = 1;
  g->openGate();
  EXPECT(g->open == 1 && g->opening == 0);
  g->openGate();  // (no unit near: open to closing, sample 0x2d)
  EXPECT(pu->state == 3 && g->closing == 1 && g->open == 0);
  g->appearance = nullptr;  // (the hand-made appearance and type aren't the heaps')
}

// A unit running into an object that isn't a gate (a building given to the gate type's handleCollision): the
// building isn't written to; the original wrote a gate's wantOpen (+0xe0) and offender (+0xfc) into it, past a
// smaller object's end.
TEST(gates_collidee_not_a_gate) {
  World world;
  GateType type;
  gateType(type);
  BuildingType buildingType;
  auto* b = new (0x100) Building;
  b->BaseObject::init();
  b->GameObject::init();
  b->BigGameObject::init();
  b->Building::init();
  b->objectType = &buildingType;
  world.objects.push_back(b);
  auto* unit = world.gate(&type, 0, 1);  // (only its class, side, position and states read)
  unit->objectClass = 2;
  unit->alignment = -1;
  std::vector<uint8_t> image(sizeof(Building));
  std::memcpy(image.data(), static_cast<void*>(b), sizeof(Building));
  EXPECT(type.handleCollision(b, unit) == 1);
  EXPECT(std::memcmp(image.data(), static_cast<void*>(b), sizeof(Building)) == 0);

  // A gate as the collidee: the unit (on its side, near, standing, not jumping) opens it and is its offender.
  auto* g = world.gate(&type, 0, 0);
  g->wantOpen = 0;
  EXPECT(type.handleCollision(g, unit) == 1);
  EXPECT(g->wantOpen == 1 && g->offender == unit);
}

namespace {
// A mover whose isJumping answers as the test says (a mech's or an elemental's override, as the virtual reaches it).
struct JumpingMover : Mover {
  int32_t jumps = 0;
  int32_t isJumping(vector_3d*) override { return jumps; }
};
}  // namespace

// A unit in a gate asks its own isJumping (the movers' vtable +0x344): a jumping mover opens the gate but isn't the
// unit it would blow up; standing, it is; a plain Mover answers 0. A unit's class on an object that isn't a mover (the
// gate standing in as the unit above) is taken as not jumping: the original called whatever its vtable held at +0x344.
TEST(gates_unit_jumping) {
  World world;
  GateType type;
  gateType(type);
  auto* g = world.gate(&type, 0, 0);
  void* block = ::operator new(sizeof(JumpingMover));
  auto* unit = ::new (block) JumpingMover;
  unit->objectClass = 2;
  unit->alignment = -1;
  unit->position = g->position;
  unit->jumps = 1;
  EXPECT(type.handleCollision(g, unit) == 1);
  EXPECT(g->wantOpen == 1 && g->offender == nullptr);
  unit->jumps = 0;
  g->wantOpen = 0;
  EXPECT(type.handleCollision(g, unit) == 1);
  EXPECT(g->wantOpen == 1 && g->offender == unit);
  g->offender = nullptr;
  auto* plain = ::new (::operator new(sizeof(Mover))) Mover;
  plain->objectClass = 3;
  plain->alignment = -1;
  plain->position = g->position;
  EXPECT(type.handleCollision(g, plain) == 1);
  EXPECT(g->offender == plain);
  g->offender = nullptr;
  // (let go without destroy: the movers were never made into units)
  ::operator delete(static_cast<void*>(plain));
  ::operator delete(block);
}
