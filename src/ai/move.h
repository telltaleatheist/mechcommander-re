#pragma once
// The map units move on (the original's G:\mcx\ai\Move.cpp and ai\move.h): a mission's ground, one 8-byte cell a
// terrain vertex, read from the terrain's .dat, with its heights, what each cell is and whether its 3 by 3 movement
// cells can be crossed (docs/terrain.md, "The scenario map"); the sight lines across it, the objects stood on it
// (ObjectMap), the paths laid over it (MovePath, MovePathManager) and the chunks a path is sent in (MoveChunk).
// The searches that find the paths (MoveMap, GlobalMap) are MC1-71 and MC1-72. docs/pathfinding.md.
#include <cstddef>
#include <cstdint>
#include <vector>

#include "Lib/cvmath.h"

class File;
class FitIniFile;
class GameObject;
class MechWarrior;
class ObjectBlockManager;
class PriorityQueue;
struct ObjectQueueNode;
struct _ObjectPosition;

// A vertex's cell (MapTile, 8 bytes). k is a movement cell, cellRow * 3 + cellCol.
//   word0 bits 7..12: the height, in levels above the map's base (ScenarioMap::baseElevation)
//   word0 bit 13: saved by spreadState (an object's spread is on it until restorePreservedMap)
//   word0 bits 14 + 2k: movement cell k can be crossed; bits 15 + 2k: it can be seen across
//   word1 bits 0..6: what lies on it (the overlay: a road, a bridge, a gate)
//   word1 bits 11..12 and 13..14: the Inner Sphere's and the Clans' mine layout (mineLayout's row)
//   word1 bits 15 + k: movement cell k is locked by a path (MovePath::lock)
//   word1 bit 24: something on it blocks sensors
struct MapTile {
  uint32_t word0;
  uint32_t word1;

  // MCX.EXE 2.99.7.2601 @ 0x00686910 ?getCellPassable@_MapTile@@QAEKJJ@Z (_MapTile::getCellPassable)
  // Movement cell (cellRow, cellCol)'s crossable bit, 1 or 0 (cellRow 0..2: no bound, as the original's).
  uint32_t getCellPassable(int32_t cellRow, int32_t cellCol) const {
    const uint32_t bit = uint32_t(cellRow * 3 + cellCol) * 2;
    return (word0 & (0x4000u << (bit & 31))) >> ((bit + 0xe) & 31);
  }
  // MCX.EXE 2.99.7.2601 @ 0x0068a100 ?getCellPathLocked@_MapTile@@QAEKJJ@Z (_MapTile::getCellPathLocked)
  // Movement cell (cellRow, cellCol)'s path-locked bit, 1 or 0.
  uint32_t getCellPathLocked(int32_t cellRow, int32_t cellCol) const {
    const uint32_t k = uint8_t(cellCol + cellRow * 3);
    return ((0x8000u << (k & 31)) & word1) >> ((k + 0xf) & 31);
  }
  // MCX.EXE 2.99.7.2601 @ 0x0068ab30 ?setCellPathLocked@_MapTile@@QAEXJJK@Z (_MapTile::setCellPathLocked)
  // Quirk (kept): the value is shifted in whole, so one over 1 sets the bits above too.
  void setCellPathLocked(int32_t cellRow, int32_t cellCol, uint32_t value) {
    const uint32_t k = uint8_t(cellCol + cellRow * 3);
    word1 = (value << ((k + 0xf) & 31)) | (~(0x8000u << (k & 31)) & word1);
  }
};

// The largest map: 12 blocks of 20 vertices a side, 3 movement cells a vertex.
constexpr int32_t MAX_MAP_TILES = 240;
constexpr int32_t MAX_MAP_CELLS = MAX_MAP_TILES * 3;
constexpr int32_t MAX_PRESERVED_TILES = 300;

// A cell's word0 as it was before spreadState marked it, to put back.
struct PreservedTile {
  int16_t row;
  int16_t col;
  uint32_t word0;
};

