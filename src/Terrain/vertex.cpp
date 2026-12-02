// L:\mcx\Terrain\Vertex.cpp: the map's blocks of vertices and the ground's height, slope and facing.
// docs/terrain.md.
#include "Terrain/vertex.h"

#include <cmath>

#include "Lib/Cident.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "crt/acos.h"
#include "crt/ftol.h"
#include "gui/asystem.h"

namespace {
// The .elv sizes of the old map format, refused.
constexpr uint32_t OLD_FORMAT_SIZE_1 = 0x23318;
constexpr uint32_t OLD_FORMAT_SIZE_2 = 0x4f2ec;

// A vector of floats scaled to length 1 by its length (vector_3d::magnitude, kept unrounded), unless that is 0.
void unit(float v[3]) {
  const double length = std::sqrt(double(v[2]) * double(v[2]) + double(v[1]) * double(v[1]) + double(v[0]) * double(v[0]));
  if (length != 0.0) {
    v[0] = float(double(v[0]) / length);
    v[1] = float(double(v[1]) / length);
    v[2] = float(double(v[2]) / length);
  }
}
}  // namespace

// ---- The lookups' shared part (each the same code inline in the original)

float cellHeight(uint32_t word0) {
  const uint32_t level = ((word0 >> 7) & 0x3f) + uint32_t(GameMap->baseElevation);
  return float(double(level) * double(Terrain::metersPerElevLevel));
}

TerrainCorner terrainCorner(const vector_3d& pos) {
  TerrainCorner c;
  const double meters = Terrain::metersPerVertex;
  const double over = Terrain::OneOvermetersPerVertex;
  c.left = float(meters * std::floor(over * double(pos.x)));
  c.top = float(meters * (std::floor(over * double(pos.y)) + 1.0));
  c.colScale = over * double(c.left);
  c.rowScale = float(over * double(c.top));
  const int32_t half = Terrain::blocksMapSide * Terrain::verticesBlockSide >> 1;
  c.col = crt_ftol(std::floor(c.colScale)) + half;
  c.row = half - crt_ftol(std::floor(double(c.rowScale)));
  return c;
}

TerrainTriangle terrainTriangle(const TerrainCorner& corner, const vector_3d& pos) {
  TerrainTriangle t;
  const MapTile c00 = GameMap->cellAt(corner.row, corner.col);
  const MapTile c01 = GameMap->cellAt(corner.row, corner.col + 1);
  const MapTile c11 = GameMap->cellAt(corner.row + 1, corner.col + 1);
  const MapTile c10 = GameMap->cellAt(corner.row + 1, corner.col);
  const double meters = Terrain::metersPerVertex;
  const float x = float(std::floor(corner.colScale) * meters);
  const float y = float(std::floor(double(corner.rowScale)) * meters);
  t.e00 = cellHeight(c00.word0);
  t.dx = std::fabs(double(pos.x) - double(corner.left));
  t.dy = std::fabs(double(corner.top) - double(pos.y));
  const float stepX = float((double(x) + meters) - double(x));
  const float stepY = float((double(y) - meters) - double(y));
  auto rise = [&](const MapTile& c) { return float(double(cellHeight(c.word0)) - double(t.e00)); };
  if (t.dx <= t.dy) {
    t.v1[0] = 0.0f;
    t.v1[1] = stepY;
    t.v1[2] = rise(c10);
  } else {
    t.v1[0] = stepX;
    t.v1[1] = 0.0f;
    t.v1[2] = rise(c01);
  }
  t.v2[0] = stepX;
  t.v2[1] = stepY;
  t.v2[2] = rise(c11);
  unit(t.v1);
  unit(t.v2);
  t.nx = double(t.v2[2]) * double(t.v1[1]) - double(t.v2[1]) * double(t.v1[2]);
  t.ny = double(t.v1[2]) * double(t.v2[0]) - double(t.v2[2]) * double(t.v1[0]);
  t.nz = double(t.v2[1]) * double(t.v1[0]) - double(t.v1[1]) * double(t.v2[0]);
  return t;
}

float TerrainTriangle::height(const TerrainCorner& /*corner*/) const {
  double x = nx, y = ny, z = nz;
  if (z < 0.0) {
    x = -x;
    y = -y;
    z = -z;
  }
  return float(-((x / z) * dx + -dy * (y / z)) + double(e00));
}

// ---- MapBlockManager

