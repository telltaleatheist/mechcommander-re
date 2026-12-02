#pragma once
// FIX (A): smackw32.dll, RAD Game Tools' Smacker library (1997), which the game played its movies through: a
// decoder of our own with the calls the game makes, each answering as the library does (docs/movies.md). Written
// from the format's public description (the MultimediaWiki's "Smacker" page) and checked frame by frame against
// the library itself running in the emulator (tests/differential/smackw32.py). Not RAD's code.
#include <cstddef>
#include <cstdint>

namespace dsound {
class Device;
}

namespace smk {
struct Decoder;
}

// The movie, as smack.h lays out its public part: the game reads Width, Height, Frames, NewPalette, Palette and
// FrameNum at these offsets (+0x04, +0x08, +0x0c, +0x68, +0x6c, +0x374).
struct Smack {
  uint32_t Version;            // +0x00 'SMK2' or 'SMK4'
  uint32_t Width;              // +0x04
  uint32_t Height;             // +0x08 twice the stored height when the movie is interlaced or doubled
  uint32_t Frames;             // +0x0c
  int32_t MSPerFrame;          // +0x10 the header's rate: > 0 ms, < 0 hundredths of a ms, 0 ten a second
  uint32_t SmackerType;        // +0x14 the header's flags (1 ring frame, 2 Y interlaced, 4 Y doubled)
  uint32_t LargestInTrack[7];  // +0x18
  uint32_t tablesize;          // +0x34 the Huffman trees' bytes in the file
  uint32_t codesize;           // +0x38 the four trees' table sizes (MMAP, MCLR, FULL, TYPE)
  uint32_t absize;             // +0x3c
  uint32_t detailsize;         // +0x40
  uint32_t typesize;           // +0x44
  uint32_t TrackType[7];       // +0x48 each sound track's rate and flags, as the header has them
  uint32_t extra;              // +0x64
  uint32_t NewPalette;         // +0x68 1 when the frame read last brought colors
  uint8_t Palette[772];        // +0x6c 256 colors, 8 bits each (and 4 bytes spare)
  uint32_t PalType;            // +0x370
  uint32_t FrameNum;           // +0x374 the frame read last (0 first)
  uint32_t LastRectx, LastRecty, LastRectw, LastRecth;  // +0x378 (not RAD's values: see SmackToBufferRect)
  uint32_t OpenFlags;          // +0x388
  uint32_t LeftOfs, TopOfs;    // +0x38c
  smk::Decoder* decoder;       // the port's own (where the library kept its state)
};
static_assert(offsetof(Smack, NewPalette) == 0x68 && offsetof(Smack, Palette) == 0x6c &&
              offsetof(Smack, FrameNum) == 0x374);

// SmackOpen's flags (smack.h).
constexpr uint32_t SMACKTRACK1 = 0x2000, SMACKTRACKS = 0xfe000;
constexpr uint32_t SMACKAUTOEXTRA = 0xffffffff;

// The library's calls the game makes, as stand-ins (each named for its smackw32.dll export).
// _SmackOpen@12: the movie read from its file (any case, '\' or '/'), its first frame read (its colors in
// Palette, NewPalette 1); nullptr when it isn't there or isn't a Smacker movie. `flags`' track bits ask for those
// sound tracks.
Smack* SmackOpen(const char* name, uint32_t flags, uint32_t extrabuf);
// _SmackClose@4.
void SmackClose(Smack* s);
// _SmackToBuffer@28: where SmackDoFrame draws: `buf` with rows `pitch` bytes apart, the movie at left, top. With
// flags 0 (the game's), `height` isn't used: the buffer must hold the movie there.
void SmackToBuffer(Smack* s, uint32_t left, uint32_t top, uint32_t pitch, uint32_t height, void* buf, uint32_t flags);
// _SmackDoFrame@4: the frame read last decoded into the buffer: unchanged blocks, and the odd rows of an interlaced
// movie, keep what the buffer holds. Its sound to the sound card.
uint32_t SmackDoFrame(Smack* s);
// _SmackNextFrame@4: the next frame read (its colors, its sound); past the last, the first again.
void SmackNextFrame(Smack* s);
// _SmackToBufferRect@8: 1 while a changed rectangle is left to copy. The game ignores it (docs/movies.md).
uint32_t SmackToBufferRect(Smack* s, uint32_t surfaceType);
// _SmackWait@4: 1 when it isn't yet time for the next frame.
uint32_t SmackWait(Smack* s);
// _SmackColorRemap@16: every color the frames draw from now on is the nearest of `pal`'s first `count` colors
// (paltype 0: 3 bytes each, red, green, blue) to the movie's current colors, searched from the color's own number.
void SmackColorRemap(Smack* s, const void* pal, uint32_t count, uint32_t paltype);
// _SmackDDSurfaceType@4: what the library made of a DirectDraw surface. Here no surface is one it knows: -1.
int32_t SmackDDSurfaceType(void* surface);
// _SmackSoundUseDirectSound@4: the movies' sound through this device (nullptr: none).
uint8_t SmackSoundUseDirectSound(dsound::Device* device);

namespace smk {
// The decoder's clock (ms); a stand-in for the tests (nullptr: the steady clock).
extern uint32_t (*clock)();
// Each sound track's samples from the frame read last, as decoded (8 bits unsigned or 16 bits signed, interleaved
// when stereo): for the tests.
const uint8_t* trackData(Smack* s, int track, uint32_t* bytes);
}  // namespace smk
