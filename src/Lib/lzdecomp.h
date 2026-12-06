#pragma once
#include <cstdint>

struct LZState {
  uint8_t hashBuffer[0x4000];  // 0x007d8ff4
  uint32_t oldChain;           // 0x007dcff4
  uint32_t chain;              // 0x007dcff8
  uint32_t maxIndex;           // 0x007dcffc
  uint32_t codeMask;           // 0x007dd000
  uint32_t freeIndex;          // 0x007dd004
  const uint8_t* srcBufEnd;    // 0x007dd008
  uint8_t oldSuffix;           // 0x007dd010
};
extern LZState lzState;

// MCX.EXE 2.99.7.2601 @ 0x0064cc80 ?LZDecomp@@YAJPAE0K@Z (LZDecomp)
// FIX (A): docs/fixes.md (LZDecomp).
long LZDecomp(uint8_t* dest, const uint8_t* src, unsigned long srcLen, unsigned long destLen = ~0ul);
