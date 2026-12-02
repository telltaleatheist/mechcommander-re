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