class ScenarioMap {
 public:
  MapTile* map = nullptr;       // +0x000 height rows of width cells
  int32_t height = 0;           // +0x004 rows
  int32_t width = 0;            // +0x008 columns
  int32_t baseElevation = 0;    // +0x00c levels added to each cell's
  // +0x010 FIX (A): 0 from the start; no init sets the original's, which holds what its heap block held.
  int32_t numPreserved = 0;
  PreservedTile preserved[MAX_PRESERVED_TILES] = {};  // +0x014
  uint8_t* pathMap = nullptr;   // +0x974 a byte a cell: how many marked paths cross it
  // FIX (A): cells saved past the 300 (the original wrote on over pathMap and the next block); port only.
  std::vector<PreservedTile> overflow;

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);

  void init(int32_t numColumns, int32_t numRows);
  int32_t init(File* mapFile);
  int32_t init(void* scenario);
  int32_t write(File* mapFile);
  void destroy();
  void print(char* fileName, int32_t row, int32_t col, int32_t rows, int32_t cols);

  int32_t inBounds(int32_t row, int32_t col);
  MapTile getTile(int32_t row, int32_t col);
  void worldToMapPos(vector_3d pos, int32_t& tileRow, int32_t& tileCol, int32_t& cellRow, int32_t& cellCol);
  void worldToMapTilePos(vector_3d pos, int32_t& tileRow, int32_t& tileCol);
  int32_t cellPassable(vector_3d pos);
  float getTerrainElevation(vector_3d pos);

  void spreadState(int32_t cellRow, int32_t cellCol, int32_t radius);
  int32_t placeObject(vector_3d position, float radius);
  int32_t placeObjects(ObjectQueueNode* objects);
  void placeTerrainObject(GameObject* object);
  void placeTerrainObjects(ObjectBlockManager* manager);
  void updateMovingObjects();
  void restorePreservedMap();
  int32_t getLOS(vector_3d pos);
  uint32_t getInnerSphereMine(int32_t row, int32_t col, int32_t cellRow, int32_t cellCol);
  uint32_t getClanMine(int32_t row, int32_t col, int32_t cellRow, int32_t cellCol);
  int32_t getLOF(vector_3d pos);
  int32_t lineOfSight(vector_3d from, vector_3d to);
  int32_t lineOfFire(vector_3d from, vector_3d to);
  void lineOfSensor(vector_3d from, vector_3d to, int32_t& terrainBlocks, int32_t& objectBlocks);
  int32_t getOverlayWeight(int32_t row, int32_t col, int32_t cellRow, int32_t cellCol, GameObject* mover);

  // The cell at map[width * row + col], as the original reads it once it has asserted (row, col) is on the map: a
  // column past the edge runs on into the next row. FIX (A): outside the map's memory, where the original read
  // whatever lay beyond, an empty cell (docs/terrain.md).
  MapTile cellAt(int32_t row, int32_t col) const;
  // MCX.EXE 2.99.7.2601 @ 0x0068a130 ?getCellPathLocked@ScenarioMap@@QAEKJJJJ@Z (ScenarioMap::getCellPathLocked)
  // Through cellAt (FIX (A): outside the map's memory, not locked).
  uint32_t getCellPathLocked(int32_t row, int32_t col, int32_t cellRow, int32_t cellCol) const {
    return cellAt(row, col).getCellPathLocked(cellRow, cellCol);
  }
  // MCX.EXE 2.99.7.2601 @ 0x0068ab70 ?setCellPathLocked@ScenarioMap@@QAEXJJJJK@Z (ScenarioMap::setCellPathLocked)
  // FIX (A): outside the map's memory, nothing written (the original wrote past it).
  void setCellPathLocked(int32_t row, int32_t col, int32_t cellRow, int32_t cellCol, uint32_t value);
};

// Where an object stands in the object map (_ObjectPosition, 0x24 bytes in systemHeap): its tile's row list, sorted
// by column.
struct _ObjectPosition {
  GameObject* object = nullptr;     // +0x00
  int32_t row = 0;                  // +0x04 its tile
  int32_t col = 0;                  // +0x08
  int32_t cellRow = 0;              // +0x0c its movement cell in the tile
  int32_t cellCol = 0;              // +0x10
  int32_t mapCellRow = 0;           // +0x14 the movement cell counted from the map's top left
  int32_t mapCellCol = 0;           // +0x18
  _ObjectPosition* prev = nullptr;  // +0x1c
  _ObjectPosition* next = nullptr;  // +0x20
};

