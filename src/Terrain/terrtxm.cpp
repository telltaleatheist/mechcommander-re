// L:\mcx\Terrain\TerrTxm.cpp: the terrain's tile cache. docs/terrain.md, "Tiles".
#include "Terrain/terrtxm.h"

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Terrain/terrain.h"
#include "Vfx/canvas.h"
#include "crt/strcmpi.h"
#include "gui/asystem.h"
#include "gui/events.h"

int32_t tileCacheReqs = 0;
int32_t tileCacheHits = 0;
int32_t tileCacheMiss = 0;
char tilePath[80];
char tile90Path[80];

// MCX.EXE 2.99.7.2601 @ 0x00747820 ?init@TerrainTiles@@QAEJPADJ@Z (TerrainTiles::init)
// The cache for the tile files `name` (tilePath + name.pak, tile90Path + name90.pak): a heap of heapSize bytes and
// an empty entry for each tile.
int32_t TerrainTiles::init(const char* name, int32_t heapSize) {
  tileCacheReqs = 0;
  tileCacheHits = 0;
  tileCacheMiss = 0;
  // Declared so they go in the original's order at the end: the 90 file's name freed first (systemHeap's free list).
  FullPathFileName tileName;
  FullPathFileName tile90Name;
  UserHeap* heap = new UserHeap;  // the original returns -0x4555fffd when new fails
  tileHeap = heap;
  int32_t result = heap->init(uint32_t(heapSize), nullptr);
  if (result != 0) return result;
  auto* file = new PacketFile;  // -0x4555fffe when new fails
  tileFile = file;
  tileName.init(tilePath, name, ".pak");
  result = file->open(tileName, READ, 50);
  if (result != 0) return result;
  const int32_t count = file->getNumPackets();
  numTiles = count;
  const int32_t half = count >> 1;
  auto* file90 = new PacketFile;  // -0x4555fffe when new fails
  tile90File = file90;
  tile90Name.init(tile90Path, name, "90.pak");
  file90->open(tile90Name, READ, 50);  // what it answers isn't looked at
  field04 = 0;
  halfTiles = half;
  tiles = static_cast<TerrainTile*>(heap->malloc(uint32_t(count) * 8));
  if (tiles == nullptr) return -0x4555ffff;
  for (int32_t i = 0; i < count; i++) tiles[i] = TerrainTile{0, 0};
  tileHeap->mallocFatals = 0;
  notDefaultTiles = crt_strcmpi("tiles", name) == 0 ? 0 : 1;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00747a30 ?preload@TerrainTiles@@QAEJPAD@Z (TerrainTiles::preload)
// The tiles the map's .pre lists (a long each, counted from numTiles / 2), read now, stamped turn -1 so dumpLRU
// keeps them. The .pre's error when there isn't one (some maps have none), else 0.
int32_t TerrainTiles::preload(const char* terrainName) {
  FullPathFileName preName;
  preName.init(terrainPath, terrainName, ".pre");
  File preFile;
  const int32_t result = preFile.open(preName, READ, 50);
  if (result != 0) return result;
  const uint32_t size = preFile.fileSize();
  const int32_t was = events.turn;
  events.turn = -1;
  for (uint32_t n = size >> 2; n != 0; n--) readTile((numTiles >> 1) + preFile.readLong());
  events.turn = was;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00747af0 ?destroy@TerrainTiles@@QAEXXZ (TerrainTiles::destroy)
void TerrainTiles::destroy() {
  if (tileFile) {
    tileFile->close();
    delete tileFile;
  }
  tileFile = nullptr;
  if (tile90File) {
    tile90File->close();
    delete tile90File;
  }
  tile90File = nullptr;
  forgetTiles();
  delete tileHeap;
  tileHeap = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00747b60 ?dumpLRU@TerrainTiles@@QAEXJ@Z (TerrainTiles::dumpLRU)
// Room made: every tile read before this frame let go (those stamped -1, the preloaded, kept). bytesNeeded isn't
// used.
void TerrainTiles::dumpLRU(int32_t /*bytesNeeded*/) {
  UserHeap* heap = tileHeap;
  heap->coreLeft();
  for (int32_t i = 0; i < numTiles; i++) {
    TerrainTile& t = tiles[i];
    if (t.data != NO_TILE && t.data != 0 && t.turn > -1 && events.turn != t.turn && events.turn - t.turn > -1) {
      sprites::forgetTable(heap->at(t.data));  // FIX (A): the drawing's guard (registerTile)
      heap->free(heap->at(t.data));
      t.data = 0;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00747bc0 ?readTile@TerrainTiles@@QAEPAUTerrainTile@@J@Z (TerrainTiles::readTile)
// A tile read into the cache (whether or not it was there already: the callers look first), from name90.pak below
// numTiles / 2 and name.pak from there on, stamped with the frame. nullptr past numTiles, for a tile with no
// picture, or when the heap stays full after dumpLRU.
TerrainTile* TerrainTiles::readTile(int32_t tile) {
  if (tile > numTiles) return nullptr;
  // FIX (A): tile numTiles (let through by the check above) and a negative one have no entry: the original wrote
  // its marks past the table's ends, into the heap's block headers (docs/terrain.md).
  if (tile < 0 || tile == numTiles) return nullptr;
  PacketFile* file = tile < (numTiles >> 1) ? tile90File : tileFile;
  TerrainTile* entry = &tiles[tile];
  if (file->seekPacket(tile) != 0) entry->data = NO_TILE;
  const int32_t size = file->getPacketSize();
  if (size == 0) {
    entry->data = NO_TILE;
    return nullptr;
  }
  auto* picture = static_cast<uint8_t*>(tileHeap->malloc(uint32_t(size)));
  if (picture == nullptr) {
    dumpLRU(size);
    picture = static_cast<uint8_t*>(tileHeap->malloc(uint32_t(size)));
    if (picture == nullptr) return nullptr;
  }
  file->readPacket(tile, picture);
  entry->data = tileHeap->addressOf(picture);
  if (entry->data != NO_TILE) sprites::registerTable(picture, uint32_t(size));  // FIX (A), below
  entry->turn = events.turn;
  return entry->data == NO_TILE ? nullptr : entry;
}

uint8_t* TerrainTiles::picture(const TerrainTile& t) {
  return t.data == 0 || t.data == NO_TILE ? nullptr : tileHeap->at(t.data);
}

// FIX (A) (docs/sprites.md "Damaged shapes"): the drawing reads a tile's picture only inside it, so each picture is
// registered as a table when read and forgotten when let go; the original trusts the offsets in it. At the end every
// one in the heap is forgotten: those a second readTile of a cached tile left behind too (still taken: the original
// leaks them).
void TerrainTiles::forgetTiles() {
  if (tileHeap != nullptr && tileHeap->heap != nullptr) sprites::forgetTablesIn(tileHeap->heap, tileHeap->totalSize);
}
