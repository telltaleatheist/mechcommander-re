#pragma once
// FIX (A): docs/fixes.md (SMACKW32.DLL).
#include <cstddef>
#include <cstdint>

namespace dsound {
class Device;
}

namespace smk {
struct Decoder;
}

struct Smack {
  uint32_t Version;            // +0x00
  uint32_t Width;              // +0x04
  uint32_t Height;             // +0x08
  uint32_t Frames;             // +0x0c
  int32_t MSPerFrame;          // +0x10
  uint32_t SmackerType;        // +0x14
  uint32_t LargestInTrack[7];  // +0x18
  uint32_t tablesize;          // +0x34
  uint32_t codesize;           // +0x38
  uint32_t absize;             // +0x3c
  uint32_t detailsize;         // +0x40
  uint32_t typesize;           // +0x44
  uint32_t TrackType[7];       // +0x48
  uint32_t extra;              // +0x64
  uint32_t NewPalette;         // +0x68
  uint8_t Palette[772];        // +0x6c
  uint32_t PalType;            // +0x370
  uint32_t FrameNum;           // +0x374
  uint32_t LastRectx, LastRecty, LastRectw, LastRecth;  // +0x378
  uint32_t OpenFlags;          // +0x388
  uint32_t LeftOfs, TopOfs;    // +0x38c
  smk::Decoder* decoder;
};
static_assert(offsetof(Smack, NewPalette) == 0x68 && offsetof(Smack, Palette) == 0x6c &&
              offsetof(Smack, FrameNum) == 0x374);

constexpr uint32_t SMACKTRACK1 = 0x2000, SMACKTRACKS = 0xfe000;
constexpr uint32_t SMACKAUTOEXTRA = 0xffffffff;

Smack* SmackOpen(const char* name, uint32_t flags, uint32_t extrabuf);
// _SmackClose@4
void SmackClose(Smack* s);
// _SmackToBuffer@28
void SmackToBuffer(Smack* s, uint32_t left, uint32_t top, uint32_t pitch, uint32_t height, void* buf, uint32_t flags);
// _SmackDoFrame@4
uint32_t SmackDoFrame(Smack* s);
// _SmackNextFrame@4
void SmackNextFrame(Smack* s);
// _SmackToBufferRect@8
uint32_t SmackToBufferRect(Smack* s, uint32_t surfaceType);
// _SmackWait@4
uint32_t SmackWait(Smack* s);
// _SmackColorRemap@16
void SmackColorRemap(Smack* s, const void* pal, uint32_t count, uint32_t paltype);
// _SmackDDSurfaceType@4
int32_t SmackDDSurfaceType(void* surface);
// _SmackSoundUseDirectSound@4
uint8_t SmackSoundUseDirectSound(dsound::Device* device);

namespace smk {
extern uint32_t (*clock)();
const uint8_t* trackData(Smack* s, int track, uint32_t* bytes);
}  // namespace smk
