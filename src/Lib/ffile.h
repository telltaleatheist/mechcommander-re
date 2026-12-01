#pragma once
// lib\ffile: the FastFiles, the packed .fst archives the game reads its data from when a file is not on disk (the
// original's L:\mcx\Lib\ffile.cpp and fastfile.cpp). The format and its quirks: docs/fastfile.md.
#include <cstdint>

#include "Lib/win32file.h"

// Error codes (the original's, as negative longs).
constexpr int32_t FASTFILE_NO_RAM = -0x4520fff3;
constexpr int32_t FASTFILE_BAD_INDEX = -0x4520fff0;
constexpr int32_t FASTFILE_READ_PAST_EOF = -0x4520fff8;
constexpr int32_t FASTFILE_SEEK_ERROR = -0x4520fff7;

#pragma pack(push, 1)
// One file in the archive's table, 262 bytes as on disk.
struct FastFileEntry {
  int32_t offset;    // +0x00 where its bytes start in the archive
  int32_t size;      // +0x04 its size in the archive (packed, when it differs from realSize)
  int32_t realSize;  // +0x08 its size once unpacked
  char name[250];    // +0x0c its path, as File::open is asked for it ("data\missions\...")
};
#pragma pack(pop)
static_assert(sizeof(FastFileEntry) == 0x106, "262-byte entries");

// What the game keeps per entry, 12 bytes in the original.
struct FastFileRecord {
  int32_t inUse;         // +0 set by openFast; without it every call but openFast refuses the entry
  int32_t position;      // +4 set by seekFast, never by readFast
  FastFileEntry* entry;  // +8
};

// The original's 24-byte FastFile.
class FastFile {
 public:
  int32_t numFiles = 0;                  // +0x00 the archive's count, read into place
  FastFileRecord* files = nullptr;       // +0x04
  char* fileName = nullptr;              // +0x08
  win32::HANDLE handle = nullptr;        // +0x0c (INVALID_HANDLE_VALUE in the original's constructor)
  int32_t length = 0;                    // +0x10 the archive's size
  int32_t logicalPosition = 0;           // +0x14 where the archive's file pointer was left

  // MCX.EXE 2.99.7.2601 @ 0x00644d50 ??0FastFile@@QAE@XZ (FastFile::FastFile)
  FastFile() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00644d70 ??1FastFile@@QAE@XZ (FastFile::~FastFile): empty; close is called first.
  ~FastFile() = default;

  int32_t open(const char* fname);
  void close();
  int32_t openFast(const char* fname);
  void closeFast(int32_t index);
  int32_t seekFast(int32_t index, int32_t offset, int32_t from);
  int32_t readFast(int32_t index, void* buf, int32_t size);
  int32_t tellFast(int32_t index);
  int32_t sizeFast(int32_t index);
  int32_t lzSizeFast(int32_t index);

 private:
  FastFileRecord* record(int32_t index);
};

// The packed entries' read buffer, kept between reads and grown when an entry needs more.
struct LZPacketState {
  uint32_t bufferSize = 512000;      // 0x0078dfb0 LZPacketBufferSize
  uint8_t* buffer = nullptr;         // 0x007d8f98 LZPacketBuffer
};
extern LZPacketState lzPacket;

// The registered archives (fastfile.cpp). systemInit (0x007590d0) counts the *.fst in the current folder into
// maxFastFiles, allocates fastFiles with that many slots, then calls FastFileInit for each.
extern FastFile** fastFiles;  // 0x0080a854
extern int32_t numFastFiles;  // 0x0080a858
extern int32_t maxFastFiles;  // 0x0080a85c
extern int32_t ffLastError;   // 0x007d8f94

int FastFileInit(const char* fname);
void FastFileFini();
FastFile* FastFileFind(const char* fname);
