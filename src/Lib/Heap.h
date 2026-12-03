#pragma once
// lib\heap: the game's memory pools (the original's L:\mcx\Lib\Heap.cpp). A HeapManager reserves one block of
// memory; a UserHeap hands it out in pieces, with a free list kept in order of size. docs/heaps.md.
#include <cstddef>
#include <cstdint>

class UserHeap;

// The original's error callback, Fatal unless the game sets another (docs/errors.md).
using ErrorHandlerFn = void (*)(uint32_t code, const char* message, const char* message2);
extern ErrorHandlerFn ErrorHandler;  // 0x0078def4

extern UserHeap* systemHeap;   // 0x007aaf8c
extern UserHeap* objectCache;  // 0x007e3738 ObjectTypeManager::objectCache, the objects' heap (ObjectTypeManager::init makes it)

constexpr int32_t HEAP_NO_COMMIT = -0x4522ffff;    // 0xbadd0001 commitHeap with all of it committed
constexpr int32_t HEAP_TOO_BIG = -0x4522fff9;      // 0xbadd0007 commitHeap past the reservation
constexpr int32_t HEAP_COMMIT_FAILED = -0x4522fff8;// 0xbadd0008
constexpr int32_t HEAP_NO_RESERVE = -0x4522fff7;   // 0xbadd0009 createHeap
constexpr uint32_t HEAP_CORRUPT = 0xbadd0005;      // walkHeap: heapState
constexpr uint32_t HEAP_PAGE = 0x1000;             // GetSystemInfo's page size (FIX (A))

class HeapManager {
 public:
  uint8_t* heap = nullptr;        // +0x04 the reservation
  int32_t memReserved = 0;        // +0x08
  uint32_t totalSize = 0;         // +0x0c
  uint32_t committedSize = 0;     // +0x10
  uint32_t whoMadeMe = 0;         // +0x14 the caller's address in the original; 0 here
  HeapManager* nxt = nullptr;     // +0x18
  // FIX (A): the heap's address as the original's 32-bit links hold it (docs/heaps.md). Each new heap takes the
  // next range from nextHeapAddress, as VirtualAlloc gave each its own.
  uint32_t heapAddress = 0;
  static uint32_t nextHeapAddress;

  HeapManager();
  virtual ~HeapManager();
  // MCX.EXE 2.99.7.2601 @ 0x00646f40 ?heapType@HeapManager@@UAEEXZ (HeapManager::heapType)
  virtual uint8_t heapType() { return 0; }

  void destroy();
  void init();
  operator uint8_t*();
  uint8_t* getHeapPtr();
  int32_t createHeap(uint32_t size);
  int32_t commitHeap(uint32_t size = 0);
  int32_t decommitHeap(uint32_t size = 0);
  void MemoryDump();
  // MCX.EXE 2.99.7.2601 @ 0x00649050 ?owner@HeapManager@@QAEKXZ (HeapManager::owner)
  uint32_t owner() { return whoMadeMe; }
  // MCX.EXE 2.99.7.2601 @ 0x00649070 ?tSize@HeapManager@@QAEKXZ (HeapManager::tSize)
  uint32_t tSize() { return committedSize; }

  // The heap's 32-bit addresses and the memory they name.
  uint8_t* at(uint32_t address) { return heap + (address - heapAddress); }
  uint32_t addressOf(const void* p) { return heapAddress + uint32_t(static_cast<const uint8_t*>(p) - heap); }
};

// A block's header, in the heap's own memory: 8 bytes before what malloc hands out, 16 in all for a free block.
// The links are 32-bit addresses, as in the original (FIX (A), docs/heaps.md).
struct HeapBlock {
  uint32_t blockSize;   // +0x0 bit 0 set: in use
  uint32_t upperBlock;  // +0x4 the block just below it in memory, 0 for the first
  uint32_t previous;    // +0x8 the free list, a ring in order of size
  uint32_t next;        // +0xc
};

class UserHeap : public HeapManager {
 public:
  uint32_t heapStart = 0;        // +0x1c the first block
  uint32_t heapEnd = 0;          // +0x20 the end marker
  uint32_t firstNearBlock = 0;   // +0x24 the free list's smallest block (as the code leaves it)
  uint32_t heapSize = 0;         // +0x28
  int32_t mallocFatals = 0;      // +0x2c
  uint32_t heapState = 0;        // +0x30 0, or HEAP_CORRUPT once walkHeap finds damage
  char* heapName = nullptr;      // +0x34

