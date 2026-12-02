#pragma once
// The terrain's tiles (the original's L:\mcx\Terrain\TerrTxm.cpp): a cache of the tile files' pictures, each read
// into a heap of its own when asked for and let go oldest first when the heap is full. docs/terrain.md, "Tiles".
#include <cstdint>

class PacketFile;
class UserHeap;

// A tile's place in the cache (8 bytes, in the tile heap): its picture's address in that heap, and the frame it was
// read. The address is 32 bits, as in the original, so the table keeps its size (docs/heaps.md, "Objects in a
// heap"); TerrainTiles::picture turns it into memory.
struct TerrainTile {
  uint32_t data;  // 0 not read; NO_TILE when its packet couldn't be found
  int32_t turn;
};
constexpr uint32_t NO_TILE = 0xffffffff;

class TerrainTiles {
 public:
  int32_t numTiles = 0;             // +0x00 the tile file's packets
  int32_t field04 = 0;              // +0x04
  int32_t halfTiles = 0;            // +0x08 numTiles / 2
  TerrainTile* tiles = nullptr;     // +0x0c numTiles entries, in the heap
  PacketFile* tileFile = nullptr;   // +0x10 name.pak: the tiles from numTiles / 2 on
  PacketFile* tile90File = nullptr; // +0x14 name90.pak: those before
  UserHeap* tileHeap = nullptr;     // +0x18
  int32_t notDefaultTiles = 0;      // +0x1c 1 unless the files are "tiles"

  ~TerrainTiles() { destroy(); }

  int32_t init(const char* name, int32_t heapSize);
  int32_t preload(const char* terrainName);
  void destroy();
  void forgetTiles();  // FIX (A): the pictures' table registrations dropped (terrtxm.cpp)
  void dumpLRU(int32_t bytesNeeded);
  TerrainTile* readTile(int32_t tile);

  // An entry's picture (nullptr for 0 or NO_TILE).
  uint8_t* picture(const TerrainTile& t);
};

extern int32_t tileCacheReqs;  // 0x0080a3fc
extern int32_t tileCacheHits;  // 0x0080a400
extern int32_t tileCacheMiss;  // 0x0080a404
extern char tilePath[80];      // 0x007943dc
extern char tile90Path[80];    // 0x0079442c
