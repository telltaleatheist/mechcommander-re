// The collision system (docs/collision.md): where the original reads or writes through address 0, past its memory
// or memory it freed, the port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each
// runs a case the original would take out of bounds; under the address sanitizer, a read or write past our memory
// fails the run.
#include <cstdint>
#include <new>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/artlry.h"
#include "abl/ablgame.h"
#include "Object/bldng.h"
#include "Object/collsn.h"
#include "Object/gameobj.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Terrain/terrmap.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "Camera/camera.h"
#include "Engine/crater.h"
#include "Sound/soundsys.h"
#include "gui/ahelp.h"
#include "gui/events.h"
#include "sprite/mactor.h"
#include "check.h"
#include "fixes/fixes.h"
#include "main.h"
#include "iface/iface.h"

namespace {

std::vector<std::string> seen;  // what the types were asked, in order
std::string reports;            // the asserts' and Fatals' texts
int32_t deletes = 0;

// An object of a class (9 unless set), all of them at the origin unless moved.
class Thing : public BigGameObject {
 public:
  std::string name;
  ~Thing() override {
    seen.push_back("delete " + name);
    deletes++;
  }
};

// A type: what its handleCollision and handleDestruction answer, logged.
class Kind : public ObjectType {
 public:
  int32_t hit = 1, destroyed = 0;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override {
    seen.push_back("hit " + static_cast<Thing*>(collidee)->name + " " + static_cast<Thing*>(collider)->name);
    return hit;
  }
  int32_t handleDestruction(GameObject* collidee, GameObject*) override {
    seen.push_back("destroyed " + static_cast<Thing*>(collidee)->name);
    return destroyed;
  }
};

// The system as a mission's CollisionSystem block makes it (24 squares of 200, 300 objects, 100 collisions, 20
// alerts), its heaps of their own, objectList's three lists empty.
struct World {
  UserHeap sys, cache;
  UserHeap* savedSystem = systemHeap;
  UserHeap* savedCache = objectCache;
  UserHeap* savedTypes = ObjectTypeManager::objectTypeCache;
  ObjectQueue* savedList = objectList;
  ObjectQueueNode *savedClan = clanMechList, *savedIs = innerSphereMechList;
  ScenarioMap* savedMap = GameMap;
  AssertHooks savedAsserts = assertHooks;
  float mpv = Terrain::metersPerVertex;
  CollisionSystem* system = nullptr;
  ObjectQueue queue;
  ObjectQueueNode lists[3] = {ObjectQueueNode("default"), ObjectQueueNode("clan"), ObjectQueueNode("is")};
  Kind* kind = nullptr;

  explicit World(uint32_t squares = 24) {
    seen.clear();
    deletes = 0;
    const std::string dir = std::string(MCG_TEST_TMP) + "/collision_bounds";
    std::filesystem::create_directories(dir);
    setWriteFolder(dir);  // a Fatal's report (default.1st, default.err)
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
    EXPECT(sys.init(0x200000, "collision bounds") == 0);
    EXPECT(cache.init(0x100000, "collision objects") == 0);
    systemHeap = &sys;
    objectCache = &cache;
    ObjectTypeManager::objectTypeCache = &cache;
    GameMap = nullptr;
    Terrain::metersPerVertex = 128.0f;  // getBlockAndVertexNumber's Assert
    for (auto& list : lists) queue.addList(&list);
    objectList = &queue;
    clanMechList = &lists[1];
    innerSphereMechList = &lists[2];
    CollisionSystem::xGridSize = CollisionSystem::yGridSize = squares;
    CollisionSystem::gridRadius = 200;
    CollisionSystem::maxObjects = 0x4b0;
    CollisionSystem::maxCollisions = 100;
    CollisionSystem::warningDist = 250.0f;
    CollisionSystem::collisionHeap = new UserHeap;
    EXPECT(CollisionSystem::collisionHeap->init(0xffff, nullptr) == 0);
    system = new CollisionSystem;
    system->collisionList = static_cast<CollisionRecord*>(
        heapObjectNew(CollisionSystem::collisionHeap, 100 * sizeof(CollisionRecord), 100 << 4));
    system->collisionGrid = new CollisionGrid;
    globalCollisionAlert = new GlobalCollisionAlert;
    EXPECT(globalCollisionAlert->init(20) == 0);
    collisionSystem = system;
    kind = new (0x60u) Kind;
  }
  ~World() {
    for (auto& list : lists) {
      for (BaseObject* at = list.head; at != nullptr;) {
        BaseObject* next = at->queueNext;
        delete at;
        at = next;
      }
      list.head = list.tail = nullptr;
    }
    delete kind;
    objectList = &queue;  // destroy's grid and alerts, as made
    system->destroy();
    delete system;
    collisionSystem = nullptr;
    systemHeap = savedSystem;
    objectCache = savedCache;
    ObjectTypeManager::objectTypeCache = savedTypes;
    objectList = savedList;
    clanMechList = savedClan;
    innerSphereMechList = savedIs;
    GameMap = savedMap;
    Terrain::metersPerVertex = mpv;
    sys.destroy();
    cache.destroy();
    setWriteFolder("");
    assertHooks = savedAsserts;
  }
  // An object of the class at x, y, on list k (or none, -1), that can collide.
  Thing* thing(const char* name, int32_t objectClass = 9, float x = 0, float y = 0, int32_t k = 0) {
    auto* t = new (0x800u) Thing;
    t->init();
    t->name = name;
    t->objectClass = objectClass;
    t->field24 = 1;
    t->objectType = kind;
    t->position = {x, y, 0};
    if (k >= 0) lists[k].addNode(t);
    return t;
  }
  bool saw(const std::string& what) const {
    for (const auto& s : seen)
      if (s == what) return true;
    return false;
  }
};

}  // namespace

