#pragma once
// The original's L:\mcx\main.cpp.
#include <cstdint>


extern int32_t languageOffset;  // 0x0080a86c: added to every string id (0 for the English game)
extern uint32_t AblSymbolTableHeapSize;   // 0x007a5464 0x19000
extern uint32_t AblStackHeapSize;         // 0x007a5468 0xa000
extern uint32_t AblCodeHeapSize;          // 0x007a546c 0x19000
extern uint32_t AblRunTimeStackSize;      // 0x007a5470 0x5000
extern uint32_t AblMaxCodeBlockSize;      // 0x007a5474 0x2800
extern uint32_t AblMaxRegisteredModules;  // 0x007a5478 200
extern uint32_t AblMaxStaticVariables;    // 0x007a547c 100
// MCX.EXE 2.99.7.2601 @ 0x00759b30 ?ABLDebuggerPrintCallback@@YAXPAD@Z (ABLDebuggerPrintCallback)
void ABLDebuggerPrintCallback(char* s);

// FIX (A): the strings come from the player's MCX.EXE, its RT_STRING resources, read once (Windows reads them
bool loadStringResources(const char* exePath);

// MCX.EXE 2.99.7.2601 @ 0x0075aa30 ?cLoadString@@YAJPAUHINSTANCE__@@IPADH@Z (cLoadString)
int cLoadString(void* instance, uint32_t id, char* buffer, int bufferSize);


struct FixedLengthString {
  int32_t size;    // +0x00
  int32_t length;  // +0x04
  char* text;      // +0x08
  // MCX.EXE 2.99.7.2601 @ 0x0075d740 ??6FixedLengthString@@QAEAAV0@PAD@Z (FixedLengthString::operator<<)
  FixedLengthString& operator<<(const char* s);
};

enum : uint32_t {
  ERR_TITLED = 0x20,
  ERR_ASSERT = 0x04,
  ERR_VERIFY = 0x08,
  ERR_EXCEPTION = 0x10,
  ERR_USER_BREAK = 0x80,
  ERR_WALK_ONCE = 0x2c,
  ERR_WALK_TWICE = 0x40,
  ERR_CAPTURE = 0x8e,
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

constexpr int32_t ERROR_RETURN_CONTINUE = 0x3eb;
constexpr int32_t ERROR_RETURN_IGNORE = 3;

// FIX (A): what AssertTest does through Windows (the stack walk, the symbols, the machine's details, the dialog,
struct AssertHooks {
  void (*stopMovies)();  // stands for BriefingScreen::StopSmackerMovies 0x006dd3b0
  const char* (*symbolFromAddress)(uint32_t);   // GetSymbolFromAddress 0x0075be70: "" without symbols
  const char* (*locationFromAddress)(uint32_t); // GetLocationFromAddress 0x0075bdf0
  uint32_t (*captureAddress)();  // FIX (A): Windows, no original function
  void (*initStackWalk)();                      // InitStackWalk 0x0075bd60
  uint32_t (*walkStack)();                      // WalkStack 0x0075bdb0: the next frame's address
  void (*processorDetails)(FixedLengthString&); // GetProcessorDetails 0x0075dc60
  void (*machineDetails)(FixedLengthString&);   // GetMachineDetails 0x0075d7b0
  void (*gameDetails)(FixedLengthString&);      // GetGameDetails 0x0075e180
  void (*showDialog)(const char* report, uint32_t flags);  // FIX (A): Windows, no original function
  void (*hideCursor)();  // FIX (A): Windows, no original function
  int (*reentered)();  // FIX (A): Windows, no original function
  void (*shutdown)();  // FIX (A): Windows, no original function
  void (*exitGame)(int code);  // FIX (A): Windows, no original function
  void (*debugBreak)();  // FIX (A): Windows, no original function
};
extern AssertHooks assertHooks;

// MCX.EXE 2.99.7.2601 @ 0x0075e750 ?FatalShutDown@@YAXXZ (FatalShutDown)
// FIX (A): docs/fixes.md (FatalShutDown).
void FatalShutDown();

// MCX.EXE 2.99.7.2601 @ 0x0075e800 ?AssertTest@@YAHHPAD@Z (AssertTest)
int AssertTest(uint32_t flags, const char* text);