// MCX.EXE 2.99.7.2601 @ 0x00747cf0 ??2MapBlockManager@@SAPAXI@Z (MapBlockManager::operator_new)
// From terrainHeap, a block of the original's 0x3c bytes (docs/heaps.md, "Objects in a heap").
void* MapBlockManager::operator new(size_t size) noexcept {
  return heapObjectNew(Terrain::terrainHeap, size, 0x3c);
}

// MCX.EXE 2.99.7.2601 @ 0x00747d10 ??3MapBlockManager@@SAXPAX@Z (MapBlockManager::operator_delete)
void MapBlockManager::operator delete(void* p) { heapObjectDelete(Terrain::terrainHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x00747d30 ?destroy@MapBlockManager@@QAEXXZ (MapBlockManager::destroy)
void MapBlockManager::destroy() {
  if (elvFile) {
    elvFile->close();
    delete elvFile;
  }
  elvFile = nullptr;
  systemHeap->free(blocks);
  blocks = nullptr;
  HeapManager::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x00747d80 ?init@MapBlockManager@@QAEJPADJJ@Z (MapBlockManager::init)
// The .elv (terrainPath + name.elv, a packet a block) read whole into the heap, numBlocks + 1 blocks of blockBytes:
// the last is read from a packet the file doesn't have, so it stays as the heap began (zero). Then the drawing's
// lists, from terrainHeap. A file the size of the old format is fatal.
int32_t MapBlockManager::init(const char* name, int32_t numBlocks, int32_t blockBytes) {
  FullPathFileName elvName;
  elvName.init(terrainPath, name, ".elv");
  auto* file = new PacketFile;  // the original returns -0x4555fff2 when new fails
  elvFile = file;
  int32_t result = file->open(elvName, READ, 50);
  if (result != 0) return result;
  if (file->fileSize() == OLD_FORMAT_SIZE_1 || file->fileSize() == OLD_FORMAT_SIZE_2 ||
      file->fileSize() == OLD_FORMAT_SIZE_2)
    Fatal(0xffffffff, " Old Map format.  Resave in Teditor! ", nullptr);
  if (blocks == nullptr) {
    const int32_t count = numBlocks + 1;
    result = createHeap(uint32_t(count * blockBytes));
    if (result != 0) return result;
    result = commitHeap(0);
    if (result != 0) return result;
    uint8_t* base = getHeapPtr();
    blocks = static_cast<uint32_t*>(systemHeap->malloc(uint32_t(count) * 4));
    for (int32_t i = 0; i < count; i++) {
      const int32_t vertices = Terrain::verticesBlockSide * Terrain::verticesBlockSide;
      blocks[i] = addressOf(base + vertices * i * 8);
      elvFile->readPacket(i, at(blocks[i]));
    }
  }
  const uint32_t longs = uint32_t(numBlocks) * 4;
  blockList = static_cast<int32_t*>(Terrain::terrainHeap->malloc(longs));
  field24 = static_cast<int32_t*>(Terrain::terrainHeap->malloc(longs));
  field38 = static_cast<int32_t*>(Terrain::terrainHeap->malloc(longs));
  field34 = static_cast<int32_t*>(Terrain::terrainHeap->malloc(uint32_t(numBlocks) * 8));
  for (int32_t i = 0; i < numBlocks; i++) blockList[i] = -1;
  elvFile->close();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00747f70 ?blockPtr@MapBlockManager@@QAEPAUPrecompVertex@@J@Z (MapBlockManager::blockPtr)
// A block off the map gives the spare one past the last (read from the packet the .elv doesn't have: zeros).
PrecompVertex* MapBlockManager::blockPtr(int32_t block) {
  const int32_t count = Terrain::blocksMapSide * Terrain::blocksMapSide;
  if (block < 0 || block >= count) block = count;
  return reinterpret_cast<PrecompVertex*>(at(blocks[block]));
}

// MCX.EXE 2.99.7.2601 @ 0x00747fa0 ?getTopLeftElevation@MapBlockManager@@QAEMXZ (MapBlockManager::getTopLeftElevation)
// The map's first vertex's height in meters (0 before the .elv is open).
float MapBlockManager::getTopLeftElevation() {
  if (elvFile == nullptr) return 0.0f;
  return float(double(float(blockPtr(0)[0].elevation)) * double(Terrain::metersPerElevLevel));
}

// MCX.EXE 2.99.7.2601 @ 0x00748590 ?setOverlayTile@MapBlockManager@@QAEXJJJ@Z (MapBlockManager::setOverlayTile)
// Quirk (kept): adds tile to what is there rather than setting it.
void MapBlockManager::setOverlayTile(int32_t block, int32_t vertex, int32_t tile) {
  int16_t& t = reinterpret_cast<PrecompVertex*>(at(blocks[block]))[vertex].overlayTile;
  t = int16_t(t + int16_t(tile));
}

// MCX.EXE 2.99.7.2601 @ 0x007485b0 ?getOverlayTile@MapBlockManager@@QAEJJJ@Z (MapBlockManager::getOverlayTile)
int32_t MapBlockManager::getOverlayTile(int32_t block, int32_t vertex) {
  return reinterpret_cast<PrecompVertex*>(at(blocks[block]))[vertex].overlayTile;
}

// MCX.EXE 2.99.7.2601 @ 0x007485d0 ?setTile@MapBlockManager@@QAEXJJJ@Z (MapBlockManager::setTile)
// Quirk (kept): adds, as setOverlayTile.
void MapBlockManager::setTile(int32_t block, int32_t vertex, int32_t tile) {
  int16_t& t = reinterpret_cast<PrecompVertex*>(at(blocks[block]))[vertex].tile;
  t = int16_t(t + int16_t(tile));
}

// MCX.EXE 2.99.7.2601 @ 0x007485f0 ?getTile@MapBlockManager@@QAEJJJ@Z (MapBlockManager::getTile)
int32_t MapBlockManager::getTile(int32_t block, int32_t vertex) {
  return reinterpret_cast<PrecompVertex*>(at(blocks[block]))[vertex].tile;
}

// MCX.EXE 2.99.7.2601 @ 0x00748610 ?markSeen@MapBlockManager@@QAEXAAVvector_2d@@PAVVertex@@AAVvector_3d@@2MME@Z (MapBlockManager::markSeen)
// Empty in the original.
void MapBlockManager::markSeen(vector_2d*, Vertex*, vector_3d&, vector_3d&, float, float, uint8_t) {}

// MCX.EXE 2.99.7.2601 @ 0x00748620 ?terrainAngle@MapBlockManager@@QAEMAAVvector_3d@@PAV2@@Z (MapBlockManager::terrainAngle)
// The angle in degrees between the ground's normal under pos and straight up, and the normal itself into *normal.
// Quirk (kept): the normal is the triangle's edges' cross product taken the way that points down on level ground,
// so level ground is 180 degrees and a slope less (docs/discoveries.md); a normal with no height (never on a real
// map) answers the corner's height instead of an angle. Off the map: asserted, then (FIX (A)) empty cells.
float MapBlockManager::terrainAngle(vector_3d& pos, vector_3d* normal) {
  const TerrainCorner corner = terrainCorner(pos);
  for (int32_t i = 0; i < 4; i++) {
    const int32_t r = corner.row + (i >> 1), c = corner.col + ((i == 1 || i == 2) ? 1 : 0);
    Assert(r >= 0 && r < GameMap->height && c >= 0 && c < GameMap->width, 0, " Map Tile out of bounds ", nullptr);
  }
  const TerrainTriangle t = terrainTriangle(corner, pos);
  vector_3d n{float(t.nx), float(t.ny), float(t.nz)};
  float angle;
  if (n.z == 0.0f) {
    angle = t.e00;
  } else {
    float v[3] = {n.x, n.y, n.z};
    unit(v);
    n = vector_3d{v[0], v[1], v[2]};
    angle = float(crt_acos(double(n.z)) * 57.2957795132);
  }
  if (normal) *normal = n;
  return angle;
}

// MCX.EXE 2.99.7.2601 @ 0x00748ae0 ?terrainNormal@MapBlockManager@@QAE?AVvector_3d@@AAV2@@Z (MapBlockManager::terrainNormal)
// The ground's normal under pos, length 1, facing up: the edges' cross product the other way from terrainAngle's,
// turned over (operator&) when it points down. Off the map: as terrainAngle.
vector_3d MapBlockManager::terrainNormal(vector_3d& pos) {
  const TerrainCorner corner = terrainCorner(pos);
  for (int32_t i = 0; i < 4; i++) {
    const int32_t r = corner.row + (i >> 1), c = corner.col + ((i == 1 || i == 2) ? 1 : 0);
    Assert(r >= 0 && r < GameMap->height && c >= 0 && c < GameMap->width, 0, " Map Tile out of bounds ", nullptr);
  }
  const TerrainTriangle t = terrainTriangle(corner, pos);
  const float* a = t.v1;
  const float* b = t.v2;
  vector_3d n{float(double(b[1]) * double(a[2]) - double(b[2]) * double(a[1])),
              float(double(b[2]) * double(a[0]) - double(a[2]) * double(b[0])),
              float(double(a[1]) * double(b[0]) - double(b[1]) * double(a[0]))};
  if (double(n.z) < 0.0) {
    // operator& (0x006649e0): v1 x v2.
    n = vector_3d{float(double(b[2]) * double(a[1]) - double(b[1]) * double(a[2])),
                  float(double(b[0]) * double(a[2]) - double(b[2]) * double(a[0])),
                  float(double(b[1]) * double(a[0]) - double(b[0]) * double(a[1]))};
  }
  normalize(n);
  return n;
}

// MCX.EXE 2.99.7.2601 @ 0x00748f80 ?terrainElevation@MapBlockManager@@QAEMAAVvector_3d@@@Z (MapBlockManager::terrainElevation)
float MapBlockManager::terrainElevation(vector_3d& pos) { return newTerrainElevation(pos); }

// MCX.EXE 2.99.7.2601 @ 0x00749500 ?generateRandomBlock@MapBlockManager@@QAEXPAUPrecompVertex@@@Z (MapBlockManager::generateRandomBlock)
// A block of level ground at the map's base, tile 0x29 under and over. Never called; preserved.
void MapBlockManager::generateRandomBlock(PrecompVertex* block) {
  const int32_t n = Terrain::verticesBlockSide * Terrain::verticesBlockSide;
  for (int32_t i = 0; i < n; i++) {
    block[i].elevation = uint8_t(GameMap->baseElevation);
    block[i].field1 = 0;
    block[i].tile = 0x29;
    block[i].overlayTile = 0x29;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00748fa0 ?newTerrainElevation@@YAMAAVvector_3d@@@Z (newTerrainElevation)
// The ground's height in meters under a world position: on the plane of the triangle it is over (docs/terrain.md,
// "Heights"). 0 off the map (its last row and column included). On a bridge's deck (the corner's overlay 0x25 to
// 0x28), level with its highest corner, or one level above when all four are level.
float newTerrainElevation(vector_3d& pos) {
  const TerrainCorner corner = terrainCorner(pos);
  const int32_t row = corner.row, col = corner.col;
  if (row < 0 || row >= GameMap->height || col < 0 || col >= GameMap->width) return 0.0f;
  if (row + 1 < 0 || row + 1 >= GameMap->height || col + 1 < 0 || col + 1 >= GameMap->width) return 0.0f;
  const MapTile c00 = GameMap->cellAt(row, col);
  const uint32_t overlay = c00.word1 & 0x7f;
  if (overlay == 0x25 || overlay == 0x26 || overlay == 0x27 || overlay == 0x28) {
    uint32_t l00 = (c00.word0 >> 7) & 0x3f;
    const uint32_t l01 = (GameMap->cellAt(row, col + 1).word0 >> 7) & 0x3f;
    const uint32_t l11 = (GameMap->cellAt(row + 1, col + 1).word0 >> 7) & 0x3f;
    const uint32_t l10 = (GameMap->cellAt(row + 1, col).word0 >> 7) & 0x3f;
    if (l01 == l00 && l01 == l11 && l11 == l10) {
      l00++;
    } else {
      if (l00 < l01) l00 = l01;
      if (l00 < l11) l00 = l11;
      if (l00 < l10) l00 = l10;
    }
    return float(double(int32_t(uint32_t(GameMap->baseElevation) + l00)) * double(Terrain::metersPerElevLevel));
  }
  const TerrainTriangle t = terrainTriangle(corner, pos);
  if (t.nz != 0.0) return t.height(corner);
  return t.e00;
}

// ---- The windows' pools

// MCX.EXE 2.99.7.2601 @ 0x00749540 ??2VertexManager@@SAPAXI@Z (VertexManager::operator_new)
void* VertexManager::operator new(size_t size) noexcept {
  return heapObjectNew(Terrain::terrainHeap, size, 0x24);
}

// MCX.EXE 2.99.7.2601 @ 0x00749560 ??3VertexManager@@SAXPAX@Z (VertexManager::operator_delete)
void VertexManager::operator delete(void* p) { heapObjectDelete(Terrain::terrainHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x00749580 ??2TerrainTileManager@@SAPAXI@Z (TerrainTileManager::operator_new)
void* TerrainTileManager::operator new(size_t size) noexcept {
  return heapObjectNew(Terrain::terrainHeap, size, 0x24);
}

// MCX.EXE 2.99.7.2601 @ 0x007495a0 ??3TerrainTileManager@@SAXPAX@Z (TerrainTileManager::operator_delete)
void TerrainTileManager::operator delete(void* p) { heapObjectDelete(Terrain::terrainHeap, p); }
