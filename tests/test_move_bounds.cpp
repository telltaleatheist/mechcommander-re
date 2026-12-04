// The map units move on (docs/pathfinding.md): where the original reads or writes past its memory, the port's
// guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the original would
// take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>
#include <vector>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/Pqueue.h"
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

// ---- MoveMap, the short-range search (MC1-71).

namespace {
// A MoveMap over World's map, with no unit moving (MovingObject) and no long-range map unless a test sets them; the
// search's open list is dropped at the end, before World's heap goes.
struct Search {
  World& w;
  GameObject* moving = MovingObject;
  GlobalMap* global = GlobalMoveMap;
  int32_t escape = FindingEscapePath, jump = JumpOnBlocked;
  MoveMap* m = new MoveMap;
  MovePath* path = make<MovePath>();
  explicit Search(World& world) : w(world) {
    MovingObject = nullptr;
    GlobalMoveMap = nullptr;
    FindingEscapePath = JumpOnBlocked = 0;
    path->init(MAX_STEPS_PER_MOVEPATH);
  }
  ~Search() {
    if (openList != nullptr) {
      openList->destroy();
      delete openList;
      openList = nullptr;
    }
    m->destroy();
    delete m;
    unmake(path);
    MovingObject = moving, GlobalMoveMap = global, FindingEscapePath = escape, JumpOnBlocked = jump;
  }
  // The 15 by 15 block from the map's corner, from cell (1, 1) to the goal cell (gr, gc).
  int32_t setUp(int32_t gr, int32_t gc, int32_t offsets = 8) {
    vector_3d start = World::at(0, 0);
    return m->setUp(w.map, 0, 0, 15, 15, &start, 1, 1, World::at(gr / 3, gc / 3), gr, gc, nullptr, 1, 0, offsets,
                    0);
  }
};
}  // namespace

// No unit moving and no long-range map: side 0, not a vehicle, every area -1 (the original called through or read
// address 0); the search and the escape still run.
TEST(movemap_no_moving_object_or_long_range_map) {
  World w;
  Search s(w);
  EXPECT(s.setUp(40, 40) == 0);
  vector_3d goal{};
  int32_t cell[2] = {-1, -1};
  EXPECT(s.m->calcPath(s.path, &goal, cell) > 0 && cell[0] == 40 && cell[1] == 40);
  EXPECT(s.m->adjacentCellOpen(1, 1, 0) == 1);
  EXPECT(s.m->adjacentCellOpen(1, 1, 9999) == 0);  // a step outside cellShift
  FindingEscapePath = 1;
  EXPECT(s.setUp(40, 40) == 0);
  EXPECT(s.m->calcEscapePath(s.path, &goal, cell) >= 0);
  // Only adjacentCellOpen's quirk reported: it asks the map about its cell numbers (to 44) as vertices (to 39).
  const std::string quirk = "00000000 -  Map Tile out of bounds \n";
  for (size_t at; (at = reports.find(quirk)) != std::string::npos;) reports.erase(at, quirk.size());
  EXPECT(reports.empty());
}

// A door outside the long-range map's list reads as zeros: no cells, no goal. A door's direction outside setGoal's
// table (on the original's stack) is no way at all: -1, and no goal.
TEST(movemap_door_outside_list_or_table) {
  World w;
  Search s(w);
  std::vector<uint8_t> doors(2 * 0x3b, 0);
  for (int32_t k = 0; k < 2; k++) {
    uint8_t* d = doors.data() + k * 0x3b;
    d[0] = 5, d[2] = 5, d[6] = 3;  // vertex (5, 5), 3 cells long
    d[0x13] = k == 0 ? 4 : 0xff;   // direction 4, and -1
  }
  GlobalMap g;
  g.height = g.width = World::N;
  g.numDoors = 2;
  g.doors = doors.data();
  GlobalMoveMap = &g;
  vector_3d start = World::at(0, 0);
  const vector_3d there = World::at(6, 6);
  for (int32_t door : {7, -1, 0, 1}) {
    EXPECT(s.m->setUp(w.map, 0, 0, 15, 15, &start, 1, 1, 0, door, there, nullptr, 1, 0, 8, 0) == -1);
    if (door >= 0 && door < 2) EXPECT(s.m->doorDirection == -1);
  }
  EXPECT(reports.find("Bad Area Door Direction") != std::string::npos);
  EXPECT(reports.find("FUDGE 1") != std::string::npos);
}

// More steps tried than cellShift's 104: the 104 (the original read past its tables).
TEST(movemap_steps_past_table) {
  World w;
  Search s(w);
  EXPECT(s.setUp(20, 20, 500) == 0);
  int32_t cell[2] = {-1, -1};
  EXPECT(s.m->calcPath(s.path, nullptr, cell) > 0 && cell[0] == 20 && cell[1] == 20);
}

// No goalCell: the cell reached isn't written (the original wrote through address 0).
TEST(movemap_no_goal_cell) {
  World w;
  Search s(w);
  EXPECT(s.setUp(30, 12) == 0);
  EXPECT(s.m->calcPath(s.path, nullptr, nullptr) > 0);
}

// A goal step that is a jump adds the distance of the step after the last, by that step's direction: a negative
// one adds 0 (the original read the float before cellShiftDistance). calcPath writes only 0 to 103 there.
TEST(movemap_jump_goal_step_negative_direction) {
  World w;
  Search s(w);
  for (PathStep& step : s.path->stepList) {
    step.direction = -1;
    step.distanceToGoal = 0;
  }
  EXPECT(s.setUp(1, 3, 16) == 0);  // two cells straight east of the start (1, 1): one jump
  EXPECT(s.m->calcPath(s.path, nullptr, nullptr) == 1);
  EXPECT(s.path->stepList[0].direction > 7 && s.path->stepList[0].distanceToGoal == 0.0f);
}

