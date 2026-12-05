#pragma once
// The map's vertices (the original's L:\mcx\Terrain\Vertex.cpp): the .elv's blocks of vertices kept whole in a heap
// of their own, and the ground's height, slope and facing under any world position. docs/terrain.md.
#include <cstddef>
#include <cstdint>

#include "Lib/Heap.h"
#include "Lib/cvmath.h"

class PacketFile;
struct MapTile;
struct TerrainTile;

// A vertex as the .elv keeps it (8 bytes), verticesBlockSide squared to a block, row after row.
struct PrecompVertex {
  uint8_t elevation;     // +0 the height in levels (getTopLeftElevation reads the map's first)
  uint8_t field1;        // +1
  uint16_t field2;       // +2
  int16_t tile;          // +4 its tile (a packet of the tile files)
  int16_t overlayTile;   // +6 what lies on it
};

// A vertex a terrain window draws (0x18 bytes, in VertexManager's heap: its addresses are 32 bits, as the
// original's, docs/heaps.md), visibleVerticesPerSide squared of them a window, row after row.
struct Vertex {
  uint32_t pVertex;    // +0x00 its PrecompVertex: an address in mapBlockManager's heap
  int32_t px;          // +0x04 where it is on the screen
  int32_t py;          // +0x08
  int16_t blockNum;    // +0x0c its block
  int16_t vertexNum;   // +0x0e its place in the block
  uint32_t posTile;    // +0x10 its row on the map << 16 | its column
  uint8_t clipped;     // +0x14 off the pane
  uint8_t redraw;      // +0x15 its tiles drawn again (the view moved more than a screen, or forceRedraw)
  uint8_t moved;       // +0x16 near an edge the view moved past (not read)
  uint8_t field17;     // +0x17

  PrecompVertex* precomp();
};
static_assert(sizeof(Vertex) == 0x18, "the original's size");

// A square between four vertices (0x1c bytes, in TerrainTileManager's heap), with the tiles drawn on it.
struct TerrainBlock {
  uint32_t vertices[4];  // +0x00 top left, top right, bottom right, bottom left: addresses in VertexManager's heap
  uint32_t tile;         // +0x10 its tile's TerrainTile as last drawn: an address in the tile heap, 0 for none
  uint32_t overlay;      // +0x14 its overlay's, the same way
  uint8_t field18[3];    // +0x18
  uint8_t visibleCount;  // +0x1b how many of its corners drawOverlay last saw visible

  Vertex* vertex(int32_t i);
  int32_t init(Vertex* topLeft, Vertex* topRight, Vertex* bottomRight, Vertex* bottomLeft);
  void draw(int32_t hazeLevel, uint8_t pass);
  void drawOverlay(int32_t hazeLevel, uint8_t pass);
  void drawLine(int32_t color, int32_t pass);
  void drawHaze(int32_t hazeLevel, uint8_t pass);
};
static_assert(sizeof(TerrainBlock) == 0x1c, "the original's size");

// The blocks (0x3c bytes): a heap holding every block's vertices, read whole from the .elv.
class MapBlockManager : public HeapManager {
 public:
  // +0x1c each block's vertices: their addresses in this heap (32 bits, as the original's, docs/heaps.md), a
  // table in systemHeap, one more than the map has
  uint32_t* blocks = nullptr;
  int32_t* blockList = nullptr;      // +0x20 the block each window's camera is over (numBlocks of them, -1 to start)
  int32_t* field24 = nullptr;        // +0x24 each window's: that block, moved on by makeLists to its first vertex's
  int32_t blockCol = 0;              // +0x28 update's and makeLists' block column and row
  int32_t blockRow = 0;              // +0x2c
  PacketFile* elvFile = nullptr;     // +0x30 the .elv, closed once read
  float* field34 = nullptr;          // +0x34 each window's first vertex inside its block (column, row) (numBlocks pairs)
  int32_t* field38 = nullptr;        // +0x38 each window's: makeLists' steps right (1) and down (blocksMapSide)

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
  int32_t update(vector_3d& pos, int32_t window);
  void makeLists(Vertex* vertices, int32_t& numVertices, TerrainBlock* tiles, int32_t& numTiles, int32_t window);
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

// terrainAngle's and terrainNormal's triangle: their edges are vector_3ds in memory, so every step is a float.
struct TerrainTriangle {
  // The two edges from the corner (each scaled to length 1) and the normal they make.
  float v1[3];
  float v2[3];
  double nx, ny, nz;  // v1 x v2
  float e00;          // the corner's height
};
// The corners' four cells (top left, top right, bottom right, bottom left) and the triangle the position is over:
// the upper right one when it is nearer the top edge than the left, else the lower left. The cells are read through
// ScenarioMap::cellAt (FIX (A): an empty cell off the map, where the original read past it).
TerrainTriangle terrainTriangle(const TerrainCorner& corner, const vector_3d& pos);

// The two height lookups' plane (ScenarioMap::getTerrainElevation and newTerrainElevation): the same triangle worked
// on the x87 stack, so most steps keep a double's digits and only what the original stores is a float (docs/
// terrain.md, "Heights, slopes and facing"). Where the two differ, scenarioMap picks getTerrainElevation's way.
struct TerrainPlane {
  float nx, ny, nz;  // the normal, stored as floats
  float dx, dy;      // the position's distance from the vertex's left edge and from its top, stored as floats
  double e00;        // the corner's height: a float in getTerrainElevation, unrounded in newTerrainElevation
  // The height at the position on the plane (nz not 0), upward-facing.
  float height() const;
};
TerrainPlane terrainPlane(const TerrainCorner& corner, const vector_3d& pos, bool scenarioMap);
// A cell's height in meters: its level plus the map's base, times metersPerElevLevel.
float cellHeight(uint32_t word0);
