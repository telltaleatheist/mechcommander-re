#pragma once
#include <cstdint>
#include <vector>

#include "Lib/cvmath.h"

class HeapManager;
class PacketFile;
class UserHeap;

struct CraterData {
  int32_t type;        // +0x00
  vector_3d position;  // +0x04
  int32_t frame;       // +0x10
};
static_assert(sizeof(CraterData) == 0x14);

class CraterManager {
 public:
  HeapManager* craterHeap = nullptr;  // +0x00
  UserHeap* shapeHeap = nullptr;      // +0x04
  uint32_t craterHeapSize = 0;        // +0x08
  uint32_t shapeHeapSize = 0;         // +0x0c
  PacketFile* craterFile = nullptr;   // +0x10
  int32_t numCraters = 0;             // +0x14
  int32_t nextCrater = 0;             // +0x18
  CraterData* craters = nullptr;      // +0x1c
  int32_t numShapes = 0;              // +0x20
  int32_t halfShapes = 0;             // +0x24
  uint32_t shapeTable = 0;

  std::vector<uint8_t> slack;

  // FIX (A): docs/fixes.md (CraterManager, SmokeManager operator new).
  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p) noexcept;

  int32_t init(int32_t count, uint32_t shapeSize, const char* fileName);
  void destroy();
  uint8_t* getCrater(int32_t index);
  int32_t addCrater(int32_t type, vector_3d& position, int32_t frame);
  // MCX.EXE 2.99.7.2601 @ 0x006b4570 ?update@CraterManager@@QAEJXZ (CraterManager::update)
  int32_t update() { return 1; }
  void render();

  uint8_t* tableByte(int64_t offset);
  uint32_t tableEntry(int32_t index);
  void setTableEntry(int32_t index, uint32_t address);
  uint8_t* shapeAt(uint32_t address);
};

extern CraterManager* craterManager;  // 0x007f09b4