// Every object on the map by tile: a list for each row (ObjectMap, 0x10 bytes in systemHeap).
class ObjectMap {
 public:
  ScenarioMap* map = nullptr;          // +0x00
  int32_t height = 0;                  // +0x04 rows
  int32_t width = 0;                   // +0x08 columns
  _ObjectPosition** rows = nullptr;    // +0x0c a list a row (systemHeap)

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);
  void init(ScenarioMap* scenarioMap);
  void addObject(GameObject* object);
  int32_t updateObject(GameObject* object, int32_t unused);
  void removeObject(GameObject* object);
  int32_t getNumObjects(int32_t row, int32_t col);
  int32_t getNumSensorBlockingObjects(int32_t row, int32_t col);
  void destroy();
};

// A run of up to 4 movement cells, packed into a word for the network (MoveChunk, 0x58 bytes).
class MoveChunk {
 public:
  int32_t stepCoords[4][4];   // +0x00 each step's tile row, tile column, cell row, cell column
  int32_t stepRelation[3];    // +0x40 each next step's direction from the one before (0 north, clockwise)
  int32_t numSteps;           // +0x4c 1 to 4
  int32_t run;                // +0x50
  uint32_t data;              // +0x54 the packed word

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);
  void init();
  void build(GameObject* mover, class MovePath* path1, class MovePath* path2);
  void build(GameObject* mover, vector_3d jumpGoal);
  void pack(GameObject* mover);
  void unpack(GameObject* mover);
  int32_t equalTo(GameObject* mover, MoveChunk* chunk);
};

// A step of a path (0x1c bytes).
struct PathStep {
  int16_t tileRow;        // +0x00
  int16_t tileCol;        // +0x02
  int16_t cellRow;        // +0x04
  int16_t cellCol;        // +0x06
  float distanceToGoal;   // +0x08
  vector_3d destination;  // +0x0c the cell's middle
  int8_t direction;       // +0x18 from the step before (0 north, clockwise)
  uint8_t pad19[3];
};

constexpr int32_t MAX_STEPS_PER_MOVEPATH = 200;

// A path a unit follows, cell by cell (MovePath, 0x1610 bytes).
class MovePath {
 public:
  vector_3d goal;                               // +0x0000 the last step's destination
  vector_3d target;                             // +0x000c
  int32_t numSteps;                             // +0x0018
  int32_t numStepsWhenNotPaused;                // +0x001c
  int32_t curStep;                              // +0x0020
  int32_t cost;                                 // +0x0024
  PathStep stepList[MAX_STEPS_PER_MOVEPATH];    // +0x0028
  int32_t marked;                               // +0x1608 its steps counted in GameMap's pathMap
  int32_t globalStep;                           // +0x160c the long-range route's step it is part of, or -1

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);
  int32_t init(int32_t numSteps);
  void clear();
  void destroy();
  float getDistanceLeft(vector_3d position, int32_t step);
  void mark();
  void unmark();
  void lock(int32_t start, int32_t range, uint32_t setting);
  int32_t isLocked(int32_t start, int32_t range, int32_t* reachedEnd);
  int32_t isBlocked(int32_t start, int32_t range, int32_t* reachedEnd);
  int32_t crossesBridge(int32_t start, int32_t range);
  int32_t crossesTile(int32_t start, int32_t range, int32_t tileRow, int32_t tileCol);
  int32_t crossesClosedClanGate(int32_t start, int32_t range);
  int32_t crossesClosedISGate(int32_t start, int32_t range);
  int32_t crossesClosedGate(int32_t start, int32_t range);
  void setMoveChunk(MoveChunk* chunk);
  void getMoveChunk(MoveChunk* chunk, int32_t start, int32_t range, int32_t run);
  void setDestination(int32_t step, vector_3d destination);
  // Step i as the original reads it, at this + 0x28 + i * 0x1c. FIX (A): outside the path's memory, a step of
  // zeros (the original read the heap beyond).
  PathStep step(int32_t i) const;
};

