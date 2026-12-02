#pragma once
// The scenario map (the original's G:\mcx\ai\Move.cpp and ai\move.h): a mission's ground, one 8-byte cell a terrain
// vertex, read from the terrain's .dat. Its heights, what each cell is and whether its 3 by 3 movement cells can be
// crossed. Only the map's data and its lookups are ported so far; the pathfinding (GlobalMap, MoveMap, the path
// locks, line of sight, objects placed on it) is step 5 of the porting order. docs/terrain.md, "The scenario map".
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"

class File;

// A vertex's cell (MapTile, 8 bytes): the bits the ported code reads.
//   word0 bits 7..12: the height, in levels above the map's base (ScenarioMap::baseElevation)
//   word0 bits 14 + 2k: movement cell k (k = cellRow * 3 + cellCol) can be crossed
//   word1 bits 0..6: what lies on it (overlay type 0x25..0x28: a bridge's deck, level with its highest corner)
struct MapTile {
  uint32_t word0;
  uint32_t word1;
};

// The largest map: 12 blocks of 20 vertices a side, 3 movement cells a vertex.
constexpr int32_t MAX_MAP_TILES = 240;
constexpr int32_t MAX_MAP_CELLS = MAX_MAP_TILES * 3;

class ScenarioMap {
 public:
  MapTile* map = nullptr;       // +0x000 height rows of width cells
  int32_t height = 0;           // +0x004 rows
  int32_t width = 0;            // +0x008 columns
  int32_t baseElevation = 0;    // +0x00c levels added to each cell's
  uint8_t field010[0x964] = {}; // +0x010 the pathfinding's (step 5)
  uint8_t* pathMap = nullptr;   // +0x974 a byte a cell, cleared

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

  // The cell at (row, col) for a lookup that has already asserted it's on the map. FIX (A): off it, the original
  // read whatever lay beyond its map's memory; an empty cell here (docs/terrain.md).
  MapTile cellAt(int32_t row, int32_t col) const;
};

extern ScenarioMap* GameMap;                         // 0x00807fd8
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

void worldCoordToMapCell(vector_3d pos, int32_t& row, int32_t& col);
