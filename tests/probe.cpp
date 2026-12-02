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

// ---- Packet files, FIT files, LZCompress, cLoadString and AssertTest (docs/packetfile.md, docs/fit.md).
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Lib/lzcomp.h"
#include "main.h"

// LZCompress @ 0x0064c920.
PROBE int32_t probe_lzcompress(uint8_t* dest, const uint8_t* src, uint32_t len) { return LZCompress(dest, src, len); }

// File's other methods, on any File (a PacketFile or FitIniFile too).
PROBE int32_t probe_file_open_child(File* f, File* parent, uint32_t size, int32_t children) {
  return f->open(parent, size, children);
}
PROBE int32_t probe_file_create(File* f, const char* name) { return f->create(name); }
PROBE int32_t probe_file_read_at(File* f, uint32_t pos, uint8_t* buf, int32_t len) { return f->read(pos, buf, len); }
PROBE uint32_t probe_file_read_value(File* f, int32_t kind) {
  switch (kind) {
    case 0: return f->readByte();
    case 1: return uint32_t(uint16_t(f->readWord()));
    case 2: return uint32_t(f->readLong());
    default: return uint32_t(uint16_t(f->readShort()));
  }
}
PROBE int32_t probe_file_read_string(File* f, uint8_t* buf) { return f->readString(buf); }
PROBE int32_t probe_file_read_line(File* f, uint8_t* buf, int32_t len, int32_t ex) {
  return ex ? f->readLineEx(buf, len) : f->readLine(buf, len);
}
PROBE int32_t probe_file_write(File* f, const uint8_t* buf, int32_t len) { return f->write(buf, len); }
PROBE int32_t probe_file_write_at(File* f, uint32_t pos, const uint8_t* buf, int32_t len) {
  return f->write(pos, buf, len);
}
PROBE int32_t probe_file_write_value(File* f, int32_t kind, uint32_t v) {
  switch (kind) {
    case 0: return f->writeByte(uint8_t(v));
    case 1: return f->writeWord(int16_t(v));
    case 2: return f->writeLong(int32_t(v));
    case 3: {
      float x;
      std::memcpy(&x, &v, 4);
      return f->writeFloat(x);
    }
    default: return f->writeShort(int16_t(v));
  }
}
PROBE int32_t probe_file_write_text(File* f, const char* s, int32_t line) {
  return line ? f->writeLine(s) : f->writeString(s);
}
PROBE uint32_t probe_file_num_lines(File* f) { return f->getNumLines(); }
PROBE void probe_file_skip(File* f, int32_t n) { f->skip(n); }
PROBE void probe_file_seek_end(File* f) { f->seekEnd(); }
PROBE void probe_file_delete_file(File* f) { f->deleteFile(); }
PROBE int probe_file_exists(const char* name) { return fileExists(name); }
PROBE int probe_file_open_already(const char* name) { return fileOpenAlready(name); }

// PacketFile @ 0x0064ce50..0x0064d980.
PROBE PacketFile* probe_pak_new() { return new PacketFile; }
PROBE void probe_pak_delete(PacketFile* f) {
  f->PacketFile::~PacketFile();
  ::operator delete(f);
}
PROBE int32_t probe_pak_open(PacketFile* f, const char* name, int32_t mode) { return f->open(name, FileMode(mode)); }
PROBE int32_t probe_pak_create(PacketFile* f, const char* name) { return f->create(name); }
PROBE void probe_pak_close(PacketFile* f) { f->close(); }
PROBE int32_t probe_pak_seek(PacketFile* f, int32_t i) { return f->seekPacket(i); }
PROBE int32_t probe_pak_read(PacketFile* f, int32_t i, uint8_t* buf) { return f->readPacket(i, buf); }
PROBE int32_t probe_pak_read_packed(PacketFile* f, int32_t i, uint8_t* buf) { return f->readPackedPacket(i, buf); }
PROBE uint32_t probe_pak_offset(PacketFile* f, int32_t i, int32_t* type) { return f->readPacketOffset(i, type); }
PROBE void probe_pak_step(PacketFile* f, int32_t up) {
  if (up) ++*f;
  else --*f;
}
PROBE void probe_pak_reserve(PacketFile* f, int32_t n, int32_t sum) { f->reserve(n, sum); }
PROBE int32_t probe_pak_write(PacketFile* f, int32_t i, const uint8_t* buf, int32_t size, int32_t type) {
  return f->writePacket(i, buf, size, uint8_t(type));
}
PROBE int32_t probe_pak_write_in_place(PacketFile* f, int32_t i, const uint8_t* buf) { return f->writePacket(i, buf); }
PROBE int32_t probe_pak_insert(PacketFile* f, int32_t i, const uint8_t* buf, int32_t size, int32_t type) {
  return f->insertPacket(i, buf, size, uint8_t(type));
}
// numPackets, currentPacket, packetSize, packetBase, packetType, packetUnpackedSize, usesCheckSum, a table, and the
// getters: getNumPackets, getCurrentPacket, getPacketSize, getPackedPacketSize, getStorageType.
PROBE void probe_pak_fields(PacketFile* f, int32_t* out) {
  out[0] = f->numPackets;
  out[1] = f->currentPacket;
  out[2] = f->packetSize;
  out[3] = f->packetBase;
  out[4] = f->packetType;
  out[5] = f->packetUnpackedSize;
  out[6] = f->usesCheckSum;
  out[7] = f->seekTable != nullptr;
  out[8] = f->getNumPackets();
  out[9] = f->getCurrentPacket();
  out[10] = f->getPacketSize();
  out[11] = f->getPackedPacketSize();
  out[12] = f->getStorageType();
}
PROBE uint32_t probe_lz_packet_buffer_size() { return lzPacket.bufferSize; }