// A block wider than the nodes' rows (init's 2 by 6 vertices, then setUp's 2 by 6: rows of 18 cells on rows of 6) runs
// its rows into each other, and the walk back from the goal meets a node the search never reached: its parent of -1
// ends the walk (the original read cellShift before the table). The game's block is always its allocation's 15 by 15.
TEST(movemap_walk_back_unreached_parent) {
  World w;
  Search s(w);
  s.m->init(2, 6);
  vector_3d start = World::at(0, 0);
  EXPECT(s.m->setUp(w.map, 0, 0, 2, 6, &start, 1, 1, World::at(1, 4), 4, 14, nullptr, 1, 0, 8, 0) == 0);
  EXPECT(s.m->calcPath(s.path, nullptr, nullptr) == 7);  // the walk's steps, the unreached node's among them
}

// A block bigger than the nodes (init's 2 by 2, then setUp's 15 by 15): the nodes past them are a blank one of the
// port's own; clear stops at the nodes (the original ran on through the heap).
TEST(movemap_nodes_past_allocation) {
  World w;
  Search s(w);
  s.m->init(2, 2);
  EXPECT(s.setUp(40, 40) == 0);
  int32_t cell[2] = {-1, -1};
  s.m->calcPath(s.path, nullptr, cell);
  s.m->clear();
  EXPECT(w.heap.totalCoreLeft() > 0);
}

// A goal far outside the block: Fatal's "Bad Move Goal", its line whole in the port's buffer (the original's 72
// bytes ran over), then the search goes on.
TEST(movemap_bad_goal_message) {
  World w;
  Search s(w);
  EXPECT(s.setUp(40, 40) == 0);
  s.m->goalR = s.m->goalC = -2000000000;
  s.m->calcPath(s.path, nullptr, nullptr);
  const size_t at = reports.find("Bad Move Goal: 0 [-2000000000(45), -2000000000(45)], (");
  EXPECT(at != std::string::npos && reports.find(", 0.00)\n", at) != std::string::npos);  // to its end
}

// No start position and no cell: the start is -999999's cell (the original copied through address 0).
TEST(movemap_start_without_position) {
  World w;
  Search s(w);
  s.m->setStart(nullptr, -1, -1);
  EXPECT(s.m->start.x == -999999.0f && s.m->start.y == -999999.0f);
}

// A negative g: Fatal's report, and the search goes on (as the original, when the player chooses to).
TEST(movemap_negative_g) {
  World w;
  Search s(w);
  EXPECT(s.setUp(40, 40) == 0);
  s.m->node(3, 3)->g = 0;
  s.m->propogateCost(3, 3, 5, -1);
  EXPECT(reports.find("Negative g-cost in MoveMap") != std::string::npos);
}

// The same with the dialog answering quit (nobody choosing to go on): Fatal ends the game there and never returns,
// so a loop lowering g (a negative cost, docs/pathfinding.md) stops at its Fatal rather than running out of stack.
#ifndef _WIN32
TEST(movemap_negative_g_quits) {
  std::fflush(nullptr);
  const pid_t child = fork();
  if (child == 0) {
    World w;
    Search s(w);
    s.setUp(40, 40);
    assertHooks.showDialog = [](const char*, uint32_t) { assertState.errorReturn = 0; };  // quit
    s.m->node(3, 3)->g = 0;
    s.m->propogateCost(3, 3, 5, -1);
    std::_Exit(99);  // Fatal returned
  }
  int status = 0;
  EXPECT(child > 0 && waitpid(child, &status, 0) == child);
  EXPECT(WIFEXITED(status) && WEXITSTATUS(status) == 1);
}
#endif

// init(FitIniFile), which nothing calls: a MoveMap file's vertex costs, with the sizes swapped (quirk: init is given
// (height, width), so the file's height is the width).
TEST(movemap_init_from_file) {
  World w;
  Search s(w);
  const std::string name = std::string(MCG_TEST_TMP) + "/move_bounds/movemap.fit";
  {
    File f;
    EXPECT(f.create(name.c_str()) == 0);
    f.writeString("FITini\r\n[Header]\r\nst FileType = \"MoveMap\"\r\n\r\n[MapData]\r\nl Height = 4\r\n"
                  "l Width = 2\r\nc[8] VertexCost = 1,2,3,4,5,6,7,8\r\n\r\nFITend\r\n");
    f.close();
  }
  FitIniFile fit;
  EXPECT(fit.open(name.c_str()) == 0);
  EXPECT(s.m->init(&fit) == 0);
  EXPECT(s.m->maxCellWidth == 12 && s.m->maxCellHeight == 6);  // 4 wide, 2 high: swapped
  EXPECT(s.m->map[0].cost == 1 && s.m->map[3].cost == 2 && s.m->map[3 * 12].cost == 5);
  fit.close();
}

// A block wider than about 170 cells drawn as text: each row a string (the original's 512 bytes ran over).
TEST(movemap_debug_wide_block) {
  World w;
  Search s(w);
  s.m->init(60, 2);
  const std::string name = std::string(MCG_TEST_TMP) + "/move_bounds/movemap.dbg";
  File f;
  EXPECT(f.create(name.c_str()) == 0);
  s.m->writeDebug(&f);
  f.close();
  EXPECT(std::filesystem::file_size(name) > 3 * 6 * 180);
}

