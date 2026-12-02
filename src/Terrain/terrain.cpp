// L:\mcx\Terrain\Terrain.cpp: the terrain read from the game's files and the lookups on it. Its drawing (update,
// render, the windows' cameras) is MC1-46. docs/terrain.md.
#include "Terrain/terrain.h"

#include <cmath>
#include <cstring>

#include "Engine/bitflag.h"
#include "Lib/Cident.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Terrain/terrtxm.h"
#include "Terrain/vertex.h"
#include "ai/move.h"
#include "crt/ftol.h"
#include "gui/asystem.h"

int32_t Terrain::verticesBlockSide = 0;
int32_t Terrain::blocksMapSide = 0;
int32_t Terrain::blocksToCache = 0;
int32_t Terrain::totalBlocks = 0;
int32_t Terrain::totalVertices = 0;
int32_t Terrain::visibleVerticesPerSide = 0;
int32_t Terrain::visibleBlocksPerSide = 0;
float Terrain::metersPerElevLevel = 0;
float Terrain::metersPerVertex = 0;
float Terrain::OneOvermetersPerVertex = 0;
float Terrain::OneOververticesBlockSide = 0;
int32_t Terrain::verticesMapSide = 0;
float Terrain::metersPerVertexDivMAPCELL_DIM = 0;
float Terrain::metersMapSide = 0;
float Terrain::metersBlockSide = 0;
UserHeap* Terrain::terrainHeap = nullptr;
PANE* Terrain::terrainPane = nullptr;
WINDOW* Terrain::terrainWindow = nullptr;
char* Terrain::terrainName = nullptr;
int32_t* Terrain::screenPosX = nullptr;
int32_t* Terrain::screenPosY = nullptr;
int32_t* Terrain::blockOffsets = nullptr;
int32_t Terrain::currentPass = 0;
int32_t Terrain::forceRedraw = 0;
MapBlockManager* Terrain::mapBlockManager = nullptr;
void* Terrain::terrainObjectManager = nullptr;
TerrainTiles* Terrain::terrainTiles = nullptr;
VertexManager* Terrain::vertexManager = nullptr;
TerrainTileManager* Terrain::terrainTileManager = nullptr;
TacticalMap* Terrain::terrainTacticalMap = nullptr;
ByteFlag* Terrain::terrainVisibleBits = nullptr;
BitFlag* Terrain::ISSeenBits = nullptr;
ByteFlag* Terrain::ClanVisibleBits = nullptr;
BitFlag* Terrain::ClanSeenBits = nullptr;
vector_3d Terrain::mapTopLeft3d100{};
vector_3d Terrain::mapTopLeft3d50{};
vector_2d Terrain::mapTopLeft2d100{};
vector_2d Terrain::mapTopLeft2d50{};

Terrain* land = nullptr;
vector_2d prevPosition{};
uint32_t blockMemSize = 0;
int32_t usedBlockList[0x144];
int32_t moverBlockList[0x144];
int32_t visualRangeTable[256];
TerrainHooks terrainHooks;

