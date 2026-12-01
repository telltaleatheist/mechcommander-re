// C entry points over ported functions, loaded by tests/differential/*.py to compare them with the original x86
// code running in the emulator (docs/testing.md, Differential tests). Each takes plain C types.
#include <cstdint>
#include <cstdlib>

#include "Lib/cvmath.h"

#if defined(_WIN32)
#define PROBE extern "C" __declspec(dllexport)
#else
#define PROBE extern "C" __attribute__((visibility("default")))
#endif

// operator|(vector_3d&, vector_3d&) @ 0x00658270, on two arrays of three floats (x, y, z).
PROBE double probe_cvmath_dot(const float* a, const float* b) {
  vector_3d va{a[0], a[1], a[2]};
  vector_3d vb{b[0], b[1], b[2]};
  return va | vb;
}

// ---- The packed data files (docs/fastfile.md).
#include <cstring>

#include "Lib/File.h"
#include "Lib/ffile.h"
#include "Lib/lzdecomp.h"

// LZDecomp @ 0x0064cc80.
PROBE int32_t probe_lzdecomp(uint8_t* dest, const uint8_t* src, uint32_t len) { return int32_t(LZDecomp(dest, src, len)); }

// FastFile @ 0x00644d50..0x006452c0, one method each.
PROBE FastFile* probe_ff_new() { return new FastFile; }
PROBE void probe_ff_delete(FastFile* f) { delete f; }
PROBE int32_t probe_ff_open(FastFile* f, const char* name) { return f->open(name); }
PROBE void probe_ff_close(FastFile* f) { f->close(); }
PROBE int32_t probe_ff_openfast(FastFile* f, const char* name) { return f->openFast(name); }
PROBE void probe_ff_closefast(FastFile* f, int32_t i) { f->closeFast(i); }
PROBE int32_t probe_ff_seek(FastFile* f, int32_t i, int32_t off, int32_t from) { return f->seekFast(i, off, from); }
PROBE int32_t probe_ff_read(FastFile* f, int32_t i, void* buf, int32_t size) { return f->readFast(i, buf, size); }
PROBE int32_t probe_ff_tell(FastFile* f, int32_t i) { return f->tellFast(i); }
PROBE int32_t probe_ff_size(FastFile* f, int32_t i) { return f->sizeFast(i); }
PROBE int32_t probe_ff_lzsize(FastFile* f, int32_t i) { return f->lzSizeFast(i); }
// The fields the original keeps: count, length, logicalPosition, and whether there is a table, a name, a handle.
PROBE void probe_ff_fields(FastFile* f, int32_t* out) {
  out[0] = f->numFiles;
  out[1] = f->length;
  out[2] = f->logicalPosition;
  out[3] = f->files != nullptr;
  out[4] = f->fileName != nullptr;
  out[5] = f->handle != nullptr;
}
// Entry i's 262 bytes, as read from the archive.
PROBE const void* probe_ff_entry(FastFile* f, int32_t i) { return f->files[i].entry; }
PROBE uint32_t probe_lz_packet_size() { return lzPacket.bufferSize; }

// The registered archives (fastfile.cpp) and File (File.cpp).
PROBE void probe_fastfiles_setup(int32_t slots) {
  maxFastFiles = slots;
  numFastFiles = 0;
  fastFiles = static_cast<FastFile**>(std::calloc(size_t(slots), sizeof(FastFile*)));
}
PROBE int probe_fastfile_init(const char* name) { return FastFileInit(name); }
PROBE void probe_fastfile_fini() { FastFileFini(); }
PROBE int32_t probe_fastfiles_count() { return numFastFiles; }
PROBE int32_t probe_ff_last_error() { return ffLastError; }
PROBE File* probe_file_new() { return new File; }
PROBE void probe_file_delete(File* f) {  // ~File is not virtual in the original: destroyed as exactly a File
  f->File::~File();
  ::operator delete(f);
}
PROBE int32_t probe_file_open(File* f, const char* name, int32_t mode, int32_t children) {
  return f->open(name, FileMode(mode), children);
}
PROBE void probe_file_close(File* f) { f->close(); }
PROBE int32_t probe_file_read(File* f, uint8_t* buf, int32_t len) { return f->read(buf, len); }
PROBE int32_t probe_file_seek(File* f, int32_t pos, int32_t from) { return f->seek(pos, from); }
PROBE uint32_t probe_file_length(File* f) { return f->getLength(); }
PROBE int probe_file_eof(File* f) { return f->eof(); }
PROBE int probe_file_isopen(File* f) { return f->isOpen(); }
PROBE uint32_t probe_file_last_error() { return File::lastError; }
PROBE int32_t probe_new_position() { return newPosition; }
// The fields: fileMode, length, logicalPosition, inRAM, fastFileHandle, maxChildren, numChildren, and whether there
// is a name, a handle, a fastFile, an image, a child list.
PROBE void probe_file_fields(File* f, int32_t* out) {
  out[0] = f->fileMode;
  out[1] = int32_t(f->length);
  out[2] = int32_t(f->logicalPosition);
  out[3] = f->inRAM;
  out[4] = f->fastFileHandle;
  out[5] = f->maxChildren;
  out[6] = f->numChildren;
  out[7] = f->fileName != nullptr;
  out[8] = f->handle != nullptr;
  out[9] = f->fastFile != nullptr;
  out[10] = f->fileImage != nullptr;
  out[11] = f->childList != nullptr;
}
// LZDecomp's globals: the code table, then oldChain, chain, maxIndex, codeMask, freeIndex and oldSuffix.
PROBE void probe_lz_state(uint8_t* table, uint32_t* out) {
  std::memcpy(table, lzState.hashBuffer, sizeof(lzState.hashBuffer));
  out[0] = lzState.oldChain;
  out[1] = lzState.chain;
  out[2] = lzState.maxIndex;
  out[3] = lzState.codeMask;
  out[4] = lzState.freeIndex;
  out[5] = lzState.oldSuffix;
}
