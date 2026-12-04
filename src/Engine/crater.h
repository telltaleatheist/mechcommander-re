#pragma once
// engine\crater: the craters and footprints left on the ground (the original's L:\mcx\Engine\crater.cpp).
// docs/effects.md, "Craters".
#include <cstdint>
#include <vector>

#include "Lib/cvmath.h"

class HeapManager;
class PacketFile;
class UserHeap;

// A crater (0x14 bytes, as the original's, in the manager's own heap). Type -1: none yet.
struct CraterData {
  int32_t type;        // +0x00 its shape in the crater file (and that +halfShapes zoomed out)
  vector_3d position;  // +0x04
  int32_t frame;       // +0x10 its frame (a footprint's facing)
};
static_assert(sizeof(CraterData) == 0x14);

// ---- CraterManager: 0x2c bytes (the scenario's, in systemHeap; no constructor).
class CraterManager {
 public:
  HeapManager* craterHeap = nullptr;  // +0x00 the craters (0x1c bytes each kept, 0x14 used)
  UserHeap* shapeHeap = nullptr;      // +0x04 the crater file's shapes, and their table
  uint32_t craterHeapSize = 0;        // +0x08
  uint32_t shapeHeapSize = 0;         // +0x0c each packet's size and 100
  PacketFile* craterFile = nullptr;   // +0x10
  int32_t numCraters = 0;             // +0x14 the ring's size (the mission's NumCraters)
  int32_t nextCrater = 0;             // +0x18 the record the next crater takes
  CraterData* craters = nullptr;      // +0x1c the ring, in craterHeap
  int32_t numShapes = 0;              // +0x20 the crater file's packets
  int32_t halfShapes = 0;             // +0x24 where the zoomed-out shapes start
  // +0x28 the shapes' table (11 pointers' room in shapeHeap): its address there, its entries addresses there too.
  uint32_t shapeTable = 0;

  // (The port's) the rest of the shape heap's last page past its end, where the table's last entries go
  // (tableByte).
  std::vector<uint8_t> slack;

  int32_t init(int32_t count, uint32_t shapeSize, const char* fileName);
  void destroy();
  uint8_t* getCrater(int32_t index);
  int32_t addCrater(int32_t type, vector_3d& position, int32_t frame);
  // MCX.EXE 2.99.7.2601 @ 0x006b4570 ?update@CraterManager@@QAEJXZ (CraterManager::update)
  int32_t update() { return 1; }
  void render();

  // The shapes' table's entry: 4 bytes of shapeHeap at shapeTable + 4 * index, wherever they fall (past the table
  // and the heap too, as the original). The shape an entry holds, or none.
  uint8_t* tableByte(int64_t offset);
  uint32_t tableEntry(int32_t index);
  void setTableEntry(int32_t index, uint32_t address);
  uint8_t* shapeAt(uint32_t address);
};

extern CraterManager* craterManager;  // 0x007f09b4
