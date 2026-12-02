// lib\heap: the game's memory pools (docs/heaps.md).
#include "Lib/Heap.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "Lib/aError.h"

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
