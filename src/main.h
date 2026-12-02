#pragma once
// main (the original's L:\mcx\main.cpp): its leaves that every level calls, cLoadString and AssertTest.
#include <cstdint>

// --- cLoadString (docs/strings.md) ---

extern int32_t languageOffset;  // 0x0080a86c: added to every string id (0 for the English game)

// FIX (A): the strings come from the player's MCX.EXE, its RT_STRING resources, read once (Windows reads them
// from the running exe). False when the file can't be read or has no strings.
bool loadStringResources(const char* exePath);

// MCX.EXE 2.99.7.2601 @ 0x0075aa30 ?cLoadString@@YAHPAUHINSTANCE__@@IPADH@Z (cLoadString)
int cLoadString(void* instance, uint32_t id, char* buffer, int bufferSize);

// --- AssertTest (docs/errors.md) ---

// A text buffer that keeps what fits (the original's FixedLengthString).
struct FixedLengthString {
  int32_t size;    // +0x00
  int32_t length;  // +0x04
  char* text;      // +0x08
  // MCX.EXE 2.99.7.2601 @ 0x0075d740 ??6FixedLengthString@@QAEAAV0@PAD@Z (FixedLengthString::operator<<)
  FixedLengthString& operator<<(const char* s);
};

// Error flags (ErrorFlags): what kind of report.
enum : uint32_t {
  ERR_TITLED = 0x20,    // the caller set ErrorTitle: "<title> : <text>"
  ERR_ASSERT = 0x04,
  ERR_VERIFY = 0x08,
  ERR_EXCEPTION = 0x10,
  ERR_USER_BREAK = 0x80,
  ERR_WALK_ONCE = 0x2c,  // these and 0x40 each take one more frame of the stack walk
  ERR_WALK_TWICE = 0x40,
  ERR_CAPTURE = 0x8e,    // these take the address AssertTest was called from
};

struct AssertState {
  uint32_t errorFlags = 0;           // 0x0080aa40 ErrorFlags
  const char* errorTitle = nullptr;  // 0x0080b2c8 ErrorTitle
  const char* exceptionText = nullptr;  // 0x0080b6fc ErrorExceptionText
  char* errorMessage = nullptr;      // 0x0080ad44 ErrorMessage: the report, for the dialog
  int32_t errorReturn = 0;           // 0x0080ba78 ErrorReturn: the dialog's answer
  uint32_t savedEip = 0;             // 0x0080a988 SavedContext.Eip
  bool inAssert = false;             // 0x0080bb1a: a report under way
};
extern AssertState assertState;

constexpr int32_t ERROR_RETURN_CONTINUE = 0x3eb;  // the dialog's "continue" (AssertTest returns 1)
constexpr int32_t ERROR_RETURN_IGNORE = 3;        // "ignore" (AssertTest returns 0)

// FIX (A): what AssertTest does through Windows (the stack walk, the symbols, the machine's details, the dialog,
// the shutdown) goes through these, set by the frontend; the defaults report on stderr and quit.
struct AssertHooks {
  void (*stopMovies)();                         // the briefing's movies, when one plays
  const char* (*symbolFromAddress)(uint32_t);   // GetSymbolFromAddress 0x0075be70: "" without symbols
  const char* (*locationFromAddress)(uint32_t); // GetLocationFromAddress 0x0075bdf0
  uint32_t (*captureAddress)();                 // the caller's address, for ERR_CAPTURE
  void (*initStackWalk)();                      // InitStackWalk 0x0075bd60
  uint32_t (*walkStack)();                      // WalkStack 0x0075bdb0: the next frame's address
  void (*processorDetails)(FixedLengthString&); // GetProcessorDetails 0x0075dc60
  void (*machineDetails)(FixedLengthString&);   // GetMachineDetails 0x0075d7b0
  void (*gameDetails)(FixedLengthString&);      // GetGameDetails 0x0075e180
  void (*showDialog)(const char* report, uint32_t flags);  // sets assertState.errorReturn
  void (*hideCursor)();                         // after "ignore"
  int (*reentered)();                           // an error while reporting one: 1 to quit
  void (*shutdown)();                           // the game's shutdown before it quits
  void (*exitGame)(int code);                   // _exit
  void (*debugBreak)();                         // Fatal after "continue": int 3
};
extern AssertHooks assertHooks;

// MCX.EXE 2.99.7.2601 @ 0x0075e800 ?AssertTest@@YAHHPAD@Z (AssertTest)
int AssertTest(uint32_t flags, const char* text);
