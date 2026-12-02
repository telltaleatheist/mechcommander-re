// FIX (A): the Win32 file calls over the C library's files (win32file.h).
#include "Lib/win32file.h"

#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace win32 {

// A Windows handle reads and writes in any order; a C file needs a seek between the two.
struct FileHandle {
  std::FILE* f;
  int last;  // 0 none, 1 read, 2 write
};

namespace {
uint32_t lastError = 0;

uint32_t fromErrno() {
  if (errno == ENOENT) return ERROR_FILE_NOT_FOUND;
  if (errno == ENOTDIR) return ERROR_PATH_NOT_FOUND;
  return ERROR_ACCESS_DENIED;
}

bool sameLetters(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    unsigned char x = static_cast<unsigned char>(a[i]), y = static_cast<unsigned char>(b[i]);
    if (x - 'A' < 26u) x += 0x20;
    if (y - 'A' < 26u) y += 0x20;
    if (x != y) return false;
  }
  return true;
}

void switchTo(HANDLE h, int op) {
  if (h->last && h->last != op) std::fseek(h->f, 0, SEEK_CUR);
  h->last = op;
}
}  // namespace

// As MechWarrior 3's any_case: part by part, the name as written when it is there, else the first entry of the
// folder with the same letters in another case.
std::string diskPath(const char* name) {
  std::string path(name);
  for (char& c : path)
    if (c == '\\') c = '/';
  std::error_code ec;
  if (path.empty() || fs::exists(path, ec)) return path;
  std::string at;
  size_t i = 0;
  if (path[0] == '/') {
    at = "/";
    i = 1;
  } else if (path.size() > 2 && path[1] == ':' && path[2] == '/') {
    at = path.substr(0, 3);
    i = 3;
  }
  while (i <= path.size()) {
    size_t end = path.find('/', i);
    if (end == std::string::npos) end = path.size();
    std::string part = path.substr(i, end - i);
    i = end + 1;
    if (part.empty() || part == ".") continue;
    std::string next = at.empty() ? part : (at.back() == '/' ? at + part : at + "/" + part);
    if (part != ".." && !fs::exists(next, ec)) {
      std::string found;
      for (fs::directory_iterator it(at.empty() ? "." : at, ec), last; !ec && it != last; it.increment(ec)) {
        std::string entry = it->path().filename().string();
        if (sameLetters(entry, part)) {
          found = entry;
          break;
        }
      }
      if (found.empty()) return path;  // not there in any case: the name as given, for the error
      next = at.empty() ? found : (at.back() == '/' ? at + found : at + "/" + found);
    }
    at = next;
  }
  return at;
}

HANDLE CreateFileA(const char* name, uint32_t access, uint32_t disposition) {
  std::string path = diskPath(name);
  std::error_code ec;
  if (fs::is_directory(path, ec)) {  // Windows opens no folder as a file
    lastError = ERROR_ACCESS_DENIED;
    return nullptr;
  }
  const char* how = "rb";  // GENERIC_READ, or no access at all (a query)
  if (access & GENERIC_WRITE) how = disposition == CREATE_ALWAYS ? "w+b" : "r+b";
  else if (disposition == CREATE_ALWAYS) how = "wb";
  std::FILE* f = std::fopen(path.c_str(), how);
  if (!f) {
    lastError = fromErrno();
    return nullptr;
  }
  return new FileHandle{f, 0};
}

bool ReadFile(HANDLE h, void* buf, uint32_t size, uint32_t* read) {
  *read = 0;
  if (!h) {
    lastError = ERROR_INVALID_HANDLE;
    return false;
  }
  switchTo(h, 1);
  *read = uint32_t(std::fread(buf, 1, size, h->f));
  return true;  // a short read is not an error
}

bool WriteFile(HANDLE h, const void* buf, uint32_t size, uint32_t* written) {
  *written = 0;
  if (!h) {
    lastError = ERROR_INVALID_HANDLE;
    return false;
  }
  switchTo(h, 2);
  *written = uint32_t(std::fwrite(buf, 1, size, h->f));
  if (*written != size) {
    lastError = ERROR_ACCESS_DENIED;  // a file opened for reading only
    std::clearerr(h->f);
    return false;
  }
  return true;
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
  if (method == FILE_CURRENT) base = std::ftell(h->f);
  else if (method == FILE_END) base = long(GetFileSize(h));
  long to = base + distance;
  if (to < 0) {
    lastError = ERROR_NEGATIVE_SEEK;
    return INVALID_SET_FILE_POINTER;
  }
  std::fseek(h->f, to, SEEK_SET);
  h->last = 0;
  return uint32_t(to);
}

uint32_t GetFileSize(HANDLE h) {
  if (!h) {
    lastError = ERROR_INVALID_HANDLE;
    return 0xffffffff;
  }
  std::fflush(h->f);
  long at = std::ftell(h->f);
  std::fseek(h->f, 0, SEEK_END);
  long size = std::ftell(h->f);
  std::fseek(h->f, at, SEEK_SET);
  h->last = 0;
  return uint32_t(size);
}

bool CloseHandle(HANDLE h) {
  if (!h) {
    lastError = ERROR_INVALID_HANDLE;
    return false;
  }
  bool ok = std::fclose(h->f) == 0;
  delete h;
  return ok;
}

uint32_t GetLastError() { return lastError; }

uint32_t GetFileAttributesA(const char* name) {
  std::string path = diskPath(name);
  std::error_code ec;
  fs::file_status st = fs::status(path, ec);
  if (ec || !fs::exists(st)) {
    lastError = ERROR_FILE_NOT_FOUND;
    return INVALID_FILE_ATTRIBUTES;
  }
  return fs::is_directory(st) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}

bool DeleteFileA(const char* name) {
  std::string path = diskPath(name);
  std::error_code ec;
  if (fs::is_directory(path, ec) || !fs::remove(path, ec)) {
    lastError = ec ? ERROR_ACCESS_DENIED : ERROR_FILE_NOT_FOUND;
    return false;
  }
  return true;
}

bool CopyFileA(const char* from, const char* to, bool failIfExists) {
  std::string src = diskPath(from), dst = diskPath(to);
  std::error_code ec;
  auto opt = failIfExists ? fs::copy_options::none : fs::copy_options::overwrite_existing;
  if (!fs::copy_file(src, dst, opt, ec)) {
    lastError = ec == std::errc::file_exists ? ERROR_FILE_EXISTS : ERROR_FILE_NOT_FOUND;
    return false;
  }
  return true;
}

}  // namespace win32