// A pilot waiting for a path (_PathQueueRec, 0x24 bytes).
struct _PathQueueRec {
  float priority = 0;              // +0x00
  MechWarrior* pilot = nullptr;    // +0x04
  int32_t selectionIndex = 0;      // +0x08
  uint32_t moveParams = 0;         // +0x0c
  int32_t field10 = 0;             // +0x10
  int32_t field14 = 0;             // +0x14
  int32_t initPos = 0;             // +0x18
  _PathQueueRec* prev = nullptr;   // +0x1c
  _PathQueueRec* next = nullptr;   // +0x20
  // The port's: pilot's block address, the word the original keeps at +0x04. A free record keeps it after its
  // pilot is gone; storing the record never reads through the old pointer.
  uint32_t pilotBlock = 0;
};

constexpr int32_t MAX_PATH_REQUESTS = 300;

// The pilots waiting for paths, the highest priority first; up to 5 found a frame (MovePathManager, 0x2a3c bytes).
class MovePathManager {
 public:
  _PathQueueRec pool[MAX_PATH_REQUESTS];  // +0x0000
  _PathQueueRec* queueFront = nullptr;    // +0x2a30 the next to be found
  _PathQueueRec* queueEnd = nullptr;      // +0x2a34
  _PathQueueRec* freeList = nullptr;      // +0x2a38

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);
  int32_t init();
  void destroy();
  void remove(_PathQueueRec* rec);
  _PathQueueRec* remove(MechWarrior* pilot);
  void request(MechWarrior* pilot, int32_t selectionIndex, uint32_t moveParams, float priority, int32_t initPos);
  void calcPath();
  void update();
};

// A step of a long-range route (GlobalPathStep, 0x30 bytes): through an area, out by a door.
struct GlobalPathStep {
  int32_t field00;      // +0x00
  int32_t thruArea;     // +0x04
  int32_t goalDoor;     // +0x08
  uint8_t field0c[0x18];
  int32_t goalCell[2];  // +0x24 the door's cell the step ends at (row, col)
  int32_t costToGoal;   // +0x2c what the doors after it cost
};
static_assert(sizeof(GlobalPathStep) == 0x30, "the original's step");
constexpr int32_t MAX_GLOBAL_PATH_STEPS = 0x50;  // the callers' buffers (and calcPath's assert)

// The long-range map (GlobalMap, MC1-72's): the fields crossesBridge reads so far.

class GlobalMap {
 public:
  int32_t height = 0;                // +0x08 rows
  int32_t width = 0;                 // +0x0c columns
  int32_t sectorDim = 12;            // +0x10 a sector's side in vertices (init's 10, the constructor's 12)
  int32_t numDoors = 0;              // +0x20
  uint8_t* areaMapSmall = nullptr;   // +0x2c each tile's area when there are under 256 (0xff none), else null
  int16_t* areaMap = nullptr;        // +0x30 each tile's area otherwise (-1 none)
  uint8_t* doors = nullptr;          // +0x38 numDoors records of 0x3b bytes (the debug grid's boxes)

  int32_t calcArea(int32_t row, int32_t col);
};

// The long-range map's area of a vertex (the original's inline read of GlobalMoveMap's areaMapSmall or areaMap), -1
// for none. FIX (A): no long-range map, or a vertex outside its areas, none (the original read address 0 or past
// the areas).
int32_t areaAt(int32_t row, int32_t col);

