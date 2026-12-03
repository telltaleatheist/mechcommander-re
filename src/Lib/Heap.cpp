// lib\heap: the game's memory pools (docs/heaps.md).
#include "Lib/Heap.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_set>

#include "Lib/File.h"
#include "Lib/aError.h"
#include "crt/strnicmp.h"

ErrorHandlerFn ErrorHandler = Fatal;
UserHeap* systemHeap = nullptr;
UserHeap* objectCache = nullptr;
uint32_t HeapManager::nextHeapAddress = 0x01000000;
void (*heapDebugOutput)(const char* line) = nullptr;

// ---- HeapManager

// MCX.EXE 2.99.7.2601 @ 0x00646ff0 ??0HeapManager@@QAE@XZ (HeapManager::HeapManager)
HeapManager::HeapManager() { init(); }

// MCX.EXE 2.99.7.2601 @ 0x00646f20 ??1HeapManager@@QAE@XZ (HeapManager::~HeapManager)
HeapManager::~HeapManager() { destroy(); }

// MCX.EXE 2.99.7.2601 @ 0x00646f50 ?destroy@HeapManager@@QAEXXZ (HeapManager::destroy)
// FIX (A): the reservation is freed in one go (VirtualFree's decommit, then release).
void HeapManager::destroy() {
  if (totalSize != 0 && memReserved != 0 && heap != nullptr) std::free(heap);
  init();
}

