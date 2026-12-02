// FullPathFileName: the memory comes from systemHeap once it is running, else the C++ heap, as in the original.
#include "Lib/Cident.h"

#include <cstring>

#include "Lib/Heap.h"

namespace {
bool systemHeapRunning() { return systemHeap && systemHeap->heapSize != 0; }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00644900 ?destroy@FullPathFileName@@QAEXXZ (FullPathFileName::destroy)
void FullPathFileName::destroy() {
  if (systemHeapRunning())
    systemHeap->free(fullName);
  else
    delete[] fullName;
  fullName = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00644940 ?init@FullPathFileName@@QAEXPAD00@Z (FullPathFileName::init)
// The three joined. A null extension is left off; the original measures it first, and faults (FIX (bug)).
void FullPathFileName::init(const char* dir_path, const char* name, const char* ext) {
  destroy();
  const size_t size = std::strlen(dir_path) + std::strlen(name) + (ext ? std::strlen(ext) : 0) + 1;
  fullName = systemHeapRunning() ? static_cast<char*>(systemHeap->malloc(uint32_t(size))) : new char[size];
  std::strcpy(fullName, dir_path);
  std::strcat(fullName, name);
  if (ext) std::strcat(fullName, ext);
}
