// lib\aerror: Fatal (docs/errors.md).
#include "Lib/aError.h"

#include <cstdio>
#include <cstring>

#include "main.h"

// MCX.EXE 2.99.7.2601 @ 0x00644180 ?Fatal@@YAXIPAD0@Z (Fatal)
// "<code> - <message>", with the second message after it when both fit in the line; reported through AssertTest
// as an assert with a stack walk (0x45). When the player chooses to go on, the original breaks into the debugger.
void Fatal(uint32_t errorCode, const char* message, const char* message2) {
  char line[256] = {};  // FIX (bug): the original leaves the line unset with only the second message, or a long one
  if (message && std::strlen(message) < 0xf9) std::snprintf(line, sizeof line, "%08X - %s", errorCode, message);
  if (!message2) {
    if (!message) std::snprintf(line, sizeof line, "Fatal Error: %08X ", errorCode);
  } else if (message && std::strlen(message) + std::strlen(message2) < 0xf9) {
    std::strcat(line, message2);
  }
  if (AssertTest(0x45, line) != 0) assertHooks.debugBreak();
}

// MCX.EXE 2.99.7.2601 @ 0x00644250 ?Assert@@YAXHIPAD0@Z (Assert)
// When the condition is false, Fatal's report as an assert without a stack walk (0x44). FIX (bug): as Fatal's, the
// line starts empty; the original leaves it unset with only a long first message, and reads through a null first
// message when only the second is given.
void Assert(int condition, uint32_t errorCode, const char* message, const char* message2) {
  if (condition) return;
  char line[256] = {};
  if (message && std::strlen(message) < 0xf9) std::snprintf(line, sizeof line, "%08X - %s", errorCode, message);
  if (message && message2 && std::strlen(message) + std::strlen(message2) < 0xf9) std::strcat(line, message2);
  if (AssertTest(0x44, line) != 0) assertHooks.debugBreak();
}