  UserHeap();
  ~UserHeap() override;
  // MCX.EXE 2.99.7.2601 @ 0x00647d30 ?heapType@UserHeap@@UAEEXZ (UserHeap::heapType)
  uint8_t heapType() override { return 1; }

  int32_t init(uint32_t memSize, const char* heapId = nullptr);
  void destroy();
  uint32_t totalCoreLeft();
  uint32_t coreLeft();
  void* malloc(uint32_t memSize);
  int32_t free(void* memBlock);
  void* calloc(uint32_t memSize);
  void walkHeap(int32_t printIt = 0, int32_t skipAllocated = 0, const char* errorText = nullptr);
  int32_t getLastError();

  HeapBlock* block(uint32_t address) { return reinterpret_cast<HeapBlock*>(at(address)); }

 protected:
  void relink(uint32_t newBlock);
  void unlink(uint32_t oldBlock);
  int32_t mergeWithLower(uint32_t block);
  // The free-list steps the original writes out inline in malloc, free and mergeWithLower, on a copy of the head.
  void unlinkFrom(uint32_t b, uint32_t& head);
  void resort(uint32_t b, uint32_t& head);
};

// An object the original made in one of these heaps, whose port is bigger (8-byte pointers). FIX (A): the heap
// gives a block of the original's size, so it fills (and runs out) as the original's did and its memory matches
// it, and the object lives beside it, in ordinary memory (docs/heaps.md, "Objects in a heap"). nullptr when the
// heap is full, as the original's new then answered; the class's operator new is noexcept, so nothing is made.
void* heapObjectNew(UserHeap* heap, size_t size, uint32_t originalSize) noexcept;
void heapObjectDelete(UserHeap* heap, void* p) noexcept;
// The port's side of such an object let go, its block left in the heap (a heap that goes with it). No destructor.
void heapObjectAbandon(void* p) noexcept;
// The heap's block for such an object (its 32-bit address), 0 for nullptr.
uint32_t heapObjectAddress(UserHeap* heap, const void* p) noexcept;

// systemHeap's allocations as the original's file code makes them (docs/heaps.md, "The files' memory"); the port's
// helpers, not the original's functions. The original writes each test out inline.
// systemHeap made and running (its heapSize, +0x28, not 0).
bool systemHeapRunning() noexcept;
// From systemHeap while it runs, else the C library (File's name, child list and objects, FullPathFileName).
void* runningHeapMalloc(uint32_t size) noexcept;
void runningHeapFree(void* p) noexcept;
// From systemHeap whenever it is made (the files' images, the packet table, FitIniFile's blocks). FIX (A): with no
// systemHeap, the C library: the original read through address 0 or failed; never in the game, where start makes it
// before any file is read, only in tests that leave it out.
void* systemHeapMalloc(uint32_t size) noexcept;
void systemHeapFree(void* p) noexcept;
// File::operator new's object (heapObjectNew) from systemHeap while it runs, else from the C library (block 0).
void* fileObjectNew(size_t size, uint32_t originalSize) noexcept;
void fileObjectDelete(void* p) noexcept;
// Such an object's block in systemHeap (its 32-bit address), 0 for one that isn't (on the stack, or the C library's).
uint32_t fileObjectBlock(const void* p) noexcept;

// FIX (A): where walkHeap's listing goes (OutputDebugStringA in the original); nothing by default.
extern void (*heapDebugOutput)(const char* line);

class HeapList {
 public:
  HeapManager* heapRecords[256] = {};

  void addHeap(HeapManager* newHeap);
  void removeHeap(HeapManager* oldHeap);
  // MCX.EXE 2.99.7.2601 @ 0x00648c80 ?dumpLog@HeapList@@QAEXXZ (HeapList::dumpLog): never called; preserved
  void dumpLog();
};

class File;
// MCX.EXE 2.99.7.2601 @ 0x00648b00 ?getStringFromMap@@YAJAAVFile@@KPAD@Z (getStringFromMap): never called but by
// dumpLog; preserved
int32_t getStringFromMap(File& map, uint32_t address, char* name);

uint32_t textToLong(const char* hexString);
int32_t longToText(char* result, int32_t num, uint32_t bufLen);