namespace {
constexpr int32_t NO_RAM_FOR_TERRAIN = -0x4555fff0;  // 0xbaaa0010
constexpr int32_t LIST_LONGS = 0x144;

// The vertex a world position lies in, counted from the map's top left (markSeen's and markRadiusSeen's).
void vertexOf(const vector_3d& pos, int32_t& col, int32_t& row) {
  const double over = Terrain::OneOvermetersPerVertex;
  const float fromTop = float(double(Terrain::mapTopLeft3d100.y) - double(pos.y));
  const float c = float(std::floor(over * (double(pos.x) - double(Terrain::mapTopLeft3d100.x))));
  const float r = float(std::floor(over * double(fromTop)));
  col = crt_ftol(std::floor(double(c)));
  row = crt_ftol(std::floor(double(r)));
}

void addToList(int32_t* list, int32_t block) {
  for (int32_t i = 0; i < LIST_LONGS; i++) {
    if (list[i] == block) return;
    if (list[i] == -1) {
      list[i] = block;
      return;
    }
  }
}

void clearOne(int32_t* list) {
  if (blockMemSize == 0) blockMemSize = 0x510;
  // FIX (A): a size past the list is cut to it (the original filled on over what follows).
  std::memset(list, 0xff, blockMemSize < sizeof(usedBlockList) ? blockMemSize : sizeof(usedBlockList));
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0073b1f0 ?RevealAll@@YAXXZ (RevealAll)
// The whole map seen by the Inner Sphere (a cheat's): a circle of 10000 meters round the map's middle.
void RevealAll() {
  if (land == nullptr) return;
  vector_3d middle{0.0f, 0.0f, 0.0f};
  vector_3d facing{0.0f, 0.0f, 0.0f};  // not looked at
  land->markRadiusSeen(middle, facing, 360.0f, 10000.0f, 1);
}

// MCX.EXE 2.99.7.2601 @ 0x0073b240 ?addBlockToList@@YAXJ@Z (addBlockToList)
// A block added to the drawing's list unless there already; a full list (324) takes no more.
void addBlockToList(int32_t block) { addToList(usedBlockList, block); }

// MCX.EXE 2.99.7.2601 @ 0x0073b280 ?addMoverToList@@YAXJ@Z (addMoverToList)
void addMoverToList(int32_t block) { addToList(moverBlockList, block); }

// MCX.EXE 2.99.7.2601 @ 0x0073b2c0 ?clearList@@YAXXZ (clearList)
void clearList() { clearOne(usedBlockList); }

// MCX.EXE 2.99.7.2601 @ 0x0073b2f0 ?clearMoverList@@YAXXZ (clearMoverList)
void clearMoverList() { clearOne(moverBlockList); }

// MCX.EXE 2.99.7.2601 @ 0x0073b320 ?getTerrainWindow@Terrain@@QAEPAVTerrainWindow@@J@Z (Terrain::getTerrainWindow)
TerrainWindow* Terrain::getTerrainWindow(int32_t window) { return &windows[window]; }

// MCX.EXE 2.99.7.2601 @ 0x0073b340 ?init@Terrain@@UAEXXZ (Terrain::init)
void Terrain::init() {
  field0c = -1;
  field08 = 0;
  field10 = 0;
  windows = nullptr;
  numberOfWindows = 0;
  field04 = 1;
  field20 = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0073b360 ?init@Terrain@@QAEJPAD@Z (Terrain::init)
// The map `name` (its .fit, .elv and .pre in terrainPath, its tiles in tilePath): the sizes, the heap, the tile
// cache, what each side has seen, the windows' pools, then the objects on it and the tactical map (hooks). 0, or
// the first error met.
int32_t Terrain::init(const char* name) {
  clearList();
  clearMoverList();
  const size_t length = std::strlen(name);
  terrainName = static_cast<char*>(::operator new(length + 1));
  std::strncpy(terrainName, name, length);
  terrainName[length] = '\0';
  FullPathFileName fitName;
  fitName.init(terrainPath, name, ".fit");
  FitIniFile fit;
  int32_t result = fit.open(fitName, READ, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("TerrainData")) != 0) return result;
  if ((result = fit.readIdLong("VerticesBlockSide", verticesBlockSide)) != 0) return result;
  if ((result = fit.readIdLong("BlocksMapSide", blocksMapSide)) != 0) return result;
  if ((result = fit.readIdFloat("MetersPerElevLevel", metersPerElevLevel)) != 0) return result;
  if ((result = fit.readIdFloat("MetersPerVertex", metersPerVertex)) != 0) return result;
  if ((result = fit.readIdLong("VisibleVerticesPerSide", visibleVerticesPerSide)) != 0) return result;
  if ((result = fit.readIdLong("NumberOfWindows", numberOfWindows)) != 0) return result;
  if ((result = fit.readIdULong("TerrainHeapSize", terrainHeapSize)) != 0) return result;
  if ((result = fit.seekBlock("TileData")) != 0) return result;
  uint32_t tileHeapSize = 0;
  if ((result = fit.readIdULong("TerrainTileHeapSize", tileHeapSize)) != 0) return result;
  char tileFileName[80];
  if ((result = fit.readIdString("TerrainTileFile", tileFileName, 0x4f)) != 0) return result;

  terrainHeap = new UserHeap;
  terrainHeapSize = uint32_t((verticesBlockSide * verticesBlockSide * 8 + 4) * blocksMapSide * blocksMapSide) +
                    0x18 + terrainHeapSize / 100;
  terrainHeap->init(terrainHeapSize, nullptr);  // what it answers isn't looked at
  totalBlocks = blocksMapSide * blocksMapSide;
  totalVertices = verticesBlockSide * verticesBlockSide;
  const int32_t mapVertices = totalBlocks * totalVertices;
  screenPosX = static_cast<int32_t*>(terrainHeap->malloc(uint32_t(mapVertices) * 4));
  screenPosY = static_cast<int32_t*>(terrainHeap->malloc(uint32_t(mapVertices) * 4));
  for (int32_t i = 0; i < mapVertices; i++) screenPosX[i] = 0x11111111;
  blockOffsets = static_cast<int32_t*>(terrainHeap->malloc(uint32_t(totalBlocks) * 4));
  for (int32_t i = 0; i < totalBlocks; i++) blockOffsets[i] = i * totalVertices;

  terrainTiles = new TerrainTiles;
  result = terrainTiles->init(tileFileName, int32_t(tileHeapSize));
  if (result != 0) return result;
  terrainTiles->preload(name);

  visibleBlocksPerSide =
      crt_ftol(std::floor(double(visibleVerticesPerSide) / double(verticesBlockSide) + 0.5));
  if ((visibleBlocksPerSide & 1) == 0) visibleBlocksPerSide++;
  if (visibleBlocksPerSide < 3) visibleBlocksPerSide = 3;
  const int32_t side = blocksMapSide * verticesBlockSide;
  metersBlockSide = float(double(verticesBlockSide) * double(metersPerVertex));
  metersMapSide = float(double(blocksMapSide) * double(metersBlockSide));
  OneOvermetersPerVertex = float(1.0 / double(metersPerVertex));
  blocksToCache = numberOfWindows * visibleBlocksPerSide * visibleBlocksPerSide;
  metersPerVertexDivMAPCELL_DIM = float(double(metersPerVertex) * double(0.33333334f));
  OneOververticesBlockSide = float(1.0 / double(verticesBlockSide));
  verticesMapSide = side >> 1;
  mapTopLeft3d100.x = metersMapSide * -0.5f;
  mapTopLeft3d100.y = metersMapSide * 0.5f;

  terrainVisibleBits = new ByteFlag;
  ISSeenBits = new BitFlag;
  ClanVisibleBits = new ByteFlag;
  ClanSeenBits = new BitFlag;
  terrainVisibleBits->init(uint32_t(side), uint32_t(side), 0);
  ISSeenBits->init(uint32_t(side), uint32_t(side), 0);
  ClanVisibleBits->init(uint32_t(side), uint32_t(side), 0);
  ClanSeenBits->init(uint32_t(side), uint32_t(side), 0);
  windows = new TerrainWindow[size_t(numberOfWindows)];

  mapBlockManager = new MapBlockManager;
  if (mapBlockManager == nullptr) return NO_RAM_FOR_TERRAIN;  // FIX (A): the original reads the blocks at address 0
  result = mapBlockManager->init(name, totalBlocks, totalVertices * 8);
  if (result != 0) return result;
  mapTopLeft3d100.z = mapBlockManager->getTopLeftElevation();

  // The windows' pools: a table of numberOfWindows stretches at each heap's start, then the stretches.
  const int32_t vertexBytes = visibleVerticesPerSide * visibleVerticesPerSide * 0x18;
  vertexManager = new VertexManager;
  if (vertexManager == nullptr) return NO_RAM_FOR_TERRAIN;  // FIX (A): the original reads +0x20 of address 0
  if (vertexManager->windowVertices == nullptr) {
    if ((result = vertexManager->createHeap(uint32_t((vertexBytes + 4) * numberOfWindows))) != 0) return result;
    if ((result = vertexManager->commitHeap(0)) != 0) return result;
    vertexManager->windowVertices = reinterpret_cast<uint32_t*>(vertexManager->getHeapPtr());
    for (int32_t i = 0; i < numberOfWindows; i++)
      vertexManager->windowVertices[i] =
          vertexManager->addressOf(vertexManager->getHeapPtr() + numberOfWindows * 4 + i * vertexBytes);
  }
  const int32_t tileBytes = visibleVerticesPerSide * visibleVerticesPerSide * 0x1c;
  terrainTileManager = new TerrainTileManager;
  if (terrainTileManager == nullptr) return NO_RAM_FOR_TERRAIN;  // FIX (A): as vertexManager's
  if (terrainTileManager->windowTiles == nullptr) {
    if ((result = terrainTileManager->createHeap(uint32_t((tileBytes + 4) * numberOfWindows))) != 0) return result;
    if ((result = terrainTileManager->commitHeap(0)) != 0) return result;
    terrainTileManager->windowTiles = reinterpret_cast<uint32_t*>(terrainTileManager->getHeapPtr());
    for (int32_t i = 0; i < numberOfWindows; i++)
      terrainTileManager->windowTiles[i] =
          terrainTileManager->addressOf(terrainTileManager->getHeapPtr() + i * tileBytes + numberOfWindows * 4);
  }

  // ObjectBlockManager (0x18 bytes, cleared) and the tactical map: step 5's, through the hooks.
  terrainObjectManager = ::operator new(0x18);
  std::memset(terrainObjectManager, 0, 0x18);
  if (terrainHooks.objectBlocksInit && (result = terrainHooks.objectBlocksInit(name)) != 0) return result;
  if (terrainHooks.tacticalMapInit && (result = terrainHooks.tacticalMapInit(&terrainTacticalMap)) != 0)
    return result;
  fit.close();

  const float s = float(std::sin(0.523598775597));
  const float c = float(std::cos(0.523598775597));
  prevPosition = vector_2d{0.0f, 0.0f};
  field2c = 0;
  viewSin = s;
  viewCos = c;
  // The corner turned 30 degrees (the drawing's view), and both at half scale.
  const vector_3d& tl = mapTopLeft3d100;
  mapTopLeft2d100.x = float(double(tl.x) * double(c) + double(tl.y) * double(c));
  mapTopLeft2d100.y = float(double(tl.x) * double(s) - double(tl.y) * double(s));
  mapTopLeft3d50.x = tl.x * 0.5f;
  mapTopLeft3d50.y = tl.y * 0.5f;
  mapTopLeft3d50.z = tl.z * 0.5f;
  const vector_3d& h = mapTopLeft3d50;
  mapTopLeft2d50.x = float(double(h.x) * double(c) + double(h.y) * double(c));
  mapTopLeft2d50.y = float(double(h.x) * double(s) - double(h.y) * double(s));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0073bdb0 ?destroy@Terrain@@UAEXXZ (Terrain::destroy)
void Terrain::destroy() {
  if (terrainTiles) {
    terrainTiles->destroy();
    delete terrainTiles;  // its destructor destroys it again
    terrainTiles = nullptr;
  }
  delete[] windows;
  windows = nullptr;
  delete mapBlockManager;
  mapBlockManager = nullptr;
  if (terrainObjectManager) {
    if (terrainHooks.objectBlocksDestroy) terrainHooks.objectBlocksDestroy();
    ::operator delete(terrainObjectManager);
  }
  terrainObjectManager = nullptr;
  if (vertexManager) {
    vertexManager->HeapManager::destroy();
    vertexManager->field1c = 0;
    vertexManager->windowVertices = nullptr;
    delete vertexManager;
  }
  vertexManager = nullptr;
  if (terrainTileManager) {
    terrainTileManager->HeapManager::destroy();
    terrainTileManager->field1c = 0;
    terrainTileManager->windowTiles = nullptr;
    delete terrainTileManager;
  }
  terrainTileManager = nullptr;
  if (terrainVisibleBits) {
    terrainVisibleBits->destroy();
    delete terrainVisibleBits;
  }
  terrainVisibleBits = nullptr;
  if (ISSeenBits) {
    ISSeenBits->destroy();
    delete ISSeenBits;
  }
  ISSeenBits = nullptr;
  if (ClanVisibleBits) {
    ClanVisibleBits->destroy();
    delete ClanVisibleBits;
  }
  ClanVisibleBits = nullptr;
  if (ClanSeenBits) {
    ClanSeenBits->destroy();
    delete ClanSeenBits;
  }
  ClanSeenBits = nullptr;
  if (terrainTacticalMap) {
    if (terrainHooks.tacticalMapDestroy) terrainHooks.tacticalMapDestroy(terrainTacticalMap);
    terrainTacticalMap = nullptr;
  }
  if (terrainHeap) {
    terrainHeap->destroy();
    delete terrainHeap;
    terrainHeap = nullptr;
  }
  ::operator delete(terrainName);
  terrainName = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0073c040 ?setOverlayTile@Terrain@@QAEXJJJ@Z (Terrain::setOverlayTile)
void Terrain::setOverlayTile(int32_t block, int32_t vertex, int32_t tile) {
  mapBlockManager->setOverlayTile(block, vertex, tile);
}

// MCX.EXE 2.99.7.2601 @ 0x0073c060 ?getOverlayTile@Terrain@@QAEJJJ@Z (Terrain::getOverlayTile)
int32_t Terrain::getOverlayTile(int32_t block, int32_t vertex) { return mapBlockManager->getOverlayTile(block, vertex); }

// MCX.EXE 2.99.7.2601 @ 0x0073c080 ?setTile@Terrain@@QAEXJJJ@Z (Terrain::setTile)
void Terrain::setTile(int32_t block, int32_t vertex, int32_t tile) { mapBlockManager->setTile(block, vertex, tile); }

// MCX.EXE 2.99.7.2601 @ 0x0073c0a0 ?getTile@Terrain@@QAEJJJ@Z (Terrain::getTile)
int32_t Terrain::getTile(int32_t block, int32_t vertex) { return mapBlockManager->getTile(block, vertex); }

// MCX.EXE 2.99.7.2601 @ 0x0073c340 ?getTerrainElevation@Terrain@@QAEMAAVvector_3d@@@Z (Terrain::getTerrainElevation)
float Terrain::getTerrainElevation(vector_3d& pos) { return mapBlockManager->terrainElevation(pos); }

// MCX.EXE 2.99.7.2601 @ 0x0073c360 ?getTerrainAngle@Terrain@@QAEMAAVvector_3d@@PAV2@@Z (Terrain::getTerrainAngle)
float Terrain::getTerrainAngle(vector_3d& pos, vector_3d* normal) { return mapBlockManager->terrainAngle(pos, normal); }

// MCX.EXE 2.99.7.2601 @ 0x0073c380 ?getTerrainNormal@Terrain@@QAE?AVvector_3d@@AAV2@@Z (Terrain::getTerrainNormal)
vector_3d Terrain::getTerrainNormal(vector_3d& pos) { return mapBlockManager->terrainNormal(pos); }

// MCX.EXE 2.99.7.2601 @ 0x0073c3c0 ?updateAllObjects@Terrain@@QAEXXZ (Terrain::updateAllObjects)
void Terrain::updateAllObjects() {
  if (terrainHooks.objectBlocksUpdateAll) terrainHooks.objectBlocksUpdateAll();
}

// MCX.EXE 2.99.7.2601 @ 0x0073c3d0 ?markSeen@Terrain@@QAEXAAVvector_3d@@0MME@Z (Terrain::markSeen)
// What a unit at pos sees, marked on its side's map (who 1 the Inner Sphere, else the Clans): a circle as far as
// visualRangeTable gives for the highest corner of the vertex it stands in. Only an all-round look (arc 360) marks
// anything; facing and range aren't used. Off the map: asserted, then (FIX (A)) empty cells.
void Terrain::markSeen(vector_3d& pos, vector_3d& /*facing*/, float arc, float /*range*/, uint8_t who) {
  if (arc != 360.0f) return;
  int32_t col, row;
  vertexOf(pos, col, row);
  uint32_t levels[4];
  const int32_t rows[4] = {row, row, row + 1, row + 1};
  const int32_t cols[4] = {col, col + 1, col + 1, col};
  for (int32_t i = 0; i < 4; i++) {
    Assert(rows[i] >= 0 && rows[i] < GameMap->height && cols[i] >= 0 && cols[i] < GameMap->width, 0,
           " Map Tile out of bounds ", nullptr);
    levels[i] = (GameMap->cellAt(rows[i], cols[i]).word0 >> 7) & 0x3f;
  }
  uint32_t top = levels[0];
  for (int32_t i = 1; i < 4; i++)
    if (top < levels[i]) top = levels[i];
  ByteFlag* bits = who == 1 ? terrainVisibleBits : ClanVisibleBits;
  bits->setCircle(uint32_t(col), uint32_t(row), uint32_t(visualRangeTable[top]));
}

// MCX.EXE 2.99.7.2601 @ 0x0073c600 ?markRadiusSeen@Terrain@@QAEXAAVvector_3d@@0MME@Z (Terrain::markRadiusSeen)
// A circle of `range` meters round pos marked seen by side `who` (1 the Inner Sphere, else the Clans), when arc is
// 360.
void Terrain::markRadiusSeen(vector_3d& pos, vector_3d& /*facing*/, float arc, float range, uint8_t who) {
  if (arc != 360.0f) return;
  const float vertices = float(double(worldUnitsPerMeter) * double(range) * double(OneOvermetersPerVertex));
  int32_t col, row;
  vertexOf(pos, col, row);
  ByteFlag* bits = who == 1 ? terrainVisibleBits : ClanVisibleBits;
  bits->setCircle(uint32_t(col), uint32_t(row), uint32_t(crt_ftol(vertices)));
}

// MCX.EXE 2.99.7.2601 @ 0x0073c6e0 ?flipBuffers@Terrain@@QAEXXZ (Terrain::flipBuffers)
// Empty in the original.
void Terrain::flipBuffers() {}

// MCX.EXE 2.99.7.2601 @ 0x0073c6f0 ?copyBuffers@Terrain@@QAEXJJ@Z (Terrain::copyBuffers)
// Empty in the original.
void Terrain::copyBuffers(int32_t, int32_t) {}

// MCX.EXE 2.99.7.2601 @ 0x0073c700 ??2TerrainWindow@@SAPAXI@Z (TerrainWindow::operator_new)
// A single window from the terrain's heap (Terrain::init makes its array with the plain new[]). Never called;
// preserved.
void* TerrainWindow::operator new(size_t size) noexcept { return heapObjectNew(Terrain::terrainHeap, size, 0x34); }

// MCX.EXE 2.99.7.2601 @ 0x0073c720 ??3TerrainWindow@@SAXPAX@Z (TerrainWindow::operator_delete)
void TerrainWindow::operator delete(void* p) { heapObjectDelete(Terrain::terrainHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x0073c7d0 ?destroy@TerrainWindow@@QAEXXZ (TerrainWindow::destroy)
void TerrainWindow::destroy() {
  camera = nullptr;
  cameraActive = 0;
  vertices = nullptr;
  tiles = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0073c7e0 ?cameraIsActive@TerrainWindow@@QAEHXZ (TerrainWindow::cameraIsActive)
// The camera's +0xd8 (Camera is MC1-46's), 0 without one.
int32_t TerrainWindow::cameraIsActive() {
  if (camera == nullptr) return 0;
  int32_t active;
  std::memcpy(&active, reinterpret_cast<const uint8_t*>(camera) + 0xd8, 4);
  return active;
}

// MCX.EXE 2.99.7.2601 @ 0x0073c800 ?getTerrainElevation@TerrainWindow@@QAEMAAVvector_3d@@@Z (TerrainWindow::getTerrainElevation)
float TerrainWindow::getTerrainElevation(vector_3d& pos) { return Terrain::mapBlockManager->terrainElevation(pos); }

// MCX.EXE 2.99.7.2601 @ 0x0073c890 ?markSeen@TerrainWindow@@QAEXAAVvector_3d@@0MME@Z (TerrainWindow::markSeen)
void TerrainWindow::markSeen(vector_3d& pos, vector_3d& facing, float arc, float range, uint8_t who) {
  Terrain::mapBlockManager->markSeen(&topLeft, vertices, pos, facing, arc, range, who);
}
