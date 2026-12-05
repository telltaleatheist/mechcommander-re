// The pilots (docs/pilots.md): where the original reads or writes through address 0 or past its memory, the port's
// guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the original would
// take out of bounds; under the address sanitizer, a read or write past our memory fails the run. The pilots, their
// orders and way paths are made in our own memory (not systemHeap's), so the sanitizer sees past them.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>
#include <vector>

#include "Lib/Heap.h"
#include "Lib/writefolder.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/mover.h"
#include "Object/team.h"
#include "Object/warrior.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "check.h"
#include "main.h"

namespace {

std::string reports;

// The heaps, a 20 by 20 map (every cell crossable) on 128-meter vertices, the asserts and Fatals taken down and
// ignored, and none of the managers, teams or hooks until a test sets them.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  ScenarioMap* savedMap = GameMap;
  AssertHooks savedAsserts = assertHooks;
  WarriorHooks savedHooks = warriorHooks;
  MoveHooks savedMoveHooks = moveHooks;
  SensorSystemManager* savedSensors = sensorSystemManager;
  PotentialContactManager* savedContacts = potentialContactManager;
  MovePathManager* savedManager = PathManager;
  MoveMap* savedFindMap = PathFindMap;
  GlobalMap* savedGlobal = GlobalMoveMap;
  int32_t savedNumMovers = Mover::numMovers;
  SortList* savedSortList = Mover::sortList;
  int32_t savedLongRange[3] = {LongRangeMovementEnabled[0], LongRangeMovementEnabled[1], LongRangeMovementEnabled[2]};
  int32_t vbs = Terrain::verticesBlockSide, bms = Terrain::blocksMapSide;
  float mpv = Terrain::metersPerVertex, one = Terrain::OneOvermetersPerVertex;
  float cell = Terrain::metersPerVertexDivMAPCELL_DIM, side = Terrain::metersMapSide;
  ScenarioMap* map = nullptr;
  static constexpr int32_t N = 20;

