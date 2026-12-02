#pragma once
// lib\file: a data file, opened from disk or, when it is not there, from the FastFiles; or a child file, a part of
// its parent (the original's L:\mcx\Lib\File.cpp). How File::open finds a file: docs/fastfile.md. The file traffic
// log (File::logFileTraffic, a debugging aid) is not ported.
#include <cstddef>
#include <cstdint>

#include "Lib/win32file.h"

class FastFile;

enum FileMode { NOMODE = 0, READ = 1, CREATE = 2, MC_APPEND = 3, WRITE = 4, RDWRITE = 5 };
enum FileClass { BASEFILE = 0, FITINIFILE = 1, PACKETFILE = 2 };

// Error codes (the original's, as negative longs and their unsigned forms).
constexpr int32_t FILE_NO_RAM = -0x4520fff3;
constexpr int32_t FILE_READ_PAST_EOF = -0x4520fff8;
constexpr int32_t FILE_SEEK_ERROR = -0x4520fff7;
constexpr int32_t FILE_WRITE_ERROR = -0x4520fff6;
constexpr int32_t FILE_TOO_MANY_CHILDREN = -0x4520fff1;
constexpr int32_t FILE_BAD_PARENT = -0x4520fff2;
constexpr int32_t FILE_PARENT_NOT_READ = -0x4520ffef;
constexpr int32_t FILE_NO_CHILD_RAM = -0x4520ffee;
constexpr uint32_t FILE_NOT_OPEN = 0xbadf0010;
constexpr uint32_t FILE_IS_CHILD = 0xbadf0011;

class File {
 public:
  static uint32_t lastError;     // 0x007d8f9c File::lastError
  static int logFileTraffic;     // 0x007d8fa0 File::logFileTraffic (the log itself is not ported)

  // +0x00 the vtable: open(File*, ...), open(char*, ...), create, close, getFileClass
  char* fileName = nullptr;          // +0x04 a child shares its parent's
  FileMode fileMode = NOMODE;        // +0x08
  win32::HANDLE handle = nullptr;    // +0x0c a child shares its parent's
  FastFile* fastFile = nullptr;      // +0x10 set only while open reads the entry into fileImage
  int32_t fastFileHandle = 0;        // +0x14 the entry's index in fastFile
  uint32_t length = 0;               // +0x18
  uint32_t logicalPosition = 0;      // +0x1c
  int32_t unknown20 = 0;             // +0x20 cleared by the constructor
  uint32_t* childTable = nullptr;    // +0x24 the children, in systemHeap: each one's block there, 0 for none (heaps.md)
  File** childList = nullptr;        // the port's: the children themselves (FIX (A): 8-byte pointers, beside it)
  int32_t numChildren = 0;           // +0x28
  int32_t maxChildren = 0;           // +0x2c
  File* parent = nullptr;            // +0x30 a child file reads a part of its parent
  uint32_t parentOffset = 0;         // +0x34 where that part starts in the parent
  uint32_t physicalLength = 0;       // +0x38 the part's length
  int32_t inRAM = 0;                 // +0x44 the whole file is in fileImage
  uint8_t* fileImage = nullptr;      // +0x48

  // MCX.EXE 2.99.7.2601 @ 0x006453a0 ??2File@@SAPAXI@Z (File::operator_new)
  // From systemHeap while it runs (a block of the original's size: File 0x4c, FitIniFile 0x60, PacketFile 0x6c),
  // else the C library. nullptr when there is no room.
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006453d0 ??3File@@SAXPAX@Z (File::operator_delete)
  static void operator delete(void* p);
  // The port's: the child table and list made (open's end).
  int32_t makeChildTable(int32_t numChild);

  // MCX.EXE 2.99.7.2601 @ 0x00645400 ??0File@@QAE@XZ (File::File)
  File() = default;
  ~File();

  virtual int32_t open(File* parentFile, uint32_t fileSize, int32_t numChildren = 50);
  virtual int32_t open(const char* fname, FileMode mode = READ, int32_t numChildren = 50);
  virtual int32_t create(const char* fname);
  virtual void close();
  // MCX.EXE 2.99.7.2601 @ 0x00645440 ?getFileClass@File@@UAE?AW4FileClass@@XZ (File::getFileClass)
  virtual FileClass getFileClass() { return BASEFILE; }

  int32_t addChild(File* child);
  void removeChild(File* child);
  void deleteFile();

  int32_t seek(int32_t position, int32_t from = 0);
  void seekEnd();
  void skip(int32_t bytes);

  int32_t read(uint32_t position, uint8_t* buffer, int32_t len);
  int32_t read(uint8_t* buffer, int32_t len);
  uint8_t readByte();
  int16_t readWord();
  int16_t readShort();
  int32_t readLong();
  int32_t readString(uint8_t* buffer);
  int32_t readLine(uint8_t* buffer, int32_t maxLength);
  int32_t readLineEx(uint8_t* buffer, int32_t maxLength);

  int32_t write(uint32_t position, const uint8_t* buffer, int32_t len);
  int32_t write(const uint8_t* buffer, int32_t len);
  int32_t writeByte(uint8_t value);
  int32_t writeWord(int16_t value);
  int32_t writeShort(int16_t value);
  int32_t writeLong(int32_t value);
  int32_t writeFloat(float value);
  int32_t writeString(const char* text);
  int32_t writeLine(const char* text);

  int isOpen();
  int eof();
  char* getFilename();
  uint32_t getLength();
  uint32_t fileSize();
  uint32_t getNumLines();

 private:
  // FIX (bug): fileImage's size, so a read past its end reads zeros, not the heap that follows it.
  size_t imageSize = 0;
  uint8_t imageAt(size_t at) const { return at < imageSize ? fileImage[at] : 0; }
  void imageCopy(uint8_t* to, size_t at, size_t n) const;
};

extern int32_t newPosition;  // 0x007d8fa8: the last position any File::seek gave (docs/fastfile.md)

// MCX.EXE 2.99.7.2601 @ 0x00645340 ?fileExists@@YAHPAD@Z (fileExists)
int fileExists(const char* fname);
// MCX.EXE 2.99.7.2601 @ 0x00645360 ?fileOpenAlready@@YAHPAD@Z (fileOpenAlready)
int fileOpenAlready(const char* fname);
