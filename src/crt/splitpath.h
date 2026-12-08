#pragma once
// _splitpath (MCX.EXE 0x00761c49), the single-byte code pages' (docs/scenario.md, "Loading a mission").
#include <cstddef>
#include <cstring>

inline void crt_splitpath(const char* path, char* drive, char* dir, char* fname, char* ext) {
  auto copy = [](char* to, const char* from, size_t n) {
    std::memcpy(to, from, n < 0xff ? n : 0xff);
    to[n < 0xff ? n : 0xff] = 0;
  };
  if (std::strlen(path) >= 1 && path[1] == ':') {
    if (drive != nullptr) copy(drive, path, 2);
    path += 2;
  } else if (drive != nullptr) {
    drive[0] = 0;
  }
  const char *slash = nullptr, *dot = nullptr, *end = path;
  for (; *end != 0; end++) {
    if (*end == '/' || *end == '\\') slash = end + 1;
    else if (*end == '.') dot = end;
  }
  if (slash != nullptr) {
    if (dir != nullptr) copy(dir, path, size_t(slash - path));
    path = slash;
  } else if (dir != nullptr) {
    dir[0] = 0;
  }
  if (dot != nullptr && dot >= path) {
    if (fname != nullptr) copy(fname, path, size_t(dot - path));
    if (ext != nullptr) copy(ext, dot, size_t(end - dot));
  } else {
    if (fname != nullptr) copy(fname, path, size_t(end - path));
    if (ext != nullptr) ext[0] = 0;
  }
}
