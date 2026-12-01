#pragma once
// lib\file: a data file, opened from disk or, when it is not there, from the FastFiles (the original's
// L:\mcx\Lib\File.cpp). Ported so far: opening by name, reading, seeking, the length and closing. Child files, writing
// and the traffic log come later. How File::open finds a file: docs/fastfile.md.
#include <cstddef>
#include <cstdint>

#include "Lib/win32file.h"

class FastFile;

enum FileMode { NOMODE = 0, READ = 1, CREATE = 2, MC_APPEND = 3, WRITE = 4, RDWRITE = 5 };

// Error codes (the original's, as negative longs).
constexpr int32_t FILE_NO_RAM = -0x4520fff3;
constexpr int32_t FILE_READ_PAST_EOF = -0x4520fff8;
constexpr int32_t FILE_SEEK_ERROR = -0x4520fff7;
constexpr int32_t FILE_NO_CHILD_RAM = -0x4520ffee;
constexpr uint32_t FILE_NOT_OPEN = 0xbadf0010;

class File {
 public:
  static uint32_t lastError;     // 0x007d8f9c File::lastError
  static int logFileTraffic;     // 0x007d8fa0 File::logFileTraffic (the log itself is not ported yet)

  // +0x00 the vtable: open(File*, ...), open(char*, ...), create, close, getFileClass
  char* fileName = nullptr;          // +0x04
  FileMode fileMode = NOMODE;        // +0x08
  win32::HANDLE handle = nullptr;    // +0x0c
  FastFile* fastFile = nullptr;      // +0x10 set only while open reads the entry into fileImage
  int32_t fastFileHandle = 0;        // +0x14 the entry's index in fastFile
  uint32_t length = 0;               // +0x18
  uint32_t logicalPosition = 0;      // +0x1c
  int32_t unknown20 = 0;             // +0x20 cleared by the constructor
  File** childList = nullptr;        // +0x24
  int32_t numChildren = 0;           // +0x28
  int32_t maxChildren = 0;           // +0x2c
  File* parent = nullptr;            // +0x30 a child file reads a part of its parent
  uint32_t parentOffset = 0;         // +0x34
  uint32_t physicalLength = 0;       // +0x38
  int32_t inRAM = 0;                 // +0x44 the whole file is in fileImage (it came from a FastFile)
  uint8_t* fileImage = nullptr;      // +0x48

  // MCX.EXE 2.99.7.2601 @ 0x00645400 ??0File@@QAE@XZ (File::File)
  File() = default;
  ~File();

  virtual int32_t open(const char* fname, FileMode mode = READ, int32_t numChildren = 50);
  virtual void close();
  // MCX.EXE 2.99.7.2601 @ 0x00645440 ?getFileClass@File@@UAE?AW4FileClass@@XZ (File::getFileClass): BASEFILE
  virtual int getFileClass() { return 0; }

  int32_t read(uint8_t* buffer, int32_t len);
  int32_t seek(int32_t position, int32_t from = 0);
  uint32_t getLength();
  uint32_t fileSize();
  int isOpen();
  int eof();

 private:
  size_t imageSize = 0;  // FIX (bug): fileImage's size, so a read past its end reads zeros, not the heap
};

extern int32_t newPosition;  // 0x007d8fa8: the last position any File::seek gave (docs/fastfile.md)
