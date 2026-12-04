// G:\mcx\ai\Move.cpp and ai\move.h: the map units move on, its sight lines, the objects on it, the paths and the
// chunks they're sent in. docs/terrain.md, "The scenario map", and docs/pathfinding.md.
#include "ai/move.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Lib/Pqueue.h"
#include "Lib/Routines.h"
#include "Lib/aError.h"
#include "Object/gameobj.h"
#include "Object/objblck.h"
#include "Object/object.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Terrain/terrain.h"
#include "Terrain/vertex.h"
#include "abl/ablgen.h"
#include "crt/fixed.h"
#include "crt/ftol.h"

extern const char* ExceptionGameMsg;  // 0x0080bb04 (abl\ablxstd)

static_assert(sizeof(MapTile) == 8 && sizeof(PreservedTile) == 8, "the map's cells are the original's");
static_assert(sizeof(MoveChunk) == 0x58 && offsetof(MoveChunk, data) == 0x54, "MoveChunk is laid out as the original");
static_assert(sizeof(PathStep) == 0x1c && offsetof(PathStep, direction) == 0x18, "a path step is the original's");
static_assert(sizeof(MovePath) == 0x1610 && offsetof(MovePath, stepList) == 0x28 &&
                  offsetof(MovePath, globalStep) == 0x160c,
              "MovePath is laid out as the original");

MoveHooks moveHooks;
ScenarioMap* GameMap = nullptr;
GlobalMap* GlobalMoveMap = nullptr;
ObjectMap* GameObjectMap = nullptr;
MovePathManager* PathManager = nullptr;
PriorityQueue* openList = nullptr;
GameObject* MovingObject = nullptr;
int32_t MoveChunkUnpackErr = 0;
int32_t NumPathsInQueue = 0;
int32_t PreserveMapTiles = 0;
int32_t MaxMovePathSteps = 0;
float tileRowToWorldCoord[MAX_MAP_TILES];
float tileColToWorldCoord[MAX_MAP_TILES];
float cellRowToWorldCoord[MAX_MAP_CELLS];
float cellColToWorldCoord[MAX_MAP_CELLS];
float cellToWorldCoord[3];
int32_t tileMulMAPCELL_DIM[MAX_MAP_TILES];
float MetersPerCell = 0;
float MapCellDiagonal = 0;
float HalfMapCell = 0;
float VerticesMapSideDivTwo = 0;
float MetersMapSideDivTwo = 0;
float metersPerWorldUnit = 0.2994f;
float worldUnitsPerMeter = 3.34f;
int32_t OverlayWeightIndex[75];
int32_t OverlayWeightTable[5 * 0x2a3];
const int8_t rowShift[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
const int8_t colShift[8] = {0, 1, 1, 1, 0, -1, -1, -1};
const int8_t mineLayout[4][9] = {{}, {}, {1, 0, 1, 0, 1, 0, 1, 0, 1}, {}};
const int8_t OverlayIsBridge[76] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
const int8_t OverlayIsClosedGate[76] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0};
const int32_t adjCellTable[9][8][4] = {
    {{-1, 0, 2, 0}, {-1, 0, 2, 1}, {0, 0, 0, 1}, {0, 0, 1, 1}, {0, 0, 1, 0}, {0, -1, 1, 2}, {0, -1, 0, 2},
     {-1, -1, 2, 2}},
    {{-1, 0, 2, 1}, {-1, 0, 2, 2}, {0, 0, 0, 2}, {0, 0, 1, 2}, {0, 0, 1, 1}, {0, 0, 1, 0}, {0, 0, 0, 0}, {-1, 0, 2, 0}},
    {{-1, 0, 2, 2}, {-1, 1, 2, 0}, {0, 1, 0, 0}, {0, 1, 1, 0}, {0, 0, 1, 2}, {0, 0, 1, 1}, {0, 0, 0, 1}, {-1, 0, 2, 1}},
    {{0, 0, 0, 0}, {0, 0, 0, 1}, {0, 0, 1, 1}, {0, 0, 2, 1}, {0, 0, 2, 0}, {0, -1, 2, 2}, {0, -1, 1, 2}, {0, -1, 0, 2}},
    {{0, 0, 0, 1}, {0, 0, 0, 2}, {0, 0, 1, 2}, {0, 0, 2, 2}, {0, 0, 2, 1}, {0, 0, 2, 0}, {0, 0, 1, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 2}, {0, 1, 0, 0}, {0, 1, 1, 0}, {0, 1, 2, 0}, {0, 0, 2, 2}, {0, 0, 2, 1}, {0, 0, 1, 1}, {0, 0, 0, 1}},
    {{0, 0, 1, 0}, {0, 0, 1, 1}, {0, 0, 2, 1}, {1, 0, 0, 1}, {1, 0, 0, 0}, {1, -1, 0, 2}, {0, -1, 2, 2}, {0, -1, 1, 2}},
    {{0, 0, 1, 1}, {0, 0, 1, 2}, {0, 0, 2, 2}, {1, 0, 0, 2}, {1, 0, 0, 1}, {1, 0, 0, 0}, {0, 0, 2, 0}, {0, 0, 1, 0}},
    {{0, 0, 1, 2}, {0, 1, 1, 0}, {0, 1, 2, 0}, {1, 1, 0, 0}, {1, 0, 0, 2}, {1, 0, 0, 1}, {0, 0, 2, 1}, {0, 0, 1, 1}}};
const int32_t GateOverlayTable[3][8] = {
    {71, 72, 73, 74, 67, 68, 69, 70}, {-1, -1, -1, -1, -1, -1, -1, -1}, {67, 68, 69, 70, 71, 72, 73, 74}};