// FitIniFile @ 0x00649090..0x0064c640.
PROBE FitIniFile* probe_fit_new() { return new FitIniFile; }
PROBE void probe_fit_delete(FitIniFile* f) {
  f->FitIniFile::~FitIniFile();
  ::operator delete(f);
}
PROBE int32_t probe_fit_open(FitIniFile* f, const char* name, int32_t mode) { return f->open(name, FileMode(mode)); }
PROBE int32_t probe_fit_open_child(FitIniFile* f, File* parent, uint32_t size) { return f->open(parent, size, 50); }
PROBE int32_t probe_fit_create(FitIniFile* f, const char* name) { return f->create(name); }
PROBE void probe_fit_close(FitIniFile* f) { f->close(); }
PROBE int32_t probe_fit_seek_block(FitIniFile* f, const char* name) { return f->seekBlock(name); }
// totalBlocks, the current block's index (-1 for none), offset, size.
PROBE void probe_fit_fields(FitIniFile* f, int32_t* out) {
  out[0] = f->totalBlocks;
  out[1] = f->currentBlockId ? int32_t(f->currentBlockId - f->fileBlocks) : -1;
  out[2] = int32_t(f->currentBlockOffset);
  out[3] = int32_t(f->currentBlockSize);
}
PROBE uint32_t probe_fit_block(FitIniFile* f, int32_t i, char* name) {
  std::memcpy(name, f->fileBlocks[i].name, 0x34);
  return f->fileBlocks[i].offset;
}
// Kinds: 0 float, 1 long, 2 boolean, 3 short, 4 char, 5 ulong, 6 ushort, 7 uchar; the value's bytes into out (4).
PROBE int32_t probe_fit_read_id(FitIniFile* f, int32_t kind, const char* name, void* out) {
  switch (kind) {
    case 0: return f->readIdFloat(name, *static_cast<float*>(out));
    case 1: return f->readIdLong(name, *static_cast<int32_t*>(out));
    case 2: return f->readIdBoolean(name, *static_cast<int32_t*>(out));
    case 3: return f->readIdShort(name, *static_cast<int16_t*>(out));
    case 4: return f->readIdChar(name, *static_cast<char*>(out));
    case 5: return f->readIdULong(name, *static_cast<uint32_t*>(out));
    case 6: return f->readIdUShort(name, *static_cast<uint16_t*>(out));
    default: return f->readIdUChar(name, *static_cast<uint8_t*>(out));
  }
}
// Kinds: 0 float, 1 long, 2 ulong, 3 short, 4 ushort, 5 char, 6 uchar.
PROBE int32_t probe_fit_read_array(FitIniFile* f, int32_t kind, const char* name, void* out, uint32_t n) {
  switch (kind) {
    case 0: return f->readIdFloatArray(name, static_cast<float*>(out), n);
    case 1: return f->readIdLongArray(name, static_cast<int32_t*>(out), n);
    case 2: return f->readIdULongArray(name, static_cast<uint32_t*>(out), n);
    case 3: return f->readIdShortArray(name, static_cast<int16_t*>(out), n);
    case 4: return f->readIdUShortArray(name, static_cast<uint16_t*>(out), n);
    case 5: return f->readIdCharArray(name, static_cast<char*>(out), n);
    default: return f->readIdUCharArray(name, static_cast<uint8_t*>(out), n);
  }
}
PROBE uint32_t probe_fit_array_elements(FitIniFile* f, int32_t kind, const char* name) {
  switch (kind) {
    case 0: return f->getIdFloatArrayElements(name);
    case 1: return f->getIdLongArrayElements(name);
    case 2: return f->getIdULongArrayElements(name);
    case 3: return f->getIdShortArrayElements(name);
    case 4: return f->getIdUShortArrayElements(name);
    case 5: return f->getIdCharArrayElements(name);
    default: return f->getIdUCharArrayElements(name);
  }
}
PROBE int32_t probe_fit_read_string(FitIniFile* f, const char* name, char* out, uint32_t n) {
  return f->readIdString(name, out, n);
}
PROBE int32_t probe_fit_string_length(FitIniFile* f, const char* name) { return f->getIdStringLength(name); }
// Writers. Kinds: 0 float, 1 boolean, 2 long, 3 short, 4 char, 5 ulong, 6 ushort, 7 uchar (value's bits in v);
// 8 string (s); 9 block (name).
PROBE int32_t probe_fit_write(FitIniFile* f, int32_t kind, const char* name, uint32_t v, const char* s) {
  float x;
  std::memcpy(&x, &v, 4);
  switch (kind) {
    case 0: return f->writeIdFloat(name, x);
    case 1: return f->writeIdBoolean(name, int32_t(v));
    case 2: return f->writeIdLong(name, int32_t(v));
    case 3: return f->writeIdShort(name, int16_t(v));
    case 4: return f->writeIdChar(name, char(v));
    case 5: return f->writeIdULong(name, v);
    case 6: return f->writeIdUShort(name, uint16_t(v));
    case 7: return f->writeIdUChar(name, uint8_t(v));
    case 8: return f->writeIdString(name, s);
    default: return f->writeBlock(name);
  }
}
// Kinds: 0 ushort, 1 long, 2 float, 3 uchar.
PROBE int32_t probe_fit_write_array(FitIniFile* f, int32_t kind, const char* name, const void* v, uint32_t n) {
  switch (kind) {
    case 0: return f->writeIdUShortArray(name, static_cast<const uint16_t*>(v), n);
    case 1: return f->writeIdLongArray(name, static_cast<const int32_t*>(v), n);
    case 2: return f->writeIdFloatArray(name, static_cast<const float*>(v), n);
    default: return f->writeIdUCharArray(name, static_cast<const uint8_t*>(v), n);
  }
}
// The text conversions. Kinds: 0 float (its bits), 1 long, 2 short, 3 char, 4 ulong, 5 ushort, 6 uchar, 7 boolean.
PROBE uint32_t probe_fit_text_to(int32_t kind, char* text) {
  FitIniFile f;
  switch (kind) {
    case 0: {
      float x = f.textToFloat(text);
      uint32_t v;
      std::memcpy(&v, &x, 4);
      return v;
    }
    case 1: return uint32_t(f.textToLong(text));
    case 2: return uint32_t(uint16_t(f.textToShort(text)));
    case 3: return uint32_t(uint8_t(f.textToChar(text)));
    case 4: return f.textToULong(text);
    case 5: return f.textToUShort(text);
    case 6: return f.textToUChar(text);
    default: return uint32_t(f.booleanToLong(text));
  }
}
// Kinds: 0 float (bits), 1 long dec, 2 long hex, 3 short dec, 4 short hex, 5 byte dec, 6 byte hex.
PROBE int32_t probe_fit_to_text(int32_t kind, char* out, uint32_t v, uint32_t len) {
  FitIniFile f;
  float x;
  std::memcpy(&x, &v, 4);
  switch (kind) {
    case 0: return f.floatToText(out, x, len);
    case 1: return f.longToTextDec(out, int32_t(v), len);
    case 2: return f.longToTextHex(out, int32_t(v), len);
    case 3: return f.shortToTextDec(out, int16_t(v), len);
    case 4: return f.shortToTextHex(out, int16_t(v), len);
    case 5: return f.byteToTextDec(out, uint8_t(v), len);
    default: return f.byteToTextHex(out, uint8_t(v), len);
  }
}
// getNextWord on a line; *used is how far it moved along the line.
PROBE int32_t probe_fit_next_word(char* line, char* out, uint32_t max, int32_t* used) {
  FitIniFile f;
  char* p = line;
  int32_t r = f.getNextWord(p, out, max);
  *used = int32_t(p - line);
  return r;
}
PROBE int32_t probe_fit_copy_string(char* dest, char* src, uint32_t len) {
  FitIniFile f;
  return f.copyString(dest, src, len);
}