// What this module reads of the parts that are later stories' (the movers, the pilots): hooks until then. Unset,
// each answers as a world without them would. A "mover" here is the original's Mover (a mech, vehicle or
// elemental), a GameObject until the movers are ported.
struct MoveHooks {
  const char* (*moverName)(GameObject* mover) = nullptr;              // a Mover's +0xc4 (unset: "(null)")
  int32_t (*overlayWeightClass)(GameObject* mover) = nullptr;         // Mover::getOverlayWeightClass (slot 0x204): 0
  int32_t (*mechCantRun)(GameObject* mech) = nullptr;                 // a BattleMech's byte +0x8a8: 0
  // A BattleMech's jump: +0x8b4 not 0 while jumping, to the point at +0x8b8. Unset: not jumping.
  int32_t (*mechJumpGoal)(GameObject* mech, vector_3d& goal) = nullptr;
  // The debug dumps' files (openlist.dbg, mvchunk.dbg) written with this text, in the write folder.
  void (*writeDebugFile)(const char* name, const char* text) = nullptr;
  // GlobalMap::getPathCost (0x006c0820, MC1-72's): what the long-range route costs from one area to another. Unset: 0.
  int32_t (*globalPathCost)(int32_t fromArea, int32_t toArea) = nullptr;
  // A GroundVehicle's (class 3) +0x8d0: not 0, MoveMap::setUp leaves out the mine costs. Unset: 0.
  int32_t (*vehicleSkipsMines)(GameObject* vehicle) = nullptr;
  // A GroundVehicle's +0x8d8 not 0 and its pilot's (+0x124) +0xa3c 1: setUp makes each vertex's middle cell cheap.
  // Unset: 0.
  int32_t (*vehicleSeeksMiddles)(GameObject* vehicle) = nullptr;
};
extern MoveHooks moveHooks;

// A MoveMap cell's search state (0x18 bytes).
struct MoveMapNode {
  int32_t cost;     // +0x00 what stepping onto it costs; 10000 and over, it can't be crossed
  int32_t parent;   // +0x04 the step (cellShift's index) back toward the start, or -1
  uint32_t flags;   // +0x08 1 open, 2 closed, 4 on the path, 8 a goal, 0x10 a mover stands on it
  int32_t g;        // +0x0c the cost from the start
  int32_t hPrime;   // +0x10 the guess to the goal, or -1 before the search reaches it
  int32_t fPrime;   // +0x14 g + hPrime, its key in the open list
};

constexpr int32_t NUM_CELL_OFFSETS = 104;  // cellShift's steps: 8 around, then rings out to 12 cells

// The short-range search (MoveMap, 0x88 bytes in systemHeap): the movement cells of a block of vertices around a
// unit, each with its cost, and an A* search over them from the start cell to a goal cell or a door's cells.
// docs/pathfinding.md, "The short-range search".
class MoveMap {
 public:
  int32_t ULr = 0;                   // +0x00 the block's top left vertex
  int32_t ULc = 0;                   // +0x04
  int32_t cellULr = 0;               // +0x08 its top left cell, ULr * 3
  int32_t cellULc = 0;               // +0x0c
  int32_t maxWidth = 0;              // +0x10 init's sizes, in vertices
  int32_t maxHeight = 0;             // +0x14
  int32_t maxCellWidth = 0;          // +0x18 maxWidth * 3: a row of nodes (only init sets it)
  int32_t maxCellHeight = 0;         // +0x1c
  int32_t width = 0;                 // +0x20 the block in use, in vertices
  int32_t height = 0;                // +0x24
  int32_t cellWidth = 0;             // +0x28 in cells
  int32_t cellHeight = 0;            // +0x2c
  MoveMapNode* map = nullptr;        // +0x30 maxCellHeight rows of maxCellWidth (systemHeap)
  vector_3d start{};                 // +0x34 (the original's constructor leaves it)
  int32_t startR = -1;               // +0x40 the start cell
  int32_t startC = -1;               // +0x44
  vector_3d goal{};                  // +0x48
  int32_t goalR = -1;                // +0x54 the goal cell
  int32_t goalC = -1;                // +0x58
  int32_t door = -1;                 // +0x5c the long-range map's door the goal is (setGoal(area, door))
  int32_t doorSide = -1;             // +0x60 1: the door's area is the one asked for
  int32_t doorDirection = -1;        // +0x64 0 north, 1 east, 2 south, 3 west; -1 not a door
  vector_3d target{-999999.0f, -999999.0f, -999999.0f};  // +0x68
  int32_t clearCost = 1;             // +0x74 a crossable cell's cost
  int32_t jumpCost = 0;              // +0x78 what a step past the 8 around adds
  int32_t numOffsets = 8;            // +0x7c how many of cellShift's steps the search tries
  float calcTime = 0;                // +0x80 (only writeDebug reads it)
  int32_t* overlayWeightTable = nullptr;  // +0x84 a weight class's overlay costs (OverlayWeightTable's by default)
  // The nodes' allocation, for the guards (port only).
  int32_t numNodes = 0;

