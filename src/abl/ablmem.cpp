// The port's own helpers for ABL (no original function): its memory by 32-bit address, its _exit and printf.
// docs/abl.md, "Memory". MC1-49.
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <initializer_list>
#include <cstdlib>
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "abl/ablgen.h"

void (*ablExitHook)(int32_t code) = nullptr;
void (*ablPrintHook)(const char* text) = nullptr;

namespace {
bool inHeap(UserHeap* h, AblAddr address) {
  return h && h->heap && address >= h->heapAddress && address - h->heapAddress < h->totalSize;
}
}  // namespace

// FIX (A): the original's links are its own pointers; here they are the heaps' 32-bit addresses.
void* ablAt(AblAddr address) {
  if (address == 0) return nullptr;
  if (address >= kDummyType && address < kDummyType + sizeof(Type))
    return reinterpret_cast<uint8_t*>(&DummyType) + (address - kDummyType);
  if (address >= kExitRoutineCodeSegment && address < kExitRoutineCodeSegment + sizeof(ExitCodeSegments))
    return ExitCodeSegments + (address - kExitRoutineCodeSegment);
  for (UserHeap* h : {AblSymTableHeap, AblStackHeap, AblCodeHeap, systemHeap})
    if (inHeap(h, address)) return h->at(address);
  // Nothing of ABL's: the original would read or write whatever was there. Stop here instead.
  fprintf(stderr, "ABL: address %#x is in none of its heaps\n", address);
  abort();
}

// ExitRoutineCodeSegment and ExitOrderCodeSegment (0x0078d328, 0x0078d330): a return's code goes on from here.
uint8_t ExitCodeSegments[16] = {0x27, 0, 0, 0, 0x0e, 0, 0, 0, 0x27, 0, 0, 0, 0x0e, 0, 0, 0};

int32_t ablGet32(AblAddr address) {
  int32_t value;
  memcpy(&value, &ablByte(address), 4);
  return value;
}
void ablPut32(AblAddr address, int32_t value) { memcpy(&ablByte(address), &value, 4); }
float ablGetReal(AblAddr address) {
  float value;
  memcpy(&value, &ablByte(address), 4);
  return value;
}
void ablPutReal(AblAddr address, float value) { memcpy(&ablByte(address), &value, 4); }

bool ablIsMemory(AblAddr address, uint32_t size) {
  if (address == 0 || address + size < address) return false;
  if (address >= kDummyType && address + size <= kDummyType + sizeof(Type)) return true;
  if (address >= kExitRoutineCodeSegment && address + size <= kExitRoutineCodeSegment + sizeof(ExitCodeSegments))
    return true;
  for (UserHeap* h : {AblSymTableHeap, AblStackHeap, AblCodeHeap, systemHeap})
    if (inHeap(h, address) && inHeap(h, address + size - 1)) return true;
  return false;
}

Type* typNone() {
  static Type none;
  none = Type{};
  return &none;
}

AblAddr ablAddress(UserHeap* heap, const void* p) { return p ? heap->addressOf(p) : 0; }

AblAddr ablMalloc(UserHeap* heap, uint32_t size) { return ablAddress(heap, heap->malloc(size)); }

int32_t ablFree(UserHeap* heap, AblAddr address) { return heap->free(address ? heap->at(address) : nullptr); }

int32_t& ablWord(AblAddr address) { return *static_cast<int32_t*>(ablAt(address)); }

uint8_t& ablByte(AblAddr address) { return *static_cast<uint8_t*>(ablAt(address)); }

// FIX (A): _exit in the original. The tests set a hook that unwinds instead.
void ablExit(int32_t code) {
  if (ablExitHook) ablExitHook(code);
  _Exit(code);
}

void ablPrintf(const char* format, ...) {
  char text[0x1000];
  va_list args;
  va_start(args, format);
  vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  if (ablPrintHook) {
    ablPrintHook(text);
  } else {
    fputs(text, stdout);
  }
}

// __CIpow(10.0, n) as the C library's pow: exact for the scale's 10^-1..10^-20 (the differential test checks each
// against the original's).
double ablPow10(int32_t n) { return std::pow(10.0, static_cast<double>(n)); }
