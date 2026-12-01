// lib\file: a data file, from disk or from the FastFiles (docs/fastfile.md).
#include "Lib/File.h"

#include <cstdlib>
#include <cstring>
#include <new>

#include "Lib/ffile.h"

using namespace win32;

uint32_t File::lastError = 0;
int File::logFileTraffic = 0;
int32_t newPosition = 0;

// The original takes its memory from systemHeap, a UserHeap, once that exists, and from the CRT before; the port's
// heaps are the C++ ones until UserHeap is ported.

// MCX.EXE 2.99.7.2601 @ 0x00645450 ??1File@@QAE@XZ (File::~File)
File::~File() { File::close(); }

// MCX.EXE 2.99.7.2601 @ 0x00645480 ?open@File@@UAEJPADW4FileMode@@J@Z (File::open)
// A file on disk comes first; only when none opens is the name looked up in the FastFiles, in the order they were
// registered, and the whole entry read into memory. The file is then in RAM and its FastFile let go. CREATE makes
// the file on disk and returns at once, without the rest of the setup.
int32_t File::open(const char* fname, FileMode mode, int32_t numChild) {
  size_t n = std::strlen(fname) + 1;
  fileName = new (std::nothrow) char[n];
  if (!fileName) return FILE_NO_RAM;
  std::strncpy(fileName, fname, n);
  uint32_t access = 0;
  fileMode = mode;
  switch (mode) {
    case READ: access = GENERIC_READ; break;
    case CREATE: case MC_APPEND: case WRITE: case RDWRITE: access = GENERIC_READ | GENERIC_WRITE; break;
    default: break;
  }
  if (mode == CREATE) {
    handle = CreateFileA(fileName, access, CREATE_ALWAYS);
    if (!handle) {
      lastError = GetLastError();
      return int32_t(lastError);
    }
    return 0;
  }
  handle = CreateFileA(fileName, access, OPEN_EXISTING);
  if (!handle) {
    fastFile = FastFileFind(fileName);
    if (!fastFile) {
      delete[] fileName;
      fileName = nullptr;
      return 2;  // ERROR_FILE_NOT_FOUND
    }
    fastFileHandle = fastFile->openFast(fileName);
    inRAM = 1;
    imageSize = fileSize();
    fileImage = static_cast<uint8_t*>(std::malloc(imageSize));
    if (fileImage) {
      FastFile* ff = fastFile;
      int32_t index = fastFileHandle;
      ff->readFast(index, fileImage, int32_t(fileSize()));
      ff->closeFast(index);
      fastFileHandle = -1;
      fastFile = nullptr;
      logicalPosition = 0;
    }
    return 0;  // also when there was no memory for it: then inRAM is set, fileImage is not, and fastFile is kept
  }
  logicalPosition = 0;
  length = isOpen() ? fileSize() : 0;
  parent = nullptr;
  parentOffset = 0;
  physicalLength = length;
  childList = nullptr;
  numChildren = 0;
  maxChildren = numChild;
  // FIX (A): never a zero-byte request, which the C library may answer with null; the CRT's _malloc(0) does not.
  childList = static_cast<File**>(std::malloc(numChild > 0 ? size_t(numChild) * sizeof(File*) : 1));
  if (!childList) return FILE_NO_CHILD_RAM;
  numChildren = 0;
  for (int32_t i = 0; i < numChild; i++) childList[i] = nullptr;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006459e0 ?close@File@@UAEXXZ (File::close)
void File::close() {
  if (!parent) delete[] fileName;
  fileName = nullptr;
  length = 0;
  if (isOpen()) {
    if (!parent && handle) CloseHandle(handle);
    handle = nullptr;
    if (fastFile) fastFile->closeFast(fastFileHandle);
    fastFile = nullptr;
    fastFileHandle = -1;
  }
  if (maxChildren != 0) {
    if (childList && maxChildren > 0)
      for (int32_t i = 0; i < maxChildren; i++)
        if (childList[i]) childList[i]->close();
    std::free(childList);
  }
  // A child would leave its parent's list here (removeChild, not ported: nothing makes a child yet).
  childList = nullptr;
  numChildren = 0;
  if (inRAM) {
    std::free(fileImage);
    fileImage = nullptr;
    imageSize = 0;
    inRAM = 0;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00646010 ?read@File@@QAEJPAEJ@Z (File::read)
int32_t File::read(uint8_t* buffer, int32_t len) {
  uint32_t got = 0;
  if (inRAM && fileImage) {
    // FIX (bug): the original copies from past the image's end too; those bytes read as zeros here.
    size_t from = logicalPosition, want = uint32_t(len);
    size_t have = from < imageSize ? imageSize - from : 0;
    size_t n = want < have ? want : have;
    if (n) std::memcpy(buffer, fileImage + from, n);
    if (want > n) std::memset(buffer + n, 0, want - n);
    logicalPosition += uint32_t(len);
    return len;
  }
  if (fastFile) {
    int32_t r = fastFile->readFast(fastFileHandle, buffer, len);
    logicalPosition += uint32_t(r);
    return r;
  }
  if (isOpen()) {
    if (!ReadFile(handle, buffer, uint32_t(len), &got)) {
      lastError = GetLastError();
      return int32_t(got);
    }
    logicalPosition += got;
    return int32_t(got);
  }
  lastError = FILE_NOT_OPEN;
  return int32_t(got);
}

// MCX.EXE 2.99.7.2601 @ 0x00645b00 ?seek@File@@QAEJJJ@Z (File::seek)
// The new position also goes to the global newPosition. A file in RAM seeking from the current place (1) adds to
// that global, the last position any file was given, not to its own.
int32_t File::seek(int32_t position, int32_t from) {
  if (from == 0) {
    if (int32_t(getLength()) < position) return FILE_READ_PAST_EOF;
  } else if (from == 1) {
    if (getLength() < logicalPosition + uint32_t(position)) return FILE_READ_PAST_EOF;
  } else if (from == 2) {
    int32_t magnitude = int32_t(uint32_t(position ^ (position >> 31)) - uint32_t(position >> 31));
    if (int32_t(getLength()) < magnitude || 0 < position) return FILE_READ_PAST_EOF;
  }
  if (!inRAM || !fileImage) {
    if (fastFile) {
      newPosition = fastFile->seekFast(fastFileHandle, position, from);  // its error codes become the position
    } else {
      if (!parent) {
        newPosition = int32_t(SetFilePointer(handle, position, uint32_t(from)));
      } else if (from == 0) {
        newPosition = int32_t(SetFilePointer(handle, int32_t(parentOffset + uint32_t(position)), FILE_BEGIN) -
                              parentOffset);
      } else if (from == 1) {
        newPosition = int32_t(SetFilePointer(handle, position, FILE_CURRENT) - parentOffset);
      } else if (from == 2) {
        newPosition = int32_t(SetFilePointer(handle, int32_t(getLength() + parentOffset), FILE_END));
        newPosition = int32_t(SetFilePointer(handle, position, FILE_CURRENT) - parentOffset);
      } else {
        newPosition = int32_t(uint32_t(newPosition) - parentOffset);
      }
      if (newPosition == -1) return FILE_SEEK_ERROR;
    }
  } else {
    if (from == 0) newPosition = position;
    else if (from == 1) newPosition = int32_t(uint32_t(newPosition) + uint32_t(position));
    else if (from == 2) newPosition = int32_t(getLength() + (parent ? parentOffset : 0) + uint32_t(position));
    if (newPosition == -1) return FILE_SEEK_ERROR;
  }
  logicalPosition = uint32_t(newPosition);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00646860 ?getLength@File@@QAEKXZ (File::getLength)
// A writable mode asks the disk each time, even for a file in RAM, whose handle is closed: 0xffffffff then.
uint32_t File::getLength() {
  if (fastFile && length == 0) return length = uint32_t(fastFile->sizeFast(fastFileHandle));
  if (parent) return length = physicalLength;
  if (isOpen() && (length == 0 || fileMode > READ)) length = GetFileSize(handle);
  return length;
}

// MCX.EXE 2.99.7.2601 @ 0x006468c0 ?fileSize@File@@QAEKXZ (File::fileSize): getLength
uint32_t File::fileSize() { return getLength(); }

// MCX.EXE 2.99.7.2601 @ 0x00646830 ?isOpen@File@@QAEHXZ (File::isOpen)
int File::isOpen() { return handle || fileImage ? 1 : 0; }

// MCX.EXE 2.99.7.2601 @ 0x00645460 ?eof@File@@QAEHXZ (File::eof)
int File::eof() { return getLength() <= logicalPosition; }