  MoveMap();
  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);
  void init(int32_t newWidth, int32_t newHeight);
  void clear();
  void placeMovers(int32_t unused);
  int32_t init(FitIniFile* file);
  void setTarget(vector_3d newTarget);
  void setStart(vector_3d* pos, int32_t row, int32_t col);
  void setGoal(vector_3d pos, int32_t row, int32_t col);
  void setGoal(int32_t area, int32_t doorIndex);
  int32_t setUp(ScenarioMap* scenarioMap, int32_t ulRow, int32_t ulCol, int32_t rows, int32_t cols,
                vector_3d* startPos, int32_t startRow, int32_t startCol, vector_3d goalPos, int32_t goalRow,
                int32_t goalCol, int32_t* weights, int32_t newClearCost, int32_t newJumpCost, int32_t offsets,
                uint32_t moveParams);
  int32_t markEscapeGoalCells(vector_3d pos);
  int32_t setUp(ScenarioMap* scenarioMap, int32_t ulRow, int32_t ulCol, int32_t rows, int32_t cols,
                vector_3d* startPos, int32_t startRow, int32_t startCol, int32_t area, int32_t doorIndex,
                vector_3d goalPos, int32_t* weights, int32_t newClearCost, int32_t newJumpCost, int32_t offsets,
                uint32_t moveParams);
  int32_t markGoalCells(vector_3d pos);
  int32_t calcPath(MovePath* path, vector_3d* goalWorldPos, int32_t* goalCell);
  int32_t adjacentCellOpen(int32_t row, int32_t col, int32_t dir);
  void propogateCost(int32_t row, int32_t col, int32_t cost, int32_t g);
  int32_t calcEscapePath(MovePath* path, vector_3d* goalWorldPos, int32_t* goalCell);
  void writeDebug(File* file);
  void destroy();

  // The node at row * maxCellWidth + col. FIX (A): null outside the allocation (the original went past it).
  MoveMapNode* node(int32_t row, int32_t col);
};

