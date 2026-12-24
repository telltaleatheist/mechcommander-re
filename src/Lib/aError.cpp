#include "Lib/aError.h"

#include <cstdio>
#include <cstring>

#include "main.h"

// MCX.EXE 2.99.7.2601 @ 0x00644180 ?Fatal@@YAXIPAD0@Z (Fatal)
void Fatal(uint32_t errorCode, const char* message, const char* message2) {
  char line[256] = {};  // FIX (bug): docs/fixes.md (Fatal).
  if (message && std::strlen(message) < 0xf9) std::snprintf(line, sizeof line, "%08X - %s", errorCode, message);
  if (!message2) {
    if (!message) std::snprintf(line, sizeof line, "Fatal Error: %08X ", errorCode);
  } else if (message && std::strlen(message) + std::strlen(message2) < 0xf9) {
    std::strncat(line, message2, sizeof line - 1 - std::strlen(line));  // FIX (A): docs/fixes.md (Fatal).
  }
  if (AssertTest(0x45, line) != 0) assertHooks.debugBreak();
}

// MCX.EXE 2.99.7.2601 @ 0x00644250 ?Assert@@YAXHIPAD0@Z (Assert)
// FIX (bug): docs/fixes.md (Assert).
void Assert(int condition, uint32_t errorCode, const char* message, const char* message2) {
  if (condition) return;
  char line[256] = {};
  if (message && std::strlen(message) < 0xf9) std::snprintf(line, sizeof line, "%08X - %s", errorCode, message);
  if (message && message2 && std::strlen(message) + std::strlen(message2) < 0xf9)
    std::strncat(line, message2, sizeof line - 1 - std::strlen(line));  // FIX (A): docs/fixes.md (Assert).
  if (AssertTest(0x44, line) != 0) assertHooks.debugBreak();
}