// With no objectList, the frame's check adds nothing and a destroyed object is left where it is; the original reads
// the list's head through address 0.
TEST(collision_without_object_list) {
  World w;
  Thing* a = w.thing("a", 9, 0, 0, -1);
  Thing* b = w.thing("b", 9, 0, 0, -1);
  w.kind->destroyed = 1;
  objectList = nullptr;
  w.system->checkObjects();
  EXPECT(seen.empty());
  w.system->checkExtents(a, b, 0.0f);
  EXPECT(w.saw("hit a b") && w.saw("destroyed a") && w.saw("destroyed b"));
  EXPECT(deletes == 0);
  delete a;
  delete b;
}

// Two movers in the same place, neither on the object map: they meet nothing; the original reads their records
// through address 0.
TEST(collision_movers_off_the_object_map) {
  World w;
  Thing* a = w.thing("a", 2, 10, 10, -1);
  Thing* b = w.thing("b", 3, 10, 10, -1);
  w.system->detectCollision(a, b);
  EXPECT(seen.empty());
  delete a;
  delete b;
}

// A mover against a building with no record, with a record but no map, and with a tile off the map: the cell isn't
// looked at and the two meet; the original reads through address 0 or past the map's cells.
TEST(collision_static_without_a_cell) {
  World w;
  w.kind->extentRadius = 5;
  Thing* m = w.thing("m", 2, 0, 0, -1);
  Thing* s = w.thing("s", 9, 0, 0, -1);
  w.system->detectStaticCollision(m, s);
  EXPECT(w.saw("hit m s"));
  _ObjectPosition record;
  record.object = m;
  m->objPosition = &record;
  seen.clear();
  w.system->detectStaticCollision(m, s);
  EXPECT(w.saw("hit m s"));
  auto* map = new ScenarioMap;
  map->init(4, 4);
  GameMap = map;
  const std::pair<int32_t, int32_t> offMap[] = {{4, 0}, {0, 4}, {-1, 0}, {0, -1}, {400, 400}};
  for (const auto& [row, col] : offMap) {
    record.row = row, record.col = col;
    seen.clear();
    w.system->detectStaticCollision(m, s);
    EXPECT(w.saw("hit m s"));
  }
  record.row = record.col = 1;  // on the map, every cell closed: they meet
  seen.clear();
  w.system->detectStaticCollision(m, s);
  EXPECT(w.saw("hit m s"));
  map->map[4 + 1].word0 = 0xffffc000u;  // on the map, crossable: they don't
  seen.clear();
  w.system->detectStaticCollision(m, s);
  EXPECT(seen.empty());
  GameMap = nullptr;
  map->destroy();
  delete map;
  m->objPosition = nullptr;
  delete m;
  delete s;
}