extern ScenarioMap* GameMap;                         // 0x00807fd8
extern GlobalMap* GlobalMoveMap;                     // 0x00807fdc
extern ObjectMap* GameObjectMap;                     // 0x00807fe0
extern MovePathManager* PathManager;                 // 0x00807fe4
extern PriorityQueue* openList;                      // 0x00807fcc MoveMap's search (MC1-71)
extern GameObject* MovingObject;                     // 0x00807fc4 the unit MoveMap is finding a path for
extern int32_t MoveChunkUnpackErr;                   // 0x00807fb8
extern int32_t NumPathsInQueue;                      // 0x00807ff0
extern int32_t PreserveMapTiles;                     // 0x00808010 spreadState saves the cells it marks
extern int32_t MaxMovePathSteps;                     // 0x0080801c the most steps a MovePath was made for
// The world positions of each vertex's row and column, and of each movement cell's, from the map's top left.
extern float tileRowToWorldCoord[MAX_MAP_TILES];     // 0x008035b8
extern float tileColToWorldCoord[MAX_MAP_TILES];     // 0x00803058
extern float cellRowToWorldCoord[MAX_MAP_CELLS];     // 0x00803be8
extern float cellColToWorldCoord[MAX_MAP_CELLS];     // 0x0080250c
extern float cellToWorldCoord[3];                    // 0x0080304c a cell's offset in its vertex
extern int32_t tileMulMAPCELL_DIM[MAX_MAP_TILES];    // 0x00807be4 n * 3
extern float MetersPerCell;                          // 0x00808014
extern float MapCellDiagonal;                        // 0x00807ff4
extern float HalfMapCell;                            // 0x00807ff8
extern float VerticesMapSideDivTwo;                  // 0x00807ffc
extern float MetersMapSideDivTwo;                    // 0x00808000
extern float metersPerWorldUnit;                     // 0x007a1c20
extern float worldUnitsPerMeter;                     // 0x007a1c1c
// How much a unit pays to cross an overlay's cells: each overlay's first entry (OverlayWeightIndex), then for each
// of 5 weight classes 0x2a3 entries (filled by the mission's setup, a later story's).
extern int32_t OverlayWeightIndex[75];               // 0x00803abc
extern int32_t OverlayWeightTable[5 * 0x2a3];        // 0x00804728
extern const int8_t rowShift[8];                     // 0x00794838 a direction's step, 0 north, clockwise
extern const int8_t colShift[8];                     // 0x00794840
extern const int8_t mineLayout[4][9];                // 0x00794dd4
extern const int8_t OverlayIsBridge[76];             // 0x00794ee0
// OverlayIsBridge read with a 7-bit overlay: past 75, the bytes after it (OverlayIsClosedGate's), as the original
// read them.
int8_t isBridge(uint32_t overlay);
extern const int8_t OverlayIsClosedGate[76];         // 0x00794f2c
extern const int32_t adjCellTable[9][8][4];          // 0x00795000 a cell's neighbor: tile row and column steps, cell
extern const int32_t GateOverlayTable[3][8];         // 0x00795480 a gate overlay as a side sees it
// MoveMap's search (MC1-71).
extern GameObject* RamObject;                        // 0x00807fc8 a unit being rammed, left off the map's movers
extern int32_t ClearBridgeTiles;                     // 0x00807fc0 the bridges' weights made 10000 cheaper
extern int32_t JumpOnBlocked;                        // 0x00807fd0 a step past the 8 around costs jumpCost alone
extern int32_t FindingEscapePath;                    // 0x00807fd4 setUp marks the escape's goal cells
extern int32_t DebugMovePathType;                    // 0x00807fec
extern int32_t GoalIsDoor;                           // 0x00808004
extern int32_t MaxHPrime;                            // 0x00794df8 the search's farthest guess to the goal
extern const int32_t cellShift[NUM_CELL_OFFSETS][2]; // 0x00794848 each step's row and column
extern const int8_t reverseShift[NUM_CELL_OFFSETS];  // 0x00794b88 a step's opposite
extern const int32_t IsDiagonalStep[NUM_CELL_OFFSETS];  // 0x00794bf0
extern const int32_t StepAdjDir[9];                  // 0x00794d90 the two straight steps beside a diagonal one
extern const int32_t adjTile[4][2];                  // 0x00794db4 a door direction's step
extern float cellShiftDistance[NUM_CELL_OFFSETS];    // 0x00803418 each step's length in world units
extern char doorCellState[0x400];                    // 0x0080bf00 markGoalCells's: the door cells no mech is on

void worldCoordToMapCoord(vector_3d pos, int32_t& tileRow, int32_t& tileCol, int32_t& cellRow, int32_t& cellCol);
void worldCoordToMapTile(vector_3d pos, int32_t& tileRow, int32_t& tileCol);
void worldCoordToMapCell(vector_3d pos, int32_t& row, int32_t& col);
vector_3d relativePositionToPoint(vector_3d point, float angle, float distance, uint32_t flags);
void mapTileCellToWorldPos(int32_t tileRow, int32_t tileCol, int32_t cellRow, int32_t cellCol, vector_3d& pos);
void mapCellToWorldPos(int32_t cellRow, int32_t cellCol, vector_3d& pos);
void DebugOpenList(char* message);
int32_t calcTileTypeFromIndex(int32_t index);
int32_t calcOverlayTypeFromIndex(int32_t index);
void freeObjectList(_ObjectPosition* list);
void DebugMoveChunk(GameObject* mover, MoveChunk* chunk1, MoveChunk* chunk2);
int32_t isLRBlocked(MapTile* tile);
int32_t cellFacing(GameObject* object);