namespace {
// The tables' entries the original fills: a row or column count from the file, which the disc keeps within the
// tables (FIX (A): a larger one is cut there; the original wrote on over the globals after them).
int32_t upTo(int32_t n, int32_t size) { return n < size ? n : size; }

// A table entry the original read without a check (worldToMapPos off the map). FIX (A): 0 outside the table, where
// the original read its neighbors (docs/terrain.md).
float entry(const float* table, int32_t size, int32_t i) { return i >= 0 && i < size ? table[i] : 0.0f; }

// What every init does first: the vertex and cell tables, from the terrain's sizes.
void fillTables(int32_t rows, int32_t cols) {
  for (int32_t i = 0; i < MAX_MAP_TILES; i++) tileMulMAPCELL_DIM[i] = i * 3;
  const float half = Terrain::metersMapSide * 0.5f;
  for (int32_t i = 0; i < upTo(rows, MAX_MAP_TILES); i++)
    tileRowToWorldCoord[i] = float(double(half) - double(float(i)) * double(Terrain::metersPerVertex));
  for (int32_t i = 0; i < upTo(cols, MAX_MAP_TILES); i++)
    tileColToWorldCoord[i] = float(double(float(i)) * double(Terrain::metersPerVertex) - double(half));
  const double cell = double(Terrain::metersPerVertex) * double(0.33333334f);
  for (int32_t i = 0; i < 3; i++) cellToWorldCoord[i] = float(double(float(i)) * float(cell));
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006b9660 ??2ScenarioMap@@SAPAXI@Z (ScenarioMap::operator_new)
// From systemHeap, a block of the original's 0x978 bytes (docs/heaps.md, "Objects in a heap").
void* ScenarioMap::operator new(size_t size) noexcept { return heapObjectNew(systemHeap, size, 0x978); }

// MCX.EXE 2.99.7.2601 @ 0x006b9680 ??3ScenarioMap@@SAXPAX@Z (ScenarioMap::operator_delete)
void ScenarioMap::operator delete(void* p) { heapObjectDelete(systemHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x006b96a0 ?init@ScenarioMap@@QAEXJJ@Z (ScenarioMap::init)
// An empty map of numRows by numColumns (the editor's). Never called; preserved.
void ScenarioMap::init(int32_t numColumns, int32_t numRows) {
  MetersPerCell = Terrain::metersPerVertexDivMAPCELL_DIM;
  fillTables(numRows, numColumns);
  const float cell = float(double(Terrain::metersPerVertex) * double(0.33333334f));
  width = numColumns;
  height = numRows;
  VerticesMapSideDivTwo = float(double(float(Terrain::verticesBlockSide * Terrain::blocksMapSide)) * 0.5);
  MetersMapSideDivTwo = Terrain::metersMapSide * 0.5f;
  MapCellDiagonal = float(double(cell) * double(metersPerWorldUnit) * 1.4142);
  HalfMapCell = float(double(cell) * 0.5);
  const uint32_t cells = uint32_t(numColumns * numRows);
  map = static_cast<MapTile*>(systemHeap->malloc(cells * 8));
  if (!map) Fatal(0, "Not enough Memory for ScenarioMap", nullptr);
  memclear(map, int(cells * 8));
  pathMap = static_cast<uint8_t*>(systemHeap->malloc(cells));
  if (!pathMap) Fatal(0, " No RAM for pathMap ", nullptr);
  memclear(pathMap, int(cells));
}

// MCX.EXE 2.99.7.2601 @ 0x006b9840 ?init@ScenarioMap@@QAEJPAVFile@@@Z (ScenarioMap::init)
// The terrain's .dat: rows, columns, the base height, then the cells, row after row.
int32_t ScenarioMap::init(File* mapFile) {
  MetersPerCell = Terrain::metersPerVertexDivMAPCELL_DIM;
  MapCellDiagonal = float(double(Terrain::metersPerVertex) * double(0.33333334f) * double(metersPerWorldUnit) * 1.4142);
  HalfMapCell = float(double(Terrain::metersPerVertex) * double(0.33333334f) * 0.5);
  VerticesMapSideDivTwo = float((Terrain::verticesBlockSide * Terrain::blocksMapSide) / 2);
  MetersMapSideDivTwo = Terrain::metersMapSide * 0.5f;
  const int32_t rows = mapFile->readLong();
  height = rows;
  const int32_t cols = mapFile->readLong();
  width = cols;
  fillTables(rows, cols);
  const float half = Terrain::metersMapSide * 0.5f;
  for (int32_t i = 0; i < upTo(rows * 3, MAX_MAP_CELLS); i++)
    cellRowToWorldCoord[i] = float(double(half) - double(float(i)) * double(MetersPerCell));
  for (int32_t i = 0; i < upTo(cols * 3, MAX_MAP_CELLS); i++)
    cellColToWorldCoord[i] = float(double(float(i)) * double(MetersPerCell) - double(half));
  baseElevation = mapFile->readLong();
  const uint32_t cells = uint32_t(cols * rows);
  map = static_cast<MapTile*>(systemHeap->malloc(cells * 8));
  if (!map) Fatal(0, "Not enough Memory for ScenarioMap", nullptr);
  mapFile->read(reinterpret_cast<uint8_t*>(map), int32_t(cells * 8));
  pathMap = static_cast<uint8_t*>(systemHeap->malloc(cells));
  if (!pathMap) Fatal(0, " No RAM for pathMap ", nullptr);
  memclear(pathMap, int(cells));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ba060 ?init@ScenarioMap@@QAEJPAVScenario@@@Z (ScenarioMap::init)
// Never called; preserved.
int32_t ScenarioMap::init(void* /*scenario*/) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x006b9a80 ?write@ScenarioMap@@QAEJPAVFile@@@Z (ScenarioMap::write)
// The .dat as init reads it (the editor's). Never called; preserved.
int32_t ScenarioMap::write(File* mapFile) {
  mapFile->writeLong(height);
  const int32_t cols = width;
  mapFile->writeLong(cols);
  mapFile->writeLong(baseElevation);
  return mapFile->write(reinterpret_cast<const uint8_t*>(map), cols * height * 8);
}

// MCX.EXE 2.99.7.2601 @ 0x006bb3f0 ?destroy@ScenarioMap@@QAEXXZ (ScenarioMap::destroy)
void ScenarioMap::destroy() {
  if (map) {
    systemHeap->free(map);
    map = nullptr;
  }
  if (pathMap) {
    systemHeap->free(pathMap);
    pathMap = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bb290 ?print@ScenarioMap@@QAEXPADJJJJ@Z (ScenarioMap::print)
// A debug picture of part of the map into a text file: "." for a vertex with a cell that can be crossed, "X" for
// one without. Never called; preserved.
void ScenarioMap::print(char* fileName, int32_t row, int32_t col, int32_t rows, int32_t cols) {
  File* f = new File;
  f->create(fileName);
  for (int32_t r = row; r < row + rows; r++) {
    char line[512];
    line[0] = '\0';
    for (int32_t c = col; c < col + cols; c++)
      std::strcat(line, (map[width * r + c].word0 & 0x55554000) != 0 ? "." : "X");
    std::strcat(line, "\n");
    f->writeString(line);
  }
  f->writeString("\n");
  f->close();
  delete f;
}

// MCX.EXE 2.99.7.2601 @ 0x006c3920 ?inBounds@ScenarioMap@@QAEHJJ@Z (ScenarioMap::inBounds)
int32_t ScenarioMap::inBounds(int32_t row, int32_t col) {
  return row > -1 && row < height && col > -1 && col < width;
}

MapTile ScenarioMap::cellAt(int32_t row, int32_t col) const {
  const int64_t i = int64_t(width) * row + col;
  if (map == nullptr || i < 0 || i >= int64_t(width) * height) return MapTile{0, 0};
  return map[i];
}

// MCX.EXE 2.99.7.2601 @ 0x006c3950 ?getTile@ScenarioMap@@QAE?AU_MapTile@@JJ@Z (ScenarioMap::getTile)
MapTile ScenarioMap::getTile(int32_t row, int32_t col) {
  Assert(row >= 0 && row < height && col >= 0 && col < width, 0, " Map Tile out of bounds ", nullptr);
  return cellAt(row, col);
}

// MCX.EXE 2.99.7.2601 @ 0x0064fd80 ?worldToMapPos@ScenarioMap@@QAEXVvector_3d@@AAJ111@Z (ScenarioMap::worldToMapPos)
// A world position's vertex and its movement cell in it. Quirk (kept): the vertex's row and column are cut to 16
// bits (the original keeps them in shorts).
void ScenarioMap::worldToMapPos(vector_3d pos, int32_t& tileRow, int32_t& tileCol, int32_t& cellRow,
                                int32_t& cellCol) {
  const int32_t c = int16_t(crt_ftol(std::floor(double(Terrain::OneOvermetersPerVertex) * double(pos.x) +
                                                double(VerticesMapSideDivTwo))));
  tileCol = c;
  const int32_t r = int16_t(crt_ftol(std::floor((double(MetersMapSideDivTwo) - double(pos.y)) *
                                                double(Terrain::OneOvermetersPerVertex))));
  tileRow = r;
  cellCol = crt_ftol((double(pos.x) - double(entry(tileColToWorldCoord, MAX_MAP_TILES, c))) / double(MetersPerCell));
  cellRow = crt_ftol((double(entry(tileRowToWorldCoord, MAX_MAP_TILES, r)) - double(pos.y)) / double(MetersPerCell));
}

// MCX.EXE 2.99.7.2601 @ 0x006515e0 ?worldToMapTilePos@ScenarioMap@@QAEXVvector_3d@@AAJ1@Z (ScenarioMap::worldToMapTilePos)
void ScenarioMap::worldToMapTilePos(vector_3d pos, int32_t& tileRow, int32_t& tileCol) {
  tileCol = int16_t(crt_ftol(std::floor(double(Terrain::OneOvermetersPerVertex) * double(pos.x) +
                                        double(VerticesMapSideDivTwo))));
  tileRow = int16_t(crt_ftol(std::floor((double(MetersMapSideDivTwo) - double(pos.y)) *
                                        double(Terrain::OneOvermetersPerVertex))));
}

// MCX.EXE 2.99.7.2601 @ 0x006b9ad0 ?cellPassable@ScenarioMap@@QAEHVvector_3d@@@Z (ScenarioMap::cellPassable)
// Whether the movement cell under a world position can be crossed. FIX (A): off the map, the original read past
// its cells; an empty cell here (cannot be crossed).
int32_t ScenarioMap::cellPassable(vector_3d pos) {
  int32_t tileRow, tileCol, cellRow, cellCol;
  worldToMapPos(pos, tileRow, tileCol, cellRow, cellCol);
  const uint32_t shift = uint32_t((cellRow * 3 + cellCol) * 2);
  return int32_t((cellAt(tileRow, tileCol).word0 & (0x4000u << (shift & 31))) >> ((shift + 14) & 31));
}

// MCX.EXE 2.99.7.2601 @ 0x006b8f70 ?worldCoordToMapCell@@YAXVvector_3d@@AAJ1@Z (worldCoordToMapCell)
// A world position's movement cell, counted from the map's top left.
void worldCoordToMapCell(vector_3d pos, int32_t& row, int32_t& col) {
  col = crt_ftol((double(MetersMapSideDivTwo) + double(pos.x)) / double(Terrain::metersPerVertexDivMAPCELL_DIM));
  row = crt_ftol((double(MetersMapSideDivTwo) - double(pos.y)) / double(Terrain::metersPerVertexDivMAPCELL_DIM));
}

// MCX.EXE 2.99.7.2601 @ 0x006ba540 ?getTerrainElevation@ScenarioMap@@QAEMVvector_3d@@@Z (ScenarioMap::getTerrainElevation)
// The ground's height under a world position, as newTerrainElevation finds it (docs/terrain.md, "Heights"), with
// the vertex held inside the map and no bridge decks. A vertical triangle is fatal.
float ScenarioMap::getTerrainElevation(vector_3d pos) {
  TerrainCorner corner = terrainCorner(pos);
  const int32_t last = Terrain::blocksMapSide * Terrain::verticesBlockSide - 2;
  if (corner.row < 0) corner.row = 0;
  if (corner.row > last) corner.row = last;
  if (corner.col < 0) corner.col = 0;
  if (corner.col > last) corner.col = last;
  Assert(corner.row >= 0 && corner.row < GameMap->height && corner.col >= 0 && corner.col < GameMap->width, 0,
         " move:terrelev MapTile Out of Bounds ", nullptr);
  Assert(corner.row + 1 >= 0 && corner.row + 1 < GameMap->height && corner.col + 1 >= 0 &&
             corner.col + 1 < GameMap->width,
         0, " move:terrelev2 MapTile Out of Bounds ", nullptr);
  // The four corners' getTile asserts, inlined in the original, in the order terrainTriangle reads them.
  const int32_t rows[4] = {corner.row, corner.row, corner.row + 1, corner.row + 1};
  const int32_t cols[4] = {corner.col, corner.col + 1, corner.col + 1, corner.col};
  for (int32_t i = 0; i < 4; i++)
    Assert(rows[i] >= 0 && rows[i] < GameMap->height && cols[i] >= 0 && cols[i] < GameMap->width, 0,
           " Map Tile out of bounds ", nullptr);
  TerrainTriangle t = terrainTriangle(corner, pos);
  if (t.nz == 0.0) {
    Fatal(0, " Vertical Terrain ", nullptr);
    return 0.0f;
  }
  return t.height(corner);
}

namespace {
// tileMulMAPCELL_DIM[i], i * 3. FIX (A): past the table (a row or column off a 240-vertex map, a corrupt chunk) the
// original read the globals after it; the value the table would hold here.
int32_t tileMul(int32_t i) { return i >= 0 && i < MAX_MAP_TILES ? tileMulMAPCELL_DIM[i] : i * 3; }

// A movement cell's bit pair in word0 (k = cellRow * 3 + cellCol): x86's shifts, which take the count mod 32.
uint32_t cellBits(uint32_t word, int32_t cellRow, int32_t cellCol, uint32_t low, uint32_t first) {
  const uint32_t shift = uint32_t((cellRow * 3 + cellCol) * 2);
  return (word & (low << (shift & 31))) >> ((shift + first) & 31);
}
uint32_t passableBit(uint32_t word0, int32_t cellRow, int32_t cellCol) {
  return cellBits(word0, cellRow, cellCol, 0x4000, 14);
}

// The cell the original reads at map[width * row + col]: a row's columns run on into the next row's, as there.
// FIX (A): outside the map's memory, none (the original read past it).
MapTile* cellPtr(ScenarioMap* m, int32_t row, int32_t col) {
  const int64_t i = int64_t(m->width) * row + col;
  if (m->map == nullptr || i < 0 || i >= int64_t(m->width) * m->height) return nullptr;
  return &m->map[i];
}
MapTile cellOf(ScenarioMap* m, int32_t row, int32_t col) { return m->cellAt(row, col); }

// vector_3d::magnitude (0x00664a30): sqrt(x*x + y*y + z*z) in the x87's double, not rounded to a float.
double magnitude(float x, float y, float z) {
  return std::sqrt(double(x) * x + double(y) * y + double(z) * z);
}

// The original's 32-bit address of something kept beside a heap block (docs/heaps.md, "Objects in a heap"), or 0.
uint32_t blockAddress(const void* p) { return p ? heapObjectAddress(systemHeap, p) : 0; }

// Writes the original's words for p into its systemHeap block, so the heap's memory is the original's.
void storeWords(const void* p, const uint32_t* words, int32_t count) {
  if (p == nullptr || systemHeap == nullptr) return;
  std::memcpy(systemHeap->at(heapObjectAddress(systemHeap, p)), words, size_t(count) * 4);
}

void storeRecord(const _ObjectPosition* r) {
  if (r == nullptr) return;
  const uint32_t w[9] = {blockAddress(r->object), uint32_t(r->row), uint32_t(r->col), uint32_t(r->cellRow),
                         uint32_t(r->cellCol), uint32_t(r->mapCellRow), uint32_t(r->mapCellCol),
                         blockAddress(r->prev), blockAddress(r->next)};
  storeWords(r, w, 9);
}

// ObjectMap's rows as the original's words.
void storeRows(const ObjectMap* m) {
  if (m->rows == nullptr) return;
  for (int32_t i = 0; i < m->height; i++) {
    const uint32_t w = blockAddress(m->rows[i]);
    std::memcpy(systemHeap->at(heapObjectAddress(systemHeap, m->rows) + uint32_t(i) * 4), &w, 4);
  }
}

void storeObjectMap(const ObjectMap* m) {
  const uint32_t w[4] = {blockAddress(m->map), uint32_t(m->height), uint32_t(m->width), blockAddress(m->rows)};
  storeWords(m, w, 4);
}

// MovePathManager as the original's 0x2a3c bytes.
void storeManager(const MovePathManager* m) {
  if (m == nullptr || systemHeap == nullptr) return;
  std::vector<uint32_t> w(0x2a3c / 4);
  for (int32_t i = 0; i < MAX_PATH_REQUESTS; i++) {
    const _PathQueueRec& r = m->pool[i];
    uint32_t* o = &w[size_t(i) * 9];
    std::memcpy(&o[0], &r.priority, 4);
    o[1] = blockAddress(r.pilot);
    o[2] = uint32_t(r.selectionIndex), o[3] = r.moveParams, o[4] = uint32_t(r.field10), o[5] = uint32_t(r.field14);
    o[6] = uint32_t(r.initPos), o[7] = blockAddress(r.prev), o[8] = blockAddress(r.next);
  }
  const uint32_t base = heapObjectAddress(systemHeap, m);
  const auto at = [&](const _PathQueueRec* r) {
    return r ? base + uint32_t(reinterpret_cast<const uint8_t*>(r) - reinterpret_cast<const uint8_t*>(m->pool)) /
                          sizeof(_PathQueueRec) * 0x24
             : 0u;
  };
  // The records' links are into the manager itself: the block's own addresses.
  for (int32_t i = 0; i < MAX_PATH_REQUESTS; i++) {
    w[size_t(i) * 9 + 7] = at(m->pool[i].prev);
    w[size_t(i) * 9 + 8] = at(m->pool[i].next);
  }
  w[0x2a30 / 4] = at(m->queueFront), w[0x2a34 / 4] = at(m->queueEnd), w[0x2a38 / 4] = at(m->freeList);
  std::memcpy(systemHeap->at(base), w.data(), 0x2a3c);
}

// A path's step as the original reads it, at this + 0x28 + i * 0x1c: steps outside the list are the path's own
// bytes there. FIX (A): outside the path's memory, a step of zeros (the original read the heap beyond).
PathStep stepOf(const MovePath* path, int32_t i) {
  PathStep s{};
  const int64_t at = 0x28 + int64_t(i) * 0x1c;
  if (at >= 0 && at + 0x1c <= int64_t(sizeof(MovePath)))
    std::memcpy(&s, reinterpret_cast<const uint8_t*>(path) + at, sizeof s);
  return s;
}

// The end of a run of steps from start (-1: the current one): start + range, held to the steps there are.
int32_t runEnd(const MovePath* path, int32_t& start, int32_t range) {
  if (start == -1) start = path->curStep;
  int32_t end = start + range;
  if (path->numStepsWhenNotPaused <= start + range) end = path->numStepsWhenNotPaused;
  return end;
}

// cellDirToCell (inlined in MoveChunk::build): the direction from one movement cell to the next, -2 if not next to
// each other.
const int32_t deltaDir[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}};  // 0x00795880
int32_t cellDirToCell(int32_t tileRow1, int32_t tileCol1, int32_t cellRow1, int32_t cellCol1, int32_t tileRow2,
                      int32_t tileCol2, int32_t cellRow2, int32_t cellCol2) {
  const int32_t r = tileMul(tileRow2) + cellRow2 - tileMul(tileRow1) - cellRow1 + 1;
  const int32_t c = tileMul(tileCol2) + cellCol2 - tileMul(tileCol1) - cellCol1 + 1;
  if (r < 0 || r > 2 || c < 0 || c > 2 || deltaDir[r][c] == -1) return -2;
  return deltaDir[r][c];
}

void writeDebugFile(const char* name, const char* text) {
  if (moveHooks.writeDebugFile) moveHooks.writeDebugFile(name, text);
}

// FIX (A): bounded by ChunkDebugMsg's size, where the original's strcat runs on.
void appendChunkMsg(const char* text) {
  strncat(ChunkDebugMsg, text, sizeof(ChunkDebugMsg) - strlen(ChunkDebugMsg) - 1);
}

const char* moverName(GameObject* mover) {
  const char* name = moveHooks.moverName ? moveHooks.moverName(mover) : nullptr;
  return name ? name : "(null)";
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006b8eb0 ?worldCoordToMapCoord@@YAXVvector_3d@@AAJ111@Z (worldCoordToMapCoord)
// A world position's vertex and its movement cell in it, cut toward 0 (worldToMapPos floors).
void worldCoordToMapCoord(vector_3d pos, int32_t& tileRow, int32_t& tileCol, int32_t& cellRow, int32_t& cellCol) {
  const int32_t c = crt_ftol(double(Terrain::OneOvermetersPerVertex) * double(pos.x) + double(VerticesMapSideDivTwo));
  tileCol = c;
  const int32_t r = crt_ftol((double(MetersMapSideDivTwo) - double(pos.y)) * double(Terrain::OneOvermetersPerVertex));
  tileRow = r;
  cellCol = crt_ftol((double(pos.x) - double(entry(tileColToWorldCoord, MAX_MAP_TILES, c))) / double(MetersPerCell));
  cellRow = crt_ftol((double(entry(tileRowToWorldCoord, MAX_MAP_TILES, r)) - double(pos.y)) / double(MetersPerCell));
}

// MCX.EXE 2.99.7.2601 @ 0x006b8f30 ?worldCoordToMapTile@@YAXVvector_3d@@AAJ1@Z (worldCoordToMapTile)
void worldCoordToMapTile(vector_3d pos, int32_t& tileRow, int32_t& tileCol) {
  tileCol = crt_ftol(double(Terrain::OneOvermetersPerVertex) * double(pos.x) + double(VerticesMapSideDivTwo));
  tileRow = crt_ftol((double(MetersMapSideDivTwo) - double(pos.y)) * double(Terrain::OneOvermetersPerVertex));
}

// MCX.EXE 2.99.7.2601 @ 0x006b8fb0 ?relativePositionToPoint@@YA?AVvector_3d@@V1@MMK@Z (relativePositionToPoint)
// The point distance meters from point at angle degrees (0 ahead, the world's +y; distance > 0 goes the other way),
// walked back toward point while its cells can't be crossed; with flags bit 1 (2), walked out from point while
// they can. Quirk (kept): it stops a step short of the first cell that changes (docs/pathfinding.md).
vector_3d relativePositionToPoint(vector_3d point, float angle, float distance, uint32_t flags) {
  const double d = -(double(worldUnitsPerMeter) * double(distance));
  const double rad = double(angle) * 0.017453292519943295;
  const float sinf_ = float(std::sin(rad));
  const double cosv = std::cos(rad);
  const float offX = float(double(sinf_) * d);
  const float offY = float(cosv * d);
  const double endX = double(offX) + double(point.x);
  const float endY = float(double(offY) + double(point.y));
  const bool outward = (flags & 2) != 0;
  float startX, startY, toX, toY;
  if (outward) {
    startX = point.x, startY = point.y, toX = float(endX), toY = endY;
  } else {
    startX = float(endX), startY = endY, toX = point.x, toY = point.y;
  }
  const double dx = double(toX) - double(startX);
  const float dxf = float(dx);
  const float dyf = float(double(toY) - double(startY));
  const double len = std::sqrt(double(dyf) * dyf + double(dxf) * dxf);
  const float lenf = float(len);
  double dirX = dx;
  float dirY = dyf;
  if (len != 0.0) {
    dirX = double(dxf) / double(lenf);
    dirY = float(double(dyf) / double(lenf));
  }
  const float step = float(double(Terrain::metersPerVertex) * double(0.33333334f) * 0.5);
  const float stepX = float(dirX * double(step));
  const double stepYd = double(dirY) * double(step);
  const float stepY = float(stepYd);
  if (std::sqrt(stepYd * double(stepY) + double(stepX) * stepX) == 0.0) return vector_3d{point.x, point.y, 0.0f};

  // vector_2d's operator- (0x00664e40): float fields.
  const float diffX = float(double(startX) - double(toX));
  const float diffY = float(double(startY) - double(toY));
  const float dist = float(std::sqrt(double(diffX) * diffX + double(diffY) * diffY));
  float curX = startX, curY = startY, traveled = 0.0f;
  const auto passable = [&](float x, float y) {
    int32_t tileRow, tileCol, cellRow, cellCol;
    GameMap->worldToMapPos(vector_3d{x, y, 0.0f}, tileRow, tileCol, cellRow, cellCol);
    return passableBit(cellOf(GameMap, tileRow, tileCol).word0, cellRow, cellCol);
  };
  uint32_t open = passable(curX, curY);
  float prevX = curX, prevY = curY;
  while ((outward ? open != 0 : open == 0) && traveled < dist) {
    prevX = curX, prevY = curY;
    curX = float(double(stepX) + double(curX));
    curY = float(double(stepY) + double(curY));
    const double a = double(curX) - double(startX), b = double(curY) - double(startY);
    traveled = float(std::sqrt(b * b + a * a));
    open = passable(curX, curY);
  }
  const double lim = double(Terrain::metersMapSide) * 0.5 - double(Terrain::metersPerVertex);
  if (prevX < -lim) prevX = float(-lim);
  if (prevX > lim) prevX = float(lim);
  if (prevY < -lim) prevY = float(-lim);
  if (prevY > lim) prevY = float(lim);
  const float z = GameMap->getTerrainElevation(vector_3d{prevX, prevY, 0.0f});
  return vector_3d{prevX, prevY, z};
}

// MCX.EXE 2.99.7.2601 @ 0x006b93f0 ?mapTileCellToWorldPos@@YAXJJJJAAVvector_3d@@@Z (mapTileCellToWorldPos)
// A movement cell's middle.
void mapTileCellToWorldPos(int32_t tileRow, int32_t tileCol, int32_t cellRow, int32_t cellCol, vector_3d& pos) {
  pos.z = 0.0f;
  pos.x = float(double(entry(tileColToWorldCoord, MAX_MAP_TILES, tileCol)) +
                double(entry(cellToWorldCoord, 3, cellCol)) + double(HalfMapCell));
  pos.y = float(double(entry(tileRowToWorldCoord, MAX_MAP_TILES, tileRow)) -
                double(entry(cellToWorldCoord, 3, cellRow)) - double(HalfMapCell));
}

// MCX.EXE 2.99.7.2601 @ 0x006b9440 ?mapCellToWorldPos@@YAXJJAAVvector_3d@@@Z (mapCellToWorldPos)
// A movement cell's middle, the cell counted from the map's top left.
void mapCellToWorldPos(int32_t cellRow, int32_t cellCol, vector_3d& pos) {
  pos.x = float(double(HalfMapCell) + double(entry(cellColToWorldCoord, MAX_MAP_CELLS, cellCol)));
  pos.y = float(double(entry(cellRowToWorldCoord, MAX_MAP_CELLS, cellRow)) - double(HalfMapCell));
  pos.z = 0.0f;
}

// MCX.EXE 2.99.7.2601 @ 0x006b9480 ?DebugOpenList@@YAXPAD@Z (DebugOpenList)
// MoveMap's search's open list written to openlist.dbg after a message. Quirk (kept): it lists the queue's first
// numItems nodes from [0], the sentinel, so the last item is left out (docs/pathfinding.md).
void DebugOpenList(char* message) {
  std::string text = message ? message : "";
  char line[512];
  if (MovingObject) {
    snprintf(line, sizeof(line), "MovingObject = %s [%d]\n", moverName(MovingObject), MovingObject->partId);
    text += line;
    if (MovingObject->objectClass == 4) text += "Is an elemental!\n";
  }
  text += "\nOPENLIST INFO\n";
  const int32_t n = openList ? openList->numItems : 0;
  snprintf(line, sizeof(line), "NumItems = %d\n", n);
  text += line;
  for (int32_t i = 0; i < n; i++) {
    // FIX (A): past the queue's list (a count over its size), stops: the original read on.
    if (openList->pqList == nullptr || i > openList->maxItems) break;
    const PQNode& item = openList->pqList[i];
    snprintf(line, sizeof(line), "Item: %04d\n     key: %d\n      id: %d\n     row: %d\n     col: %d\n", i,
             item.key, item.id, item.data[0], item.data[1]);
    text += line;
  }
  writeDebugFile("openlist.dbg", text.c_str());
}

// MCX.EXE 2.99.7.2601 @ 0x006b9b40 ?calcTileTypeFromIndex@@YAJJ@Z (calcTileTypeFromIndex)
// A terrain tile's type from its index in the tile set (the editor's). Never called; preserved.
int32_t calcTileTypeFromIndex(int32_t index) {
  // Types 1 to 0x28 are 79 tiles each.
  for (int32_t t = 1; t <= 0x28; t++)
    if (index < t * 0x4f) return t;
  static const int32_t limits[][2] = {{0xc6e, 0x29}, {0xc84, 0x2a}, {0xc88, 0x2b}, {0xc96, 0x2c}, {0xca4, 0x2d},
                                      {0xcb0, 0x2e}, {0xcbc, 0x2f}, {0xcc8, 0x30}, {0xcd4, 0x31}, {0xce0, 0x32},
                                      {0xcec, 0x33}, {0xcf4, 0x34}, {0xcfc, 0x35}, {0xd15, 0x3a}, {0xd22, 0x36},
                                      {0xd30, 0x38}, {0xd3e, 0x37}};
  for (const auto& l : limits)
    if (index < l[0]) return l[1];
  return index > 0xd65 ? 0 : 2;
}

// MCX.EXE 2.99.7.2601 @ 0x006b9e80 ?calcOverlayTypeFromIndex@@YAJJ@Z (calcOverlayTypeFromIndex)
// An overlay's type from its tile index (the editor's). Never called; preserved.
int32_t calcOverlayTypeFromIndex(int32_t i) {
  if (i == 0x29) return 0;
  if ((0xd01 < i && i < 0xd0a) || (0xe7d < i && i < 0xe82)) return 0x3b;
  if ((0xd09 < i && i < 0xd0e) || (0xd65 < i && i < 0xd6e)) return 0x3e;
  if ((0xd0d < i && i < 0xd12) || (0xd6d < i && i < 0xd76)) return 0x3f;
  if (i < 0xd51 || (0xda7 < i && i < 0xdbc)) return 0x3c;
  if (i < 0xd64 || (0xdbb < i && i < 0xdce)) return 0x3d;
  if (i < 0xd82) return 0x42;
  if (i < 0xd95) return 0x40;
  if (i < 0xda8) return 0x41;
  if (i < 0xdcd) return 0;
  if (i < 0xde1) {
    if (i < 0xdd1) return 1;
    if (i < 0xdd4) return 2;
    return i - 0xdd1;
  }
  if (i < 0xdf4) {
    if (i < 0xde4) return 0x10;
    if (i < 0xde7) return 0x11;
  } else if (0xdf7 < i) {
    if (i < 0xe07) return 0x25;
    if (i < 0xe16) return 0x26;
    if (i < 0xe25) return 0x27;
    if (i < 0xe34) return 0x28;
    if (i < 0xe42) return i - 0xe0b;
    if (i < 0xe51) return 0x37;
    if (i < 0xe60) return 0x38;
    if (i < 0xe6f) return 0x39;
    return i > 0xe7d ? 0 : 0x3a;
  }
  return i - 0xdd5;
}

namespace {
// What follows OverlayIsClosedGate in the exe (0x00794f78): crossesClosedGate's reads for an overlay past 75.
const int8_t afterClosedGate[52] = {0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                    0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
// The overlay tables read with a 7-bit overlay: past 75, the bytes after each table, as the original read them.
int8_t isBridge(uint32_t overlay) {
  return overlay < 76 ? OverlayIsBridge[overlay] : OverlayIsClosedGate[overlay - 76];
}
int8_t isClosedGate(uint32_t overlay) {
  return overlay < 76 ? OverlayIsClosedGate[overlay] : afterClosedGate[overlay - 76];
}

// The map's cell under a path step (map[width * tileRow + tileCol], GameMap's).
MapTile* stepCell(const PathStep& s) { return GameMap ? cellPtr(GameMap, s.tileRow, s.tileCol) : nullptr; }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006ba070 ?spreadState@ScenarioMap@@QAEXJJJ@Z (ScenarioMap::spreadState)
// Marks a movement cell and those around it, depth cells out, as not crossable (an object stood there), saving each
// vertex's word0 first while PreserveMapTiles is set. Quirk (kept): it walks every path of depth steps, 8 ways at
// each, so a cell is visited many times over (docs/pathfinding.md).
void ScenarioMap::spreadState(int32_t cellRow, int32_t cellCol, int32_t radius) {
  if (cellRow < 0 || cellRow >= height * 3 || cellCol < 0 || cellCol >= width * 3 || radius <= 0) return;
  const int32_t tileRow = cellRow / 3, tileCol = cellCol / 3;
  MapTile& cell = map[width * tileRow + tileCol];
  if (PreserveMapTiles && (cell.word0 & 0x2000) == 0) {
    const PreservedTile saved{int16_t(tileRow), int16_t(tileCol), cell.word0};
    // FIX (A): past the 300, the original wrote on over pathMap and the heap after the map; kept apart here.
    if (numPreserved < MAX_PRESERVED_TILES)
      preserved[numPreserved] = saved;
    else
      overflow.push_back(saved);
    cell.word0 |= 0x2000;
    numPreserved++;
  }
  const uint32_t shift = uint32_t(((cellRow - tileRow * 3) * 3 + (cellCol - tileCol * 3)) * 2);
  cell.word0 &= ~(0x4000u << (shift & 31));
  for (int32_t dir = 0; dir < 8; dir++) spreadState(cellRow + rowShift[dir], cellCol + colShift[dir], radius - 1);
}

// MCX.EXE 2.99.7.2601 @ 0x006ba190 ?placeObject@ScenarioMap@@QAEJVvector_3d@@M@Z (ScenarioMap::placeObject)
// An object of the given radius (world units) at a position: its cells marked, radius in movement cells deep, a
// radius of half a cell to one counting as one.
int32_t ScenarioMap::placeObject(vector_3d position, float radius) {
  int32_t row, col;
  worldCoordToMapCell(position, row, col);
  double cells = double(radius) / (double(metersPerWorldUnit) * double(Terrain::metersPerVertexDivMAPCELL_DIM));
  if (cells > 0.5 && cells < 1.0) cells = 1.0;
  spreadState(row, col, crt_ftol(cells));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ba210 ?placeObjects@ScenarioMap@@QAEJPAUObjectQueueNode@@@Z (ScenarioMap::placeObjects)
// Each object in a list that's in use and has a type, placed.
int32_t ScenarioMap::placeObjects(ObjectQueueNode* objects) {
  for (BaseObject* o = objects->head; o != nullptr; o = o->queueNext) {
    if (o->getUseMe() == 0 || o->getObjectType() == nullptr) continue;
    const float radius = o->getObjectType()->extentRadius;
    placeObject(static_cast<GameObject*>(o)->getPosition(), radius);
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ba290 ?placeTerrainObject@ScenarioMap@@QAEXPAVGameObject@@@Z (ScenarioMap::placeTerrainObject)
// Empty in this game.
void ScenarioMap::placeTerrainObject(GameObject* /*object*/) {}

// MCX.EXE 2.99.7.2601 @ 0x006ba2a0 ?placeTerrainObjects@ScenarioMap@@QAEXPAVObjectBlockManager@@@Z (ScenarioMap::placeTerrainObjects)
// Each terrain object of each block made, updated and placed (placeTerrainObject is empty), then each cell's word1
// bits 7 and 8 cleared (a buffer nothing fills, or'd in). Never called; preserved.
void ScenarioMap::placeTerrainObjects(ObjectBlockManager* manager) {
  PacketFile* file = manager->objectFile;
  const uint32_t cells = uint32_t(width * height);
  uint8_t* marks = static_cast<uint8_t*>(systemHeap->malloc(cells));
  memclear(marks, int(cells));
  for (int32_t block = 0; block < Terrain::blocksMapSide * Terrain::blocksMapSide; block++) {
    if (file == nullptr || !file->isOpen()) continue;
    file->seekPacket(block);
    const int32_t size = file->getPacketSize();
    if (size == 0) continue;
    uint8_t* data = static_cast<uint8_t*>(systemHeap->malloc(uint32_t(size)));
    if (data == nullptr) {
      Fatal(0, "Cannot place terrain objects", nullptr);
      continue;  // FIX (A): the original went on through address 0
    }
    std::memset(data, 0xff, size_t(size));
    file->readPacket(block, data);
    for (int32_t i = 0; i < int32_t(uint32_t(size) / 11); i++) {
      const uint8_t* r = data + i * 11;
      int16_t f[5];
      std::memcpy(f, r, 10);
      if (f[0] == -1) continue;
      GameObject* object = createObject(f[0]);
      const vector_2d a{float(int32_t(f[1])), float(int32_t(f[2]))};
      const vector_2d b{float(int32_t(uint16_t(f[3]))), float(int32_t(uint16_t(f[4])))};
      object->setTerrainPosition(a, b);
      object->update();
      placeTerrainObject(object);
      delete object;
    }
    systemHeap->free(data);
  }
  for (uint32_t i = 0; marks != nullptr && map != nullptr && i < cells; i++)
    map[i].word1 = (uint32_t(marks[i] & 0xfe) << 6) | (map[i].word1 & 0xfffffe7f);
  systemHeap->free(marks);
}

// MCX.EXE 2.99.7.2601 @ 0x006ba4c0 ?updateMovingObjects@ScenarioMap@@QAEXXZ (ScenarioMap::updateMovingObjects)
// Every mech placed on the map, the cells it marks saved for restorePreservedMap.
void ScenarioMap::updateMovingObjects() {
  PreserveMapTiles = 1;
  if (clanMechList) placeObjects(clanMechList);  // FIX (A): no lists made, none placed (the original read address 0)
  if (innerSphereMechList) placeObjects(innerSphereMechList);
  PreserveMapTiles = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ba500 ?restorePreservedMap@ScenarioMap@@QAEXXZ (ScenarioMap::restorePreservedMap)
// The saved word0s put back.
void ScenarioMap::restorePreservedMap() {
  for (int32_t i = 0; i < numPreserved; i++) {
    const PreservedTile& p = i < MAX_PRESERVED_TILES ? preserved[i] : overflow[size_t(i - MAX_PRESERVED_TILES)];
    if (MapTile* t = cellPtr(this, p.row, p.col)) t->word0 = p.word0;
  }
  overflow.clear();
  numPreserved = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006baa80 ?getLOS@ScenarioMap@@QAEJVvector_3d@@@Z (ScenarioMap::getLOS)
// Whether the movement cell under a position can be seen across.
int32_t ScenarioMap::getLOS(vector_3d pos) {
  int32_t tileRow, tileCol, cellRow, cellCol;
  worldToMapPos(pos, tileRow, tileCol, cellRow, cellCol);
  return cellBits(cellOf(this, tileRow, tileCol).word0, cellRow, cellCol, 0x8000, 15) != 0;
}

namespace {
// A mine layout's movement cell: mineLayout[layout][cellRow * 3 + cellCol]. FIX (A): 0 outside the table.
uint32_t mineAt(uint32_t layout, int32_t cellRow, int32_t cellCol) {
  const int64_t i = int64_t(layout) * 9 + cellRow * 3 + cellCol;
  return i >= 0 && i < 36 ? uint32_t(int32_t(mineLayout[i / 9][i % 9])) : 0;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006baaf0 ?getInnerSphereMine@ScenarioMap@@QAEKJJJJ@Z (ScenarioMap::getInnerSphereMine)
// Whether the Inner Sphere's mines lie in a movement cell.
uint32_t ScenarioMap::getInnerSphereMine(int32_t row, int32_t col, int32_t cellRow, int32_t cellCol) {
  return mineAt((cellOf(this, row, col).word1 >> 0xb) & 3, cellRow, cellCol);
}

// MCX.EXE 2.99.7.2601 @ 0x006bab30 ?getClanMine@ScenarioMap@@QAEKJJJJ@Z (ScenarioMap::getClanMine)
uint32_t ScenarioMap::getClanMine(int32_t row, int32_t col, int32_t cellRow, int32_t cellCol) {
  return mineAt((cellOf(this, row, col).word1 >> 0xd) & 3, cellRow, cellCol);
}

// MCX.EXE 2.99.7.2601 @ 0x006bab70 ?getLOF@ScenarioMap@@QAEJVvector_3d@@@Z (ScenarioMap::getLOF)
// Whether a shot passes a position: above the ground and over a crossable cell. Never called; preserved.
int32_t ScenarioMap::getLOF(vector_3d pos) {
  if (pos.z < getTerrainElevation(pos)) return 0;
  int32_t tileRow, tileCol, cellRow, cellCol;
  worldToMapPos(pos, tileRow, tileCol, cellRow, cellCol);
  return passableBit(cellOf(this, tileRow, tileCol).word0, cellRow, cellCol) != 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bac10 ?lineOfSight@ScenarioMap@@QAEHVvector_3d@@0@Z (ScenarioMap::lineOfSight)
// Whether every movement cell from one point to another, a third of a cell at a time, can be seen across, with the
// mechs placed on the map meanwhile.
int32_t ScenarioMap::lineOfSight(vector_3d from, vector_3d to) {
  const double dx = double(to.x) - double(from.x);
  float dy = float(double(to.y) - double(from.y));
  const double dz = double(to.z) - double(from.z);
  float dz_ = float(dz);
  const double len = std::sqrt((double(dy) * dy + dz * dz) + dx * dx);
  double dirX = dx;
  if (len != 0.0) {
    dirX = dx / len;
    dy = float(double(dy) / len);
    dz_ = float(double(dz_) / len);
  }
  const float step = float(double(metersPerWorldUnit) * double(Terrain::metersPerVertexDivMAPCELL_DIM) * double(0.33f));
  const float stepX = float(dirX * double(step));
  const float stepY = float(double(dy) * double(step));
  const float stepZ = float(double(dz_) * double(step));
  const float dist = float(magnitude(float(double(from.x) - double(to.x)), float(double(from.y) - double(to.y)),
                                     float(double(from.z) - double(to.z))) *
                           double(metersPerWorldUnit));
  updateMovingObjects();
  const double curX = double(stepX) + double(from.x);
  vector_3d cur{float(curX), float(double(stepY) + double(from.y)), float(double(stepZ) + double(from.z))};
  float rx = float(curX - double(from.x));
  float ry = float(double(cur.y) - double(from.y));
  float rz = float(double(cur.z) - double(from.z));
  double traveled = std::sqrt((double(rz) * rz + double(ry) * ry) + double(rx) * rx) * double(metersPerWorldUnit);
  int32_t clear = 1;
  while (traveled < double(dist)) {
    if (getLOS(cur) == 0) clear = 0;
    cur.x = float(double(cur.x) + double(stepX));
    cur.y = float(double(cur.y) + double(stepY));
    cur.z = float(double(cur.z) + double(stepZ));
    rx = float(double(cur.x) - double(from.x));
    ry = float(double(cur.y) - double(from.y));
    rz = float(double(cur.z) - double(from.z));
    traveled = magnitude(rx, ry, rz) * double(metersPerWorldUnit);
    if (!clear) break;
  }
  restorePreservedMap();
  return clear;
}

// MCX.EXE 2.99.7.2601 @ 0x006bae00 ?lineOfFire@ScenarioMap@@QAEHVvector_3d@@0@Z (ScenarioMap::lineOfFire)
// The same across the map's flat plan, without the mechs.
int32_t ScenarioMap::lineOfFire(vector_3d from, vector_3d to) {
  const double dx = double(to.x) - double(from.x);
  const double dyd = double(to.y) - double(from.y);
  float dy = float(dyd);
  const double len = std::sqrt(dyd * double(dy) + dx * dx);
  double dirX = dx;
  if (len != 0.0) {
    dirX = dx / len;
    dy = float(double(dy) / len);
  }
  const float step = float(double(Terrain::metersPerVertexDivMAPCELL_DIM) * double(0.33f));
  const float stepX = float(dirX * double(step));
  const float stepY = float(double(dy) * double(step));
  const double a = double(from.x) - double(to.x), b = double(from.y) - double(to.y);
  const float dist = float(std::sqrt(a * a + b * b));
  float curX = float(double(stepX) + double(from.x)), curY = float(double(stepY) + double(from.y));
  double rx = double(curX) - double(from.x), ry = double(curY) - double(from.y);
  double traveled = std::sqrt(ry * ry + rx * rx);
  int32_t clear = 1;
  while (traveled < double(dist)) {
    if (getLOS(vector_3d{curX, curY, 0.0f}) == 0) clear = 0;
    curX = float(double(curX) + double(stepX));
    curY = float(double(curY) + double(stepY));
    rx = double(curX) - double(from.x), ry = double(curY) - double(from.y);
    traveled = std::sqrt(ry * ry + rx * rx);
    if (!clear) break;
  }
  return clear;
}

// MCX.EXE 2.99.7.2601 @ 0x006baf30 ?lineOfSensor@ScenarioMap@@QAEXVvector_3d@@0AAJ1@Z (ScenarioMap::lineOfSensor)
// What stands between two points, two movement cells at a time: each vertex passed whose ground is above the line
// (terrainBlocks), and the objects on it and its sensor-blocking mark (objectBlocks).
void ScenarioMap::lineOfSensor(vector_3d from, vector_3d to, int32_t& terrainBlocks, int32_t& objectBlocks) {
  float dX = float(double(to.x) - double(from.x));
  float dY = float(double(to.y) - double(from.y));
  const float dz0 = float(double(to.z) - double(from.z));
  double dZ = dz0;
  const double m = magnitude(dX, dY, dz0);
  if (m != 0.0) {
    dX = float(double(dX) / m);
    dY = float(double(dY) / m);
    dZ = double(dz0) / m;
  }
  const double step = double(metersPerWorldUnit) * double(Terrain::metersPerVertexDivMAPCELL_DIM) * 2.0;
  dX = float(double(dX) * step);
  dY = float(double(dY) * step);
  const float stepZ = float(dZ * step);
  const float dist = float(magnitude(float(double(from.x) - double(to.x)), float(double(from.y) - double(to.y)),
                                     float(double(from.z) - double(to.z))) *
                           double(metersPerWorldUnit));
  updateMovingObjects();
  vector_3d cur{float(double(dX) + double(from.x)), float(double(dY) + double(from.y)),
                float(double(stepZ) + double(from.z))};
  float rx = float(double(cur.x) - double(from.x)), ry = float(double(cur.y) - double(from.y)),
        rz = float(double(cur.z) - double(from.z));
  double traveled = double(float(std::sqrt((double(rz) * rz + double(ry) * ry) + double(rx) * rx) *
                                 double(metersPerWorldUnit)));
  int32_t lastRow, lastCol;
  worldToMapTilePos(from, lastRow, lastCol);
  terrainBlocks = 0;
  objectBlocks = 0;
  while (traveled < double(dist)) {
    int32_t row, col;
    worldToMapTilePos(cur, row, col);
    if (row != lastRow || col != lastCol) {
      if (getTerrainElevation(cur) > cur.z) terrainBlocks++;
      // FIX (A): no object map yet, no objects (the original read address 0).
      if (GameObjectMap) objectBlocks += GameObjectMap->getNumSensorBlockingObjects(row, col);
      objectBlocks += (cellOf(this, row, col).word1 & 0x1000000) == 0x1000000;
      lastRow = row, lastCol = col;
    }
    cur.x = float(double(cur.x) + double(dX));
    cur.y = float(double(cur.y) + double(dY));
    cur.z = float(double(cur.z) + double(stepZ));
    rx = float(double(cur.x) - double(from.x));
    ry = float(double(cur.y) - double(from.y));
    rz = float(double(cur.z) - double(from.z));
    traveled = std::sqrt((double(rz) * rz + double(ry) * ry) + double(rx) * rx) * double(metersPerWorldUnit);
  }
  restorePreservedMap();
}

// MCX.EXE 2.99.7.2601 @ 0x006bb1d0 ?getOverlayWeight@ScenarioMap@@QAEJJJJJPAVMover@@@Z (ScenarioMap::getOverlayWeight)
// What a mover pays to cross a movement cell's overlay, by its weight class; a gate as its side sees it, 20000 for
// one closed to it.
int32_t ScenarioMap::getOverlayWeight(int32_t row, int32_t col, int32_t cellRow, int32_t cellCol, GameObject* mover) {
  int32_t overlay = int32_t(cellOf(this, row, col).word1 & 0x7f);
  if (overlay == 0) return 0;
  const int32_t weightClass = moveHooks.overlayWeightClass ? moveHooks.overlayWeightClass(mover) : 0;
  if (overlay >= 0x43 && overlay <= 0x4a) {
    // FIX (A): a side outside the table (-1, 0 and 1 are in it) counts as closed; the original read past it.
    const int64_t i = (int64_t(mover->getAlignment()) + 1) * 8 + (overlay - 67);
    overlay = i >= 0 && i < 24 ? GateOverlayTable[i / 8][i % 8] : -1;
    if (overlay == -1) return 20000;
  }
  // FIX (A): 0 outside the tables (an overlay past 74, a weight class past 4); the original read past them.
  if (overlay < 0 || overlay >= 75) return 0;
  const int64_t i = int64_t(OverlayWeightIndex[overlay]) + int64_t(weightClass) * 0x2a3 + cellRow * 3 + cellCol;
  return i >= 0 && i < 5 * 0x2a3 ? OverlayWeightTable[i] : 0;
}

// ---- ObjectMap

namespace {
// Each record of a row's list and the row's word stored as the original's (a bad list's loop is cut off).
void storeRow(const ObjectMap* m, int32_t row) {
  if (m->rows == nullptr || row < 0 || row >= m->height) return;
  int32_t n = 0;
  for (const _ObjectPosition* r = m->rows[row]; r != nullptr && n < 0x10000; r = r->next, n++) storeRecord(r);
  storeRows(m);
}

// Links a record into its row's list, sorted by column: before the first at or past its column, else at the end.
void linkRecord(ObjectMap* m, _ObjectPosition* rec, int32_t row) {
  // FIX (A): off the object map's rows, left unlinked; the original wrote past its rows.
  if (m->rows == nullptr || row < 0 || row >= m->height) return;
  _ObjectPosition* node = m->rows[row];
  if (node == nullptr) {
    rec->prev = nullptr;
    rec->next = nullptr;
    m->rows[row] = rec;
    return;
  }
  if (rec->col > node->col) {
    while (node->next != nullptr) {
      _ObjectPosition* next = node->next;
      Assert(node != next, 0, " Bad ObjPosition Next ", nullptr);
      node = next;
      if (node->col >= rec->col) break;
    }
    if (rec->col > node->col) {
      rec->prev = node;
      rec->next = nullptr;
      node->next = rec;
      return;
    }
  }
  rec->next = node;
  rec->prev = node->prev;
  node->prev = rec;
  if (rec->prev == nullptr)
    m->rows[row] = rec;
  else
    rec->prev->next = rec;
}

void unlinkRecord(ObjectMap* m, _ObjectPosition* rec) {
  if (rec->prev)
    rec->prev->next = rec->next;
  else if (m->rows != nullptr && rec->row >= 0 && rec->row < m->height)  // FIX (A): as linkRecord
    m->rows[rec->row] = rec->next;
  if (rec->next) rec->next->prev = rec->prev;
}

void freeRecord(_ObjectPosition* rec) {
  if (rec) heapObjectDelete(systemHeap, rec);
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006bb430 ??2ObjectMap@@SAPAXI@Z (ObjectMap::operator_new)
void* ObjectMap::operator new(size_t size) noexcept { return heapObjectNew(systemHeap, size, 0x10); }

// MCX.EXE 2.99.7.2601 @ 0x006bb450 ??3ObjectMap@@SAXPAX@Z (ObjectMap::operator_delete)
void ObjectMap::operator delete(void* p) { heapObjectDelete(systemHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x006bb470 ?init@ObjectMap@@QAEXPAVScenarioMap@@@Z (ObjectMap::init)
// An empty list for each of the map's rows.
void ObjectMap::init(ScenarioMap* scenarioMap) {
  map = scenarioMap;
  width = scenarioMap->width;
  height = scenarioMap->height;
  // The rows are the original's height * 4 bytes in systemHeap, the pointers beside them (heapObjectNew).
  rows = static_cast<_ObjectPosition**>(heapObjectNew(systemHeap, size_t(height) * sizeof(_ObjectPosition*),
                                                      uint32_t(height) * 4));
  if (rows == nullptr) {
    Fatal(0, "Not enough Memory for ObjectMap", nullptr);
    storeObjectMap(this);
    return;  // FIX (A): the original cleared through address 0
  }
  std::memset(rows, 0, size_t(height) * sizeof(_ObjectPosition*));
  memclear(systemHeap->at(heapObjectAddress(systemHeap, rows)), height * 4);
  storeObjectMap(this);
}

// MCX.EXE 2.99.7.2601 @ 0x006bb4d0 ?addObject@ObjectMap@@QAEXPAVGameObject@@@Z (ObjectMap::addObject)
// An object put in its tile's row list. Quirk (kept): its record's map cell (mapCellRow, mapCellCol) is left as the
// heap had it until updateObject.
void ObjectMap::addObject(GameObject* object) {
  int32_t tileRow, tileCol, cellRow, cellCol;
  GameMap->worldToMapPos(object->getPosition(), tileRow, tileCol, cellRow, cellCol);
  void* block = heapObjectNew(systemHeap, sizeof(_ObjectPosition), 0x24);
  if (block == nullptr) {
    Fatal(0, " No RAM for ObjectPosition ", nullptr);
    return;  // FIX (A): the original wrote through address 0
  }
  uint32_t left[2];
  std::memcpy(left, systemHeap->at(heapObjectAddress(systemHeap, block)) + 0x14, 8);
  _ObjectPosition* rec = new (block) _ObjectPosition;
  rec->object = object;
  rec->row = tileRow, rec->col = tileCol, rec->cellRow = cellRow, rec->cellCol = cellCol;
  rec->mapCellRow = int32_t(left[0]), rec->mapCellCol = int32_t(left[1]);
  rec->prev = rec->next = nullptr;
  object->setObjPosition(rec);
  linkRecord(this, rec, tileRow);
  storeRecord(rec);
  storeRow(this, tileRow);
}

// MCX.EXE 2.99.7.2601 @ 0x006bb5f0 ?updateObject@ObjectMap@@QAEHPAVGameObject@@H@Z (ObjectMap::updateObject)
// An object moved to its tile's row list and its cells recorded; off the map, it's taken off (asserting it isn't a
// mover) and 0 returned.
int32_t ObjectMap::updateObject(GameObject* object, int32_t /*unused*/) {
  int32_t row, col, cellRow, cellCol;
  GameMap->worldToMapPos(object->getPosition(), row, col, cellRow, cellCol);
  // FIX (A): no type, 0; the original read address 4.
  const int32_t typeId = object->getObjectType() ? object->getObjectType()->objTypeNum : 0;
  char text[0x400];
  snprintf(text, sizeof(text), "Bad Cell - Object: %d   Positionx: %s   Positiony: %s\t CRow: %d   CCol: %d", typeId,
           crtFixed(object->getPosition().x, 6).c_str(), crtFixed(object->getPosition().y, 6).c_str(), cellRow,
           cellCol);
  Assert(cellRow >= 0 && cellRow <= 2, uint32_t(cellRow), text, nullptr);
  Assert(cellCol >= 0 && cellCol <= 2, uint32_t(cellCol), text, nullptr);
  if (row <= -1 || row >= GameMap->height || col <= -1 || col >= GameMap->width) {
    snprintf(text, sizeof(text), "Object: %d   Positionx: %s   Positiony: %s\t TRow: %d   TCol: %d", typeId,
             crtFixed(object->getPosition().x, 6).c_str(), crtFixed(object->getPosition().y, 6).c_str(), row, col);
    const int32_t c = object->objectClass;
    Assert(!(c == 2 || c == 3 || c == 4 || c == 8), 0, text, nullptr);
    removeObject(object);
    return 0;
  }
  Assert(row >= 0 && row < height, 0, " Object moved off map ", nullptr);
  Assert(col >= 0 && col < width, 0, " Object moved off map ", nullptr);
  _ObjectPosition* rec = object->getObjPosition();
  if (rec == nullptr) return 1;  // FIX (A): never added; the original wrote through address 0
  if (rec->row != row || rec->col != col) {
    const int32_t oldRow = rec->row;
    unlinkRecord(this, rec);
    rec->row = row;
    rec->col = col;
    linkRecord(this, rec, row);
    storeRow(this, oldRow);
  }
  rec->cellRow = cellRow;
  rec->cellCol = cellCol;
  rec->mapCellRow = tileMul(row) + cellRow;
  rec->mapCellCol = tileMul(col) + cellCol;
  storeRecord(rec);
  storeRow(this, row);
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006bb900 ?removeObject@ObjectMap@@QAEXPAVGameObject@@@Z (ObjectMap::removeObject)
void ObjectMap::removeObject(GameObject* object) {
  _ObjectPosition* rec = object->getObjPosition();
  if (rec) {
    unlinkRecord(this, rec);
    const int32_t row = rec->row;
    freeRecord(rec);
    storeRow(this, row);
  }
  object->setObjPosition(nullptr);
}

// MCX.EXE 2.99.7.2601 @ 0x006bb960 ?getNumObjects@ObjectMap@@QAEJJJ@Z (ObjectMap::getNumObjects)
// How many objects stand on a tile. Quirk (kept): it reads GameObjectMap, whichever map it's called on. Never
// called; preserved.
int32_t ObjectMap::getNumObjects(int32_t row, int32_t col) {
  ObjectMap* m = GameObjectMap;
  // FIX (A): no row there, none; the original read past its rows.
  if (m == nullptr || m->rows == nullptr || row < 0 || row >= m->height) return 0;
  const _ObjectPosition* r = m->rows[row];
  while (r != nullptr && r->col < col) r = r->next;
  int32_t n = 0;
  for (; r != nullptr && r->col < col + 1; r = r->next)
    if (r->object != nullptr) n++;
  return n;
}

// MCX.EXE 2.99.7.2601 @ 0x006bb9b0 ?getNumSensorBlockingObjects@ObjectMap@@QAEJJJ@Z (ObjectMap::getNumSensorBlockingObjects)
// How many objects on a tile block sensors: all but class 0x15. Quirk (kept): GameObjectMap's, as getNumObjects.
int32_t ObjectMap::getNumSensorBlockingObjects(int32_t row, int32_t col) {
  ObjectMap* m = GameObjectMap;
  if (m == nullptr || m->rows == nullptr || row < 0 || row >= m->height) return 0;  // FIX (A): as getNumObjects
  const _ObjectPosition* r = m->rows[row];
  while (r != nullptr && r->col < col) r = r->next;
  int32_t n = 0;
  for (; r != nullptr && r->col < col + 1; r = r->next)
    if (r->object != nullptr && r->object->objectClass != 0x15) n++;
  return n;
}

// MCX.EXE 2.99.7.2601 @ 0x006bba10 ?freeObjectList@@YAXPAU_ObjectPosition@@@Z (freeObjectList)
// A row's records freed from its end back, each object told it's off the map.
void freeObjectList(_ObjectPosition* list) {
  if (list == nullptr) return;
  freeObjectList(list->next);
  if (list->object) list->object->setObjPosition(nullptr);
  freeRecord(list);
}

// MCX.EXE 2.99.7.2601 @ 0x006bba50 ?destroy@ObjectMap@@QAEXXZ (ObjectMap::destroy)
void ObjectMap::destroy() {
  for (int32_t i = 0; rows != nullptr && i < height; i++) {
    if (rows[i]) {
      freeObjectList(rows[i]);
      rows[i] = nullptr;
    }
  }
  storeRows(this);
  if (rows) heapObjectDelete(systemHeap, rows);
  rows = nullptr;
  storeObjectMap(this);
}

// ---- MoveChunk

// MCX.EXE 2.99.7.2601 @ 0x006bbaa0 ?DebugMoveChunk@@YAXPAVMover@@PAVMoveChunk@@1@Z (DebugMoveChunk)
// A mover and one or two chunks written to mvchunk.dbg, the text left in ChunkDebugMsg for the error screen.
void DebugMoveChunk(GameObject* mover, MoveChunk* chunk1, MoveChunk* chunk2) {
  // FIX (A): each line cut at its 0x200 (snprintf); the original's sprintf ran on over its stack (a longer name).
  char line[0x200];
  ChunkDebugMsg[0] = '\0';
  if (mover) {
    snprintf(line, sizeof(line), "Mover = %s (%d)\n", moverName(mover), mover->partId);
    appendChunkMsg(line);
    const vector_3d p = mover->getPosition();
    snprintf(line, sizeof(line), "Mover World Pos = (%s, %s, %s)\n", crtFixed(p.x, 4).c_str(),
             crtFixed(p.y, 4).c_str(), crtFixed(p.z, 4).c_str());
    appendChunkMsg(line);
    const _ObjectPosition* at = mover->getObjPosition();
    _ObjectPosition none;  // FIX (A): off the object map, zeros; the original read address 0
    if (at == nullptr) at = &none;
    snprintf(line, sizeof(line), "Mover Obj Pos = [%d, %d, %d, %d]\n", at->row, at->col, at->cellRow, at->cellCol);
    appendChunkMsg(line);
    if (mover->getPilot() == nullptr) appendChunkMsg("NULL pilot!\n");
    vector_3d goal{};
    if (mover->objectClass == 2 && moveHooks.mechJumpGoal && moveHooks.mechJumpGoal(mover, goal)) {
      int32_t tileRow, tileCol, cellRow, cellCol;
      worldCoordToMapCoord(goal, tileRow, tileCol, cellRow, cellCol);
      snprintf(line, sizeof(line), "Jumping to [%d, %d, %d, %d]\n", tileRow, tileCol, cellRow, cellCol);
      appendChunkMsg(line);
    }
    appendChunkMsg("\n");
  }
  MoveChunk* chunks[2] = {chunk1, chunk2};
  for (int32_t k = 0; k < 2; k++) {
    const MoveChunk* c = chunks[k];
    if (c == nullptr) continue;
    appendChunkMsg(k == 0 ? "CHUNK1\n" : "\nCHUNK2\n");
    for (int32_t i = 0; i < 4; i++) {
      snprintf(line, sizeof(line), "stepPos[%d] = (%d, %d, %d, %d)\n", i, c->stepCoords[i][0], c->stepCoords[i][1],
               c->stepCoords[i][2], c->stepCoords[i][3]);
      appendChunkMsg(line);
    }
    snprintf(line, sizeof(line), "stepRelPos = %d, %d, %d\n", c->stepRelation[0], c->stepRelation[1],
             c->stepRelation[2]);
    appendChunkMsg(line);
    snprintf(line, sizeof(line), "numSteps = %d\n", c->numSteps);
    appendChunkMsg(line);
    snprintf(line, sizeof(line), "run = %c\n", c->run != 0 ? 'T' : 'F');
    appendChunkMsg(line);
  }
  writeDebugFile("mvchunk.dbg", ChunkDebugMsg);
  ExceptionGameMsg = ChunkDebugMsg;
}

// MCX.EXE 2.99.7.2601 @ 0x006bc060 ??2MoveChunk@@SAPAXI@Z (MoveChunk::operator_new)
// From systemHeap once it's made, else the C library. The chunk is laid out as the original's, in the block.
void* MoveChunk::operator new(size_t size) noexcept {
  return systemHeap ? systemHeap->malloc(uint32_t(size)) : std::malloc(size);
}

// MCX.EXE 2.99.7.2601 @ 0x006bc090 ??3MoveChunk@@SAXPAX@Z (MoveChunk::operator_delete)
void MoveChunk::operator delete(void* p) {
  if (systemHeap)
    systemHeap->free(p);
  else
    std::free(p);
}

// MCX.EXE 2.99.7.2601 @ 0x0065b5b0 ?init@MoveChunk@@QAEXXZ (MoveChunk::init)
void MoveChunk::init() {
  stepCoords[0][0] = -1;
  stepCoords[0][1] = -1;
  numSteps = 0;
  run = 0;
  data = 0;
}

namespace {
// A chunk's step i from a path's step.
void setChunkStep(MoveChunk* c, int32_t i, const PathStep& s) {
  c->stepCoords[i][0] = s.tileRow, c->stepCoords[i][1] = s.tileCol;
  c->stepCoords[i][2] = s.cellRow, c->stepCoords[i][3] = s.cellCol;
  if (i == 1)
    c->stepRelation[0] = cellDirToCell(c->stepCoords[0][0], c->stepCoords[0][1], c->stepCoords[0][2],
                                       c->stepCoords[0][3], c->stepCoords[1][0], c->stepCoords[1][1],
                                       c->stepCoords[1][2], c->stepCoords[1][3]);
  else
    c->stepRelation[i - 1] = s.direction;
}

// A mover's spot on the object map as a chunk's first step, and nothing after it.
void startAtMover(MoveChunk* c, GameObject* mover) {
  const _ObjectPosition* at = mover->getObjPosition();
  _ObjectPosition none;  // FIX (A): off the object map, zeros; the original read address 0
  if (at == nullptr) at = &none;
  c->stepCoords[0][0] = at->row, c->stepCoords[0][1] = at->col;
  c->stepCoords[0][2] = at->cellRow, c->stepCoords[0][3] = at->cellCol;
  c->stepRelation[0] = c->stepRelation[1] = c->stepRelation[2] = 0;
  c->numSteps = 1;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006bc0c0 ?build@MoveChunk@@QAEXPAVMover@@PAVMovePath@@1@Z (MoveChunk::build)
// The next steps a mover sends: where it stands (or, when not next to its path's current step, that step), then up
// to 3 of its path's steps, and when the path ends there and path2 is the next part of the route, path2's first.
void MoveChunk::build(GameObject* mover, MovePath* path1, MovePath* path2) {
  startAtMover(this, mover);
  if (path1 != nullptr && path1->numSteps > 0) {
    const int32_t total = path1->numSteps;
    int32_t reachedEnd = 1;
    if (path1->curStep < total) {
      const int32_t cur = path1->curStep;
      const PathStep s = stepOf(path1, cur);
      const bool same = stepCoords[0][0] == s.tileRow && stepCoords[0][1] == s.tileCol &&
                        stepCoords[0][2] == s.cellRow && stepCoords[0][3] == s.cellCol;
      int32_t from = cur, count;
      if (same || cellDirToCell(stepCoords[0][0], stepCoords[0][1], stepCoords[0][2], stepCoords[0][3], s.tileRow,
                                s.tileCol, s.cellRow, s.cellCol) == -2) {
        stepCoords[0][0] = s.tileRow, stepCoords[0][1] = s.tileCol;
        stepCoords[0][2] = s.cellRow, stepCoords[0][3] = s.cellCol;
        from = cur + 1;
      }
      count = total - from;
      reachedEnd = count < 3;
      if (count >= 3) count = 3;
      numSteps = count;
      for (int32_t i = 0; i < numSteps; i++) setChunkStep(this, i + 1, stepOf(path1, from + i));
      numSteps++;
    }
    const bool continues = path2 != nullptr && path1->globalStep > -1 && path2->globalStep == path1->globalStep + 1;
    if (reachedEnd && continues && path2->numStepsWhenNotPaused > 0 && numSteps < 4) {
      int32_t n = 4 - numSteps;
      if (path2->numSteps < n) n = path2->numSteps;
      int32_t i = numSteps;
      for (int32_t k = 0; k < n; k++, i++) {
        Assert(i <= 3, uint32_t(i), " MoveChunk.build: path2 and bad curStep > MOVECHUNK_NUM_STEPS ", nullptr);
        if (i > 3) break;  // FIX (A): past the 4 steps; the original wrote on over the relations
        setChunkStep(this, i, stepOf(path2, k));
      }
      numSteps += n;
      Assert(numSteps <= 4, uint32_t(i), " MoveChunk.build: path2 and bad curStep > MOVECHUNK_NUM_STEPS ", nullptr);
    }
  }
  if (numSteps < 1 || numSteps > 4) startAtMover(this, mover);
  MechWarrior* pilot = mover->getPilot();
  // FIX (A): no pilot, no run; the original read address 0.
  run = moveHooks.pilotMoveRun && pilot ? moveHooks.pilotMoveRun(pilot) : 0;
  if (run != 0 && mover->objectClass == 2) run = !(moveHooks.mechCantRun && moveHooks.mechCantRun(mover));
  data = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bc5f0 ?build@MoveChunk@@QAEXPAVMover@@Vvector_3d@@@Z (MoveChunk::build)
// A chunk of the one cell at a position (a jump's). Never called; preserved.
void MoveChunk::build(GameObject* /*mover*/, vector_3d jumpGoal) {
  worldCoordToMapCoord(jumpGoal, stepCoords[0][0], stepCoords[0][1], stepCoords[0][2], stepCoords[0][3]);
  stepRelation[0] = stepRelation[1] = stepRelation[2] = 0;
  numSteps = 1;
  run = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bc660 ?pack@MoveChunk@@QAEXPAVMover@@@Z (MoveChunk::pack)
// The chunk in a word: from the top, the first step's map cell row (10 bits) and column (10), numSteps - 1 (2), run
// (1), then the 3 directions (3 bits each). Quirk (kept): a direction of -2 (not next to the step before) isn't
// masked and spills into the bits above it (docs/pathfinding.md).
void MoveChunk::pack(GameObject* mover) {
  uint32_t d = (uint32_t(tileMul(stepCoords[0][1]) + stepCoords[0][3]) << 3) |
               (uint32_t(tileMul(stepCoords[0][0]) + stepCoords[0][2]) << 13) | uint32_t(numSteps * 2 - 2);
  if (run) d |= 1;
  d = (d << 3) | uint32_t(stepRelation[0]);
  d = (d << 3) | uint32_t(stepRelation[1]);
  d = (d << 3) | uint32_t(stepRelation[2]);
  data = d;
  if (numSteps < 1 || numSteps > 4) {
    DebugMoveChunk(mover, this, nullptr);
    char text[0x400];
    snprintf(text, sizeof(text), " MoveChunk.pack: bad numSteps %d (save mvchunk.dbg file) ", numSteps);
    Assert(0, uint32_t(numSteps), text, nullptr);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bc710 ?unpack@MoveChunk@@QAEXPAVMover@@@Z (MoveChunk::unpack)
// The word back into steps, each after the first its neighbor in its direction (adjCellTable); MoveChunkUnpackErr
// says what was wrong (1 numSteps, 2 a step past 3, 3 a direction past 7).
void MoveChunk::unpack(GameObject* mover) {
  MoveChunkUnpackErr = 0;
  const uint32_t d = data;
  stepRelation[2] = int32_t(d & 7);
  stepRelation[1] = int32_t((d >> 3) & 7);
  stepRelation[0] = int32_t((d >> 6) & 7);
  run = int32_t((d >> 9) & 1);
  numSteps = int32_t((d >> 10) & 3) + 1;
  const int32_t colCell = int32_t((d >> 12) & 0x3ff);
  stepCoords[0][1] = colCell / 3;
  stepCoords[0][3] = colCell - tileMul(colCell / 3);
  data = d >> 22;
  const int32_t rowCell = int32_t(data & 0x3ff);
  stepCoords[0][0] = rowCell / 3;
  stepCoords[0][2] = rowCell - tileMul(rowCell / 3);
  if (numSteps < 1 || numSteps > 4) {
    MoveChunkUnpackErr = 1;
    return;
  }
  for (int32_t k = 0; k < numSteps - 1; k++) {
    if (k < 0 || k > 2) {
      MoveChunkUnpackErr = 2;
      return;
    }
    const int32_t rel = stepRelation[k];
    if (rel < 0 || rel > 7) {
      MoveChunkUnpackErr = 3;
      return;
    }
    const int32_t* a = adjCellTable[stepCoords[k][2] * 3 + stepCoords[k][3]][rel];
    stepCoords[k + 1][0] = stepCoords[k][0] + a[0];
    stepCoords[k + 1][1] = stepCoords[k][1] + a[1];
    stepCoords[k + 1][2] = a[2];
    stepCoords[k + 1][3] = a[3];
  }
  if (numSteps < 1 || numSteps > 4) {
    DebugMoveChunk(mover, this, nullptr);
    char text[0x400];
    snprintf(text, sizeof(text), " MoveChunk.unpack: bad numSteps %d (save mvchunk.dbg file) ", numSteps);
    Assert(0, uint32_t(numSteps), text, nullptr);
  }
}

namespace {
// A chunk's word at a byte offset as the original reads it. FIX (A): past the chunk's 0x58 bytes, 0 (the original
// read the memory after it).
int32_t chunkWord(const MoveChunk* c, int64_t offset) {
  if (offset < 0 || offset + 4 > int64_t(sizeof(MoveChunk))) return 0;
  int32_t w;
  std::memcpy(&w, reinterpret_cast<const uint8_t*>(c) + offset, 4);
  return w;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006bc8d0 ?equalTo@MoveChunk@@QAEHPAVMover@@PAV1@@Z (MoveChunk::equalTo)
// Whether two chunks are the same; when not, both written out (DebugMoveChunk).
int32_t MoveChunk::equalTo(GameObject* mover, MoveChunk* chunk) {
  if (numSteps != chunk->numSteps || run != chunk->run) {
    DebugMoveChunk(mover, this, chunk);
    return 0;
  }
  for (int32_t i = 0; i < numSteps; i++)
    for (int32_t j = 0; j < 4; j++)
      if (chunkWord(this, i * 16 + j * 4) != chunkWord(chunk, i * 16 + j * 4)) {
        DebugMoveChunk(mover, this, chunk);
        return 0;
      }
  for (int32_t i = 0; i < numSteps - 1; i++)
    if (chunkWord(this, 0x40 + i * 4) != chunkWord(chunk, 0x40 + i * 4)) {
      DebugMoveChunk(mover, this, chunk);
      return 0;
    }
  return 1;
}

// ---- MovePath

// MCX.EXE 2.99.7.2601 @ 0x006bc9b0 ??2MovePath@@SAPAXI@Z (MovePath::operator_new)
// As MoveChunk's: the path is laid out as the original's, in the block.
void* MovePath::operator new(size_t size) noexcept {
  return systemHeap ? systemHeap->malloc(uint32_t(size)) : std::malloc(size);
}

// MCX.EXE 2.99.7.2601 @ 0x006bc9e0 ??3MovePath@@SAXPAX@Z (MovePath::operator_delete)
void MovePath::operator delete(void* p) {
  if (systemHeap)
    systemHeap->free(p);
  else
    std::free(p);
}

// MCX.EXE 2.99.7.2601 @ 0x006bca10 ?init@MovePath@@QAEJJ@Z (MovePath::init)
// The step counts set; the new most steps any path was made for, or -1.
int32_t MovePath::init(int32_t steps) {
  numSteps = steps;
  numStepsWhenNotPaused = steps;
  if (MaxMovePathSteps < steps) {
    MaxMovePathSteps = steps;
    return steps;
  }
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006bca40 ?clear@MovePath@@QAEXXZ (MovePath::clear)
void MovePath::clear() {
  if (numSteps > 0) unmark();
  goal = vector_3d{0.0f, 0.0f, 0.0f};
  numSteps = 0;
  numStepsWhenNotPaused = 0;
  curStep = 0;
  cost = 0;
  marked = 0;
  globalStep = -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006bca80 ?destroy@MovePath@@QAEXXZ (MovePath::destroy)
void MovePath::destroy() { numSteps = 0; }

// MCX.EXE 2.99.7.2601 @ 0x006bca90 ?getDistanceLeft@MovePath@@QAEMVvector_3d@@J@Z (MovePath::getDistanceLeft)
// The distance from a position to a step (-1: the current one), in meters, plus that step's distance to the goal.
float MovePath::getDistanceLeft(vector_3d position, int32_t step) {
  if (step == -1) step = curStep;
  const PathStep s = stepOf(this, step);
  const double a = double(position.x) - double(s.destination.x);
  const double b = double(position.y) - double(s.destination.y);
  const float c = float(double(position.z) - double(s.destination.z));
  const double len = std::sqrt((b * b + double(c) * c) + a * a);
  return float(len * double(metersPerWorldUnit) + double(s.distanceToGoal));
}

namespace {
// The path-count byte under a step. FIX (A): off the map's memory, none (the original wrote past pathMap).
uint8_t* pathCount(const PathStep& s) {
  if (GameMap == nullptr || GameMap->pathMap == nullptr) return nullptr;
  const int64_t i = int64_t(GameMap->width) * s.tileRow + s.tileCol;
  return i >= 0 && i < int64_t(GameMap->width) * GameMap->height ? &GameMap->pathMap[i] : nullptr;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006bcaf0 ?mark@MovePath@@QAEXXZ (MovePath::mark)
// Each step's vertex counted in GameMap's pathMap. Never called; preserved.
void MovePath::mark() {
  if (marked) return;
  for (int32_t i = 0; i < numSteps; i++) {
    if (uint8_t* p = pathCount(stepOf(this, i))) ++*p;
    Assert(1, 0, " Negative pathMap Count ", nullptr);
  }
  marked = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006bcb70 ?unmark@MovePath@@QAEXXZ (MovePath::unmark)
void MovePath::unmark() {
  if (!marked) return;
  for (int32_t i = 0; i < numSteps; i++) {
    if (uint8_t* p = pathCount(stepOf(this, i))) --*p;
    Assert(1, 0, " Negative pathMap Count ", nullptr);
  }
  marked = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bcbf0 ?lock@MovePath@@QAEXJJK@Z (MovePath::lock)
// Sets each step's path-locked bit (word1 bit 15 + its cell) to setting, range steps from start (-1: the current
// one). Quirk (kept): setting is shifted in whole, so a value over 1 sets the bits above too. Never called;
// preserved.
void MovePath::lock(int32_t start, int32_t range, uint32_t setting) {
  const int32_t end = runEnd(this, start, range);
  for (int32_t i = start; i < end; i++) {
    const PathStep s = stepOf(this, i);
    MapTile* t = stepCell(s);
    if (t == nullptr) continue;  // FIX (A): off the map's memory, nothing written
    const uint32_t k = uint32_t(s.cellRow * 3 + s.cellCol);
    t->word1 = (setting << ((k + 15) & 31)) | (t->word1 & ~(0x8000u << (k & 31)));
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bcc90 ?isLocked@MovePath@@QAEHJJPAH@Z (MovePath::isLocked)
// Whether any of range steps from start (-1: the current one) is locked; reachedEnd set when the run went to the
// path's end.
int32_t MovePath::isLocked(int32_t start, int32_t range, int32_t* reachedEnd) {
  if (start == -1) start = curStep;
  int32_t end = start + range;
  if (reachedEnd) *reachedEnd = 0;
  if (end >= numStepsWhenNotPaused) {
    if (reachedEnd) *reachedEnd = 1;
    end = numStepsWhenNotPaused;
  }
  for (int32_t i = start; i < end; i++) {
    const PathStep s = stepOf(this, i);
    const MapTile* t = stepCell(s);
    const uint32_t k = uint32_t(s.cellRow * 3 + s.cellCol);
    if ((((t ? t->word1 : 0) & (0x8000u << (k & 31))) >> ((k + 15) & 31)) != 0) return 1;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bcd40 ?isBlocked@MovePath@@QAEHJJPAH@Z (MovePath::isBlocked)
// Whether any of the steps can't be crossed now (an object spread over it), as isLocked.
int32_t MovePath::isBlocked(int32_t start, int32_t range, int32_t* reachedEnd) {
  if (start == -1) start = curStep;
  int32_t end = start + range;
  if (reachedEnd) *reachedEnd = 0;
  if (end >= numStepsWhenNotPaused) {
    if (reachedEnd) *reachedEnd = 1;
    end = numStepsWhenNotPaused;
  }
  for (int32_t i = start; i < end; i++) {
    const PathStep s = stepOf(this, i);
    const MapTile* t = stepCell(s);
    if (passableBit(t ? t->word0 : 0, s.cellRow, s.cellCol) == 0) return 1;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bce00 ?crossesBridge@MovePath@@QAEJJJ@Z (MovePath::crossesBridge)
// The long-range map's area of the first bridge among range steps from start (-1: the current one), or -1.
int32_t MovePath::crossesBridge(int32_t start, int32_t range) {
  const int32_t end = runEnd(this, start, range);
  for (int32_t i = start; i < end; i++) {
    const PathStep s = stepOf(this, i);
    const MapTile* t = stepCell(s);
    if (!isBridge((t ? t->word1 : 0) & 0x7f)) continue;
    GlobalMap* g = GlobalMoveMap;
    if (g == nullptr) return -1;  // FIX (A): no long-range map, no area (the original read address 0)
    const int64_t at = int64_t(g->width) * s.tileRow + s.tileCol;
    // FIX (A): outside the long-range map, no area; the original read past it.
    if (at < 0 || at >= int64_t(g->width) * g->height) return -1;
    if (g->areaMapSmall) {
      const int32_t area = g->areaMapSmall[at];
      return area != 0xff ? area : -1;
    }
    if (g->areaMap == nullptr) return -1;
    const int32_t area = g->areaMap[at];
    return area >= 0 ? area : -1;
  }
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006bcee0 ?crossesTile@MovePath@@QAEJJJJJ@Z (MovePath::crossesTile)
// The first of the steps on a vertex, or -1. Never called; preserved.
int32_t MovePath::crossesTile(int32_t start, int32_t range, int32_t tileRow, int32_t tileCol) {
  const int32_t end = runEnd(this, start, range);
  for (int32_t i = start; i < end; i++) {
    const PathStep s = stepOf(this, i);
    if (s.tileRow == tileRow && s.tileCol == tileCol) return i;
  }
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006bcf40 ?crossesClosedClanGate@MovePath@@QAEJJJ@Z (MovePath::crossesClosedClanGate)
// Never called; preserved.
int32_t MovePath::crossesClosedClanGate(int32_t /*start*/, int32_t /*range*/) { return -1; }

// MCX.EXE 2.99.7.2601 @ 0x006bcf50 ?crossesClosedISGate@MovePath@@QAEJJJ@Z (MovePath::crossesClosedISGate)
// Never called; preserved.
int32_t MovePath::crossesClosedISGate(int32_t /*start*/, int32_t /*range*/) { return -1; }

// MCX.EXE 2.99.7.2601 @ 0x006bcf60 ?crossesClosedGate@MovePath@@QAEJJJ@Z (MovePath::crossesClosedGate)
// The first of the steps on a closed gate, or -1.
int32_t MovePath::crossesClosedGate(int32_t start, int32_t range) {
  const int32_t end = runEnd(this, start, range);
  for (int32_t i = start; i < end; i++) {
    const MapTile* t = stepCell(stepOf(this, i));
    if (isClosedGate((t ? t->word1 : 0) & 0x7f)) return i;
  }
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006bcfd0 ?setMoveChunk@MovePath@@QAEXPAVMoveChunk@@@Z (MovePath::setMoveChunk)
// The path made from a chunk another machine sent: its steps' cells, each with its middle, the goal the last.
// Quirk (kept): with no steps, the goal is read from the path's own counts (zeros).
void MovePath::setMoveChunk(MoveChunk* chunk) {
  const int32_t n = chunk->numSteps;
  for (int32_t i = 0; i < n; i++) {
    PathStep s = stepOf(this, i);
    s.tileRow = int16_t(chunkWord(chunk, i * 16));
    s.tileCol = int16_t(chunkWord(chunk, i * 16 + 4));
    s.cellRow = int16_t(chunkWord(chunk, i * 16 + 8));
    s.cellCol = int16_t(chunkWord(chunk, i * 16 + 12));
    s.destination.x = float(double(entry(cellToWorldCoord, 3, s.cellCol)) +
                            double(entry(tileColToWorldCoord, MAX_MAP_TILES, s.tileCol)) + double(HalfMapCell));
    s.destination.y = float(double(entry(tileRowToWorldCoord, MAX_MAP_TILES, s.tileRow)) -
                            double(entry(cellToWorldCoord, 3, s.cellRow)) - double(HalfMapCell));
    s.distanceToGoal = 0.0f;
    s.destination.z = 0.0f;
    s.direction = 0;
    if (i < MAX_STEPS_PER_MOVEPATH) stepList[i] = s;  // FIX (A): past the 200, not written (past the path)
  }
  numStepsWhenNotPaused = n;
  numSteps = n;
  curStep = 0;
  const PathStep last = stepOf(this, n - 1);
  goal = last.destination;
  target = vector_3d{0.0f, 0.0f, 0.0f};
  marked = 0;
  cost = -1;
  globalStep = -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006bd0d0 ?getMoveChunk@MovePath@@QAEXPAVMoveChunk@@JJH@Z (MovePath::getMoveChunk)
// Empty in this game. Never called; preserved.
void MovePath::getMoveChunk(MoveChunk* /*chunk*/, int32_t /*start*/, int32_t /*range*/, int32_t /*run*/) {}

// MCX.EXE 2.99.7.2601 @ 0x006c39b0 ?setDestination@MovePath@@QAEXJVvector_3d@@@Z (MovePath::setDestination)
void MovePath::setDestination(int32_t step, vector_3d destination) {
  const int64_t at = 0x34 + int64_t(step) * 0x1c;
  // FIX (A): outside the path, nothing written; the original wrote past it.
  if (at >= 0 && at + 12 <= int64_t(sizeof(MovePath)))
    std::memcpy(reinterpret_cast<uint8_t*>(this) + at, &destination, 12);
}

// ---- MovePathManager

// MCX.EXE 2.99.7.2601 @ 0x006bd0e0 ??2MovePathManager@@SAPAXI@Z (MovePathManager::operator_new)
void* MovePathManager::operator new(size_t size) noexcept { return heapObjectNew(systemHeap, size, 0x2a3c); }

// MCX.EXE 2.99.7.2601 @ 0x006bd100 ??3MovePathManager@@SAXPAX@Z (MovePathManager::operator_delete)
void MovePathManager::operator delete(void* p) { heapObjectDelete(systemHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x006bd120 ?init@MovePathManager@@QAEJXZ (MovePathManager::init)
// Every record free, in order; the rest of each record left as the heap had it.
int32_t MovePathManager::init() {
  // The fields init leaves, as the block holds them.
  if (systemHeap) {
    const uint8_t* block = systemHeap->at(heapObjectAddress(systemHeap, this));
    for (int32_t i = 0; i < MAX_PATH_REQUESTS; i++) {
      const uint8_t* r = block + i * 0x24;
      std::memcpy(&pool[i].priority, r, 4);
      std::memcpy(&pool[i].field10, r + 0x10, 4);
      std::memcpy(&pool[i].field14, r + 0x14, 4);
      std::memcpy(&pool[i].initPos, r + 0x18, 4);
    }
  }
  for (int32_t i = 0; i < MAX_PATH_REQUESTS; i++) {
    pool[i].pilot = nullptr;
    pool[i].selectionIndex = 0;
    pool[i].moveParams = 0;
    pool[i].prev = i > 0 ? &pool[i - 1] : nullptr;
    pool[i].next = i < MAX_PATH_REQUESTS - 1 ? &pool[i + 1] : nullptr;
  }
  queueFront = nullptr;
  queueEnd = nullptr;
  NumPathsInQueue = 0;
  freeList = &pool[0];
  storeManager(this);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bd180 ?destroy@MovePathManager@@QAEXXZ (MovePathManager::destroy)
void MovePathManager::destroy() {}

// MCX.EXE 2.99.7.2601 @ 0x006bd190 ?remove@MovePathManager@@QAEXPAU_PathQueueRec@@@Z (MovePathManager::remove)
// A request taken out of the queue and put at the free list's head.
void MovePathManager::remove(_PathQueueRec* rec) {
  _PathQueueRec* prev = rec->prev;
  _PathQueueRec* next = rec->next;
  if (prev)
    prev->next = next;
  else
    queueFront = next;
  if (next)
    next->prev = prev;
  else
    queueEnd = prev;
  rec->prev = nullptr;
  rec->next = freeList;
  freeList = rec;
  NumPathsInQueue--;
  storeManager(this);
}

// MCX.EXE 2.99.7.2601 @ 0x006bd1f0 ?remove@MovePathManager@@QAEPAU_PathQueueRec@@PAVMechWarrior@@@Z (MovePathManager::remove)
// A pilot's waiting request taken out, or none.
_PathQueueRec* MovePathManager::remove(MechWarrior* pilot) {
  _PathQueueRec* rec = moveHooks.pilotPathRequest ? moveHooks.pilotPathRequest(pilot) : nullptr;
  if (rec == nullptr) return nullptr;
  remove(rec);
  if (moveHooks.setPilotPathRequest) moveHooks.setPilotPathRequest(pilot, nullptr);
  return rec;
}

// MCX.EXE 2.99.7.2601 @ 0x006bd230 ?request@MovePathManager@@QAEXPAVMechWarrior@@JKMJ@Z (MovePathManager::request)
// A pilot's path asked for, queued by priority, highest first. Quirk (kept): among equal priorities the newest
// goes first (docs/pathfinding.md).
void MovePathManager::request(MechWarrior* pilot, int32_t selectionIndex, uint32_t moveParams, float priority,
                              int32_t initPos) {
  remove(pilot);
  _PathQueueRec* rec = freeList;
  if (rec == nullptr) {
    Fatal(0, " Too many pilots calcing paths ", nullptr);
    return;  // FIX (A): the original went on through address 0
  }
  freeList = rec->next;
  if (freeList) freeList->prev = nullptr;
  rec->selectionIndex = selectionIndex;
  rec->initPos = initPos;
  rec->priority = priority;
  rec->pilot = pilot;
  rec->moveParams = moveParams;
  if (queueEnd == nullptr) {
    rec->prev = nullptr;
    rec->next = nullptr;
    queueEnd = rec;
    queueFront = rec;
  } else {
    _PathQueueRec* last = nullptr;
    _PathQueueRec* node = queueEnd;
    while (node != nullptr && node->priority <= priority) {
      last = node;
      node = node->prev;
    }
    if (node != nullptr) {
      rec->prev = node;
      rec->next = node->next;
      node->next = rec;
      if (rec->next)
        rec->next->prev = rec;
      else
        queueEnd = rec;
    } else {
      rec->prev = nullptr;
      rec->next = last;
      last->prev = rec;
      queueFront = rec;
    }
  }
  if (moveHooks.setPilotPathRequest) moveHooks.setPilotPathRequest(pilot, rec);
  NumPathsInQueue++;
  storeManager(this);
}

// MCX.EXE 2.99.7.2601 @ 0x006bd310 ?calcPath@MovePathManager@@QAEXXZ (MovePathManager::calcPath)
// The front request taken out and its pilot's path found, when the pilot has a unit.
void MovePathManager::calcPath() {
  _PathQueueRec* rec = queueFront;
  if (rec == nullptr) return;
  remove(rec);
  MechWarrior* pilot = rec->pilot;
  if (moveHooks.setPilotPathRequest) moveHooks.setPilotPathRequest(pilot, nullptr);
  if (moveHooks.pilotHasVehicle && moveHooks.pilotHasVehicle(pilot) && moveHooks.calcMovePath)
    moveHooks.calcMovePath(pilot, rec->selectionIndex, rec->moveParams, rec->initPos);
}

// MCX.EXE 2.99.7.2601 @ 0x006bd350 ?update@MovePathManager@@QAEXXZ (MovePathManager::update)
// Up to 5 paths found a frame.
void MovePathManager::update() {
  for (int32_t i = 0; i < 5 && queueFront != nullptr; i++) calcPath();
}

// MCX.EXE 2.99.7.2601 @ 0x006bdf80 ?isLRBlocked@@YAHPAU_MapTile@@@Z (isLRBlocked)
// Whether a vertex's 3 by 3 movement cells hold a full row or column that can't be crossed.
int32_t isLRBlocked(MapTile* tile) {
  const uint32_t w = tile->word0;
  bool b[9];
  for (int32_t k = 0; k < 9; k++) b[k] = ((~w >> (14 + 2 * k)) & 1) != 0;
  return (b[0] && b[1] && b[2]) || (b[3] && b[4] && b[5]) || (b[6] && b[7] && b[8]) || (b[0] && b[3] && b[6]) ||
         (b[1] && b[4] && b[7]) || (b[2] && b[5] && b[8]);
}

// MCX.EXE 2.99.7.2601 @ 0x006c1470 ?cellFacing@@YAJPAVGameObject@@@Z (cellFacing)
// Which of the 8 directions (0 north, clockwise) an object faces, from its facing toward a point 50 meters north of
// it. Never called; preserved.
int32_t cellFacing(GameObject* object) {
  if (object == nullptr) return 0;
  vector_3d p = object->getPosition();
  p.y = float(double(p.y) + 50.0);
  const float f = object->relFacingTo(p, -1);
  if (f < -157.5f) return 4;
  if (f < -112.5f) return 3;
  if (f < -67.5f) return 2;
  if (f < -22.5f) return 1;
  if (f < 22.5f) return 0;
  if (f < 67.5f) return 7;
  if (f < 112.5f) return 6;
  if (f < 157.5f) return 5;
  return 4;
}
