#pragma once
#include <cstdint>

class HeapManager;
struct PANE;
struct WINDOW;

class BitFlag {
 public:
  HeapManager* flagHeap = nullptr;  // +0x00
  uint8_t field04 = 0;              // +0x04
  uint32_t rows = 0;                // +0x08
  uint32_t columns = 0;             // +0x0c
  uint8_t maskValue = 0;            // +0x10
  uint32_t divValue = 1;            // +0x14
  uint32_t colWidth = 1;            // +0x18
  uint32_t totalFlags = 0;          // +0x1c
  uint32_t totalRAM = 0;            // +0x20

  int32_t init(uint32_t numRows, uint32_t numColumns, uint32_t initialValue);
  void resetAll(uint32_t value);
  void destroy();
  void setFlag(uint32_t r, uint32_t c);
  void setGroup(uint32_t r, uint32_t c, uint32_t length);
  uint8_t getFlag(uint32_t r, uint32_t c);

  uint8_t* bits();
};

class ByteFlag {
 public:
  HeapManager* flagHeap = nullptr;  // +0x00
  uint32_t rows = 0;                // +0x04
  uint32_t columns = 0;             // +0x08
  uint32_t totalFlags = 0;          // +0x0c
  uint32_t totalRAM = 0;            // +0x10
  PANE* flagPane = nullptr;         // +0x14
  WINDOW* flagWindow = nullptr;     // +0x18

  int32_t init(uint32_t numRows, uint32_t numColumns, uint32_t initialValue);
  void setCircle(uint32_t x, uint32_t y, uint32_t radius);
  void resetAll(uint32_t value);
  void destroy();
  void setFlag(uint32_t r, uint32_t c);
  void setGroup(uint32_t r, uint32_t c, uint32_t length);
  uint8_t getFlag(uint32_t r, uint32_t c);

  uint8_t* bytes();
};
