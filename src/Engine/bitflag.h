#pragma once
// The bit and byte maps the terrain keeps over its vertices (the original's G:\mcx\Engine\Bitflag.cpp): which have
// been seen and which can be seen now, one flag per vertex in a heap of its own. docs/terrain.md, "The seen maps".
#include <cstdint>

class HeapManager;
struct PANE;
struct WINDOW;

// One bit a flag (0x24 bytes in the original): a row of rows is cols >> 3 bytes.
class BitFlag {
 public:
  HeapManager* flagHeap = nullptr;  // +0x00
  uint8_t field04 = 0;              // +0x04 (nothing reads it)
  uint32_t rows = 0;                // +0x08
  uint32_t columns = 0;             // +0x0c
  uint8_t maskValue = 0;            // +0x10 the bit getFlag tests, 1 once reset
  uint32_t divValue = 1;            // +0x14 bits a byte (8)
  uint32_t colWidth = 1;            // +0x18 bytes a row (columns >> 3, rounded down)
  uint32_t totalFlags = 0;          // +0x1c
  uint32_t totalRAM = 0;            // +0x20 bytes (rows * columns >> 3)

  int32_t init(uint32_t numRows, uint32_t numColumns, uint32_t initialValue);
  void resetAll(uint32_t value);
  void destroy();
  void setFlag(uint32_t r, uint32_t c);
  void setGroup(uint32_t r, uint32_t c, uint32_t length);
  uint8_t getFlag(uint32_t r, uint32_t c);

  uint8_t* bits();  // the heap's bytes (getHeapPtr)
};

// One byte a flag (0x1c bytes), 0xff set: also a VFX window over its bytes, so circles can be filled into it.
class ByteFlag {
 public:
  HeapManager* flagHeap = nullptr;  // +0x00
  uint32_t rows = 0;                // +0x04
  uint32_t columns = 0;             // +0x08
  uint32_t totalFlags = 0;          // +0x0c
  uint32_t totalRAM = 0;            // +0x10
  PANE* flagPane = nullptr;         // +0x14 the whole window, its far corner one past (columns, rows)
  WINDOW* flagWindow = nullptr;     // +0x18 the bytes, columns by rows

  int32_t init(uint32_t numRows, uint32_t numColumns, uint32_t initialValue);
  void setCircle(uint32_t x, uint32_t y, uint32_t radius);
  void resetAll(uint32_t value);
  void destroy();
  void setFlag(uint32_t r, uint32_t c);
  void setGroup(uint32_t r, uint32_t c, uint32_t length);
  uint8_t getFlag(uint32_t r, uint32_t c);

  uint8_t* bytes();
};
