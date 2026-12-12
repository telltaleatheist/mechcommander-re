#pragma once
// FIX (A): docs/fixes.md (CreateFileA).
#include <cstdint>
#include <string>
#include <vector>

namespace win32 {

struct FileHandle;
using HANDLE = FileHandle*;
constexpr uint32_t GENERIC_READ = 0x80000000;
constexpr uint32_t GENERIC_WRITE = 0x40000000;
constexpr uint32_t CREATE_ALWAYS = 2;
constexpr uint32_t OPEN_EXISTING = 3;
constexpr uint32_t FILE_BEGIN = 0, FILE_CURRENT = 1, FILE_END = 2;
constexpr uint32_t INVALID_SET_FILE_POINTER = 0xffffffff;
constexpr uint32_t INVALID_FILE_ATTRIBUTES = 0xffffffff;
constexpr uint32_t FILE_ATTRIBUTE_DIRECTORY = 0x10, FILE_ATTRIBUTE_NORMAL = 0x80;
constexpr uint32_t ERROR_FILE_NOT_FOUND = 2, ERROR_PATH_NOT_FOUND = 3, ERROR_ACCESS_DENIED = 5,
                   ERROR_INVALID_HANDLE = 6, ERROR_INVALID_PARAMETER = 87, ERROR_NEGATIVE_SEEK = 131,
                   ERROR_FILE_EXISTS = 80;

HANDLE CreateFileA(const char* name, uint32_t access, uint32_t disposition);
bool ReadFile(HANDLE h, void* buf, uint32_t size, uint32_t* read);
bool WriteFile(HANDLE h, const void* buf, uint32_t size, uint32_t* written);
uint32_t SetFilePointer(HANDLE h, int32_t distance, uint32_t method);
uint32_t GetFileSize(HANDLE h);
bool CloseHandle(HANDLE h);
uint32_t GetLastError();
uint32_t GetFileAttributesA(const char* name);
bool DeleteFileA(const char* name);
bool CopyFileA(const char* from, const char* to, bool failIfExists);

// FIX (B): docs/fixes.md (win32 file layer), docs/shell.md (Where the game writes)
void setWriteRedirect(const std::string& folder);
std::string diskPath(const char* name);
// FIX (B): docs/fixes.md (win32 file layer)
std::vector<std::string> listDirectory(const char* directory);

}
