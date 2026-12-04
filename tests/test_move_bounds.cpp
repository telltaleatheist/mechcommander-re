// The map units move on (docs/pathfinding.md): where the original reads or writes past its memory, the port's
// guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the original would
// take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>
#include <vector>

#include "Lib/Heap.h"
#include "Lib/writefolder.h"
#include "Object/gameobj.h"
#include "Object/objque.h"
#include "Terrain/terrain.h"
#include "abl/ablgen.h"
#include "ai/move.h"
#include "check.h"
#include "main.h"

namespace {

std::string reports;

// A mover: its pilot, weight class and name, beside BigGameObject's own fields.
class Mover : public BigGameObject {
 public:
  MechWarrior* pilot = nullptr;
  int32_t weightClass = 0;
  std::string name;
  MechWarrior* getPilot() override { return pilot; }
};

struct Pilot {
  int32_t hasVehicle = 1;
  _PathQueueRec* request = nullptr;
};
Pilot* pilotOf(MechWarrior* p) { return reinterpret_cast<Pilot*>(p); }

// Objects the module names by their heap blocks: a 16-byte header first (address 0: none).
template <class T>
T* make() {
  auto* raw = static_cast<uint8_t*>(std::calloc(1, 16 + sizeof(T)));
  return ::new (raw + 16) T;
}
template <class T>
void unmake(T* p) {
  p->~T();
  std::free(reinterpret_cast<uint8_t*>(p) - 16);
}

// A 40 by 40 map in a heap of its own, on a 240-vertex terrain of 128-meter vertices; every cell crossable.
struct World {
  UserHeap heap;
  UserHeap* savedHeap = systemHeap;
  ScenarioMap* savedMap = GameMap;
  AssertHooks savedAsserts = assertHooks;
  int32_t vbs = Terrain::verticesBlockSide, bms = Terrain::blocksMapSide;
  float mpv = Terrain::metersPerVertex, one = Terrain::OneOvermetersPerVertex;
  float cell = Terrain::metersPerVertexDivMAPCELL_DIM, side = Terrain::metersMapSide;
  ScenarioMap* map = nullptr;
  static constexpr int32_t N = 40;

  World() {
    reports.clear();
    const std::string dir = std::string(MCG_TEST_TMP) + "/move_bounds";
    std::filesystem::create_directories(dir);
    setWriteFolder(dir);  // the Fatal's report (default.1st, default.err)
    moveHooks = MoveHooks{};
    moveHooks.overlayWeightClass = [](GameObject* m) { return static_cast<Mover*>(m)->weightClass; };
    moveHooks.moverName = [](GameObject* m) { return static_cast<Mover*>(m)->name.c_str(); };
    moveHooks.pilotPathRequest = [](MechWarrior* p) { return pilotOf(p)->request; };
    moveHooks.setPilotPathRequest = [](MechWarrior* p, _PathQueueRec* r) { pilotOf(p)->request = r; };
    moveHooks.pilotHasVehicle = [](MechWarrior* p) { return pilotOf(p)->hasVehicle; };
    moveHooks.pilotMoveRun = [](MechWarrior* p) { return pilotOf(p)->hasVehicle; };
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
    EXPECT(heap.init(0x200000, "move bounds") == 0);
    systemHeap = &heap;
    Terrain::verticesBlockSide = 20, Terrain::blocksMapSide = 12, Terrain::metersPerVertex = 128.0f;
    Terrain::OneOvermetersPerVertex = 1.0f / 128.0f, Terrain::metersPerVertexDivMAPCELL_DIM = 128.0f / 3.0f;
    Terrain::metersMapSide = 240.0f * 128.0f;
    map = new ScenarioMap;
    map->init(N, N);
    GameMap = map;
    for (int32_t i = 0; i < N * N; i++) map->map[i] = MapTile{0xffffc000u, 0};
  }
  ~World() {
    map->destroy();
    delete map;
    GameMap = savedMap;
    systemHeap = savedHeap;
    heap.destroy();
    Terrain::verticesBlockSide = vbs, Terrain::blocksMapSide = bms, Terrain::metersPerVertex = mpv;
    Terrain::OneOvermetersPerVertex = one, Terrain::metersPerVertexDivMAPCELL_DIM = cell;
    Terrain::metersMapSide = side;
    moveHooks = MoveHooks{};
    assertHooks = savedAsserts;
    setWriteFolder("");
  }
  bool pathMapClear() const {
    for (int32_t i = 0; i < N * N; i++)
      if (map->pathMap[i] != 0) return false;
    return true;
  }
  // The world position of a vertex's middle cell.
  static vector_3d at(int32_t row, int32_t col) {
    vector_3d p{};
    mapTileCellToWorldPos(row, col, 1, 1, p);
    return p;
  }
};

}  // namespace

