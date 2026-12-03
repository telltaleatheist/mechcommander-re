// The port's own helpers for ABL (no original function): its memory by 32-bit address, its _exit and printf.
// docs/abl.md, "Memory". MC1-49.
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <initializer_list>
#include <cstdlib>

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
  for (UserHeap* h : {AblSymTableHeap, AblStackHeap, AblCodeHeap, systemHeap})
    if (inHeap(h, address)) return h->at(address);
  // Nothing of ABL's: the original would read or write whatever was there. Stop here instead.
  fprintf(stderr, "ABL: address %#x is in none of its heaps\n", address);
  abort();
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
