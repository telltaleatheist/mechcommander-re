#pragma once
// docs/logistics.md, L5.
#include <cstdint>

#include "gui/afont.h"
#include "gui/aport.h"

// aSystem +0x7d4, 0x128 bytes.
class SMUTI {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00728e10 ?init@SMUTI@@QAEJPADPAVaPort@@J@Z (SMUTI::init)
  int32_t init(const char* fileName, aPort* target, int32_t width);
  // MCX.EXE 2.99.7.2601 @ 0x00728ed0 ?process@SMUTI@@QAEJPAEPAVaPort@@JJ@Z (SMUTI::process)
  int32_t process(uint8_t* text, aPort* target, int32_t width, int32_t y);
  // MCX.EXE 2.99.7.2601 @ 0x00729430 ?checkWrap@SMUTI@@QAEXE@Z (SMUTI::checkWrap)
  void checkWrap(uint8_t next);

  aFont* font = nullptr;       // +0x00
  aPort* port = nullptr;       // +0x04
  int32_t width = 0;           // +0x08
  int32_t x = 0;               // +0x0c
  int32_t y = 0;               // +0x10
  int32_t baseX = 0;           // +0x14
  int32_t sizeIndex = 0;       // +0x18
  int32_t colorIndex = 0;      // +0x1c
  uint8_t line[0x100] = {};    // +0x20
  int32_t length = 0;          // +0x120
  int32_t centered = 0;        // +0x124
};