// Past 300 saved cells the original wrote on over pathMap and the heap after the map; the port keeps them apart and
// puts them all back.
TEST(move_preserved_past_300_kept_apart) {
  World w;
  const int32_t saved = PreserveMapTiles;
  PreserveMapTiles = 1;
  for (int32_t r = 0; r < 20; r++)
    for (int32_t c = 0; c < 20; c++) w.map->spreadState(r * 3 + 1, c * 3 + 1, 1);
  EXPECT(w.map->numPreserved == 400);
  EXPECT(w.map->overflow.size() == 100);
  EXPECT(w.pathMapClear());
  EXPECT((w.map->map[19 * World::N + 19].word0 & 0x2000) != 0);
  w.map->restorePreservedMap();
  EXPECT(w.map->numPreserved == 0 && w.map->overflow.empty());
  bool back = true;
  for (int32_t i = 0; i < World::N * World::N; i++) back = back && w.map->map[i].word0 == 0xffffc000u;
  EXPECT(back);
  PreserveMapTiles = saved;
}

// An overlay past the 75, a gate seen by a side outside the table and a weight class past the 5 read nothing past
// the tables.
TEST(move_overlay_weight_outside_tables) {
  World w;
  // Every weight 7, so an entry read past the index table (the original's) gives 7 where the guard gives 0.
  std::vector<int32_t> index(OverlayWeightIndex, OverlayWeightIndex + 75);
  std::vector<int32_t> table(OverlayWeightTable, OverlayWeightTable + 5 * 0x2a3);
  for (int32_t& x : OverlayWeightIndex) x = 0;
  for (int32_t& x : OverlayWeightTable) x = 7;
  Mover* m = make<Mover>();
  m->init();
  w.map->map[0].word1 = 3;
  EXPECT(w.map->getOverlayWeight(0, 0, 1, 1, m) == 7);
  w.map->map[0].word1 = 100;
  EXPECT(w.map->getOverlayWeight(0, 0, 1, 1, m) == 0);
  w.map->map[0].word1 = 0x43;
  m->alignment = 5;
  EXPECT(w.map->getOverlayWeight(0, 0, 1, 1, m) == 20000);
  m->alignment = 0;
  w.map->map[0].word1 = 10;
  m->weightClass = 9;
  EXPECT(w.map->getOverlayWeight(0, 0, 2, 2, m) == 0);
  std::copy(index.begin(), index.end(), OverlayWeightIndex);
  std::copy(table.begin(), table.end(), OverlayWeightTable);
  unmake(m);
}

// An object off the object map's rows: added unlinked (the original linked it past its rows), counted nowhere, and
// updated off the map (taken off, asserting it isn't a mover) and removed without a write past them.
TEST(move_object_off_the_map) {
  World w;
  ObjectMap* om = new ObjectMap;
  om->init(w.map);
  ObjectMap* savedOm = GameObjectMap;
  GameObjectMap = om;
  Mover* m = make<Mover>();
  m->init();
  m->objectClass = 2;
  m->position = vector_3d{5.5f * 128.0f - 15360.0f, 15360.0f - 100.5f * 128.0f, 0.0f};  // vertex row 100
  om->addObject(m);
  EXPECT(m->objPosition != nullptr);
  int32_t total = 0;
  for (int32_t r = 0; r < World::N; r++) {
    EXPECT(om->rows[r] == nullptr);
    for (int32_t c = 0; c < World::N; c++) total += om->getNumObjects(r, c);
  }
  EXPECT(total == 0);
  EXPECT(om->getNumObjects(-1, 0) == 0 && om->getNumSensorBlockingObjects(World::N, 0) == 0);
  EXPECT(om->updateObject(m, 0) == 0);
  EXPECT(reports.find("TRow: 100") != std::string::npos);
  om->removeObject(m);
  om->destroy();
  delete om;
  GameObjectMap = savedOm;
  unmake(m);
}

// A 301st pilot asking for a path: the original's Fatal returned and it went on through address 0; the port's
// stops there, the queue's 300 left as they were and each found in turn.
TEST(move_path_manager_full) {
  World w;
  static int32_t found;
  found = 0;
  moveHooks.calcMovePath = [](MechWarrior*, int32_t, uint32_t, int32_t) { return ++found, 0; };
  MovePathManager* pm = new MovePathManager;
  pm->init();
  const int32_t queued = NumPathsInQueue;
  std::vector<Pilot*> pilots;
  for (int32_t i = 0; i < 301; i++) {
    pilots.push_back(make<Pilot>());
    pm->request(reinterpret_cast<MechWarrior*>(pilots.back()), i, 0, float(i % 7), 0);
  }
  EXPECT(reports.find("Too many pilots calcing paths") != std::string::npos);
  EXPECT(NumPathsInQueue - queued == 300);
  EXPECT(pilots.back()->request == nullptr);
  for (int32_t i = 0; i < 301; i++) pm->calcPath();
  EXPECT(found == 300 && pm->queueFront == nullptr);
  pm->destroy();
  delete pm;
  for (Pilot* p : pilots) unmake(p);
  NumPathsInQueue = queued;
}

