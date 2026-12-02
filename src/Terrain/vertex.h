#pragma once
// The map's vertices (the original's L:\mcx\Terrain\Vertex.cpp): the .elv's blocks of vertices kept whole in a heap
// of their own, and the ground's height, slope and facing under any world position. docs/terrain.md.
#include <cstddef>
#include <cstdint>

#include "Lib/Heap.h"
#include "Lib/cvmath.h"

class PacketFile;
class Vertex;
struct MapTile;

// A vertex as the .elv keeps it (8 bytes), verticesBlockSide squared to a block, row after row.
struct PrecompVertex {
  uint8_t elevation;     // +0 the height in levels (getTopLeftElevation reads the map's first)
  uint8_t field1;        // +1
  uint16_t field2;       // +2
  int16_t tile;          // +4 its tile (a packet of the tile files)
  int16_t overlayTile;   // +6 what lies on it
};

// The blocks (0x3c bytes): a heap holding every block's vertices, read whole from the .elv.
class MapBlockManager : public HeapManager {
 public:
  // +0x1c each block's vertices: their addresses in this heap (32 bits, as the original's, docs/heaps.md), a
  // table in systemHeap, one more than the map has
  uint32_t* blocks = nullptr;
  int32_t* blockList = nullptr;      // +0x20 numBlocks, -1 (the drawing's)
  int32_t* field24 = nullptr;        // +0x24 numBlocks (the drawing's)
  PacketFile* elvFile = nullptr;     // +0x30 the .elv, closed once read
  int32_t* field34 = nullptr;        // +0x34 numBlocks pairs (the drawing's)
  int32_t* field38 = nullptr;        // +0x38 numBlocks (the drawing's)

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);
  MapBlockManager() { HeapManager::init(); }
  ~MapBlockManager() override { destroy(); }

  void destroy();
  int32_t init(const char* name, int32_t numBlocks, int32_t blockBytes);
  PrecompVertex* blockPtr(int32_t block);
  float getTopLeftElevation();
  void setOverlayTile(int32_t block, int32_t vertex, int32_t tile);
  int32_t getOverlayTile(int32_t block, int32_t vertex);
  void setTile(int32_t block, int32_t vertex, int32_t tile);
  int32_t getTile(int32_t block, int32_t vertex);
  void markSeen(vector_2d* topLeft, Vertex* vertices, vector_3d& pos, vector_3d& facing, float arc, float range,
                uint8_t who);
  float terrainAngle(vector_3d& pos, vector_3d* normal);
  vector_3d terrainNormal(vector_3d& pos);
  float terrainElevation(vector_3d& pos);
  void generateRandomBlock(PrecompVertex* block);
};

// The pools each terrain window draws from (0x24 bytes): a heap cut into one stretch a window.
class VertexManager : public HeapManager {
 public:
  int32_t field1c = 0;               // +0x1c
  uint32_t* windowVertices = nullptr;  // +0x20 each window's stretch (its address), the table at the heap's start

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);
  VertexManager() { HeapManager::init(); }
};

class TerrainTileManager : public HeapManager {
 public:
  int32_t field1c = 0;               // +0x1c
  uint32_t* windowTiles = nullptr;   // +0x20 as VertexManager's

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);
  TerrainTileManager() { HeapManager::init(); }
};

float newTerrainElevation(vector_3d& pos);

// What the four height lookups (newTerrainElevation, MapBlockManager::terrainAngle and terrainNormal,
// ScenarioMap::getTerrainElevation) share, each the same code inline in the original: the vertex a position lies
// in (its corner, the scenario map's row and column) and the triangle of it the position is over. docs/terrain.md,
// "Heights".
struct TerrainCorner {
  float left;       // the vertex's left edge, in meters
  float top;        // its top edge (its row's y)
  double colScale;  // left / metersPerVertex, as the original keeps it (unrounded)
  float rowScale;   // top / metersPerVertex, rounded to a float as the original stores it
  int32_t row;      // the scenario map's row and column
  int32_t col;
};
TerrainCorner terrainCorner(const vector_3d& pos);

struct TerrainTriangle {
  // The two edges from the corner (each scaled to length 1), the normal they make and the position's offsets.
  float v1[3];
  float v2[3];
  double nx, ny, nz;  // v1 x v2
  double dx, dy;      // the position's distance from the vertex's left edge and from its top
  float e00;          // the corner's height
  // The height at the position on the triangle's plane (nz not 0), upward-facing.
  float height(const TerrainCorner& corner) const;
};
// The corners' four cells (top left, top right, bottom right, bottom left) and the triangle the position is over:
// the upper right one when it is nearer the top edge than the left, else the lower left. The cells are read through
// ScenarioMap::cellAt (FIX (A): an empty cell off the map, where the original read past it).
TerrainTriangle terrainTriangle(const TerrainCorner& corner, const vector_3d& pos);
// A cell's height in meters: its level plus the map's base, times metersPerElevLevel.
float cellHeight(uint32_t word0);
