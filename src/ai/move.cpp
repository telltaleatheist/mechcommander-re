// G:\mcx\ai\Move.cpp and ai\move.h: the scenario map's data and lookups. docs/terrain.md, "The scenario map".
#include "ai/move.h"

#include <cmath>
#include <cstring>

#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Routines.h"
#include "Lib/aError.h"
#include "Terrain/terrain.h"
#include "Terrain/vertex.h"
#include "crt/ftol.h"

ScenarioMap* GameMap = nullptr;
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
  if (row < 0 || row >= height || col < 0 || col >= width) return MapTile{0, 0};
  return map[width * row + col];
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
  TerrainTriangle t = terrainTriangle(corner, pos);
  if (t.nz == 0.0) {
    Fatal(0, " Vertical Terrain ", nullptr);
    return 0.0f;
  }
  return t.height(corner);
}
