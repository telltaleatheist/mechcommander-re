#pragma once
// lib\lzdecomp: the LZW decompression of the packed data files (the original's L:\mcx\Lib\lzdecomp.cpp, in
// assembly there). The format and its quirks: docs/fastfile.md.
#include <cstdint>

// The decoder's state, the original's globals. They outlive a call, as there: the code table is never cleared, only
// overwritten, so a stream that names a code it has not yet defined reads what an earlier call left.
struct LZState {
  uint8_t hashBuffer[0x4000];  // 0x007d8ff4 LZHashBuffer: 3 bytes per code (the previous code, then the last byte)
  uint32_t oldChain;           // 0x007dcff4 LZOldChain: the previous code
  uint32_t chain;              // 0x007dcff8 LZChain: the code being expanded
  uint32_t maxIndex;           // 0x007dcffc LZMaxIndex: the first code the current width cannot hold
  uint32_t codeMask;           // 0x007dd000 LZCodeMask
  uint32_t freeIndex;          // 0x007dd004 LZFreeIndex: the next code to define
  const uint8_t* srcBufEnd;    // 0x007dd008 LZSrcBufEnd: the last place a code may start (3 bytes before the end)
  uint8_t oldSuffix;           // 0x007dd010 LZOldSuffix: the first byte of the previous string
};
extern LZState lzState;

// MCX.EXE 2.99.7.2601 @ 0x0064cc80 ?LZDecomp@@YAJPAE0K@Z (LZDecomp)
// FIX (A): `destLen`, the output's room (the original has none). A stream that gives more fills the room and returns
// destLen + 1, so a caller checking the size it expects sees another, as the original's would (after writing past).
long LZDecomp(uint8_t* dest, const uint8_t* src, unsigned long srcLen, unsigned long destLen = ~0ul);
