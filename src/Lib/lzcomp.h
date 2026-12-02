#pragma once
// lib\lzcomp: the LZW compression the game writes packed packets with (the original's L:\mcx\Lib\lzcomp.cpp, in
// assembly there): the format LZDecomp reads (docs/fastfile.md). Used by PacketFile::writePacket for save games.
#include <cstdint>

// The compressor's state, the original's globals.
struct LZCState {
  uint8_t* hashBuf;            // 0x007d8fc0 LZCHashBuf: 9 bytes per code (first child, next sibling, byte)
  uint32_t inBufferUpperLimit; // 0x007d8fc4 (an address there: here an index into the input)
  uint32_t inBufferPos;        // 0x007d8fc8
  uint32_t outBufferPos;       // 0x007d8fd0 (an index into the output)
  uint32_t prefixCode;         // 0x007d8fd8
  uint32_t freeCode;           // 0x007d8fdc
  uint32_t maxCode;            // 0x007d8fe0
  uint32_t nBits;              // 0x007d8fe4
  uint32_t bitOffset;          // 0x007d8fe8
  uint8_t k;                   // 0x007d8fec K
};
extern LZCState lzcState;
constexpr uint32_t LZC_HASH_SIZE = 0xc400;
constexpr int32_t LZC_NO_RAM = -0x3434ffff;  // 0xcbcb0001

// MCX.EXE 2.99.7.2601 @ 0x0064c920 ?LZCompress@@YAJPAE0K@Z (LZCompress)
int32_t LZCompress(uint8_t* dest, const uint8_t* src, uint32_t len);
