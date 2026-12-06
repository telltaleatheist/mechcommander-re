#include "Lib/Cident.h"

#include <cstring>

#include "Lib/Heap.h"

// MCX.EXE 2.99.7.2601 @ 0x00644900 ?destroy@FullPathFileName@@QAEXXZ (FullPathFileName::destroy)
void FullPathFileName::destroy() {
  runningHeapFree(fullName);
  fullName = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00644940 ?init@FullPathFileName@@QAEXPAD00@Z (FullPathFileName::init)
// FIX (bug): docs/fixes.md (FullPathFileName::init).
void FullPathFileName::init(const char* dir_path, const char* name, const char* ext) {
  destroy();
  const size_t size = std::strlen(dir_path) + std::strlen(name) + (ext ? std::strlen(ext) : 0) + 1;
  fullName = static_cast<char*>(runningHeapMalloc(uint32_t(size)));
  std::strcpy(fullName, dir_path);
  std::strcat(fullName, name);
  if (ext) std::strcat(fullName, ext);
}

// MCX.EXE 2.99.7.2601 @ 0x007367b0 ?init@IDString@@QAEXPAD@Z (IDString::init)
void IDString::init(const char* name) {
  std::strncpy(id, name, 7);
  id[7] = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00660050 ??8IDString@@QAEHPAD@Z (IDString::operator==)
int32_t IDString::operator==(const char* name) const {
  for (int32_t i = 0; i < 8; ++i) {
    if (name[i] != id[i]) return 0;
    if (name[i] == 0) return 1;
  }
  return 1;
}
