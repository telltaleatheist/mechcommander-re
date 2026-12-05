// G:\mcx\ai\Move.cpp's GlobalMap: the long-range map, its areas and doors, and the A* search across them.
// docs/pathfinding.md, "The long-range map".
//
// The records (areas, doors, their door lists and links, the area maps, the cost table) are systemHeap's bytes as
// the original's, a pointer in them a 32-bit heap address. Every access goes through heapBytes: one inside the heap
// reads and writes the heap's own bytes as the original did, even past a record's block (the heap is the original's
// byte for byte); one outside it (address 0, a stray address) reads 0 and writes nothing, FIX (A): the original read
// or wrote through it (docs/fixes.md).
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Pqueue.h"
#include "Lib/aError.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "gui/events.h"

int32_t BlockWallTiles = 1;
int32_t GlobalMap::minTileR = 0;
int32_t GlobalMap::maxTileR = 0;
int32_t GlobalMap::minTileC = 0;
int32_t GlobalMap::maxTileC = 0;

static_assert(offsetof(GlobalMapArea, doors) == 0x4 && offsetof(GlobalMapArea, numDoors) == 0xc &&
                  offsetof(GlobalMapArea, closed) == 0x19 && offsetof(GlobalMapArea, field25) == 0x25,
              "an area is laid out as the original's");
static_assert(offsetof(GlobalMapDoor, open) == 0x7 && offsetof(GlobalMapDoor, area) == 0xb &&
                  offsetof(GlobalMapDoor, numLinks) == 0x15 && offsetof(GlobalMapDoor, links) == 0x17 &&
                  offsetof(GlobalMapDoor, parent) == 0x23 && offsetof(GlobalMapDoor, fPrime) == 0x37,
              "a door is laid out as the original's");
static_assert(offsetof(GlobalPathStep, costLeft) == 0x2c, "a route step is laid out as the original's");

namespace {

// An area's fields.
constexpr uint32_t A_SECTOR_R = 0x0, A_SECTOR_C = 0x2, A_DOORS = 0x4, A_TYPE = 0x8, A_NUM_DOORS = 0xc,
                   A_FIELD0D = 0xd, A_FIELD11 = 0x11, A_CLOSED = 0x19, A_FIELD1D = 0x1d, A_FIELD21 = 0x21,
                   A_FIELD25 = 0x25;
// A door's.
constexpr uint32_t D_ROW = 0x0, D_COL = 0x2, D_CELL_ROW = 0x4, D_CELL_COL = 0x5, D_LENGTH = 0x6, D_OPEN = 0x7,
                   D_AREA = 0xb, D_AREA_COST = 0xf, D_DIRECTION = 0x13, D_NUM_LINKS = 0x15, D_LINKS = 0x17,
                   D_COST = 0x1f, D_PARENT = 0x23, D_FROM = 0x27, D_FLAGS = 0x2b, D_G = 0x2f, D_HPRIME = 0x33,
                   D_FPRIME = 0x37;
constexpr uint32_t AREA_SIZE = 0x29, DOOR_SIZE = 0x3b, INFO_SIZE = 3, LINK_SIZE = 7;

const void* NewGlobalMap = nullptr;  // operator new's last, so the constructor knows its block is systemHeap's

// The original's 32-bit sums.
int32_t add(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t mul(int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)); }
// FIX (A): a division by 0 (or the one overflow) is 0; the original's raised a divide error.
int32_t quot(int32_t a, int32_t b) { return b == 0 || (a == INT32_MIN && b == -1) ? 0 : a / b; }

// systemHeap's bytes [address, address + n), or null outside its committed memory.
uint8_t* heapBytes(uint32_t address, uint32_t n) {
  UserHeap* h = systemHeap;
  if (h == nullptr || h->heap == nullptr) return nullptr;
  const uint64_t low = h->heapAddress, high = low + h->committedSize;
  if (address < low || uint64_t(address) + n > high) return nullptr;
  return h->at(address);
}
template <class T>
T get(uint32_t address) {
  T v{};
  if (const uint8_t* p = heapBytes(address, sizeof(T))) std::memcpy(&v, p, sizeof(T));
  return v;
}
template <class T>
void put(uint32_t address, T v) {
  if (uint8_t* p = heapBytes(address, sizeof(T))) std::memcpy(p, &v, sizeof(T));
}
// A block's 32-bit address, 0 for null or memory that isn't systemHeap's.
uint32_t addr(const void* p) {
  UserHeap* h = systemHeap;
  if (p == nullptr || h == nullptr || h->heap == nullptr) return 0;
  const auto* b = static_cast<const uint8_t*>(p);
  return b >= h->heap && b < h->heap + h->committedSize ? h->addressOf(p) : 0;
}
// FIX (A): no systemHeap (only in tests), no block; the original read the heap through address 0.
void* heapMalloc(uint32_t n) { return systemHeap ? systemHeap->malloc(n) : nullptr; }
void heapFree(void* p) {
  if (systemHeap && p) systemHeap->free(p);
}
// A block named by a record's address. FIX (A): one outside the heap isn't freed (the original freed whatever it was).
void heapFreeAt(uint32_t address) {
  if (heapBytes(address, 1)) systemHeap->free(systemHeap->at(address));
}
// n bytes from the heap at address into the file. FIX (A): nothing for a span outside the heap or a negative count
// (the original's WriteFile read through it).
void writeFrom(File* file, uint32_t address, int32_t n) {
  if (n <= 0) return;
  if (const uint8_t* p = heapBytes(address, uint32_t(n))) file->write(p, n);
}
// n bytes of the file into a block. FIX (A): none read into no block (the original read into address 0).
void readInto(File* file, void* block, uint32_t n) {
  if (block) file->read(static_cast<uint8_t*>(block), int32_t(n));
}

uint32_t areaAt(const GlobalMap* g, int32_t area) { return addr(g->areas) + uint32_t(area) * AREA_SIZE; }
uint32_t doorAt(const GlobalMap* g, int32_t door) { return addr(g->doors) + uint32_t(door) * DOOR_SIZE; }
// The large area map's cell.
uint32_t largeAt(const GlobalMap* g, int32_t row, int32_t col) {
  return addr(g->areaMap) + (uint32_t(g->width) * uint32_t(row) + uint32_t(col)) * 2;
}
bool inBox(int32_t row, int32_t col) {
  return GlobalMap::minTileR <= row && row < GlobalMap::maxTileR && GlobalMap::minTileC <= col &&
         col < GlobalMap::maxTileC;
}
// The scenario map's cell (zeros off the map, FIX (A), as cellAt), and its overlay.
MapTile tileAt(ScenarioMap* map, int32_t row, int32_t col) { return map ? map->cellAt(row, col) : MapTile{0, 0}; }
uint32_t overlayAt(ScenarioMap* map, int32_t row, int32_t col) { return tileAt(map, row, col).word1 & 0x7f; }
bool onMap(ScenarioMap* map, int32_t row, int32_t col) {
  return map != nullptr && row >= 0 && row < map->height && col >= 0 && col < map->width;
}
// OverlayIsDirtRoad by overlay (0..127): past its 76 the original read on into TileIsWater.
bool dirtRoad(uint32_t overlay) {
  return (overlay < 76 ? OverlayIsDirtRoad[overlay] : TileIsWater[overlay - 76]) != 0;
}
// The queue's change, at propogateCost's door number (a door number for a queue index, kept: docs/pathfinding.md).
// One past the list is kept, as insert's own one-past write is: it stays inside the heap (docs/heaps.md). FIX (A):
// past that it changes nothing, where the original went on past the block.
void changeKey(int32_t index, int32_t key) {
  if (openList && openList->pqList && index >= 0 && index <= openList->maxItems) openList->change(index, key);
}

// The original's 0x58 bytes in its systemHeap block (docs/heaps.md, "Objects in a heap").
void storeGlobalMap(const GlobalMap* g) {
  if (!g->inHeap || systemHeap == nullptr) return;
  const uint32_t w[22] = {uint32_t(g->startRow),     uint32_t(g->startCol),     uint32_t(g->height),
                          uint32_t(g->width),        uint32_t(g->sectorDim),    uint32_t(g->sectorHeight),
                          uint32_t(g->sectorWidth),  uint32_t(g->numAreas),     uint32_t(g->numDoors),
                          uint32_t(g->numDoorInfos), uint32_t(g->numDoorLinks), addr(g->areaMapSmall),
                          addr(g->areaMap),          addr(g->areas),            addr(g->doors),
                          addr(g->doorInfos),        addr(g->doorLinks),        addr(g->doorBuildList),
                          addr(g->pathCostTable),    uint32_t(g->costTableCol), uint32_t(g->goalSectorRow),
                          uint32_t(g->goalSectorCol)};
  std::memcpy(systemHeap->at(heapObjectAddress(systemHeap, g)), w, sizeof w);
}
// Stores the map's words when the function ends.
struct Store {
  const GlobalMap* g;
  ~Store() { storeGlobalMap(g); }
};

// The four bridge fills: the cell, then along the bridge (north-south: the row above, then below; east-west: the
// column to the right, then left) while the cells carry the same overlay and have no area.
int32_t fillBridge(GlobalMap* g, ScenarioMap* map, int32_t row, int32_t col, int32_t area, uint32_t overlay,
                   bool northSouth, int32_t (GlobalMap::*fill)(ScenarioMap*, int32_t, int32_t, int32_t)) {
  if (!inBox(row, col)) return 0;
  put<int16_t>(largeAt(g, row, col), int16_t(area));
  const int32_t next[2][2] = {{northSouth ? row - 1 : row, northSouth ? col : col + 1},
                              {northSouth ? row + 1 : row, northSouth ? col : col - 1}};
  for (const auto& n : next)
    if (inBox(n[0], n[1]) && overlayAt(map, n[0], n[1]) == overlay && get<int16_t>(largeAt(g, n[0], n[1])) == -1)
      (g->*fill)(map, n[0], n[1], area);
  return 1;
}

}  // namespace

