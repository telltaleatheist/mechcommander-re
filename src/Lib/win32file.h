#pragma once
// FIX (A): the Win32 file calls File and FastFile make (CreateFileA, ReadFile, SetFilePointer, GetFileSize,
// CloseHandle, GetLastError), as their Windows results, over the C library's files, so the ported code keeps its
// lines. Paths take '\' or '/'. docs/fixes.md, docs/fastfile.md.
#include <cstdint>
#include <cstdio>

namespace win32 {

using HANDLE = std::FILE*;  // INVALID_HANDLE_VALUE is nullptr
constexpr uint32_t GENERIC_READ = 0x80000000;
constexpr uint32_t GENERIC_WRITE = 0x40000000;
constexpr uint32_t CREATE_ALWAYS = 2;
constexpr uint32_t OPEN_EXISTING = 3;
constexpr uint32_t FILE_BEGIN = 0, FILE_CURRENT = 1, FILE_END = 2;
constexpr uint32_t INVALID_SET_FILE_POINTER = 0xffffffff;
constexpr uint32_t ERROR_FILE_NOT_FOUND = 2, ERROR_ACCESS_DENIED = 5, ERROR_INVALID_HANDLE = 6,
                   ERROR_INVALID_PARAMETER = 87,
                   ERROR_NEGATIVE_SEEK = 131;

HANDLE CreateFileA(const char* name, uint32_t access, uint32_t disposition);
bool ReadFile(HANDLE h, void* buf, uint32_t size, uint32_t* read);
uint32_t SetFilePointer(HANDLE h, int32_t distance, uint32_t method);
uint32_t GetFileSize(HANDLE h);
bool CloseHandle(HANDLE h);
uint32_t GetLastError();

}  // namespace win32