  World() {
    reports.clear();
    const std::string dir = std::string(MCG_TEST_TMP) + "/warrior_bounds";
    std::filesystem::create_directories(dir);
    setWriteFolder(dir);  // the Fatal's report (default.1st, default.err)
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
    EXPECT(cache.init(0x40000, "warrior objects") == 0);
    EXPECT(sys.init(0x40000, "warrior system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    warriorHooks = WarriorHooks{};
    moveHooks = MoveHooks{};
    sensorSystemManager = nullptr, potentialContactManager = nullptr;
    PathManager = nullptr, PathFindMap = nullptr, GlobalMoveMap = nullptr;
    Mover::numMovers = 1, Mover::sortList = nullptr;
    Terrain::verticesBlockSide = 20, Terrain::blocksMapSide = 6, Terrain::metersPerVertex = 128.0f;
    Terrain::OneOvermetersPerVertex = 1.0f / 128.0f, Terrain::metersPerVertexDivMAPCELL_DIM = 128.0f / 3.0f;
    Terrain::metersMapSide = 120.0f * 128.0f;
    map = new ScenarioMap;
    map->init(N, N);
    for (int32_t i = 0; i < N * N; i++) map->map[i] = MapTile{0xffffc000u, 0};
    GameMap = map;
  }
  ~World() {
    map->destroy();
    delete map;
    GameMap = savedMap;
    objectCache = savedCache, systemHeap = savedSystem;
    assertHooks = savedAsserts, warriorHooks = savedHooks, moveHooks = savedMoveHooks;
    sensorSystemManager = savedSensors, potentialContactManager = savedContacts;
    PathManager = savedManager, PathFindMap = savedFindMap, GlobalMoveMap = savedGlobal;
    Mover::numMovers = savedNumMovers, Mover::sortList = savedSortList;
    for (int32_t i = 0; i < 3; i++) LongRangeMovementEnabled[i] = savedLongRange[i];
    Terrain::verticesBlockSide = vbs, Terrain::blocksMapSide = bms, Terrain::metersPerVertex = mpv;
    Terrain::OneOvermetersPerVertex = one, Terrain::metersPerVertexDivMAPCELL_DIM = cell;
    Terrain::metersMapSide = side;
    cache.destroy();
    sys.destroy();
    setWriteFolder("");
  }
  // The world position of a tile's middle cell.
  static vector_3d at(int32_t row, int32_t col) {
    vector_3d p{};
    mapTileCellToWorldPos(row, col, 1, 1, p);
    return p;
  }
};

// A pilot, init'd, in our own memory (not systemHeap's), with two paths of its own.
struct Pilot {
  MechWarrior* w = ::new MechWarrior;
  MovePath* paths[2] = {::new MovePath, ::new MovePath};
  Pilot() {
    w->init();
    for (MovePath* p : paths) {
      std::memset(static_cast<void*>(p), 0, sizeof(MovePath));
      p->globalStep = -1;
    }
    w->moveOrders.path[0] = paths[0], w->moveOrders.path[1] = paths[1];
  }
  ~Pilot() {
    w->~MechWarrior();
    ::operator delete(static_cast<void*>(w));
    for (MovePath* p : paths) ::operator delete(static_cast<void*>(p));
  }
  // A path of n steps east along row 5, from column 2, as followed.
  void walk(int32_t n) {
    MovePath* p = paths[0];
    for (int32_t i = 0; i < n; i++) {
      PathStep& s = p->stepList[i];
      s = PathStep{5, int16_t(2 + i), 1, 1, float(n - 1 - i) * 42.0f, World::at(5, 2 + i), 2, {}};
    }
    p->numSteps = p->numStepsWhenNotPaused = n;
    p->goal = p->stepList[n - 1].destination;
  }
  // The pilot's bytes, to see that nothing was written but what a test expects.
  std::vector<uint8_t> image() const {
    const auto* b = reinterpret_cast<const uint8_t*>(w);
    return std::vector<uint8_t>(b, b + sizeof(MechWarrior));
  }
};

// A unit for the pilot to drive: in our own memory, standing at a tile's middle cell, not moving.
struct Unit {
  Mover* m = ::new Mover;
  _ObjectPosition place{};
  Unit(MechWarrior* pilot, int32_t row, int32_t col) {
    place.row = row, place.col = col, place.cellRow = 1, place.cellCol = 1;
    m->objPosition = &place;
    m->position = m->lastValidPosition = World::at(row, col);
    m->objectClass = 2;
    m->pilot = pilot;
    pilot->vehicle = m;
  }
  ~Unit() {
    m->pilot = nullptr, m->objPosition = nullptr;
    Mover::numMovers = 1;
    m->~Mover();
    ::operator delete(static_cast<void*>(m));
  }
};

// The bytes that differ between two images, as offsets.
std::vector<size_t> changed(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
  std::vector<size_t> out;
  for (size_t i = 0; i < a.size(); i++)
    if (a[i] != b[i]) out.push_back(i);
  return out;
}

bool within(const std::vector<size_t>& offsets, size_t from, size_t to) {
  for (size_t o : offsets)
    if (o < from || o >= to) return false;
  return true;
}

}  // namespace

// A way point outside an order's 15: the original read and wrote past the list (index 1000: past the order). The
// port's reads answer the origin and its writes write nothing.
TEST(warrior_order_way_point_outside_the_list) {
  World world;
  auto* o = ::new TacticalOrder;
  o->init();
  o->setWayPoint(14, vector_3d{1.0f, 2.0f, 3.0f});
  std::vector<uint8_t> before(reinterpret_cast<uint8_t*>(o), reinterpret_cast<uint8_t*>(o) + sizeof(TacticalOrder));
  for (int32_t bad : {15, 16, -1, 1000, -1000}) {
    o->setWayPoint(bad, vector_3d{9.0f, 9.0f, 9.0f});
    const vector_3d p = o->getWayPoint(bad);
    EXPECT(p.x == 0.0f && p.y == 0.0f && p.z == 0.0f);
  }
  EXPECT(std::memcmp(before.data(), o, sizeof(TacticalOrder)) == 0);
  EXPECT(o->getWayPoint(14).z == 3.0f);
  o->destroy();
  ::operator delete(static_cast<void*>(o));
}

// No team: the original's setTeam read the team's alignment through address 0. The port's sets none and keeps the
// alignment.
TEST(warrior_set_team_none) {
  World world;
  Pilot p;
  Team team;
  team.alignment = -1;
  p.w->setTeam(&team);
  EXPECT(p.w->team == &team && p.w->alignment == -1);
  p.w->setTeam(nullptr);
  EXPECT(p.w->team == nullptr && p.w->alignment == -1);
}

// No heap: the original's operator new called through a null systemHeap. The port's makes none.
TEST(warrior_new_without_a_heap) {
  World world;
  systemHeap = nullptr;
  MechWarrior* w = new MechWarrior;
  EXPECT(w == nullptr);
  systemHeap = &world.sys;
}

// A way path of more than 15 points: the original copied all of them, reading past the way path handed in and
// writing on past the pilot's 15 (over the count and the fields after). The port's copies 15; the count is kept.
// addMoveWayPoint past 15 likewise: the original wrote past the list; the port's drops it, the count still going up.
TEST(warrior_way_path_past_fifteen) {
  World world;
  Pilot p;
  auto* way = ::new MoveWayPath;
  way->numPoints = 40;
  for (int32_t i = 0; i < TacticalOrder::MAX_WAYPOINTS; i++) way->points[i] = vector_3d{float(i), 1.0f, 2.0f};
  p.w->setMoveWayPath(way, 1);
  EXPECT(p.w->moveOrders.numWayPts == 40 && p.w->moveOrders.wayPath[14].x == 14.0f);
  EXPECT(p.w->moveOrders.curWayPt == 0 && p.w->moveOrders.curWayDir == 1);
  ::operator delete(static_cast<void*>(way));

  const size_t list = reinterpret_cast<uint8_t*>(&p.w->moveOrders.wayPath[0]) - reinterpret_cast<uint8_t*>(p.w);
  const size_t count = reinterpret_cast<uint8_t*>(&p.w->moveOrders.numWayPts) - reinterpret_cast<uint8_t*>(p.w);
  for (int32_t n : {15, 16, 100, 127, -100}) {
    p.w->moveOrders.numWayPts = int8_t(n);
    const auto before = p.image();
    p.w->addMoveWayPoint(vector_3d{7.0f, 7.0f, 7.0f}, 0);
    EXPECT(p.w->moveOrders.numWayPts == int8_t(n + 1));
    EXPECT(within(changed(before, p.image()), count, count + 1));
  }
  // (a point inside the 15 is written)
  p.w->moveOrders.numWayPts = 3;
  const auto before = p.image();
  p.w->addMoveWayPoint(vector_3d{7.0f, 7.0f, 7.0f}, 0);
  EXPECT(p.w->moveOrders.wayPath[3].x == 7.0f && p.w->moveOrders.numWayPts == 4);
  EXPECT(within(changed(before, p.image()), list + 3 * sizeof(vector_3d), count + 1));
}

// A route over the 0x50 steps: the original's Fatal returned and it copied the route on past the list (over the
// paths after it). The port's copies none.
TEST(warrior_global_path_too_long) {
  World world;
  Pilot p;
  std::vector<GlobalPathStep> route(0x60);
  for (size_t i = 0; i < route.size(); i++) route[i].thruArea = int32_t(i) + 1;
  const auto before = p.image();
  p.w->setMoveGlobalPath(route.data(), 0x60);
  EXPECT(reports.find("Global Path Too Long") != std::string::npos);
  EXPECT(p.w->moveOrders.numGlobalSteps == 0x60 && p.w->moveOrders.globalPath[0].thruArea == 0);
  EXPECT(p.w->moveOrders.path[0] == p.paths[0] && p.w->moveOrders.path[1] == p.paths[1]);
  const size_t counts = reinterpret_cast<uint8_t*>(&p.w->moveOrders.numGlobalSteps) - reinterpret_cast<uint8_t*>(p.w);
  for (size_t o : changed(before, p.image())) EXPECT(o >= counts && o < counts + 2);
}

// A long route's path whose step is outside the route: the original read the step's cost past the list (500: past
// the pilot). The port's adds nothing.
TEST(warrior_distance_left_step_outside_the_route) {
  World world;
  Pilot p;
  Unit u(p.w, 5, 2);
  p.walk(6);
  const float plain = p.w->getMoveDistanceLeft();
  EXPECT(plain > 0.0f);
  p.w->moveOrders.pathType = 2;
  p.w->moveOrders.globalPath[0].costToGoal = 1000;
  p.paths[0]->globalStep = 0;
  EXPECT(p.w->getMoveDistanceLeft() == plain + 1000.0f);
  for (int32_t bad : {0x50, 500, -1, -500}) {
    p.paths[0]->globalStep = bad;
    EXPECT(p.w->getMoveDistanceLeft() == plain);
  }
}

// A path missing: the original asserted, then read through address 0. The port's answers path[0] while it has
// steps, else none, and swaps nothing. And a unit with no pilot has no path (the original called through 0).
TEST(warrior_move_path_missing) {
  World world;
  Pilot p;
  p.walk(3);
  p.w->moveOrders.path[1] = nullptr;
  EXPECT(p.w->getMovePath() == p.paths[0]);
  EXPECT(reports.find("NULL move paths") != std::string::npos);
  p.paths[0]->numStepsWhenNotPaused = 0;
  EXPECT(p.w->getMovePath() == nullptr && p.w->moveOrders.path[0] == p.paths[0]);
  p.w->moveOrders.path[0] = nullptr, p.w->moveOrders.path[1] = p.paths[1];
  EXPECT(p.w->getMovePath() == nullptr && p.w->moveOrders.path[1] == p.paths[1]);
  EXPECT(movePathOf(nullptr) == nullptr);
}

// No path manager, the pilot waiting for a path: the original's clearMoveOrders took its request off the queue
// through address 0 (the queue's front written at the manager's +0). The port's leaves the request as it is.
TEST(warrior_clear_orders_without_a_path_manager) {
  World world;
  Pilot p;
  p.walk(3);
  p.w->moveOrders.numWayPts = 4;
  _PathQueueRec waiting;
  waiting.pilot = p.w;
  p.w->pathRequest = &waiting;
  p.w->clearMoveOrders();
  EXPECT(p.w->moveOrders.numWayPts == 0 && p.w->moveOrders.goalType == -1);
  EXPECT(p.paths[0]->numSteps == 0 && p.w->moveOrders.moveState == 1);
  EXPECT(p.w->pathRequest == &waiting);
  p.w->pathRequest = nullptr;
}

// A team with no long-range table entry (none, or an id outside the 3): the original read the team's id through
// address 0, or past LongRangeMovementEnabled. The port's takes the long routes as off: the short path is tried
// (none: the unit can't move) and, with no long-range map, the alarm order answers -13.
TEST(warrior_calc_path_team_outside_the_table) {
  World world;
  Pilot p;
  Unit u(p.w, 5, 2);
  for (int32_t i = 0; i < 3; i++) LongRangeMovementEnabled[i] = 1;
  static int32_t routes = 0;
  routes = 0;
  warriorHooks.globalCalcPath = [](int32_t, int32_t, GlobalPathStep*) { return ++routes, 0; };
  Team team;
  for (int32_t id : {-1, 3, 5, 1000, -1000, 99}) {
    team.id = id;
    p.w->team = id == 99 ? nullptr : &team;
    p.w->moveOrders.goalType = 0;
    p.w->moveOrders.goalObject = nullptr;
    p.w->moveOrders.goalLocation = World::at(15, 17);
    p.w->moveOrders.pathType = 0;
    EXPECT(p.w->calcMovePath(0, 0x20, 0) == -13);
  }
  EXPECT(routes == 0);
  p.w->team = nullptr;
}

// A long route whose step is outside the list (curGlobalStep past 0x50, or under 0): the original read the step and
// the one before past the list (from 100 on: past the pilot). The port's reads them as zeros: no door, no area.
TEST(warrior_calc_path_step_outside_the_route) {
  World world;
  Pilot p;
  Unit u(p.w, 5, 2);
  static std::vector<int32_t> asked;
  asked.clear();
  warriorHooks.doorOpen = [](int32_t door) { return asked.push_back(door), 1; };
  warriorHooks.globalDoorWorldPos = [](int32_t, int32_t, int32_t* cell) {
    asked.push_back(cell ? cell[0] : -7);
    return vector_3d{0.0f, 0.0f, 0.0f};
  };
  warriorHooks.calcGlobalStepPath = [](Mover*, MovePath*, vector_3d, int32_t area, int32_t door, vector_3d,
                                       vector_3d*, int32_t* cell, uint32_t) {
    asked.push_back(area), asked.push_back(door), asked.push_back(cell ? cell[0] : -7);
    return 0;
  };
  for (int32_t cur : {0x4f, 99, 110, -6}) {
    p.w->moveOrders.goalType = 0;
    p.w->moveOrders.goalLocation = World::at(15, 17);
    p.w->moveOrders.pathType = 2;
    p.w->moveOrders.curGlobalStep = int8_t(cur);
    p.w->moveOrders.numGlobalSteps = 120;
    p.w->moveOrders.globalPath[0x4f] = GlobalPathStep{};
    asked.clear();
    EXPECT(p.w->calcMovePath(0, 0, 0) == -8);
    EXPECT(p.w->moveOrders.curGlobalStep == int8_t(cur));
    EXPECT(asked.size() == 5);
    for (int32_t a : asked) EXPECT(a == 0);
  }
}

// A blown-bridge look at a unit off the long-range map (area -1) and along a route past the list: the original read
// the area record before the table, and the route's steps past the list (from curGlobalStep on, to the count). The
// port's takes no area as open and stops at the list's end.
TEST(warrior_blown_bridge_outside_the_tables) {
  World world;
  Pilot p;
  Unit u(p.w, 5, 2);
  p.walk(4);
  world.map->map[5 * World::N + 2].word1 = 37;  // (a bridge overlay under the unit)
  static std::vector<int32_t> closedAsked;
  static int32_t types = 0;
  closedAsked.clear(), types = 0;
  warriorHooks.areaClosed = [](int32_t area) { return closedAsked.push_back(area), 0; };
  warriorHooks.areaType = [](int32_t) { return ++types, 1; };
  p.w->moveOrders.pathType = 2;
  p.w->moveOrders.curGlobalStep = 0x4d;
  p.w->moveOrders.numGlobalSteps = 120;
  EXPECT(p.w->movingOverBlownBridge() == 0);
  for (int32_t a : closedAsked) EXPECT(a >= 0);
  EXPECT(types == 3);
}

// The pilots' list with no room for it: the original's Fatal returned and it cleared count entries at address 0.
// The port's list is empty. An index outside the list: the original wrote and read past it; the port's does
// nothing and answers none.
TEST(warrior_manager_outside_the_list) {
  World world;
  MechWarriorManager mgr;
  mgr.init(0x1000000);
  EXPECT(reports.find("No RAM for MechWarrior Manager") != std::string::npos);
  EXPECT(mgr.numWarriors == 0 && mgr.get(0) == nullptr);
  mgr.set(0, nullptr);
  mgr.init(4);
  EXPECT(mgr.numWarriors == 4);
  MechWarrior* w = new MechWarrior;
  w->init();
  mgr.set(1, w);
  for (int32_t bad : {4, 5, -1, 1000}) {
    mgr.set(bad, w);
    EXPECT(mgr.get(bad) == nullptr);
  }
  EXPECT(mgr.get(1) == w && mgr.get(0) == nullptr && mgr.get(3) == nullptr);
  mgr.destroy();
  EXPECT(mgr.numWarriors == 0);
}

// A walk off the map's memory: the original's vectorOffset read tiles past the map. The port's reads off-map tiles
// as empty cells (not crossable) and walks on to the end.
TEST(warrior_vector_offset_off_the_map) {
  World world;
  const vector_3d from{-90000.0f, -90000.0f, 0.0f}, to{-89000.0f, -89500.0f, 0.0f};
  const vector_3d r = vectorOffset(from, to, 0);
  EXPECT(r.x != from.x || r.y != from.y);
  const vector_3d back = vectorOffset(from, to, 1);
  EXPECT(back.x != to.x || back.y != to.y);
}