// No systemHeap: no alerts, and nothing to give back; the original's malloc reads the heap through address 0.
TEST(collision_alerts_without_system_heap) {
  UserHeap* saved = systemHeap;
  systemHeap = nullptr;
  GlobalCollisionAlert alerts;
  EXPECT(alerts.init(20) == COLLISION_NO_ALERT_RAM);
  EXPECT(alerts.alerts == nullptr && alerts.maxAlerts == 20);
  alerts.destroy();
  EXPECT(alerts.alerts == nullptr && alerts.maxAlerts == 0);
  systemHeap = saved;
}

// A grid whose squares' bytes pass 32 bits (0x20000001 squares a side: 4 bytes as the original counts them) gets
// no tables, and the frame's check stops with a Fatal; the original made a table of one square and added each
// object far past it.
TEST(collision_grid_past_32_bits) {
  World w(0x20000001);
  vector_3d origin{};
  EXPECT(w.system->collisionGrid->init(origin) == COLLISION_NO_GRID_RAM);
  EXPECT(w.system->collisionGrid->grid == nullptr && w.system->collisionGrid->gridIsGo == 0);
  w.thing("a");
  w.thing("b");
  w.system->checkObjects();
  EXPECT(reports.find("The mission's collision grid is too big") != std::string::npos);
  EXPECT(seen.empty());
}

// A grid too big for collisionHeap (the editor's 200 squares a side: 160,000 bytes in 0xffff) gets no tables: the
// frame's check stops with a Fatal naming the grid, and the grid's own calls (past the Fatal) hold nothing. The
// original ignores the error, writes the objects' nodes through address 0 and reads its squares there.
TEST(collision_grid_too_big_for_its_heap) {
  World w(200);
  vector_3d origin{};
  EXPECT(w.system->collisionGrid->init(origin) == COLLISION_NO_GRID_RAM);
  Thing* a = w.thing("a");
  w.system->checkObjects();
  EXPECT(reports.find("The mission's collision grid is too big") != std::string::npos);
  CollisionGrid* grid = w.system->collisionGrid;
  EXPECT(grid->add(a) == 0);
  EXPECT(grid->add(0, a) == 0);
  w.kind->extentRadius = 500;  // wider than a square: the giants' list
  EXPECT(grid->add(a) == 0);
  grid->createGrid();
  EXPECT(grid->giantObjects == nullptr && grid->nextAvailableNode == 0);
  EXPECT(seen.empty());
}

// Three objects in one square whose type answers yes to both: each destroyed object leaves its list then, and is
// deleted once, when the frame's check ends; the original deleted it at once and went on reading it (its next
// pairs, the alert check).
TEST(collision_object_destroyed_mid_pass) {
  World w;
  w.kind->destroyed = 1;
  w.kind->extentRadius = 5;
  w.thing("a");
  w.thing("b");
  w.thing("c");
  w.system->checkObjects();
  EXPECT(deletes == 3);
  EXPECT(w.lists[0].head == nullptr && w.lists[0].tail == nullptr);
  // Each deleted after every hit: none asked again once gone.
  size_t firstDelete = seen.size();
  for (size_t i = 0; i < seen.size(); i++)
    if (seen[i].rfind("delete", 0) == 0 && firstDelete == seen.size()) firstDelete = i;
  EXPECT(firstDelete == seen.size() - 3);
  EXPECT(w.saw("destroyed a") && w.saw("destroyed b") && w.saw("destroyed c"));
}

// An object with no type among the first lists: with the bug fixes on, the frame's check steps past it and goes on;
// the original goes back to the list's head, the objects before it fill the grid's nodes, and the game stops with
// "No More Collision Nodes" (as the fixes off do, not run here).
TEST(collision_object_without_type) {
  World w;
  const bool saved = mcfix::options().bugFixes;
  mcfix::options().bugFixes = true;
  w.kind->extentRadius = 5;
  w.thing("a");
  Thing* none = w.thing("none");
  none->objectType = nullptr;
  w.thing("b");
  w.system->checkObjects();
  EXPECT(w.saw("hit a b") || w.saw("hit b a"));
  EXPECT(w.system->collisionGrid->nextAvailableNode == 2);
  mcfix::options().bugFixes = saved;
}

