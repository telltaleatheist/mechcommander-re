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
  // MCX.EXE 2.99.7.2601 @ 0x0075dbe0 ??6FixedLengthString@@QAEAAV0@H@Z (FixedLengthString::operator<<)
  FixedLengthString& operator<<(int32_t value);
};

// FIX (A): docs/fixes.md (CrashHooks): what the report reads from Windows, from the C library and SDL here.
struct CrashTime {
  uint16_t year = 0, month = 0, dayOfWeek = 0, day = 0, hour = 0, minute = 0, second = 0;
};
struct CrashMemory {
  uint32_t load = 0, totalPhys = 0, availPhys = 0, totalPageFile = 0, availPageFile = 0, totalVirtual = 0,
           availVirtual = 0;
};
struct CrashHooks {
  bool (*localTime)(CrashTime*);                 // GetLocalTime 0x0075cf4a
  bool (*exeTime)(CrashTime*);                   // GetFileTime 0x0075cfed of _pgmptr
  uint32_t (*bootMilliseconds)();                // timeGetSystemTime 0x0075cec5
  void (*memoryStatus)(CrashMemory*);            // GlobalMemoryStatus 0x0075d7bd
  const char* (*exePath)();                      // _pgmptr 0x0080bb8c
  const char* (*processor)();                    // GetProcessor 0x0075da62
  const char* (*userName)();                     // ReadRegistry 0x0075da20
  const char* (*machineName)();                  // ReadRegistry 0x0075da46
  const char* (*operatingSystem)();              // ReadRegistry 0x0075da85
  const char* (*operatingSystemVersion)();       // ReadRegistry 0x0075daab
};
extern CrashHooks crashHooks;

// MCX.EXE 2.99.7.2601 @ 0x0075cb50 ?Hex8Number@@YAPADH@Z (Hex8Number)
const char* Hex8Number(int32_t value);
extern FixedLengthString GameDetailsText;  // 0x0080b860
extern float MultiplayBroadcastFrequencies[4];  // 0x007a9e18
// MCX.EXE 2.99.7.2601 @ 0x0075cb80 ?DecNumber@@YAPADH@Z (DecNumber)
const char* DecNumber(int32_t value);
// MCX.EXE 2.99.7.2601 @ 0x0075cf40 ?GetTime@@YAPADXZ (GetTime)
const char* GetTime();
// MCX.EXE 2.99.7.2601 @ 0x0075cfc0 ?GetExeTime@@YAPADXZ (GetExeTime)
const char* GetExeTime();
// MCX.EXE 2.99.7.2601 @ 0x0075ceb0 ?GetSyetemTime@@YAPADXZ (GetSyetemTime)
const char* GetSyetemTime();

struct ProcessorId {
  int32_t cpuid = 0;         // [ebp-0x4]
  int32_t noCpuidClass = 0;  // [ebp-0x4] 0x0075cca7
  char vendor[13] = {};      // [ebp-0x2c]
  uint32_t signature = 0;    // [ebp-0x1c]
  uint32_t features = 0;     // [ebp-0x10]
  uint32_t cacheWord = 0;    // [ebp-0x38]
};
// MCX.EXE 2.99.7.2601 @ 0x0075cc20 ?GetProcessor@@YAPADXZ (GetProcessor): the text from what it read
// FIX (A): docs/fixes.md (GetProcessor).
const char* ProcessorText(const ProcessorId& id);
const char* GetProcessor();

// MCX.EXE 2.99.7.2601 @ 0x0075d7b0 ?GetMachineDetails@@YAXAAVFixedLengthString@@@Z (GetMachineDetails)
// FIX (A): docs/fixes.md (GetMachineDetails).
void GetMachineDetails(FixedLengthString& out);
// MCX.EXE 2.99.7.2601 @ 0x0075e180 ?GetGameDetails@@YAXAAVFixedLengthString@@@Z (GetGameDetails)
void GetGameDetails(FixedLengthString& out);
// MCX.EXE 2.99.7.2601 @ 0x0075ca00 ?GetFullErrorMessage@@YAPADPAUHWND__@@@Z (GetFullErrorMessage)
// FIX (A): docs/fixes.md (GetFullErrorMessage).
char* GetFullErrorMessage(const char* notes);
// MCX.EXE 2.99.7.2601 @ 0x0075e4d0 ?GetLineFromFile@@YAPADPADH@Z (GetLineFromFile)
// FIX (A): docs/fixes.md (GetLineFromFile).
const char* GetLineFromFile(const char* path, int32_t line);
// MCX.EXE 2.99.7.2601 @ 0x0075e5f0 ?GetLogFile@@YAPADXZ (GetLogFile)
const char* GetLogFile();
// MCX.EXE 2.99.7.2601 @ 0x0075f340 ?GetExceptionMessage@@YAXPADH@Z (GetExceptionMessage)
void GetExceptionMessage(char* out, int32_t code);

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