// A mover without a pilot: the original read its run through address 0; the port's chunk doesn't run.
TEST(move_chunk_without_pilot) {
  World w;
  Mover* m = make<Mover>();
  m->init();
  m->position = World::at(3, 4);
  MoveChunk c{};
  c.init();
  c.run = 7;
  c.build(m, nullptr, nullptr);
  EXPECT(c.run == 0);
  EXPECT(c.numSteps == 1);
  unmake(m);
}

// Steps off the map and past the path: marking, unmarking and locking touch nothing past the map (the original wrote
// past pathMap), the runs read nothing past the path, a chunk of 300 steps fills the 200 (the original wrote past
// the path) and a destination past the path is not written.
TEST(move_path_steps_off_the_map) {
  World w;
  // The path outside the heap (the sanitizer sees past it); the heap, map and pathMap in it, compared whole.
  MovePath* p = make<MovePath>();
  p->init(5);
  for (int32_t i = 0; i < 5; i++) p->stepList[i] = PathStep{int16_t(100 + i), int16_t(i), 1, 1, 0, {}, 0, {}};
  p->stepList[4].tileRow = -500;
  const std::vector<uint8_t> before(w.heap.getHeapPtr(), w.heap.getHeapPtr() + 0x200000);
  const auto same = [&] { return std::memcmp(before.data(), w.heap.getHeapPtr(), before.size()) == 0; };
  p->mark();
  EXPECT(p->marked == 1 && same());
  p->unmark();
  EXPECT(same());
  p->lock(0, 5, 1);
  EXPECT(same());
  EXPECT(p->isLocked(0, 5, nullptr) == 0);
  p->numStepsWhenNotPaused = 400;
  int32_t end = 0;
  EXPECT(p->isBlocked(190, 300, &end) == 0 && end == 1);  // past the 200, steps of zeros: (0, 0), crossable
  MoveChunk c{};
  c.init();
  c.numSteps = 300;
  p->setMoveChunk(&c);
  EXPECT(p->numSteps == 300 && p->curStep == 0 && p->globalStep == -1);
  const PathStep last = p->stepList[MAX_STEPS_PER_MOVEPATH - 1];
  p->setDestination(250, vector_3d{1.0f, 2.0f, 3.0f});
  p->setDestination(-3, vector_3d{1.0f, 2.0f, 3.0f});
  EXPECT(std::memcmp(&last, &p->stepList[MAX_STEPS_PER_MOVEPATH - 1], sizeof last) == 0);
  unmake(p);
}

// No mech lists, no long-range map: nothing placed and no area (the original read address 0).
TEST(move_no_lists_or_long_range_map) {
  World w;
  ObjectQueueNode* clan = clanMechList;
  ObjectQueueNode* inner = innerSphereMechList;
  GlobalMap* global = GlobalMoveMap;
  clanMechList = innerSphereMechList = nullptr;
  GlobalMoveMap = nullptr;
  w.map->updateMovingObjects();
  MovePath* p = new MovePath;
  std::memset(static_cast<void*>(p), 0, sizeof(MovePath));
  p->init(3);
  for (int32_t i = 0; i < 3; i++) p->stepList[i] = PathStep{int16_t(i), 0, 1, 1, 0, {}, 0, {}};
  w.map->map[World::N].word1 = 37;  // a bridge, on the second step
  EXPECT(p->crossesBridge(0, 3) == -1);
  delete p;
  clanMechList = clan, innerSphereMechList = inner, GlobalMoveMap = global;
}

// A mover with a long name: each line of the chunk dump is cut at its 0x200 and the text stays in ChunkDebugMsg,
// whose appends are bounded (the original's strcat ran on).
TEST(move_chunk_dump_long_name) {
  World w;
  moveHooks.writeDebugFile = [](const char*, const char*) {};
  Mover* m = make<Mover>();
  m->init();
  m->name = std::string(0x2000, 'x');
  MoveChunk a{}, b{};
  a.init(), b.init();
  DebugMoveChunk(m, &a, &b);
  EXPECT(std::strlen(ChunkDebugMsg) < sizeof(ChunkDebugMsg));
  EXPECT(std::strncmp(ChunkDebugMsg, "Mover = xxx", 11) == 0);
  EXPECT(std::strncmp(ChunkDebugMsg + 0x1ff, "Mover World Pos", 15) == 0);  // the first line cut, unended
  unmake(m);
}