// A strike's landing with no collision system (a world with no mission): the objects on its block's list are still
// checked against it, as the original's (detectStaticCollision reads nothing of the system), and with one.
TEST(collision_strike_without_collision_system) {
  World w;
  struct Pair : ObjectType {  // (a type that names neither object: the strike isn't a Thing)
    int32_t handleCollision(GameObject*, GameObject*) override {
      seen.push_back("pair");
      return 0;
    }
  };
  auto* pair = new (0x60u) Pair;
  pair->extentRadius = 5;
  const int32_t blocks = Terrain::blocksMapSide, side = Terrain::verticesBlockSide, half = Terrain::verticesMapSide;
  const float over = Terrain::OneOververticesBlockSide;
  Terrain::blocksMapSide = 6, Terrain::verticesBlockSide = 20, Terrain::verticesMapSide = 60;
  Terrain::OneOververticesBlockSide = 1.0f / 20;
  auto* strike = new (0xd8u) Artillery;
  strike->objectType = pair;
  strike->field24 = 1;  // at impact, at the origin: block 15
  int32_t block = -1, vertex = -1;
  strike->getBlockAndVertexNumber(block, vertex);
  EXPECT(block == 15);
  ObjectQueueNode list("TBlk15");
  w.queue.addList(&list);
  Thing* near = w.thing("near", 9, 0, 0, -1);
  near->objectType = pair;
  list.addNode(near);
  collisionSystem = nullptr;
  strike->handleStaticCollision();
  EXPECT(seen.size() == 2);  // both types asked
  collisionSystem = w.system;
  strike->handleStaticCollision();
  EXPECT(seen.size() == 4);
  list.head = list.tail = nullptr;
  w.lists[2].next = nullptr;
  w.queue.tail = &w.lists[2];
  delete near;
  delete strike;
  delete pair;
  Terrain::blocksMapSide = blocks, Terrain::verticesBlockSide = side, Terrain::verticesMapSide = half;
  Terrain::OneOververticesBlockSide = over;
}

// MC1-175. The hooks' defaults are the real functions, and answer a clear line, nothing added or taken and no salvage
// with no map (FIX (A), docs/fixes.md).
TEST(hook_defaults_reach_the_real_code_and_none_without_a_world) {
  const GameObjectHooks game;
  const ArtilleryHooks artillery;
  const CollisionHooks collision;
  const TerrainHooks terrain;
  const AblGameHooks abl;
  EXPECT(game.mapLineOfSight == scenarioMapLineOfSight && game.mapLineOfFire == scenarioMapLineOfFire);
  EXPECT(game.removeFromObjectMap == removeFromGameObjectMap);
  EXPECT(artillery.mapTileCellToWorldPos == mapTileCellToWorldPos);
  EXPECT(artillery.addToObjectMap == addToGameObjectMap && artillery.updateObjectMap == updateGameObjectMap);
  EXPECT(artillery.markRadiusSeen == terrainMarkRadiusSeen);
  EXPECT(collision.getStopInfo == moverStopInfo);
  EXPECT(terrain.objectBlocksInit == terrainObjectBlocksInit && terrain.objectBlocksDestroy == terrainObjectBlocksDestroy);
  EXPECT(abl.addSalvage == terrainAddSalvage && abl.removeSalvage == terrainRemoveSalvage);
  EXPECT(BuildingHooks{}.removeSalvage == terrainRemoveSalvage);

  ScenarioMap* const savedMap = GameMap;
  ObjectMap* const savedObjects = GameObjectMap;
  Terrain* const savedLand = land;
  TacticalMap* const savedTactical = Terrain::terrainTacticalMap;
  GameMap = nullptr, GameObjectMap = nullptr, land = nullptr, Terrain::terrainTacticalMap = nullptr;
  EXPECT(scenarioMapLineOfSight(vector_3d{0, 0, 0}, vector_3d{1, 1, 1}) == 1);
  EXPECT(scenarioMapLineOfFire(vector_3d{0, 0, 0}, vector_3d{1, 1, 1}) == 1);
  vector_3d at{}, facing{};
  removeFromGameObjectMap(nullptr);
  addToGameObjectMap(nullptr);
  updateGameObjectMap(nullptr, 0);
  terrainMarkRadiusSeen(at, facing, 360.0f, 10.0f, 1);
  EXPECT(terrainAddSalvage(nullptr) == 0 && terrainRemoveSalvage(nullptr, 1) == 0);

  World w;
  w.kind->extentRadius = 5;
  Thing* object = w.thing("salvaged");
  object->objectClass = 3;
  // (an aObject now: its destructor reaches the application's timers; the map owns nothing here, so it isn't run)
  alignas(TacticalMap) static uint8_t tacticalStorage[sizeof(TacticalMap)];
  TacticalMap& tactical = *::new (tacticalStorage) TacticalMap;
  Terrain::terrainTacticalMap = &tactical;
  EXPECT(terrainAddSalvage(object) == -1 && tactical.numSalvage == 1 && tactical.salvage[0] == object);
  EXPECT(terrainAddSalvage(object) == -1 && tactical.numSalvage == 1);
  Thing* other = w.thing("other");
  other->objectClass = 3;
  EXPECT(terrainAddSalvage(other) == -1 && tactical.numSalvage == 2);
  EXPECT(terrainRemoveSalvage(object, 0) == -1 && tactical.numSalvage == 1 && tactical.salvage[0] == other);
  EXPECT(terrainRemoveSalvage(object, 1) == 0 && tactical.numSalvage == 1);
  EXPECT(terrainRemoveSalvage(other, 1) == -1 && tactical.numSalvage == 0);
  tactical.numSalvage = MAX_SALVAGE;
  EXPECT(terrainRemoveSalvage(object, 0) == 0 && tactical.numSalvage == MAX_SALVAGE);
  tactical.numSalvage = 0;
  GameMap = savedMap, GameObjectMap = savedObjects, land = savedLand, Terrain::terrainTacticalMap = savedTactical;
}

