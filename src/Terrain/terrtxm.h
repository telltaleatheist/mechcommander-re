#pragma once
#include <cstdint>

class PacketFile;
class UserHeap;

struct TerrainTile {
  uint32_t data;
  int32_t turn;
};
constexpr uint32_t NO_TILE = 0xffffffff;

class TerrainTiles {
 public:
  int32_t numTiles = 0;             // +0x00
  int32_t field04 = 0;              // +0x04
  int32_t halfTiles = 0;            // +0x08
  TerrainTile* tiles = nullptr;     // +0x0c
  PacketFile* tileFile = nullptr;   // +0x10
  PacketFile* tile90File = nullptr; // +0x14
  UserHeap* tileHeap = nullptr;     // +0x18
  int32_t notDefaultTiles = 0;      // +0x1c

  ~TerrainTiles() { destroy(); }

  int32_t init(const char* name, int32_t heapSize);
  int32_t preload(const char* terrainName);
  void destroy();
  void forgetTiles();  // FIX (A): docs/fixes.md (TerrainTiles::forgetTiles).
  void dumpLRU(int32_t bytesNeeded);
  TerrainTile* readTile(int32_t tile);

  uint8_t* picture(const TerrainTile& t);
};

extern int32_t tileCacheReqs;  // 0x0080a3fc
extern int32_t tileCacheHits;  // 0x0080a400
extern int32_t tileCacheMiss;  // 0x0080a404
extern char tilePath[80];      // 0x007943dc
extern char tile90Path[80];    // 0x0079442c
