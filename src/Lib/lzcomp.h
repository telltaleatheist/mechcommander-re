#pragma once
#include <cstdint>

struct LZCState {
  uint8_t* hashBuf;            // 0x007d8fc0
  uint32_t inBufferUpperLimit; // 0x007d8fc4
  uint32_t inBufferPos;        // 0x007d8fc8
  uint32_t outBufferPos;       // 0x007d8fd0
  uint32_t prefixCode;         // 0x007d8fd8
  uint32_t freeCode;           // 0x007d8fdc
  uint32_t maxCode;            // 0x007d8fe0
  uint32_t nBits;              // 0x007d8fe4
  uint32_t bitOffset;          // 0x007d8fe8
  uint8_t k;                   // 0x007d8fec
};
extern LZCState lzcState;
constexpr uint32_t LZC_HASH_SIZE = 0xc400;
constexpr int32_t LZC_NO_RAM = -0x3434ffff;  // 0xcbcb0001

// MCX.EXE 2.99.7.2601 @ 0x0064c920 ?LZCompress@@YAJPAE0K@Z (LZCompress)
int32_t LZCompress(uint8_t* dest, const uint8_t* src, uint32_t len);
