// lib\fastfile: the list of registered FastFiles (docs/fastfile.md).
#include <cstdlib>
#include <new>

#include "Lib/ffile.h"

FastFile** fastFiles = nullptr;
int32_t numFastFiles = 0;
int32_t maxFastFiles = 0;
int32_t ffLastError = 0;

// MCX.EXE 2.99.7.2601 @ 0x00644bd0 ?FastFileInit@@YAHPAD@Z (FastFileInit)
// Opens one archive into the next free slot. One that fails to open stays in that slot, uncounted, and the next
// call overwrites it.
int FastFileInit(const char* fname) {
  if (numFastFiles == maxFastFiles) {
    ffLastError = -1;
    return 0;
  }
  FastFile* ff = new (std::nothrow) FastFile;
  fastFiles[numFastFiles] = ff;
  int32_t result = ff->open(fname);
  if (result != 0) {
    ffLastError = result;
    return 0;
  }
  numFastFiles++;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00644c50 ?FastFileFini@@YAXXZ (FastFileFini)
// numFastFiles is left as it was.
void FastFileFini() {
  if (fastFiles) {
    for (int32_t i = 0; i < maxFastFiles; i++) {
      if (!fastFiles[i]) continue;  // FIX (bug): the original closes an empty slot through a null pointer
      fastFiles[i]->close();
      delete fastFiles[i];
      fastFiles[i] = nullptr;
    }
  }
  std::free(fastFiles);
  fastFiles = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00644cc0 ?FastFileFind@@YAPAVFastFile@@PAD@Z (FastFileFind)
// The first archive, in the order they were registered, holding the name. Finding it opens the entry (openFast).
FastFile* FastFileFind(const char* fname) {
  if (fastFiles) {
    for (int32_t i = 0; i < numFastFiles; i++)
      if (fastFiles[i]->openFast(fname) != -1) return fastFiles[i];
  }
  return nullptr;
}