// MC1-176. The camera's, events', mech actor's and float help's hooks default to the real calls: the object list's
// finds, the crater and object renders, the Betty sample, the cursor base read from theInterface +0x28, the fall
// sound; with no list, manager, sound system or window each answers none (FIX (A)).
TEST(camera_event_and_sound_hooks_default_to_the_real_code) {
  const CameraHooks camera;
  EXPECT(camera.findObject == cameraFindObject && camera.showWindow == cameraShowWindow);
  EXPECT(camera.renderCraters == cameraRenderCraters && camera.renderObjects == cameraRenderObjects);
  EXPECT(camera.scenarioRender == cameraScenarioRender);
  const EventHooks event;
  EXPECT(event.playBettySample == eventPlayBetty && event.revealAll == RevealAll);
  EXPECT(event.interfaceCursorBase == interfaceCursorBase);
  EXPECT(StatusChunkHooks{}.debugStatusChunk == statusChunkDebug);
  EXPECT(MechActorHooks{}.playSample == mechPlaySample && FloatHelpHooks{}.miscTerrainScreenPos == floatHelpNoTerrainPos);

  ObjectQueue* const savedList = objectList;
  BaseObject* const savedRoster = MoverRoster[1];
  SoundSystem* const savedSound = soundSystem;
  InterfaceObject* const savedInterface = events.theInterface;
  CraterManager* const savedCraters = craterManager;
  objectList = nullptr, soundSystem = nullptr, craterManager = nullptr;
  EXPECT(cameraFindObject(0x201, 0) == nullptr && cameraFindObject(0, 7) == nullptr);
  cameraRenderCraters();
  cameraRenderObjects();
  eventPlayBetty(2);
  mechPlaySample(0x1d, nullptr);
  vector_2d at{};
  EXPECT(!floatHelpNoTerrainPos(nullptr, at));

  ObjectQueue list;
  BaseObject mover;
  objectList = &list;
  MoverRoster[1] = &mover;
  EXPECT(cameraFindObject(0x201, 0) == &mover && cameraFindObject(0x1ff, 0) == nullptr && cameraFindObject(0, 7) == nullptr);
  InterfaceObject interface;
  interface.cursorBase = 0x123;
  events.theInterface = &interface;
  EXPECT(interfaceCursorBase() == 0x123);
  objectList = savedList, MoverRoster[1] = savedRoster, soundSystem = savedSound, events.theInterface = savedInterface;
  craterManager = savedCraters;
}
