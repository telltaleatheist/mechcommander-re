// FIX (A): the Win32 file calls over the C library's files (win32file.h).
#include "Lib/win32file.h"

#include <cerrno>
#include <string>
#include <sys/stat.h>

#if defined(_WIN32) && !defined(S_ISDIR)
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif

namespace win32 {

namespace {
uint32_t lastError = 0;

uint32_t fromErrno() {
  return errno == ENOENT || errno == ENOTDIR ? ERROR_FILE_NOT_FOUND : ERROR_ACCESS_DENIED;
}
}  // namespace

HANDLE CreateFileA(const char* name, uint32_t access, uint32_t disposition) {
  std::string path(name);
  for (char& c : path)
    if (c == '\\') c = '/';
  struct stat st;
  if (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {  // Windows opens no folder as a file
    lastError = ERROR_ACCESS_DENIED;
    return nullptr;
  }
  const char* how = "rb";  // GENERIC_READ, or no access at all (a query)
  if (access & GENERIC_WRITE) how = disposition == CREATE_ALWAYS ? "w+b" : "r+b";
  else if (disposition == CREATE_ALWAYS) how = "wb";
  HANDLE h = std::fopen(path.c_str(), how);
  if (!h) lastError = fromErrno();
  return h;
}

bool ReadFile(HANDLE h, void* buf, uint32_t size, uint32_t* read) {
  *read = 0;
  if (!h) {
    lastError = ERROR_INVALID_HANDLE;
    return false;
  }
  *read = uint32_t(std::fread(buf, 1, size, h));
  return true;  // a short read is not an error
}

uint32_t SetFilePointer(HANDLE h, int32_t distance, uint32_t method) {
  if (!h) {
    lastError = ERROR_INVALID_HANDLE;
    return INVALID_SET_FILE_POINTER;
  }
  if (method > FILE_END) {
    lastError = ERROR_INVALID_PARAMETER;
    return INVALID_SET_FILE_POINTER;
  }
  long base = 0;
  if (method == FILE_CURRENT) base = std::ftell(h);
  else if (method == FILE_END) base = long(GetFileSize(h));
  long to = base + distance;
  if (to < 0) {
    lastError = ERROR_NEGATIVE_SEEK;
    return INVALID_SET_FILE_POINTER;
  }
  std::fseek(h, to, SEEK_SET);
  return uint32_t(to);
}

uint32_t GetFileSize(HANDLE h) {
  if (!h) {
    lastError = ERROR_INVALID_HANDLE;
    return 0xffffffff;
  }
  long at = std::ftell(h);
  std::fseek(h, 0, SEEK_END);
  long size = std::ftell(h);
  std::fseek(h, at, SEEK_SET);
  return uint32_t(size);
}

bool CloseHandle(HANDLE h) {
  if (!h) {
    lastError = ERROR_INVALID_HANDLE;
    return false;
  }
  return std::fclose(h) == 0;
}

uint32_t GetLastError() { return lastError; }

}  // namespace win32
