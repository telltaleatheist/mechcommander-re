// FIX (A): docs/fixes.md (CreateFileA).
#include "Lib/win32file.h"

#include <cerrno>
#include <cstdio>
#include <algorithm>
#include <filesystem>
#include <set>
#include <system_error>


namespace fs = std::filesystem;

namespace win32 {

struct FileHandle {
  std::FILE* f;
  int last;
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
}

namespace {
std::string lowered(std::string s) {
  for (char& c : s)
    if (c - 'A' < 26u && c >= 'A') c = char(c + 0x20);
  return s;
}

std::string normalized(const char* name) {
  std::string path(name);
  for (char& c : path)
    if (c == '\\') c = '/';
  while (path.size() > 1 && path[0] == '.' && path[1] == '/') path.erase(0, 2);
  return path;
}

bool isRelative(const std::string& path) {
  return !path.empty() && path[0] != '/' && !(path.size() > 1 && path[1] == ':');
}

std::set<std::string> hidden;  // FIX (B): docs/fixes.md (win32 file layer)

// FIX (A): docs/fixes.md (CreateFileA): any case, below a base folder.
std::string resolveFrom(const std::string& base, const std::string& path) {
  std::error_code ec;
  const std::string whole = base.empty() ? path : base + "/" + path;
  if (path.empty() || fs::exists(whole, ec)) return whole;
  std::string at = base;
  size_t i = 0;
  if (base.empty()) {
    if (path[0] == '/') {
      at = "/";
      i = 1;
    } else if (path.size() > 2 && path[1] == ':' && path[2] == '/') {
      at = path.substr(0, 3);
      i = 3;
    }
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
      if (found.empty()) return whole;
      next = at.empty() ? found : (at.back() == '/' ? at + found : at + "/" + found);
    }
    at = next;
  }
  return at;
}

std::string redirectRoot;  // FIX (B): docs/fixes.md (win32 file layer)

// FIX (B): docs/fixes.md (win32 file layer)
bool redirected(const std::string& path, std::string& root) {
  root = redirectRoot;
  return !root.empty() && isRelative(path);
}

// FIX (B): docs/fixes.md (win32 file layer)
std::string readPath(const char* name) {
  const std::string n = normalized(name);
  std::string root;
  if (!redirected(n, root)) return diskPath(name);
  std::error_code ec;
  const std::string w = resolveFrom(root, n);
  if (fs::exists(w, ec)) return w;
  if (hidden.count(lowered(n))) return "";
  return diskPath(name);
}

// FIX (B): docs/fixes.md (win32 file layer)
std::string writePath(const char* name) {
  const std::string n = normalized(name);
  std::string root;
  if (!redirected(n, root)) return diskPath(name);
  const std::string w = resolveFrom(root, n);
  std::error_code ec;
  fs::create_directories(fs::path(w).parent_path(), ec);
  hidden.erase(lowered(n));
  return w;
}
}

void setWriteRedirect(const std::string& folder) {
  redirectRoot = folder;
  while (redirectRoot.size() > 1 && (redirectRoot.back() == '/' || redirectRoot.back() == '\\')) redirectRoot.pop_back();
  hidden.clear();
}

std::string diskPath(const char* name) { return resolveFrom("", normalized(name)); }

HANDLE CreateFileA(const char* name, uint32_t access, uint32_t disposition) {
  std::string path;
  if (!(access & GENERIC_WRITE)) {
    path = readPath(name);
  } else if (disposition == CREATE_ALWAYS) {
    path = writePath(name);
  } else {
    // FIX (B): docs/fixes.md (win32 file layer)
    const std::string n = normalized(name);
    std::string root;
    if (!redirected(n, root)) {
      path = diskPath(name);
    } else {
      std::error_code ec;
      path = resolveFrom(root, n);
      if (!fs::exists(path, ec)) {
        const std::string from = readPath(name);
        if (from.empty() || !fs::exists(from, ec)) {
          lastError = ERROR_FILE_NOT_FOUND;
          return nullptr;
        }
        path = writePath(name);
        fs::copy_file(from, path, fs::copy_options::overwrite_existing, ec);
      }
    }
  }
  if (path.empty()) {
    lastError = ERROR_FILE_NOT_FOUND;
    return nullptr;
  }
  std::error_code ec;
  if (fs::is_directory(path, ec)) {
    lastError = ERROR_ACCESS_DENIED;
    return nullptr;
  }
  const char* how = "rb";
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
  return true;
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
    lastError = ERROR_ACCESS_DENIED;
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
  std::string path = readPath(name);
  std::error_code ec;
  fs::file_status st = fs::status(path, ec);
  if (path.empty() || ec || !fs::exists(st)) {
    lastError = ERROR_FILE_NOT_FOUND;
    return INVALID_FILE_ATTRIBUTES;
  }
  return fs::is_directory(st) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}

bool DeleteFileA(const char* name) {
  const std::string n = normalized(name);
  std::string root;
  std::error_code ec;
  if (!redirected(n, root)) {
    std::string path = diskPath(name);
    if (fs::is_directory(path, ec) || !fs::remove(path, ec)) {
      lastError = ec ? ERROR_ACCESS_DENIED : ERROR_FILE_NOT_FOUND;
      return false;
    }
    return true;
  }
  bool took = false;
  const std::string w = resolveFrom(root, n);
  if (fs::exists(w, ec)) {
    if (fs::is_directory(w, ec) || !fs::remove(w, ec)) {
      lastError = ERROR_ACCESS_DENIED;
      return false;
    }
    took = true;
  }
  const std::string g = diskPath(name);
  if (!hidden.count(lowered(n)) && fs::exists(g, ec) && !fs::is_directory(g, ec)) {
    hidden.insert(lowered(n));
    took = true;
  }
  if (!took) lastError = ERROR_FILE_NOT_FOUND;
  return took;
}

bool CopyFileA(const char* from, const char* to, bool failIfExists) {
  const std::string src = readPath(from);
  std::error_code ec;
  if (src.empty() || !fs::exists(src, ec)) {
    lastError = ERROR_FILE_NOT_FOUND;
    return false;
  }
  if (failIfExists) {
    const std::string there = readPath(to);
    if (!there.empty() && fs::exists(there, ec)) {
      lastError = ERROR_FILE_EXISTS;
      return false;
    }
  }
  const std::string dst = writePath(to);
  if (!fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec)) {
    lastError = ERROR_FILE_NOT_FOUND;
    return false;
  }
  return true;
}

std::vector<std::string> listDirectory(const char* directory) {
  const std::string n = normalized(directory);
  std::string root;
  std::vector<std::string> names;
  std::set<std::string> seen;
  std::error_code ec;
  auto take = [&](const std::string& folder, bool game) {
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
      const std::string name = it->path().filename().string();
      std::string key = n;
      if (!key.empty() && key.back() != '/') key += '/';
      if (game && hidden.count(lowered(key + name))) continue;
      if (seen.insert(lowered(name)).second) names.push_back(name);
    }
    ec.clear();
  };
  if (!redirected(n, root)) {
    take(diskPath(directory), false);
    return names;
  }
  take(resolveFrom(root, n), false);
  take(diskPath(directory), true);
  return names;
}

}
