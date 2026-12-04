#pragma once
// lib\cident: a path, a name and an extension joined in memory of their own (the original's L:\mcx\Lib\Cident.cpp).
#include <cstdint>

class FullPathFileName {
 public:
  char* fullName = nullptr;  // +0x00

  FullPathFileName() = default;
  FullPathFileName(const FullPathFileName&) = delete;
  FullPathFileName& operator=(const FullPathFileName&) = delete;
  // MCX.EXE 2.99.7.2601 @ 0x006448f0 ??1FullPathFileName@@QAE@XZ (FullPathFileName::~FullPathFileName)
  ~FullPathFileName() { destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00644940 ?init@FullPathFileName@@QAEXPAD00@Z (FullPathFileName::init)
  void init(const char* dir_path, const char* name, const char* ext);
  // MCX.EXE 2.99.7.2601 @ 0x00644900 ?destroy@FullPathFileName@@QAEXXZ (FullPathFileName::destroy)
  void destroy();
  operator char*() { return fullName; }
};

// An 8-byte name (7 letters and a 0), compared letter by letter up to the first 0 or the 8th.
class IDString {
 public:
  char id[8] = {};

  // MCX.EXE 2.99.7.2601 @ 0x007367b0 ?init@IDString@@QAEXPAD@Z (IDString::init)
  void init(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x00660050 ??8IDString@@QAEHPAD@Z (IDString::operator==)
  int32_t operator==(const char* name) const;
};