// cLoadString @ 0x0075aa30, the strings read from the exe.
PROBE int probe_load_strings(const char* exe) { return loadStringResources(exe) ? 1 : 0; }
PROBE void probe_set_language_offset(int32_t v) { languageOffset = v; }
PROBE int probe_cloadstring(uint32_t id, char* buf, int size) { return cLoadString(nullptr, id, buf, size); }

// AssertTest @ 0x0075e800 and Fatal @ 0x00644180, with the hooks answering as the test's stand-ins do in the
// emulator: the symbol and location given, the walk's frames from a list, each details hook adding a line, and
// the dialog answering `answer` (ErrorReturn).
namespace {
const char* probeSymbol = "";
const char* probeLocation = "";
uint32_t probeCapture = 0;
uint32_t probeFrames[8];
int probeFrame = 0;
int32_t probeAnswer = 0;
int probeCalls[8];  // stopMovies, initStackWalk, walkStack, processor, machine, game, dialog, hideCursor
}  // namespace
PROBE void probe_assert_setup(const char* symbol, const char* location, uint32_t capture, const uint32_t* frames,
                              int32_t answer, uint32_t savedEip, const char* title) {
  probeSymbol = symbol;
  probeLocation = location;
  probeCapture = capture;
  std::memcpy(probeFrames, frames, sizeof probeFrames);
  probeFrame = 0;
  probeAnswer = answer;
  std::memset(probeCalls, 0, sizeof probeCalls);
  assertState.savedEip = savedEip;
  assertState.inAssert = false;
  assertState.errorTitle = title;
  assertHooks.stopMovies = [] { probeCalls[0]++; };
  assertHooks.symbolFromAddress = [](uint32_t) { return probeSymbol; };
  assertHooks.locationFromAddress = [](uint32_t) { return probeLocation; };
  assertHooks.captureAddress = [] { return probeCapture; };
  assertHooks.initStackWalk = [] { probeCalls[1]++; };
  assertHooks.walkStack = [] {
    probeCalls[2]++;
    return probeFrames[probeFrame++ & 7];
  };
  assertHooks.processorDetails = [](FixedLengthString& s) {
    probeCalls[3]++;
    s << "processor\n";
  };
  assertHooks.machineDetails = [](FixedLengthString& s) {
    probeCalls[4]++;
    s << "machine\n";
  };
  assertHooks.gameDetails = [](FixedLengthString& s) {
    probeCalls[5]++;
    s << "game\n";
  };
  assertHooks.showDialog = [](const char*, uint32_t) {
    probeCalls[6]++;
    assertState.errorReturn = probeAnswer;
  };
  assertHooks.hideCursor = [] { probeCalls[7]++; };
}
PROBE int probe_assert(uint32_t flags, const char* text) { return AssertTest(flags, text); }
PROBE void probe_fatal(uint32_t code, const char* message, const char* message2) { Fatal(code, message, message2); }
// errorFlags, savedEip, inAssert, errorReturn, then the hooks' call counts (8); the title into title.
PROBE void probe_assert_state(int32_t* out, char* title) {
  out[0] = int32_t(assertState.errorFlags);
  out[1] = int32_t(assertState.savedEip);
  out[2] = assertState.inAssert;
  out[3] = assertState.errorReturn;
  for (int i = 0; i < 8; i++) out[4 + i] = probeCalls[i];
  std::strcpy(title, assertState.errorTitle ? assertState.errorTitle : "");
}
// LZCompress's globals: its code table (0xc400 bytes), then prefixCode, freeCode, maxCode, nBits, bitOffset, K.
PROBE void probe_lzc_state(uint8_t* table, uint32_t* out) {
  if (lzcState.hashBuf) std::memcpy(table, lzcState.hashBuf, LZC_HASH_SIZE);
  out[0] = lzcState.prefixCode;
  out[1] = lzcState.freeCode;
  out[2] = lzcState.maxCode;
  out[3] = lzcState.nBits;
  out[4] = lzcState.bitOffset;
  out[5] = lzcState.k;
}