// MCX.EXE 2.99.7.2601 @ 0x00647010 ?init@HeapManager@@QAEXXZ (HeapManager::init)
void HeapManager::init() {
  heap = nullptr;
  memReserved = 0;
  totalSize = 0;
  committedSize = 0;
  nxt = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00647050 ??BHeapManager@@QAEPAEXZ (HeapManager::operator unsigned char *)
HeapManager::operator uint8_t*() { return getHeapPtr(); }

// MCX.EXE 2.99.7.2601 @ 0x00647070 ?getHeapPtr@HeapManager@@QAEPAEXZ (HeapManager::getHeapPtr)
uint8_t* HeapManager::getHeapPtr() {
  if (memReserved == 0 || totalSize == 0 || committedSize == 0 || heap == nullptr) return nullptr;
  return heap;
}

// MCX.EXE 2.99.7.2601 @ 0x006470b0 ?createHeap@HeapManager@@QAEJK@Z (HeapManager::createHeap)
// FIX (A): VirtualAlloc's reservation is plain zeroed memory, and the heap is given a 32-bit address range of its
// own, 64 KB aligned as VirtualAlloc's were.
int32_t HeapManager::createHeap(uint32_t size) {
  heap = static_cast<uint8_t*>(std::calloc(size ? size : 1, 1));
  if (heap == nullptr) return HEAP_NO_RESERVE;
  memReserved = 1;
  totalSize = size;
  heapAddress = nextHeapAddress;
  nextHeapAddress += (size + 0xffff) & ~0xffffu;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00647130 ?commitHeap@HeapManager@@QAEJK@Z (HeapManager::commitHeap)
// FIX (A): the memory is all there from createHeap, so committing only counts (VirtualAlloc's commit can't fail).
// The count goes up a page more than asked whenever the size is a whole number of pages, as the original's does.
int32_t HeapManager::commitHeap(uint32_t size) {
  if (size == 0) size = totalSize;
  if (size > totalSize) return HEAP_TOO_BIG;
  uint32_t left = totalSize - committedSize;
  if (left == 0) return HEAP_NO_COMMIT;
  if (left < size) size = left;
  committedSize += (size / HEAP_PAGE + 1) * HEAP_PAGE;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00647290 ?decommitHeap@HeapManager@@QAEJK@Z (HeapManager::decommitHeap)
// Only the count: the original's VirtualFree is given the count as its address, and fails (docs/heaps.md).
int32_t HeapManager::decommitHeap(uint32_t size) {
  if (size == 0) size = totalSize;
  if (committedSize < size) size = committedSize;
  committedSize -= (size / HEAP_PAGE) * HEAP_PAGE;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00647b50 ?MemoryDump@HeapManager@@QAEXXZ (HeapManager::MemoryDump)
// FIX (A): the original writes the process's Windows memory map (VirtualQuery) to memdump.txt when an ABL heap
// can't be made; there is no such map to write here, so it does nothing (docs/heaps.md).
void HeapManager::MemoryDump() {}

// ---- UserHeap

// MCX.EXE 2.99.7.2601 @ 0x00647cd0 ??0UserHeap@@QAE@XZ (UserHeap::UserHeap)
UserHeap::UserHeap() {}

// MCX.EXE 2.99.7.2601 @ 0x00647ed0 ??1UserHeap@@QAE@XZ (UserHeap::~UserHeap)
UserHeap::~UserHeap() { destroy(); }

// MCX.EXE 2.99.7.2601 @ 0x00647d40 ?init@UserHeap@@QAEJKPAD@Z (UserHeap::init)
// One free block from the start to 16 bytes short of the end (rounded down to 4), filled with 0xff; an end marker
// there, "in use" with size 0 and 0x1572 at +8.
int32_t UserHeap::init(uint32_t memSize, const char* heapId) {
  if (heapId == nullptr) {
    heapName = nullptr;
  } else {
    heapName = static_cast<char*>(std::malloc(std::strlen(heapId) + 1));
    std::strcpy(heapName, heapId);
  }
  int32_t result = createHeap(memSize);
  if (result == 0) result = commitHeap(memSize);
  if (result != 0) return result;
  uint32_t end = (heapAddress + memSize - 0x10) & ~3u;
  heapStart = heapAddress;
  heapEnd = end;
  block(heapStart)->blockSize = end - heapStart;
  block(heapStart)->upperBlock = 0;
  block(heapEnd)->blockSize = 1;
  block(heapEnd)->previous = 0x1572;
  block(heapEnd)->upperBlock = heapStart;
  std::memset(at(heapStart + 0x10), 0xff, end - heapStart - 0x10);
  firstNearBlock = 0;
  relink(heapStart);
  heapSize = memSize;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00647f00 ?destroy@UserHeap@@QAEXXZ (UserHeap::destroy)
void UserHeap::destroy() {
  HeapManager::destroy();
  heapStart = 0;
  heapEnd = 0;
  firstNearBlock = 0;
  heapSize = 0;
  if (heapName != nullptr) {
    std::free(heapName);
    heapName = nullptr;
  }
  heapState = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00647f70 ?totalCoreLeft@UserHeap@@QAEKXZ (UserHeap::totalCoreLeft)
// The free blocks' room, less 8 each, round the list from the block after the first; 0 after 10,000 of them.
uint32_t UserHeap::totalCoreLeft() {
  if (heapState != 0) return 0;
  // FIX (bug): with no free block the original reads address 0x0c and crashes (a full heap); here it is 0.
  if (firstNearBlock == 0) return 0;
  uint32_t total = 0;
  int32_t count = 10000;
  uint32_t b = firstNearBlock;
  do {
    b = block(b)->next;
    total += block(b)->blockSize - 8;
    if (--count == 0) return 0;
  } while (b != firstNearBlock);
  return total;
}

// MCX.EXE 2.99.7.2601 @ 0x00647fd0 ?coreLeft@UserHeap@@QAEKXZ (UserHeap::coreLeft)
// The largest free block's room: the one before the first, in a list kept by size.
uint32_t UserHeap::coreLeft() {
  if (heapState != 0 || firstNearBlock == 0) return 0;
  return block(block(firstNearBlock)->previous)->blockSize - 8;
}

// The free list's steps, as the original's inline assembly does them in malloc, free and mergeWithLower (the
// same steps as unlink at 0x00648700 and sort at 0x00648760), on a copy of the list's head.
void UserHeap::unlinkFrom(uint32_t b, uint32_t& head) {
  HeapBlock* p = block(b);
  if (p->next == b) {
    head = 0;
    return;
  }
  if (b == head) head = p->next;
  block(p->next)->previous = p->previous;
  block(p->previous)->next = p->next;
}

// A free block whose size changed, moved to its place in the ring by size (docs/heaps.md, the free list).
void UserHeap::resort(uint32_t b, uint32_t& head) {
  HeapBlock* p = block(b);
  uint32_t size = p->blockSize;
  uint32_t edi = p->next;
  if (edi == p->previous) {  // one or two blocks in the ring
    if (edi == b) return;
    head = b;
    if (size > block(edi)->blockSize) head = edi;
    return;
  }
  if (!(size > block(edi)->blockSize && edi != head)) {
    edi = p->previous;
    if (size >= block(edi)->blockSize) return;
    if (b == head) return;
  }
  unlinkFrom(b, head);
  uint32_t esi;
  if (p->previous == edi) {  // down the ring, towards the smaller blocks
    for (;;) {
      esi = edi;
      edi = block(edi)->previous;
      if (esi == head || !(block(edi)->blockSize > size)) break;
    }
    uint32_t t = esi;
    esi = edi;
    edi = t;
  } else {  // up the ring
    for (;;) {
      esi = edi;
      edi = block(edi)->next;
      if (edi == head || block(edi)->blockSize >= size) break;
    }
  }
  p->previous = esi;
  p->next = edi;
  block(esi)->next = b;
  block(edi)->previous = b;
  if (size < block(head)->blockSize) head = b;
}

// MCX.EXE 2.99.7.2601 @ 0x00648020 ?malloc@UserHeap@@QAEPAXK@Z (UserHeap::malloc)
// The first block round the list from the head that is big enough. With 16 bytes or more over, the block keeps the
// lower part and the top is handed out; otherwise the whole block. Its quirks (docs/heaps.md): after a split the
// head is put back as it was before the call, and the error report for a failed allocation is jumped over, so it
// only returns null.
void* UserHeap::malloc(uint32_t memSize) {
  uint32_t head = firstNearBlock;
  uint32_t result = 0;
  uint32_t size = (memSize + 0xb) & ~3u;
  if (size < 0x10) size = 0x10;
  if (memSize != 0 && size >= memSize && head != 0) {
    uint32_t b = head;
    for (;;) {
      HeapBlock* p = block(b);
      if (p->blockSize >= size) {
        uint32_t rest = p->blockSize - size;
        if (rest < 0x10) {
          p->blockSize |= 1;
          unlinkFrom(b, head);
          result = b;
        } else {
          block(b + p->blockSize)->upperBlock += rest;
          p->blockSize = rest;
          uint32_t top = b + rest;
          block(top)->blockSize = size | 1;
          block(top)->upperBlock = b;
          uint32_t h = firstNearBlock;
          resort(b, h);
          firstNearBlock = h;
          result = top;
        }
        break;
      }
      b = p->next;
      if (b == head) break;
    }
  }
  firstNearBlock = head;
  return result ? at(result + 8) : nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00648230 ?free@UserHeap@@QAEJPAX@Z (UserHeap::free)
// 0 for null or a pointer outside the heap. The block takes in the free block above it (mergeWithLower), then is
// added to the free block below it, or put on the list. The result is what the original's last step left in eax:
// the merged size, or the list's head.
int32_t UserHeap::free(void* memBlock) {
  if (memBlock == nullptr) return 0;
  uintptr_t p = reinterpret_cast<uintptr_t>(memBlock);
  if (p < reinterpret_cast<uintptr_t>(getHeapPtr()) || p > reinterpret_cast<uintptr_t>(getHeapPtr()) + totalSize)
    return 0;
  uint32_t b = addressOf(memBlock) - 8;
  if (mergeWithLower(b) == 0) return 0;
  uint32_t up = block(b)->upperBlock;
  if (up != 0 && (block(up)->blockSize & 1) == 0) {
    uint32_t size = block(b)->blockSize & ~1u;
    block(up)->blockSize += size;
    block(up + block(up)->blockSize)->upperBlock = up;
    uint32_t h = firstNearBlock;
    resort(up, h);
    firstNearBlock = h;
    return int32_t(size);
  }
  block(b)->blockSize &= ~1u;
  relink(b);
  return int32_t(firstNearBlock);
}

// MCX.EXE 2.99.7.2601 @ 0x006483b0 ?calloc@UserHeap@@QAEPAXK@Z (UserHeap::calloc)
// Never written: it returns null.
void* UserHeap::calloc(uint32_t) { return nullptr; }

// MCX.EXE 2.99.7.2601 @ 0x006483c0 ?walkHeap@UserHeap@@QAEXHHPAD@Z (UserHeap::walkHeap)
// Checks each block's links from the start to the end marker; on damage, marks the heap and reports through
// ErrorHandler. With printIt, lists the blocks (the free ones only, with skipAllocated). errorText isn't used.
void UserHeap::walkHeap(int32_t printIt, int32_t skipAllocated, const char*) {
  uint32_t b = heapStart;
  if (b == 0 || heapState != 0) return;
  for (; block(b)->blockSize != 1; b += block(b)->blockSize & ~1u) {
    HeapBlock* p = block(b);
    bool ok = true;
    if (p->upperBlock != 0) ok = (block(p->upperBlock)->blockSize & ~1u) + p->upperBlock == b;
    if (ok) {
      ok = block(b + (p->blockSize & ~1u))->upperBlock == b;
      if (ok && (p->blockSize & 1) == 0) ok = block(p->previous)->next == b && block(p->next)->previous == b;
    }
    if (!ok) {
      heapState = HEAP_CORRUPT;
      if (ErrorHandler == nullptr) return;
      std::string text = std::string("Heap check failed.\n") + " " + (heapName ? heapName : "(null)") + "\n";
      ErrorHandler(HEAP_CORRUPT, text.c_str(), nullptr);
      return;
    }
    uint32_t inUse = p->blockSize & 1;
    if ((printIt != 0 && inUse == 0) || (printIt != 0 && skipAllocated == 0)) {
      char line[256];
      std::snprintf(line, sizeof line, "%s block at DS:%08X, size = %u \n", inUse ? "Allocated" : "Free", b,
                    p->blockSize & ~1u);
      if (heapDebugOutput != nullptr) heapDebugOutput(line);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00648670 ?getLastError@UserHeap@@QAEJXZ (UserHeap::getLastError)
int32_t UserHeap::getLastError() { return int32_t(heapState); }

// MCX.EXE 2.99.7.2601 @ 0x00648690 ?relink@UserHeap@@IAEXPAUHeapBlock@@@Z (UserHeap::relink)
// Into the ring before the first block at least as big (so before its equals); the new head if smallest.
void UserHeap::relink(uint32_t newBlock) {
  uint32_t head = firstNearBlock;
  HeapBlock* p = block(newBlock);
  if (head == 0) {
    head = newBlock;
    p->previous = newBlock;
    p->next = newBlock;
  } else {
    uint32_t e = head;
    if (p->blockSize < block(e)->blockSize) {
      head = newBlock;
    } else {
      do {
        e = block(e)->next;
      } while (e != firstNearBlock && p->blockSize > block(e)->blockSize);
    }
    e = block(e)->previous;
    p->next = block(e)->next;
    p->previous = e;
    block(e)->next = newBlock;
    block(p->next)->previous = newBlock;
  }
  firstNearBlock = head;
}

// MCX.EXE 2.99.7.2601 @ 0x00648700 ?unlink@UserHeap@@IAEXPAUHeapBlock@@@Z (UserHeap::unlink)
void UserHeap::unlink(uint32_t oldBlock) {
  uint32_t head = firstNearBlock;
  unlinkFrom(oldBlock, head);
  firstNearBlock = head;
}

// MCX.EXE 2.99.7.2601 @ 0x00648830 ?mergeWithLower@UserHeap@@IAEHPAUHeapBlock@@@Z (UserHeap::mergeWithLower)
// A block being freed takes in the free block just above it in memory. 0 (and a heap check) when the block isn't
// in use or its neighbours' links don't point at it: a double free, or a pointer that isn't the heap's.
int32_t UserHeap::mergeWithLower(uint32_t b) {
  uint32_t head = firstNearBlock;
  HeapBlock* p = block(b);
  uint32_t size = p->blockSize;
  bool ok = (size & 1) != 0 && block(b + size - 1)->upperBlock == b;
  if (ok && p->upperBlock != 0) ok = ((p->upperBlock + block(p->upperBlock)->blockSize) & ~1u) == b;
  if (!ok) {
    walkHeap(0, 0, " mergeFailed ");
    firstNearBlock = head;
    return 0;
  }
  size &= ~1u;
  uint32_t above = b + size;
  uint32_t aboveSize = block(above)->blockSize;
  if ((aboveSize & 1) == 0) {
    p->blockSize = (size + aboveSize) | 1;
    block(b + size + aboveSize)->upperBlock = b;
    unlinkFrom(above, head);
  }
  firstNearBlock = head;
  return 1;
}

// ---- HeapList, and the dump's helpers

// MCX.EXE 2.99.7.2601 @ 0x006488f0 ?addHeap@HeapList@@QAEXPAVHeapManager@@@Z (HeapList::addHeap)
void HeapList::addHeap(HeapManager* newHeap) {
  for (int i = 0; i < 256; i++) {
    if (heapRecords[i] == nullptr) {
      heapRecords[i] = newHeap;
      return;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00648940 ?removeHeap@HeapList@@QAEXPAVHeapManager@@@Z (HeapList::removeHeap)
void HeapList::removeHeap(HeapManager* oldHeap) {
  for (int i = 0; i < 256; i++) {
    if (heapRecords[i] == oldHeap) {
      heapRecords[i] = nullptr;
      return;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00648990 ?textToLong@@YAKPAD@Z (textToLong)
// Hex after its first two characters ("0x"), read from the right; 0 at anything not a hex digit.
uint32_t textToLong(const char* hexString) {
  uint32_t result = 0;
  int32_t i = int32_t(std::strlen(hexString + 2));
  for (int32_t digit = 0; --i >= 0; digit++) {
    int c = static_cast<signed char>(hexString[2 + i]);
    if (c >= 'a' && c <= 'z') c -= 0x20;  // the C library's toupper, in the "C" locale
    uint32_t u = uint32_t(c) & 0xff;
    uint32_t value;
    if (u >= 'A' && u <= 'F') value = u - 0x37;
    else if (u >= '0' && u <= '9') value = u - 0x30;
    else return 0;
    result += value << ((digit * 4) & 0x1f);
  }
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x00648a90 ?longToText@@YAJPADJK@Z (longToText)
// "%08X", copied only when it fits with its end.
int32_t longToText(char* result, int32_t num, uint32_t bufLen) {
  char text[256];
  std::snprintf(text, sizeof text, "%08X", uint32_t(num));
  size_t length = std::strlen(text);
  if (length < bufLen) {
    std::memcpy(result, text, length);
    result[length] = '\0';
  }
  return 0;
}

// ---- The heap dump (docs/heaps.md, "The heap dump"): never called; preserved

namespace {

// printf's "%f" as the original's C runtime writes it, infinities and NaN included ("1.#INF00", "-1.#IND00").
std::string vc6Fixed(double v) {
  char text[400];
  if (std::isnan(v)) return std::signbit(v) ? "-1.#IND00" : "1.#QNAN0";
  if (std::isinf(v)) return v < 0 ? "-1.#INF00" : "1.#INF00";
  std::snprintf(text, sizeof text, "%f", v);
  return text;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00648b00 ?getStringFromMap@@YAJAAVFile@@KPAD@Z (getStringFromMap)
// The function an address falls in, from the linker's map file: past the "  Address" heading and the two lines after
// it, the last "0001:" line (code) whose address, from the 7th character, isn't past `address` - 0x601000 in 8 hex
// digits. Returns the name's length (the line from its 7th character, at most 0x1fe), or 0 when the code lines end
// first.
int32_t getStringFromMap(File& map, uint32_t address, char* name) {
  char key[12];
  longToText(key, int32_t(address - 0x601000), 9);
  // FIX (A): the line starts empty, and a map with no "  Address" heading ends the search at its end (0). The
  // original's line is whatever its stack held, and it searches forever: on such a map, and on a file that reads
  // nothing (dumpLog's is never opened).
  uint8_t line[0x200] = {};
  char last[0x200] = {};
  const char* text = reinterpret_cast<const char*>(line);
  map.seek(0, 0);
  int32_t got = map.readLine(line, 0x1ff);
  while (!std::strstr(text, "  Address")) {
    if (got <= 0 || map.eof()) return 0;
    got = map.readLine(line, 0x1ff);
  }
  map.readLine(line, 0x1ff);
  map.readLine(line, 0x1ff);
  std::strncpy(last, text + 6, 0x1fe);
  while (std::strstr(text, "0001:")) {
    if (crt_strnicmp(text + 6, key, 8) > 0) {
      std::strncpy(name, last, 0x1fe);
      return int32_t(std::strlen(name));
    }
    std::strncpy(last, text + 6, 0x1fe);
    map.readLine(line, 0x1ff);  // at the end of the file the line is empty, which ends the search
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00648c80 ?dumpLog@HeapList@@QAEXXZ (HeapList::dumpLog)
// Never called; preserved. heap.dump.log in the current folder: each of the 256 slots, its heap's number, type, maker,
// size and start, and for a UserHeap its free room and how broken up it is; then the totals. The map file it asks for
// the maker's function is never opened, so "Made in Function" is never written.
void HeapList::dumpLog() {
  File log;
  log.create("heap.dump.log");
  File map;
  char line[1024];
  char function[0x204];
  int32_t heapNumber = 1;
  uint32_t committed = 0, freeInCommit = 0;
  for (int32_t i = 0; i < 0x100; i++) {
    HeapManager* h = heapRecords[i];
    if (!h) {
      std::snprintf(line, sizeof line, "ListNo: %d  is Freed", i);
      log.writeLine(line);
    } else {
      std::snprintf(line, sizeof line, "ListNo: %d     Heap: %d     Type: %d     Made by: %08X", i, heapNumber,
                    h->heapType(), h->owner());
      log.writeLine(line);
      if (getStringFromMap(map, h->owner(), function) != 0) {
        std::snprintf(line, sizeof line, "Made in Function : %s", function);
        log.writeLine(line);
      }
      uint8_t* start = h->getHeapPtr();
      std::snprintf(line, sizeof line, "HeapSize: %d     HeapStart: %08X", int32_t(h->tSize()),
                    start ? h->addressOf(start) : 0u);
      log.writeLine(line);
      committed += h->tSize();
      if (h->heapType() == 1) {
        auto* u = static_cast<UserHeap*>(h);
        std::snprintf(line, sizeof line, "TotalCoreLeft: %d     CoreLeft: %d", int32_t(u->totalCoreLeft()),
                      int32_t(u->coreLeft()));
        log.writeLine(line);
        // As the x87 does it: each difference or count made a float, then divided by the other at 53 bits.
        const double percentFree = 1.0 - double(float(h->tSize() - u->coreLeft())) / double(h->tSize());
        const double fragLevel = double(float(u->coreLeft())) / double(u->totalCoreLeft());
        std::snprintf(line, sizeof line, "Frag Level: %s       PercentFree: %s", vc6Fixed(fragLevel).c_str(),
                      vc6Fixed(percentFree).c_str());
        log.writeLine(line);
        freeInCommit += u->coreLeft();
      }
      heapNumber++;
    }
    log.writeLine("---------------------------");
  }
  std::snprintf(line, sizeof line, "Total Committed Memory: %d      Total Free in Commit: %d", int32_t(committed),
                int32_t(freeInCommit));
  log.writeLine(line);
  log.writeLine("---------------------------");
  log.close();
}

namespace {
// Before each such object: the heap block's address, in 16 bytes so the object stays aligned.
constexpr size_t OBJECT_HEADER = 16;
}  // namespace

void* heapObjectNew(UserHeap* heap, size_t size, uint32_t originalSize) noexcept {
  void* block = heap->malloc(originalSize);
  if (block == nullptr) return nullptr;
  auto* raw = static_cast<uint8_t*>(std::calloc(1, OBJECT_HEADER + size));
  if (raw == nullptr) {
    heap->free(block);
    return nullptr;
  }
  const uint32_t address = heap->addressOf(block);
  std::memcpy(raw, &address, 4);
  return raw + OBJECT_HEADER;
}

void heapObjectDelete(UserHeap* heap, void* p) noexcept {
  if (p == nullptr) return;
  uint8_t* raw = static_cast<uint8_t*>(p) - OBJECT_HEADER;
  uint32_t address;
  std::memcpy(&address, raw, 4);
  heap->free(heap->at(address));
  std::free(raw);
}

void heapObjectAbandon(void* p) noexcept {
  if (p != nullptr) std::free(static_cast<uint8_t*>(p) - OBJECT_HEADER);
}

uint32_t heapObjectAddress(UserHeap*, const void* p) noexcept {
  if (p == nullptr) return 0;
  uint32_t address;
  std::memcpy(&address, static_cast<const uint8_t*>(p) - OBJECT_HEADER, 4);
  return address;
}

// ---- The files' memory (docs/heaps.md, "The files' memory")

namespace {
// The C library's side. FIX (A): never a zero-byte request (the C library may answer null; the CRT's _malloc(0)
// does not), and never a block of systemHeap's (the original's CRT free of one would corrupt the CRT's heap).
void* crtMalloc(uint32_t size) { return std::malloc(size ? size : 1); }
bool inSystemHeap(const void* p) {
  if (systemHeap == nullptr || systemHeap->heap == nullptr || p == nullptr) return false;
  const auto* b = static_cast<const uint8_t*>(p);
  return b >= systemHeap->heap && b < systemHeap->heap + systemHeap->totalSize;
}
void crtFree(void* p) {
  if (!inSystemHeap(p)) std::free(p);
}
}  // namespace

bool systemHeapRunning() noexcept { return systemHeap != nullptr && systemHeap->heapSize != 0; }

void* runningHeapMalloc(uint32_t size) noexcept {
  return systemHeapRunning() ? systemHeap->malloc(size) : crtMalloc(size);
}

void runningHeapFree(void* p) noexcept {
  if (systemHeapRunning())
    systemHeap->free(p);
  else
    crtFree(p);
}

void* systemHeapMalloc(uint32_t size) noexcept {
  return systemHeap != nullptr ? systemHeap->malloc(size) : crtMalloc(size);
}

void systemHeapFree(void* p) noexcept {
  if (systemHeap != nullptr)
    systemHeap->free(p);
  else
    crtFree(p);
}

namespace {
std::unordered_set<const void*>& heapFiles() {  // the objects fileObjectNew put in systemHeap
  static std::unordered_set<const void*> made;
  return made;
}
}  // namespace

void* fileObjectNew(size_t size, uint32_t originalSize) noexcept {
  if (systemHeapRunning()) {
    void* p = heapObjectNew(systemHeap, size, originalSize);
    if (p) heapFiles().insert(p);
    return p;
  }
  auto* raw = static_cast<uint8_t*>(std::calloc(1, OBJECT_HEADER + size));
  return raw == nullptr ? nullptr : raw + OBJECT_HEADER;  // block 0: the C library's
}

void fileObjectDelete(void* p) noexcept {
  if (p == nullptr) return;
  uint8_t* raw = static_cast<uint8_t*>(p) - OBJECT_HEADER;
  uint32_t address;
  std::memcpy(&address, raw, 4);
  // The original frees to systemHeap while it runs (which turns away the C library's) and to the C library
  // otherwise (FIX (A): a heap block left, not handed to it).
  if (address != 0 && systemHeapRunning()) systemHeap->free(systemHeap->at(address));
  heapFiles().erase(p);
  std::free(raw);
}

uint32_t fileObjectBlock(const void* p) noexcept {
  if (p == nullptr || heapFiles().count(p) == 0) return 0;
  return heapObjectAddress(systemHeap, p);
}