const int8_t TileIsWater[60] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0};

// The original's constructor, inlined where Scenario::init news the map (at 0x0073335b): the defaults in move.h,
// written into the block as the original's.
GlobalMap::GlobalMap() {
  inHeap = this == NewGlobalMap;
  NewGlobalMap = nullptr;
  storeGlobalMap(this);
}

// MCX.EXE 2.99.7.2601 @ 0x006bd370 ??2GlobalMap@@SAPAXI@Z (GlobalMap::operator_new)
void* GlobalMap::operator new(size_t size) noexcept {
  NewGlobalMap = heapObjectNew(systemHeap, size, 0x58);
  return const_cast<void*>(NewGlobalMap);
}

// MCX.EXE 2.99.7.2601 @ 0x006bd390 ??3GlobalMap@@SAXPAX@Z (GlobalMap::operator_delete)
void GlobalMap::operator delete(void* p) { heapObjectDelete(systemHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x00654ca0 ?calcArea@GlobalMap@@QAEJJJ@Z (GlobalMap::calcArea) (move.h's, in bridge.obj)
// A vertex's area, -1 for none. A vertex off the map reads on through the heap's bytes, as the original's.
int32_t GlobalMap::calcArea(int32_t row, int32_t col) {
  // FIX (A): arrays that aren't systemHeap's (only in tests): none off the map's rows or columns, or with no array.
  // In the heap: none past its memory. The original read past the arrays (or through 0).
  const void* array = areaMapSmall ? static_cast<const void*>(areaMapSmall) : static_cast<const void*>(areaMap);
  if (array != nullptr && addr(array) == 0) {
    if (row < 0 || row >= height || col < 0 || col >= width) return -1;
    if (areaMapSmall) return areaMapSmall[width * row + col] == 0xff ? -1 : areaMapSmall[width * row + col];
    return areaMap[width * row + col] < 0 ? -1 : areaMap[width * row + col];
  }
  if (areaMapSmall == nullptr) {
    const uint32_t at = largeAt(this, row, col);
    if (array == nullptr || !heapBytes(at, 2)) return -1;
    const int32_t area = get<int16_t>(at);
    return area < 0 ? -1 : area;
  }
  const uint32_t at = addr(areaMapSmall) + uint32_t(width) * uint32_t(row) + uint32_t(col);
  if (!heapBytes(at, 1)) return -1;
  const int32_t area = get<uint8_t>(at);
  return area == 0xff ? -1 : area;
}

// MCX.EXE 2.99.7.2601 @ 0x006bd3b0 ?init@GlobalMap@@QAEXJJ@Z (GlobalMap::init)
// The build's start: a large area map, every vertex no area yet, sectors of 10. Quirk (kept): the first count goes to
// the width and the second to the height, the other way from the scenario map, and both sector counts come from the
// first (the maps are all square).
void GlobalMap::init(int32_t numRows, int32_t numCols) {
  Store store{this};
  width = numRows;
  height = numCols;
  areaMap = static_cast<int16_t*>(heapMalloc(uint32_t(numRows) * uint32_t(numCols) * 2));
  if (areaMap == nullptr) Fatal(0, "Not enough Memory for LargeAreaMap", nullptr);
  for (int32_t r = 0; r < height; r++)
    for (int32_t c = 0; c < width; c++) put<int16_t>(largeAt(this, r, c), -1);
  sectorDim = 10;
  if (width % 10 != 0 || height % 10 != 0)
    Fatal(0, "Scenario Map Dimensions must be multiples of SectorDim", nullptr);
  numAreas = 0;
  areas = nullptr;
  numDoors = 0;
  sectorWidth = numRows / 10;
  sectorHeight = numRows / 10;
  doors = nullptr;
  doorBuildList = nullptr;
  pathCostTable = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006bd480 ?init@GlobalMap@@QAEJPAVFile@@@Z (GlobalMap::init)
// The mission's .gmm: the counts, the area map (bytes under 256 areas), the areas' door lists, the areas, the links,
// the doors with the search's start and goal records, and the cost table. The lists' addresses in the records are
// the map tool's, set afresh here.
int32_t GlobalMap::init(File* file) {
  Store store{this};
  const int32_t version = file->readLong();
  if (version != 0x22569) Fatal(uint32_t(version), " Bad version number in Global Map ", nullptr);
  startRow = file->readLong();
  startCol = file->readLong();
  height = file->readLong();
  width = file->readLong();
  sectorDim = file->readLong();
  sectorHeight = file->readLong();
  sectorWidth = file->readLong();
  numAreas = file->readLong();
  numDoors = file->readLong();
  numDoorInfos = file->readLong();
  numDoorLinks = file->readLong();
  areaMapSmall = nullptr;
  areaMap = nullptr;
  void* map;
  uint32_t mapBytes;
  if (numAreas < 0x100) {
    mapBytes = uint32_t(width) * uint32_t(height);
    map = areaMapSmall = static_cast<uint8_t*>(heapMalloc(mapBytes));
    if (map == nullptr) Fatal(0, " Not Enough Memory for GlobalMap:smallAreaMap ", nullptr);
  } else {
    mapBytes = uint32_t(width) * uint32_t(height) * 2;
    map = areaMap = static_cast<int16_t*>(heapMalloc(mapBytes));
    if (map == nullptr) Fatal(0, " Not Enough Memory for GlobalMap:largeAreaMap ", nullptr);
  }
  readInto(file, map, mapBytes);
  doorInfos = static_cast<DoorInfo*>(heapMalloc(uint32_t(numDoorInfos) * INFO_SIZE));
  if (doorInfos == nullptr) Fatal(0, " Not Enough Memory for GlobalMap:doorInfos ", nullptr);
  readInto(file, doorInfos, uint32_t(numDoorInfos) * INFO_SIZE);
  areas = static_cast<GlobalMapArea*>(heapMalloc(uint32_t(numAreas) * AREA_SIZE));
  if (areas == nullptr) Fatal(0, " Not Enough Memory for GlobalMap:areas ", nullptr);
  readInto(file, areas, uint32_t(numAreas) * AREA_SIZE);
  int32_t at = 0;
  for (int32_t i = 0; i < numAreas; i++) {
    put<uint32_t>(areaAt(this, i) + A_DOORS, addr(doorInfos) + uint32_t(at) * INFO_SIZE);
    at += get<int8_t>(areaAt(this, i) + A_NUM_DOORS);
  }
  doorLinks = static_cast<DoorLink*>(heapMalloc(uint32_t(numDoorLinks) * LINK_SIZE));
  if (doorLinks == nullptr) Fatal(0, " Not Enough Memory for GlobalMap:doorlinks ", nullptr);
  readInto(file, doorLinks, uint32_t(numDoorLinks) * LINK_SIZE);
  const int32_t records = numDoors + 2;
  doors = static_cast<GlobalMapDoor*>(heapMalloc(uint32_t(records) * DOOR_SIZE));
  if (doors == nullptr) Fatal(0, " Not Enough Memory for GlobalMap:doors ", nullptr);
  readInto(file, doors, uint32_t(records) * DOOR_SIZE);
  at = 0;
  for (int32_t i = 0; i < records; i++) {
    for (uint32_t side = 0; side < 2; side++) {
      put<uint32_t>(doorAt(this, i) + D_LINKS + side * 4, addr(doorLinks) + uint32_t(at) * LINK_SIZE);
      const int32_t n = get<int8_t>(doorAt(this, i) + D_NUM_LINKS + side);
      Assert(n + 2 > 1, 0, " Bad Door Links Count ", nullptr);
      at += n + 2;
    }
  }
  pathCostTable = static_cast<uint8_t*>(heapMalloc(uint32_t(numAreas) * uint32_t(numAreas)));
  if (pathCostTable == nullptr) Fatal(0, " Not Enough Memory for GlobalMap.pathCostTable ", nullptr);
  readInto(file, pathCostTable, uint32_t(numAreas) * uint32_t(numAreas));
  // The original then finds the most doors an area has (and keeps nothing of it), running costTableCol up to the
  // count of areas for each area.
  if (numAreas > 0) costTableCol = numAreas;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bd860 ?write@GlobalMap@@QAEJPAVFile@@@Z (GlobalMap::write)
// The map tool's .gmm, as init(File*) reads it; the cost table made afresh first (the old one left in the heap).
int32_t GlobalMap::write(File* file) {
  Store store{this};
  file->writeLong(0x22569);
  file->writeLong(startRow);
  file->writeLong(startCol);
  file->writeLong(height);
  file->writeLong(width);
  file->writeLong(sectorDim);
  file->writeLong(sectorHeight);
  file->writeLong(sectorWidth);
  file->writeLong(numAreas);
  file->writeLong(numDoors);
  file->writeLong(numDoorInfos);
  file->writeLong(numDoorLinks);
  if (areaMapSmall) writeFrom(file, addr(areaMapSmall), mul(width, height));
  else writeFrom(file, addr(areaMap), mul(mul(width, height), 2));
  for (int32_t i = 0; i < numAreas; i++) {
    const uint32_t a = areaAt(this, i);
    writeFrom(file, get<uint32_t>(a + A_DOORS), get<int8_t>(a + A_NUM_DOORS) * 3);
  }
  writeFrom(file, addr(areas), mul(numAreas, AREA_SIZE));
  const int32_t records = numDoors + 2;
  for (int32_t i = 0; i < records; i++) {
    for (uint32_t side = 0; side < 2; side++) {
      const int32_t n = get<int8_t>(doorAt(this, i) + D_NUM_LINKS + side) + 2;
      Assert(n > 1, 0, " Bad Door Links Count ", nullptr);
      writeFrom(file, get<uint32_t>(doorAt(this, i) + D_LINKS + side * 4), n * 7);
    }
  }
  writeFrom(file, addr(doors), mul(records, DOOR_SIZE));
  calcPathCostTable();
  writeFrom(file, addr(pathCostTable), mul(numAreas, numAreas));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bda60 ?setTempArea@GlobalMap@@QAEJJJJ@Z (GlobalMap::setTempArea)
// The area after the last, set to the vertex's sector with no doors; its number. Never called; preserved.
int32_t GlobalMap::setTempArea(int32_t row, int32_t col, int32_t) {
  const uint32_t a = areaAt(this, numAreas);
  put<int8_t>(a + A_NUM_DOORS, 0);
  put<int16_t>(a + A_SECTOR_R, int16_t(quot(row, sectorDim)));
  put<int16_t>(a + A_SECTOR_C, int16_t(quot(col, sectorDim)));
  put<int32_t>(a + A_FIELD0D, 1);
  return numAreas;
}

// MCX.EXE 2.99.7.2601 @ 0x006bdac0 ?fillNorthSouthBridgeArea@GlobalMap@@QAEHPAVScenarioMap@@JJJ@Z (GlobalMap::fillNorthSouthBridgeArea)
int32_t GlobalMap::fillNorthSouthBridgeArea(ScenarioMap* map, int32_t row, int32_t col, int32_t area) {
  return fillBridge(this, map, row, col, area, 0x25, true, &GlobalMap::fillNorthSouthBridgeArea);
}

// MCX.EXE 2.99.7.2601 @ 0x006bdbf0 ?fillEastWestBridgeArea@GlobalMap@@QAEHPAVScenarioMap@@JJJ@Z (GlobalMap::fillEastWestBridgeArea)
int32_t GlobalMap::fillEastWestBridgeArea(ScenarioMap* map, int32_t row, int32_t col, int32_t area) {
  return fillBridge(this, map, row, col, area, 0x27, false, &GlobalMap::fillEastWestBridgeArea);
}

// MCX.EXE 2.99.7.2601 @ 0x006bdd20 ?fillNorthSouthRailroadBridgeArea@GlobalMap@@QAEHPAVScenarioMap@@JJJ@Z (GlobalMap::fillNorthSouthRailroadBridgeArea)
int32_t GlobalMap::fillNorthSouthRailroadBridgeArea(ScenarioMap* map, int32_t row, int32_t col, int32_t area) {
  return fillBridge(this, map, row, col, area, 0x37, true, &GlobalMap::fillNorthSouthRailroadBridgeArea);
}

// MCX.EXE 2.99.7.2601 @ 0x006bde50 ?fillEastWestRailroadBridgeArea@GlobalMap@@QAEHPAVScenarioMap@@JJJ@Z (GlobalMap::fillEastWestRailroadBridgeArea)
int32_t GlobalMap::fillEastWestRailroadBridgeArea(ScenarioMap* map, int32_t row, int32_t col, int32_t area) {
  return fillBridge(this, map, row, col, area, 0x39, false, &GlobalMap::fillEastWestRailroadBridgeArea);
}

// MCX.EXE 2.99.7.2601 @ 0x006be0a0 ?fillArea@GlobalMap@@QAEHPAVScenarioMap@@JJJ@Z (GlobalMap::fillArea)
// A flood fill of the sector's ground from a vertex: one with a cell that can be crossed, not blocked, not a wall
// (0x3e overlay, 0x29 or 0x2a type) and, with BlockWallTiles, no 0x3c overlay, takes the area and spreads to its
// four neighbors; any other is marked -2, no area. Bridges are left to their fills, and on planet 1 dirt roads too.
int32_t GlobalMap::fillArea(ScenarioMap* map, int32_t row, int32_t col, int32_t area) {
  if (!inBox(row, col)) return 0;
  MapTile tile = tileAt(map, row, col);
  const uint32_t overlay = tile.word1 & 0x7f;
  if (overlay == 0x27 || overlay == 0x25 || overlay == 0x39 || overlay == 0x37) return 0;
  if (events.CurPlanet == 1 && dirtRoad(overlay)) return 0;
  Assert(onMap(map, row, col), 0, " Map Tile out of bounds ", nullptr);
  const uint32_t type = tile.word0 & 0x7f;
  const bool open = (tile.word0 & 0x55554000) != 0 && isLRBlocked(&tile) == 0 && overlay != 0x3e && type != 0x2a &&
                    type != 0x29 && (BlockWallTiles == 0 || overlay != 0x3c);
  if (!open) {
    put<int16_t>(largeAt(this, row, col), -2);
    return 0;
  }
  put<int16_t>(largeAt(this, row, col), int16_t(area));
  for (const auto& step : adjTile) {
    const int32_t r = step[0] + row, c = step[1] + col;
    if (inBox(r, c) && get<int16_t>(largeAt(this, r, c)) == -1) fillArea(map, r, c, area);
  }
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006be2b0 ?calcSectorAreas@GlobalMap@@QAEXPAVScenarioMap@@JJ@Z (GlobalMap::calcSectorAreas)
// Each vertex of the sector with no area yet starts a new one, by its overlay's fill.
void GlobalMap::calcSectorAreas(ScenarioMap* map, int32_t sectorRow, int32_t sectorCol) {
  Store store{this};
  minTileR = mul(sectorDim, sectorRow);
  minTileC = mul(sectorDim, sectorCol);
  maxTileR = add(sectorDim, minTileR);
  maxTileC = add(sectorDim, minTileC);
  for (int32_t r = minTileR; r < maxTileR; r++) {
    for (int32_t c = minTileC; c < maxTileC; c++) {
      if (get<int16_t>(largeAt(this, r, c)) != -1) continue;
      const uint32_t overlay = overlayAt(map, r, c);
      int32_t made;
      if (overlay == 0x25) made = fillNorthSouthBridgeArea(map, r, c, numAreas);
      else if (overlay == 0x27) made = fillEastWestBridgeArea(map, r, c, numAreas);
      else if (overlay == 0x37) made = fillNorthSouthRailroadBridgeArea(map, r, c, numAreas);
      else if (overlay == 0x39) made = fillEastWestRailroadBridgeArea(map, r, c, numAreas);
      else made = fillArea(map, r, c, numAreas);
      if (made != 0) numAreas++;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006be3c0 ?calcAreas@GlobalMap@@QAEXPAVScenarioMap@@@Z (GlobalMap::calcAreas)
// Every sector's areas, then their records (one more than there are; +0x15 left as the block held it), each with
// its sector.
void GlobalMap::calcAreas(ScenarioMap* map) {
  Store store{this};
  for (int32_t r = 0; r < sectorHeight; r++)
    for (int32_t c = 0; c < sectorWidth; c++) calcSectorAreas(map, r, c);
  if (numAreas > 10000) Fatal(0, " Too many GlobalMapAreas ", nullptr);
  const int32_t count = numAreas + 1;
  areas = static_cast<GlobalMapArea*>(heapMalloc(uint32_t(count) * AREA_SIZE));
  for (int32_t i = 0; i < count; i++) {
    const uint32_t a = areaAt(this, i);
    put<int32_t>(a + A_TYPE, 0);
    put<int8_t>(a + A_NUM_DOORS, 0);
    put<uint32_t>(a + A_DOORS, 0);
    put<int32_t>(a + A_FIELD0D, 1);
    put<int32_t>(a + A_FIELD11, -1);
    put<int32_t>(a + A_CLOSED, 0);
    put<int32_t>(a + A_FIELD1D, 0);
    put<int32_t>(a + A_FIELD21, 0);
    put<int32_t>(a + A_FIELD25, 0);
  }
  for (int32_t sr = 0; sr < sectorHeight; sr++) {
    for (int32_t sc = 0; sc < sectorWidth; sc++) {
      minTileR = mul(sectorDim, sr);
      maxTileR = add(sectorDim, minTileR);
      minTileC = mul(sectorDim, sc);
      maxTileC = add(sectorDim, minTileC);
      for (int32_t r = minTileR; r < maxTileR; r++) {
        for (int32_t c = minTileC; c < maxTileC; c++) {
          const int32_t area = get<int16_t>(largeAt(this, r, c));
          if (area < 0) continue;
          put<int16_t>(areaAt(this, area) + A_SECTOR_R, int16_t(sr));
          put<int16_t>(areaAt(this, area) + A_SECTOR_C, int16_t(sc));
        }
      }
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006be560 ?calcBridges@GlobalMap@@QAEXPAVScenarioMap@@@Z (GlobalMap::calcBridges)
// A bridge vertex's area is a bridge: 1 north-south, 2 east-west (railroad bridges the same).
void GlobalMap::calcBridges(ScenarioMap* map) {
  for (int32_t r = 0; r < height; r++) {
    for (int32_t c = 0; c < width; c++) {
      const uint32_t overlay = overlayAt(map, r, c);
      int32_t type = 0;
      if (overlay == 0x25 || overlay == 0x37) type = 1;
      else if (overlay == 0x27 || overlay == 0x39) type = 2;
      if (type) put<int32_t>(areaAt(this, get<int16_t>(largeAt(this, r, c))) + A_TYPE, type);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006be600 ?beginDoorProcessing@GlobalMap@@QAEXXZ (GlobalMap::beginDoorProcessing)
// Room for 5000 doors while they're found.
void GlobalMap::beginDoorProcessing() {
  Store store{this};
  doorBuildList = static_cast<GlobalMapDoor*>(heapMalloc(0x48058));
  if (doorBuildList == nullptr) Fatal(0, " No RAM for Door Build List ", nullptr);
}

// MCX.EXE 2.99.7.2601 @ 0x006be630 ?addDoor@GlobalMap@@QAEXJJJJJJJJ@Z (GlobalMap::addDoor)
// A door found, unless one at the same place, length and way is already listed. Past the list's 5000 the original
// wrote on into the heap (kept).
void GlobalMap::addDoor(int32_t area1, int32_t area2, int32_t row, int32_t col, int32_t cellRow, int32_t cellCol,
                        int32_t length, int32_t direction) {
  Store store{this};
  const uint32_t list = addr(doorBuildList);
  for (int32_t i = 0; i < numDoors; i++) {
    const uint32_t d = list + uint32_t(i) * DOOR_SIZE;
    if (get<int16_t>(d + D_ROW) == row && get<int16_t>(d + D_COL) == col &&
        uint32_t(get<uint8_t>(d + D_CELL_ROW)) == uint32_t(cellRow) &&
        uint32_t(get<uint8_t>(d + D_CELL_COL)) == uint32_t(cellCol) && get<int8_t>(d + D_LENGTH) == length &&
        get<int8_t>(d + D_DIRECTION) == direction)
      return;
  }
  const uint32_t d = list + uint32_t(numDoors) * DOOR_SIZE;
  put<int16_t>(d + D_ROW, int16_t(row));
  put<int16_t>(d + D_COL, int16_t(col));
  put<uint8_t>(d + D_CELL_ROW, uint8_t(cellRow));
  put<uint8_t>(d + D_CELL_COL, uint8_t(cellCol));
  put<int8_t>(d + D_LENGTH, int8_t(length));
  put<int32_t>(d + D_OPEN, 1);
  put<int16_t>(d + D_AREA, int16_t(area1));
  put<int16_t>(d + D_AREA_COST, 1);
  put<int8_t>(d + D_DIRECTION, int8_t(direction));
  put<int16_t>(d + D_AREA + 2, int16_t(area2));
  put<int16_t>(d + D_AREA_COST + 2, 1);
  put<int8_t>(d + D_DIRECTION + 1, int8_t(add(direction, 2) % 4));
  numDoors++;
}

// MCX.EXE 2.99.7.2601 @ 0x006be820 ?endDoorProcessing@GlobalMap@@QAEXXZ (GlobalMap::endDoorProcessing)
// The doors found into their own block, with room for the search's start and goal records after them.
void GlobalMap::endDoorProcessing() {
  Store store{this};
  if (doorBuildList == nullptr) return;
  const uint32_t bytes = uint32_t(numDoors + 2) * DOOR_SIZE;
  doors = static_cast<GlobalMapDoor*>(heapMalloc(bytes));
  const uint32_t from = addr(doorBuildList), to = addr(doors);
  for (uint32_t i = 0; i < bytes; i++) put<uint8_t>(to + i, get<uint8_t>(from + i));
  heapFree(doorBuildList);
  doorBuildList = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006be880 ?numAreaDoors@GlobalMap@@QAEJJ@Z (GlobalMap::numAreaDoors)
int32_t GlobalMap::numAreaDoors(int32_t area) {
  int32_t n = 0;
  for (int32_t i = 0; i < numDoors; i++)
    if (get<int16_t>(doorAt(this, i) + D_AREA) == area || get<int16_t>(doorAt(this, i) + D_AREA + 2) == area) n++;
  return n;
}

// MCX.EXE 2.99.7.2601 @ 0x006be8c0 ?getAreaDoors@GlobalMap@@QAEXJPAU_DoorInfo@@@Z (GlobalMap::getAreaDoors)
// The area's doors, and which side of each it is. A list in systemHeap is written as the heap's bytes; one
// elsewhere (a caller's own) directly. FIX (A): no list, nothing written (the original wrote through address 0).
void GlobalMap::getAreaDoors(int32_t area, DoorInfo* doorList) {
  if (doorList == nullptr) return;
  const uint32_t list = addr(doorList);
  int32_t k = 0;
  for (int32_t i = 0; i < numDoors; i++) {
    const int16_t a0 = get<int16_t>(doorAt(this, i) + D_AREA), a1 = get<int16_t>(doorAt(this, i) + D_AREA + 2);
    if (a0 != area && a1 != area) continue;
    const DoorInfo info{int16_t(i), int8_t(a1 == area)};
    if (list) {
      put<int16_t>(list + uint32_t(k) * INFO_SIZE, info.door);
      put<int8_t>(list + uint32_t(k) * INFO_SIZE + 2, info.side);
    } else {
      doorList[k] = info;
    }
    k++;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006be910 ?calcGlobalDoors@GlobalMap@@QAEXPAVScenarioMap@@@Z (GlobalMap::calcGlobalDoors)
// The doors between areas, sector by sector, east (1) then south (2): each vertex whose neighbor that way is in
// another area (bridges only along their own way) marks the movement cells on its edge that cross over, in a grid
// of the sector's cells (rows of 120). Runs of marked cells to the same area, in the same vertex column (east) or
// row (south), become doors, gathered from the sector's last cell column (or row) back.
void GlobalMap::calcGlobalDoors(ScenarioMap* map) {
  beginDoorProcessing();
  // The original's grid on its stack, 120 by 120 cells. FIX (A): a cell outside it isn't marked or reads unmarked
  // (sectors of over 40 vertices; the build's are 10).
  static int16_t grid[14400];
  auto cell = [](int32_t i) -> int16_t& {
    static int16_t outside;
    outside = -1;
    return i >= 0 && i < 14400 ? grid[i] : outside;
  };
  for (int32_t sr = 0; sr < sectorHeight; sr++) {
    for (int32_t sc = 0; sc < sectorWidth; sc++) {
      for (int32_t dir = 1; dir < 3; dir++) {
        for (auto& g : grid) g = -1;
        const int32_t dim = sectorDim;
        minTileR = mul(dim, sr);
        maxTileR = add(dim, minTileR);
        minTileC = mul(dim, sc);
        maxTileC = add(dim, minTileC);
        const int32_t cellR0 = mul(minTileR, 3), cellR1 = mul(maxTileR, 3);
        const int32_t cellC0 = mul(minTileC, 3), cellC1 = mul(maxTileC, 3);
        for (int32_t r = minTileR; r < maxTileR; r++) {
          for (int32_t c = minTileC; c < maxTileC; c++) {
            const int32_t a1 = get<int16_t>(largeAt(this, r, c));
            if (a1 < 0) continue;
            const int32_t r2 = adjTile[dir][0] + r, c2 = adjTile[dir][1] + c;
            if (r2 < 0 || r2 >= height || c2 < 0 || c2 >= width) continue;
            const int16_t a2 = get<int16_t>(largeAt(this, r2, c2));
            if (a2 < 0 || a1 == a2) continue;
            const int32_t t1 = get<int32_t>(areaAt(this, a1) + A_TYPE), t2 = get<int32_t>(areaAt(this, a2) + A_TYPE);
            // Ground to ground, or with a bridge running that way (east: 2, south: 1).
            const int32_t along = dir == 1 ? 2 : 1;
            if (!((t1 == 0 || t1 == along) && (t2 == 0 || t2 == along))) continue;
            Assert(onMap(map, r, c), 0, " Map Tile out of bounds ", nullptr);
            const uint32_t here = tileAt(map, r, c).word0;
            Assert(onMap(map, r2, c2), 0, " Map Tile out of bounds ", nullptr);
            const uint32_t there = tileAt(map, r2, c2).word0;
            const int32_t base = ((r - minTileR) * 0x78 - minTileC + c) * 3;
            // A cell of this vertex that can be crossed, beside one of the neighbor's: (row, col) in the grid.
            static const struct {
              uint32_t here, there;
              int32_t at;
            } east[3] = {{0x40000, 0x4000, 2}, {0x1000000, 0x100000, 0x78 + 2}, {0x40000000, 0x4000000, 0xf0 + 2}},
              south[3] = {{0x4000000, 0x4000, 0xf0}, {0x10000000, 0x10000, 0xf0 + 1}, {0x40000000, 0x40000, 0xf0 + 2}};
            for (const auto& pair : dir == 1 ? east : south)
              if ((here & pair.here) != 0 && (there & pair.there) != 0) cell(base + pair.at) = a2;
          }
        }
        if (dir == 1) {
          for (int32_t col = cellC1 - 1; col >= cellC0; col--) {
            for (int32_t row = cellR0; row < cellR1;) {
              const int32_t to = cell((row - cellR0) * 0x78 - cellC0 + col);
              if (to < 0) {
                row++;
                continue;
              }
              const int32_t tileCol = col / 3;
              const int32_t from = get<int16_t>(largeAt(this, row / 3, tileCol));
              int32_t length = 0;
              while (row < cellR1 && get<int16_t>(largeAt(this, row / 3, tileCol)) == from &&
                     cell((row - cellR0) * 0x78 - cellC0 + col) == to) {
                length++;
                row++;
              }
              addDoor(from, to, (row - length) / 3, tileCol, (row - length) % 3, col % 3, length, 1);
            }
          }
        } else {
          for (int32_t row = cellR1 - 1; row >= cellR0; row--) {
            for (int32_t col = cellC0; col < cellC1;) {
              const int32_t to = cell((row - cellR0) * 0x78 - cellC0 + col);
              if (to < 0) {
                col++;
                continue;
              }
              const int32_t tileRow = row / 3;
              const int32_t from = get<int16_t>(largeAt(this, tileRow, col / 3));
              int32_t length = 0;
              while (col < cellC1 && get<int16_t>(largeAt(this, tileRow, col / 3)) == from &&
                     cell((row - cellR0) * 0x78 - cellC0 + col) == to) {
                length++;
                col++;
              }
              addDoor(from, to, tileRow, (col - length) / 3, row % 3, (col - length) % 3, length, dir);
            }
          }
        }
      }
    }
  }
  endDoorProcessing();
}

// MCX.EXE 2.99.7.2601 @ 0x006befe0 ?calcAreaDoors@GlobalMap@@QAEXXZ (GlobalMap::calcAreaDoors)
// Each area's list of its doors (its count kept in a byte: over 127 the original's list went wrong).
void GlobalMap::calcAreaDoors() {
  Store store{this};
  numDoorInfos = 0;
  for (int32_t i = 0; i < numAreas; i++) {
    const int8_t n = int8_t(numAreaDoors(i));
    const uint32_t a = areaAt(this, i);
    put<int8_t>(a + A_NUM_DOORS, n);
    numDoorInfos += n;
    if (n == 0) {
      put<uint32_t>(a + A_DOORS, 0);
    } else {
      auto* list = static_cast<DoorInfo*>(heapMalloc(uint32_t(int32_t(n) * 3)));
      put<uint32_t>(a + A_DOORS, addr(list));
      getAreaDoors(i, list);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bf060 ?calcLinkCost@GlobalMap@@QAEJJJJ@Z (GlobalMap::calcLinkCost)
// What it costs to cross an area from one door to another: a MoveMap search over the area's sector, from the first
// door's middle cell to the second's, with bridges made cheap. -1 or -2 when a door isn't on the area, 9999 when
// there is no way. On planet 1 the first 0x87 weights of each of the five weight classes are cleared first.
int32_t GlobalMap::calcLinkCost(int32_t fromDoor, int32_t area, int32_t toDoor) {
  if (events.CurPlanet == 1)
    for (int32_t k = 0; k < 5; k++)
      for (int32_t j = 0; j < 0x87; j++) OverlayWeightTable[k * 0x2a3 + 9 + j] = 0;
  // A door's cell on the area's side, at the middle of its run.
  auto doorCell = [&](int32_t door, int32_t& cellRow, int32_t& cellCol) {
    const uint32_t d = doorAt(this, door);
    if (get<int16_t>(d + D_AREA) != area && get<int16_t>(d + D_AREA + 2) != area) return false;
    const int32_t side = get<int16_t>(d + D_AREA + 2) == area;
    const int32_t half = get<int8_t>(d + D_LENGTH) / 2;
    const bool down = get<int8_t>(d + D_DIRECTION) == 1;
    cellCol = get<int16_t>(d + D_COL) * 3 + get<uint8_t>(d + D_CELL_COL) + (down ? side : half);
    cellRow = get<uint8_t>(d + D_CELL_ROW) + get<int16_t>(d + D_ROW) * 3 + (down ? half : side);
    return true;
  };
  int32_t startRow, startCol, goalRow, goalCol;
  if (!doorCell(fromDoor, startRow, startCol)) return -1;
  if (!doorCell(toDoor, goalRow, goalCol)) return -2;
  const vector_3d goalPos{cellX(goalCol), cellY(goalRow), 0.0f};
  if (PathFindMap == nullptr) {
    Fatal(0, " No PathFindMap ", nullptr);
    return 9999;  // FIX (A): no search (the original called through address 0)
  }
  const int32_t dim = sectorDim;
  const uint32_t a = areaAt(this, area);
  const int32_t ulRow = mul(get<int16_t>(a + A_SECTOR_R), dim), ulCol = mul(get<int16_t>(a + A_SECTOR_C), dim);
  MovePath path{};
  path.globalStep = -1;
  int32_t cellReached[2] = {};
  ClearBridgeTiles = 1;
  PathFindMap->setUp(GameMap, ulRow, ulCol, dim, dim, nullptr, startRow % 3 + (startRow / 3 - ulRow) * 3,
                     startCol % 3 + (startCol / 3 - ulCol) * 3, goalPos, goalRow % 3 + (goalRow / 3 - ulRow) * 3,
                     goalCol % 3 + (goalCol / 3 - ulCol) * 3, nullptr, 10, 0, 8, 0);
  PathFindMap->calcPath(&path, nullptr, cellReached);
  ClearBridgeTiles = 0;
  const int32_t cost = path.cost;
  const bool none = path.numSteps == 0;
  path.destroy();
  return none ? 9999 : cost;
}

// MCX.EXE 2.99.7.2601 @ 0x006bf3b0 ?calcDoorLinks@GlobalMap@@QAEXXZ (GlobalMap::calcDoorLinks)
// Each door's links across each of its two areas to the area's other doors, with what each costs; room for two
// more on each (the search's start and goal). The start and goal records get room for the most any area has.
void GlobalMap::calcDoorLinks() {
  Store store{this};
  numDoorLinks = 0;
  int32_t most = 0;
  for (int32_t d = 0; d < numDoors; d++) {
    const uint32_t rec = doorAt(this, d);
    for (uint32_t side = 0; side < 2; side++) {
      put<int8_t>(rec + D_NUM_LINKS + side, 0);
      put<uint32_t>(rec + D_LINKS + side * 4, 0);
      const int32_t area = get<int16_t>(rec + D_AREA + side * 2);
      const int32_t n = get<int8_t>(areaAt(this, area) + A_NUM_DOORS);
      put<int8_t>(rec + D_NUM_LINKS + side, int8_t(n - 1));
      void* block = heapMalloc(uint32_t((int32_t(int8_t(n - 1)) + 2) * 7));
      put<uint32_t>(rec + D_LINKS + side * 4, addr(block));
      numDoorLinks += get<int8_t>(rec + D_NUM_LINKS + side) + 2;
      if (block == nullptr) Fatal(0, " Coud not malloc systemHeap door link ", nullptr);
      uint32_t at = 0;
      for (int32_t k = 0; k < n; k++) {
        const int32_t other = get<int16_t>(get<uint32_t>(areaAt(this, area) + A_DOORS) + uint32_t(k) * INFO_SIZE);
        if (doorAt(this, other) == rec) continue;
        const uint32_t link = get<uint32_t>(rec + D_LINKS + side * 4) + at;
        put<int16_t>(link, int16_t(other));
        put<int8_t>(link + 2, int8_t(get<int16_t>(doorAt(this, other) + D_AREA + 2) == area));
        const int32_t cost = calcLinkCost(d, area, other);
        put<int32_t>(get<uint32_t>(rec + D_LINKS + side * 4) + at + 3, cost);
        at += LINK_SIZE;
      }
      if (most < n) most = n;
    }
  }
  for (int32_t r = 0; r < 2; r++) {
    const uint32_t rec = doorAt(this, numDoors + r);
    put<int8_t>(rec + D_NUM_LINKS, int8_t(most));
    numDoorLinks += get<int8_t>(rec + D_NUM_LINKS) + 2;
    put<uint32_t>(rec + D_LINKS, addr(heapMalloc(uint32_t((get<int8_t>(rec + D_NUM_LINKS) + 2) * 7))));
    put<int8_t>(rec + D_NUM_LINKS + 1, 0);
    numDoorLinks += get<int8_t>(rec + D_NUM_LINKS + 1) + 2;
    put<uint32_t>(rec + D_LINKS + 4, addr(heapMalloc(uint32_t((get<int8_t>(rec + D_NUM_LINKS + 1) + 2) * 7))));
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bf6d0 ?calcSectorPaths@GlobalMap@@QAEXPAVScenarioMap@@JJ@Z (GlobalMap::calcSectorPaths)
// Empty in the original. Never called; preserved.
void GlobalMap::calcSectorPaths(ScenarioMap*, int32_t, int32_t) {}

// MCX.EXE 2.99.7.2601 @ 0x006bf6e0 ?calcPathCostTable@GlobalMap@@QAEXXZ (GlobalMap::calcPathCostTable)
// The table of how many doors each area's route to each other takes (calcPath writes it as it goes; 0 to itself).
void GlobalMap::calcPathCostTable() {
  Store store{this};
  pathCostTable = static_cast<uint8_t*>(heapMalloc(uint32_t(numAreas) * uint32_t(numAreas)));
  Assert(pathCostTable != nullptr, 0, " GlobalMap.calcPathCostTable: unable to malloc pathCostTable ", nullptr);
  GlobalPathStep steps[MAX_GLOBAL_PATH_STEPS];
  for (int32_t i = 0; i < numAreas; i++) {
    costTableCol = 0;
    do {
      const int32_t j = costTableCol;
      const uint32_t at = addr(pathCostTable) + uint32_t(numAreas) * uint32_t(i) + uint32_t(j);
      if (i == j) put<uint8_t>(at, 0);
      else put<uint8_t>(addr(pathCostTable) + uint32_t(i) * uint32_t(numAreas) + uint32_t(costTableCol),
                        uint8_t(calcPath(i, j, steps)));
      costTableCol = j + 1;
    } while (costTableCol < numAreas);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bf790 ?exitDirection@GlobalMap@@QAEJJJ@Z (GlobalMap::exitDirection)
// The way a door is crossed leaving an area, -1 when the door isn't on it.
int32_t GlobalMap::exitDirection(int32_t doorIndex, int32_t fromArea) {
  const uint32_t d = doorAt(this, doorIndex);
  if (get<int16_t>(d + D_AREA) == fromArea) return get<int8_t>(d + D_DIRECTION);
  if (get<int16_t>(d + D_AREA + 2) == fromArea) return get<int8_t>(d + D_DIRECTION + 1);
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006bf7e0 ?getDoorTiles@GlobalMap@@QAEXJJPAU_GlobalMapDoor@@@Z (GlobalMap::getDoorTiles)
// A copy of the area's door'th door. FIX (A): none into no record (the original wrote through address 0).
void GlobalMap::getDoorTiles(int32_t area, int32_t door, GlobalMapDoor* doorTiles) {
  if (doorTiles == nullptr) return;
  const int32_t index = get<int16_t>(get<uint32_t>(areaAt(this, area) + A_DOORS) + uint32_t(door) * INFO_SIZE);
  const uint32_t d = doorAt(this, index);
  auto* to = reinterpret_cast<uint8_t*>(doorTiles);
  for (uint32_t i = 0; i < DOOR_SIZE; i++) to[i] = get<uint8_t>(d + i);
}

// MCX.EXE 2.99.7.2601 @ 0x006bf830 ?getDoorWorldPos@GlobalMap@@QAE?AVvector_3d@@JJPAJ@Z (GlobalMap::getDoorWorldPos)
// A movement cell's middle (cell[0] its row, cell[1] its column) on the ground; the area and door aren't read.
// FIX (A): no cell, cell 0; no map, height 0 (the original read through address 0).
vector_3d GlobalMap::getDoorWorldPos(int32_t, int32_t, int32_t* cell) {
  const int32_t row = cell ? cell[0] : 0, col = cell ? cell[1] : 0;
  vector_3d pos{cellX(col), cellY(row), 0.0f};
  pos.z = GameMap ? GameMap->getTerrainElevation(pos) : 0.0f;
  return pos;
}

// MCX.EXE 2.99.7.2601 @ 0x006bf8b0 ?init@GlobalMap@@QAEJPAVScenarioMap@@JJJJ@Z (GlobalMap::init)
// The map tool's build from a scenario map (the whole map for -1, -1): the areas, the bridges, the doors, each
// area's doors and each door's links; under 256 areas the area map becomes bytes. Never called in the game.
int32_t GlobalMap::init(ScenarioMap* map, int32_t row, int32_t col, int32_t numRows, int32_t numCols) {
  Store store{this};
  if (numRows == -1) numRows = map ? map->height : 0;  // FIX (A): no map, none (the original read address 4)
  if (numCols == -1) numCols = map ? map->width : 0;
  init(numRows, numCols);
  startCol = col;
  startRow = row;
  calcAreas(map);
  calcBridges(map);
  calcGlobalDoors(map);
  // (Two empty loops over the areas and the doors: a debug print taken out.)
  calcAreaDoors();
  calcDoorLinks();
  if (numAreas < 0x100) {
    areaMapSmall = static_cast<uint8_t*>(heapMalloc(uint32_t(height) * uint32_t(width)));
    if (areaMapSmall == nullptr) Fatal(0, " Not Enough Memory for SmallAreaMap ", nullptr);
    for (int32_t r = 0; r < height; r++) {
      for (int32_t c = 0; c < width; c++) {
        const int16_t area = get<int16_t>(largeAt(this, r, c));
        put<uint8_t>(addr(areaMapSmall) + uint32_t(width) * uint32_t(r) + uint32_t(c),
                     area < 0 ? 0xff : uint8_t(area));
      }
    }
    heapFree(areaMap);
    areaMap = nullptr;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006bf9f0 ?setStartDoor@GlobalMap@@QAEXJ@Z (GlobalMap::setStartDoor)
// The search's start: the record after the doors, in the start area, linked at cost 1 to each of the area's doors,
// and each of those linked back to it (in its links' spare room).
void GlobalMap::setStartDoor(int32_t startArea) {
  const uint32_t s = doorAt(this, numDoors);
  put<int8_t>(s + D_DIRECTION, -1);
  put<int8_t>(s + D_DIRECTION + 1, -1);
  put<int16_t>(s + D_AREA, int16_t(startArea));
  put<int16_t>(s + D_AREA + 2, int16_t(startArea));
  put<int16_t>(s + D_ROW, 0);
  const uint32_t a = areaAt(this, startArea);
  put<int16_t>(s + D_COL, 0);
  put<uint8_t>(s + D_CELL_ROW, 0);
  const int8_t n = get<int8_t>(a + A_NUM_DOORS);
  put<uint8_t>(s + D_CELL_COL, 0);
  put<int8_t>(s + D_LENGTH, 0);
  put<int32_t>(s + D_OPEN, 1);
  put<int16_t>(s + D_AREA_COST, 1);
  put<int16_t>(s + D_AREA_COST + 2, 1);
  put<int8_t>(s + D_NUM_LINKS, n);
  put<int8_t>(s + D_NUM_LINKS + 1, 0);
  put<int32_t>(s + D_FROM, 1);
  if (n <= 0) return;
  for (int32_t k = 0; k < get<int8_t>(s + D_NUM_LINKS); k++) {
    const uint32_t info = get<uint32_t>(areaAt(this, startArea) + A_DOORS) + uint32_t(k) * INFO_SIZE;
    const int8_t side = get<int8_t>(info + 2);
    const int16_t door = get<int16_t>(info);
    const uint32_t link = get<uint32_t>(s + D_LINKS) + uint32_t(k) * LINK_SIZE;
    put<int16_t>(link, door);
    put<int8_t>(link + 2, side);
    put<int32_t>(link + 3, 1);
    const uint32_t o = doorAt(this, door);
    // The other door's link back, after its own (each address read afresh, as the original).
    auto back = [&] {
      return get<uint32_t>(o + D_LINKS + uint32_t(int32_t(side) * 4)) +
             uint32_t(int32_t(get<int8_t>(o + D_NUM_LINKS + uint32_t(int32_t(side))))) * LINK_SIZE;
    };
    put<int16_t>(back(), int16_t(numDoors));
    put<int8_t>(back() + 2, 0);
    put<int32_t>(back() + 3, 1);
    const uint32_t count = o + D_NUM_LINKS + uint32_t(int32_t(side));
    put<int8_t>(count, int8_t(get<int8_t>(count) + 1));
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bfb40 ?resetStartDoor@GlobalMap@@QAEXJ@Z (GlobalMap::resetStartDoor)
// The start's links back taken off the area's doors.
void GlobalMap::resetStartDoor(int32_t startArea) {
  const uint32_t s = doorAt(this, numDoors);
  for (int32_t k = 0; k < get<int8_t>(s + D_NUM_LINKS); k++) {
    const uint32_t info = get<uint32_t>(areaAt(this, startArea) + A_DOORS) + uint32_t(k) * INFO_SIZE;
    const uint32_t count =
        doorAt(this, get<int16_t>(info)) + D_NUM_LINKS + uint32_t(int32_t(get<int8_t>(info + 2)));
    put<int8_t>(count, int8_t(get<int8_t>(count) - 1));
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bfbd0 ?setGoalDoor@GlobalMap@@QAEXJ@Z (GlobalMap::setGoalDoor)
// The search's goal: the record after the start, as the start's, and the goal area's sector for the guesses.
void GlobalMap::setGoalDoor(int32_t goalArea) {
  Store store{this};
  if (goalArea < 0 || goalArea >= numAreas) {
    char text[256];
    std::snprintf(text, sizeof text, " GlobalMap.setGoalDoor: bad goalArea (%d of %d) ", goalArea, numAreas);
    Fatal(0, text, nullptr);
  }
  const uint32_t a = areaAt(this, goalArea);
  const uint32_t g = doorAt(this, numDoors + 1);
  put<int16_t>(g + D_AREA, int16_t(goalArea));
  put<int16_t>(g + D_AREA + 2, int16_t(goalArea));
  goalSectorRow = get<int16_t>(a + A_SECTOR_R);
  const int8_t n = int8_t(get<int16_t>(a + A_NUM_DOORS));
  goalSectorCol = get<int16_t>(a + A_SECTOR_C);
  put<int8_t>(g + D_DIRECTION, -1);
  put<int8_t>(g + D_DIRECTION + 1, -1);
  put<int16_t>(g + D_ROW, 0);
  put<int16_t>(g + D_COL, 0);
  put<uint8_t>(g + D_CELL_ROW, 0);
  put<uint8_t>(g + D_CELL_COL, 0);
  put<int8_t>(g + D_LENGTH, 0);
  put<int32_t>(g + D_OPEN, 1);
  put<int16_t>(g + D_AREA_COST, 1);
  put<int16_t>(g + D_AREA_COST + 2, 1);
  put<int8_t>(g + D_NUM_LINKS, n);
  put<int8_t>(g + D_NUM_LINKS + 1, 0);
  if (n <= 0) return;
  for (int32_t k = 0; k < get<int8_t>(g + D_NUM_LINKS); k++) {
    const uint32_t info = uint32_t(k) * INFO_SIZE + get<uint32_t>(areaAt(this, goalArea) + A_DOORS);
    const int16_t door = get<int16_t>(info);
    const int8_t side = get<int8_t>(info + 2);
    const uint32_t link = uint32_t(k) * LINK_SIZE + get<uint32_t>(g + D_LINKS);
    put<int16_t>(link, door);
    put<int8_t>(link + 2, side);
    put<int32_t>(link + 3, 1);
    Assert(door >= 0 && door < numDoors + 2, uint32_t(int32_t(door)), " GlobalMap.setGoalDoor: bad doorIndex ",
           nullptr);
    const uint32_t o = doorAt(this, door);
    auto back = [&] {
      return uint32_t(int32_t(get<int8_t>(o + D_NUM_LINKS + uint32_t(int32_t(side))))) * LINK_SIZE +
             get<uint32_t>(o + D_LINKS + uint32_t(int32_t(side) * 4));
    };
    put<int16_t>(back(), int16_t(int16_t(numDoors) + 1));
    put<int8_t>(back() + 2, 0);
    put<int32_t>(back() + 3, 1);
    const uint32_t count = o + D_NUM_LINKS + uint32_t(int32_t(side));
    put<int8_t>(count, int8_t(get<int8_t>(count) + 1));
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bfda0 ?resetGoalDoor@GlobalMap@@QAEXJ@Z (GlobalMap::resetGoalDoor)
void GlobalMap::resetGoalDoor(int32_t goalArea) {
  const uint32_t g = doorAt(this, numDoors + 1);
  for (int32_t k = 0; k < get<int8_t>(g + D_NUM_LINKS); k++) {
    const uint32_t info = get<uint32_t>(areaAt(this, goalArea) + A_DOORS) + uint32_t(k) * INFO_SIZE;
    const uint32_t count =
        doorAt(this, get<int16_t>(info)) + D_NUM_LINKS + uint32_t(int32_t(get<int8_t>(info + 2)));
    put<int8_t>(count, int8_t(get<int8_t>(count) - 1));
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006bfe30 ?calcHPrime@GlobalMap@@QAEJJ@Z (GlobalMap::calcHPrime)
// The search's guess from a door to the goal: sectors across and down from the middle of its two areas' sectors.
int32_t GlobalMap::calcHPrime(int32_t door) {
  Assert(door >= 0 && door < numDoors + 2, 0xffffffff, " CalcHPrime: Bad Door ", nullptr);
  const uint32_t d = doorAt(this, door);
  const uint32_t a1 = areaAt(this, get<int16_t>(d + D_AREA + 2)), a0 = areaAt(this, get<int16_t>(d + D_AREA));
  const int32_t r = (get<int16_t>(a1 + A_SECTOR_R) + get<int16_t>(a0 + A_SECTOR_R)) / 2;
  const int32_t c = (get<int16_t>(a0 + A_SECTOR_C) + get<int16_t>(a1 + A_SECTOR_C)) / 2;
  const int32_t down = goalSectorRow < r ? r - goalSectorRow : goalSectorRow - r;
  return goalSectorCol < c ? down + (c - goalSectorCol) : down + (goalSectorCol - c);
}

// MCX.EXE 2.99.7.2601 @ 0x006bfef0 ?calcPath@GlobalMap@@QAEJJJPAU_GlobalPathStep@@@Z (GlobalMap::calcPath)
// The A* search over the doors from the start area to the goal area (docs/pathfinding.md, "The long-range
// search"): links of 10000 and over and closed doors are walls. The route, its steps written from the last back:
// the area each crosses and the door it leaves by. Its length (0: none; -1: an area of -1), also kept in the cost
// table (255 for longer).
int32_t GlobalMap::calcPath(int32_t startArea, int32_t goalArea, GlobalPathStep* path) {
  if (startArea == -1 || goalArea == -1) return -1;
  if (openList == nullptr) {
    openList = new PriorityQueue;
    openList->pqList = nullptr;
    openList->numItems = 0;
    openList->init(5000, -2000000);
  }
  const int32_t startDoor = numDoors, goalDoor = numDoors + 1;
  for (int32_t i = 0; i < numDoors + 2; i++) {
    const uint32_t d = doorAt(this, i);
    put<int32_t>(d + D_COST, 1);
    put<int32_t>(d + D_PARENT, -1);
    put<int32_t>(d + D_FROM, -1);
    put<uint32_t>(d + D_FLAGS, 0);
    put<int32_t>(d + D_G, 0);
    put<int32_t>(d + D_HPRIME, -1);
    put<int32_t>(d + D_FPRIME, 0);
  }
  setStartDoor(startArea);
  setGoalDoor(goalArea);
  openList->numItems = 0;
  // FIX (A): the node words after the key and id are 0; the original's are what its stack held (unset).
  PQNode first{0, startDoor, {0, 0}};
  if (openList->insert(first) != 0) Fatal(0, "PathFind OPEN overflow", nullptr);
  bool found = false;
  put<uint32_t>(doorAt(this, startDoor) + D_FLAGS, get<uint32_t>(doorAt(this, startDoor) + D_FLAGS) | 1);
  while (openList->numItems != 0) {
    PQNode best;
    openList->remove(best);
    const int32_t cur = best.id;
    const uint32_t rec = doorAt(this, cur);
    const int32_t g = get<int32_t>(rec + D_G);
    put<uint32_t>(rec + D_FLAGS, (get<uint32_t>(rec + D_FLAGS) & ~1u) | 2);
    if (cur == goalDoor) {
      found = true;
      break;
    }
    const int32_t from = get<int32_t>(rec + D_FROM);
    const uint32_t side = uint32_t(1 - from);
    const int32_t area = get<int16_t>(rec + D_AREA + side * 2);
    const int32_t numLinks = get<int8_t>(rec + 0x16 - uint32_t(from));
    for (int32_t k = 0; k < numLinks; k++) {
      const uint32_t link = get<uint32_t>(rec + D_LINKS + side * 4) + uint32_t(k) * LINK_SIZE;
      const int32_t next = get<int16_t>(link);
      Assert(next >= 0 && next < numDoors + 2, 0, " Bad Door Index ", nullptr);
      const int32_t cost = get<int32_t>(link + 3);
      const uint32_t n = doorAt(this, next);
      if (get<int32_t>(n + D_OPEN) == 0 || cost >= 10000) continue;
      if (get<int32_t>(n + D_HPRIME) == -1) put<int32_t>(n + D_HPRIME, calcHPrime(next));
      const int32_t newG = add(g, cost);
      const int32_t nextFrom = get<int16_t>(n + D_AREA + 2) == area;
      const uint32_t flags = get<uint32_t>(n + D_FLAGS);
      if ((flags & 1) == 0 && (flags & 2) == 0) {
        // Not yet reached: onto the open list.
        put<int32_t>(n + D_FROM, nextFrom);
        put<int32_t>(n + D_PARENT, cur);
        put<int32_t>(n + D_G, newG);
        const int32_t f = add(newG, get<int32_t>(n + D_HPRIME));
        put<int32_t>(n + D_COST, cost);
        put<int32_t>(n + D_FPRIME, f);
        PQNode item{f, next, {0, 0}};
        if (openList->insert(item) != 0) Fatal(0, "PathFind OPEN overflow", nullptr);
        put<uint32_t>(n + D_FLAGS, get<uint32_t>(n + D_FLAGS) | 1);
      } else if ((flags & 1) == 0) {
        // Closed, and reached cheaper: the saving carried on through its links.
        if (!(newG < get<int32_t>(n + D_G))) continue;
        put<int32_t>(n + D_COST, cost);
        put<int32_t>(n + D_PARENT, cur);
        put<int32_t>(n + D_FROM, nextFrom);
        Assert(next >= 0 && next < numDoors + 2 && (nextFrom == 0 || nextFrom == 1) && g >= 0, 0xffffffff,
               " Bad Door Propogate ", nullptr);
        const uint32_t m = doorAt(this, next);
        if (!(newG < get<int32_t>(m + D_G))) continue;
        put<int32_t>(m + D_G, newG);
        put<int32_t>(m + D_FPRIME, add(get<int32_t>(m + D_HPRIME), newG));
        if ((get<uint8_t>(m + D_FLAGS) & 1) == 0) {
          const uint32_t side2 = uint32_t(1 - nextFrom);
          const int32_t n2 = get<int8_t>(m + 0x16 - uint32_t(nextFrom));
          for (int32_t j = 0; j < n2; j++) {
            const uint32_t link2 = get<uint32_t>(m + D_LINKS + side2 * 4) + uint32_t(j) * LINK_SIZE;
            const int32_t d2 = get<int16_t>(link2);
            Assert(d2 >= 0 && d2 < numDoors + 2, 0, " Bad Door Index ", nullptr);
            const int32_t c2 = get<int32_t>(link2 + 3);
            const uint32_t r2 = doorAt(this, d2);
            const int32_t from2 = get<int16_t>(r2 + D_AREA + 2) == get<int16_t>(m + D_AREA + side2 * 2);
            if (get<int32_t>(r2 + D_OPEN) == 0 || c2 >= 10000 || get<int32_t>(r2 + D_HPRIME) == -1) continue;
            // Quirk (kept): a door whose parent this is gets this door's side, not its own (docs/pathfinding.md).
            if (next == get<int32_t>(r2 + D_PARENT)) {
              propogateCost(d2, c2, int32_t(side2), get<int32_t>(m + D_G));
            } else if (add(get<int32_t>(m + D_G), c2) < get<int32_t>(r2 + D_G)) {
              put<int32_t>(r2 + D_COST, c2);
              put<int32_t>(r2 + D_PARENT, next);
              put<int32_t>(r2 + D_FROM, from2);
              propogateCost(d2, c2, from2, get<int32_t>(m + D_G));
            }
          }
        } else {
          // (Never reached: the door isn't open here.)
          if (openList->find(next) == 0) {
            char text[128];
            std::snprintf(text, sizeof text,
                          "GlobalMap.propogateCost: Cannot find globalmap door [%d, %d, %d, %d] for change\n", next,
                          cost, nextFrom, g);
            DebugOpenList(text);
            Fatal(0, "GlobalMap.propogateCost: Save OPENLIST.DBG file for Glenn!", nullptr);
          }
          changeKey(next, get<int32_t>(m + D_FPRIME));  // quirk: the door's number for the queue's index
        }
      } else if (newG < get<int32_t>(n + D_G)) {
        // On the open list, reached cheaper: its key lowered.
        put<int32_t>(n + D_FROM, nextFrom);
        put<int32_t>(n + D_COST, cost);
        put<int32_t>(n + D_FPRIME, add(get<int32_t>(n + D_HPRIME), newG));
        put<int32_t>(n + D_PARENT, cur);
        put<int32_t>(n + D_G, newG);
        const int32_t index = openList->find(next);
        if (index == 0) {
          char text[128];
          std::snprintf(text, sizeof text,
                        "GlobalMap.calcPath: Cannot find globalmap door [%d, %d, %d, %d] for change\n", next, k,
                        nextFrom, cost);
          DebugOpenList(text);
          Fatal(0, "GlobalMap.calcPath: Save OPENLIST.DBG file for Glenn!", nullptr);
        }
        openList->change(index, get<int32_t>(n + D_FPRIME));
      }
    }
  }
  resetStartDoor(startArea);
  resetGoalDoor(goalArea);
  if (!found) return 0;
  int32_t count = 1;
  for (int32_t d = goalDoor; d != startDoor; d = get<int32_t>(doorAt(this, d) + D_PARENT)) count++;
  const int32_t steps = count - 1;
  Assert(steps < 0x50, uint32_t(steps), " Too Many Long Range Move Steps ", nullptr);
  int32_t d = goalDoor, toGoal = 0;
  for (int32_t i = steps - 1; i >= 0; i--) {
    const uint32_t rec = doorAt(this, d);
    const int32_t from = get<int32_t>(rec + D_FROM);
    // FIX (A): steps past the caller's 0x50 aren't written (the original wrote past its buffer).
    if (path && i < MAX_GLOBAL_PATH_STEPS) {
      path[i].area = get<int16_t>(rec + D_AREA + uint32_t(from) * 2);
      path[i].exitDoor = d;
      path[i].costLeft = toGoal;
    }
    toGoal = add(toGoal, get<int32_t>(rec + D_COST));
    d = get<int32_t>(rec + D_PARENT);
  }
  if (pathCostTable) {
    const uint32_t at = addr(pathCostTable) + uint32_t(goalArea) + uint32_t(numAreas) * uint32_t(startArea);
    if (uint32_t(get<uint8_t>(at)) != uint32_t(steps)) put<uint8_t>(at, count > 0xff ? 0xff : uint8_t(steps));
  }
  return steps;
}

// MCX.EXE 2.99.7.2601 @ 0x006c0540 ?propogateCost@GlobalMap@@QAEXJJJJ@Z (GlobalMap::propogateCost)
// A cheaper way to a door, carried on through its links to the doors it leads to; one on the open list has its key
// changed instead (quirk, kept: by its door number, not its place in the queue).
void GlobalMap::propogateCost(int32_t door, int32_t cost, int32_t entrySide, int32_t g) {
  Assert(door >= 0 && door < numDoors + 2 && (entrySide == 0 || entrySide == 1) && g >= 0, 0xffffffff,
         " Bad Door Propogate ", nullptr);
  const int32_t newG = add(cost, g);
  const uint32_t rec = doorAt(this, door);
  if (!(newG < get<int32_t>(rec + D_G))) return;
  put<int32_t>(rec + D_G, newG);
  put<int32_t>(rec + D_FPRIME, add(get<int32_t>(rec + D_HPRIME), newG));
  if ((get<uint8_t>(rec + D_FLAGS) & 1) != 0) {
    if (openList == nullptr || openList->find(door) == 0) {  // FIX (A): no queue, as not found
      char text[128];
      std::snprintf(text, sizeof text,
                    "GlobalMap.propogateCost: Cannot find globalmap door [%d, %d, %d, %d] for change\n", door, cost,
                    entrySide, g);
      DebugOpenList(text);
      Fatal(0, "GlobalMap.propogateCost: Save OPENLIST.DBG file for Glenn!", nullptr);
    }
    changeKey(door, get<int32_t>(rec + D_FPRIME));
    return;
  }
  const uint32_t side = uint32_t(1 - entrySide);
  const int32_t numLinks = get<int8_t>(rec + 0x16 - uint32_t(entrySide));
  for (int32_t k = 0; k < numLinks; k++) {
    const uint32_t link = get<uint32_t>(rec + D_LINKS + side * 4) + uint32_t(k) * LINK_SIZE;
    const int32_t next = get<int16_t>(link);
    Assert(next >= 0 && next < numDoors + 2, 0, " Bad Door Index ", nullptr);
    const int32_t c = get<int32_t>(link + 3);
    const uint32_t n = doorAt(this, next);
    const int32_t nextFrom = get<int16_t>(n + D_AREA + 2) == get<int16_t>(rec + D_AREA + side * 2);
    if (get<int32_t>(n + D_OPEN) == 0 || c >= 10000 || get<int32_t>(n + D_HPRIME) == -1) continue;
    if (door == get<int32_t>(n + D_PARENT)) {
      propogateCost(next, c, int32_t(side), get<int32_t>(rec + D_G));  // quirk: this door's side, as calcPath's
    } else if (add(get<int32_t>(rec + D_G), c) < get<int32_t>(n + D_G)) {
      put<int32_t>(n + D_COST, c);
      put<int32_t>(n + D_PARENT, door);
      put<int32_t>(n + D_FROM, nextFrom);
      propogateCost(next, c, nextFrom, get<int32_t>(rec + D_G));
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006c0740 ?calcPath@GlobalMap@@QAEJVvector_3d@@0PAU_GlobalPathStep@@@Z (GlobalMap::calcPath)
// The route between two world positions' areas. FIX (A): no map, vertex (0, 0) (the original called through
// address 0).
int32_t GlobalMap::calcPath(vector_3d start, vector_3d goal, GlobalPathStep* path) {
  int32_t startRow = 0, startCol = 0, goalRow = 0, goalCol = 0;
  if (GameMap) {
    GameMap->worldToMapTilePos(start, startRow, startCol);
    GameMap->worldToMapTilePos(goal, goalRow, goalCol);
  }
  auto areaOf = [&](int32_t row, int32_t col) {
    const uint32_t i = uint32_t(width) * uint32_t(row) + uint32_t(col);
    if (areaMapSmall) {
      const int32_t a = get<uint8_t>(addr(areaMapSmall) + i);
      return a == 0xff ? -1 : a;
    }
    const int32_t a = get<int16_t>(addr(areaMap) + i * 2);
    return a < 0 ? -1 : a;
  };
  const int32_t startArea = areaOf(startRow, startCol);
  const int32_t goalArea = areaOf(goalRow, goalCol);
  return calcPath(startArea, goalArea, path);
}

// MCX.EXE 2.99.7.2601 @ 0x006c0820 ?getPathCost@GlobalMap@@QAEJJJ@Z (GlobalMap::getPathCost)
// The cost table's doors from one area to another; 0 for no area.
int32_t GlobalMap::getPathCost(int32_t startArea, int32_t goalArea) {
  if (startArea < 0 || goalArea < 0) return 0;
  return get<uint8_t>(addr(pathCostTable) + uint32_t(numAreas) * uint32_t(startArea) + uint32_t(goalArea));
}

// MCX.EXE 2.99.7.2601 @ 0x006c0860 ?openDoor@GlobalMap@@QAEXJ@Z (GlobalMap::openDoor)
void GlobalMap::openDoor(int32_t door) { put<int32_t>(doorAt(this, door) + D_OPEN, 1); }

// MCX.EXE 2.99.7.2601 @ 0x006c0890 ?closeDoor@GlobalMap@@QAEXJ@Z (GlobalMap::closeDoor)
void GlobalMap::closeDoor(int32_t door) { put<int32_t>(doorAt(this, door) + D_OPEN, 0); }

// MCX.EXE 2.99.7.2601 @ 0x006c08c0 ?closeArea@GlobalMap@@QAEXJ@Z (GlobalMap::closeArea)
// An area shut (a bridge destroyed): its doors closed and no route to or from it in the cost table.
void GlobalMap::closeArea(int32_t area) {
  const uint32_t a = areaAt(this, area);
  put<int32_t>(a + A_CLOSED, 1);
  for (int32_t k = 0; k < get<int8_t>(a + A_NUM_DOORS); k++)
    closeDoor(get<int16_t>(get<uint32_t>(a + A_DOORS) + uint32_t(k) * INFO_SIZE));
  for (int32_t i = 0; i < numAreas; i++) {
    put<uint8_t>(addr(pathCostTable) + uint32_t(numAreas) * uint32_t(i) + uint32_t(area), 0);
    put<uint8_t>(addr(pathCostTable) + uint32_t(numAreas) * uint32_t(area) + uint32_t(i), 0);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006c0950 ?print@GlobalMap@@QAEXPADJJJJ@Z (GlobalMap::print)
// A debug picture of the large area map into a text file: each vertex's area in hex, "** " none, ">< " can't be
// crossed. Quirk (kept): it prints only when there is no large map, so the original read through address 0. FIX (A):
// those reads are 0, and a row stops at the line's 500 bytes. Never called; preserved.
void GlobalMap::print(char* fileName, int32_t row, int32_t col, int32_t rows, int32_t cols) {
  if (areaMap != nullptr) return;
  File* f = new File;
  f->create(fileName);
  char line[500];
  std::snprintf(line, sizeof line, "ULr: %d, ULc: %d, h: %d, w: %d\n", row, col, rows, cols);
  f->writeString(line);
  for (int32_t r = row; r < row + rows; r++) {
    line[0] = '\0';
    for (int32_t c = col; c < col + cols; c++) {
      const int16_t area = get<int16_t>((uint32_t(width) * uint32_t(r) + uint32_t(c)) * 2);
      char hex[16];
      const char* text = ">< ";
      if (area == -1) {
        text = "** ";
      } else if (area != -2) {
        std::snprintf(hex, sizeof hex, "%02x ", int32_t(area));
        text = hex;
      }
      std::strncat(line, text, sizeof line - 1 - std::strlen(line));
    }
    std::strncat(line, "\n", sizeof line - 1 - std::strlen(line));
    f->writeString(line);
  }
  f->writeString("\n");
  f->close();
  delete f;
}

// MCX.EXE 2.99.7.2601 @ 0x006c0b20 ?destroy@GlobalMap@@QAEXXZ (GlobalMap::destroy)
// Everything freed. The areas' door lists and the doors' links are freed one by one only when they aren't in the
// .gmm's single blocks.
void GlobalMap::destroy() {
  Store store{this};
  if (areaMapSmall) {
    heapFree(areaMapSmall);
    areaMapSmall = nullptr;
  }
  if (areaMap) {
    heapFree(areaMap);
    areaMap = nullptr;
  }
  if (areas) {
    if (doorInfos == nullptr) {
      for (int32_t i = 0; i < numAreas + 1; i++) {
        const uint32_t at = areaAt(this, i) + A_DOORS;
        if (const uint32_t list = get<uint32_t>(at)) {
          heapFreeAt(list);
          put<uint32_t>(at, 0);
        }
      }
    }
    heapFree(areas);
    areas = nullptr;
  }
  if (doors) {
    if (doorLinks == nullptr) {
      for (int32_t i = 0; i < numDoors + 2; i++) {
        for (uint32_t side = 0; side < 2; side++) {
          const uint32_t at = doorAt(this, i) + D_LINKS + side * 4;
          if (const uint32_t links = get<uint32_t>(at)) {
            heapFreeAt(links);
            put<uint32_t>(at, 0);
          }
        }
      }
    }
    heapFree(doors);
    doors = nullptr;
  }
  if (doorInfos) {
    heapFree(doorInfos);
    doorInfos = nullptr;
  }
  if (doorLinks) {
    heapFree(doorLinks);
    doorLinks = nullptr;
  }
  if (pathCostTable) {
    heapFree(pathCostTable);
    pathCostTable = nullptr;
  }
}
