// The probe's ABL part (MC1-49): ABLi_init, ABLi_preProcess and ABLi_close, and ABL's state, for
// tests/differential/test_abl.py. Apart from probe.cpp: ablgen.h's globals (stack, level, date) would clash there.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "Lib/Heap.h"
#include "abl/ablgen.h"
#include "main.h"

#if defined(_WIN32)
#define PROBE extern "C" __declspec(dllexport)
#else
#define PROBE extern "C" __attribute__((visibility("default")))
#endif

namespace {
// How a call stopped: 0 it returned, 1 Fatal (its line), 2 _exit (its code).
struct AblStop {
  int kind;
};
std::string stopText;
std::string printed;

// The game's Fatal and _exit end it; here they unwind to the probe call, which says which it was.
template <typename F>
int stopping(F&& f) {
  stopText.clear();
  try {
    f();
  } catch (const AblStop& s) {
    assertState.inAssert = false;
    return s.kind;
  }
  return 0;
}

// The 32-bit globals, each with the original's address. A pointer into a buffer is given as the original's
// address of the same place; a pointer to something that isn't ABL memory as 0 or 1.
struct Global {
  const char* name;
  uint32_t address;
  uint32_t (*value)();
};
#define W(name, address) {#name, address, [] { return uint32_t(name); }}
#define NZ(name, address) {#name, address, [] { return uint32_t(name != nullptr); }}
const Global globals[] = {
    W(Crunch, 0x0078bb94), W(IncludeDebugInfo, 0x0078bb90), W(codeBuffer, 0x007c3e2c),
    W(codeBufferPtr, 0x007c3e30), W(codeSegmentPtr, 0x007c3e34), W(codeSegmentLimit, 0x007c3e38),
    W(statementStartPtr, 0x007c3e3c), W(MaxCodeBufferSize, 0x007c3e68), NZ(AblSymTableHeap, 0x007d6a58),
    NZ(AblStackHeap, 0x007d6a5c), NZ(AblCodeHeap, 0x007d6a60), W(NumModules, 0x007c3de0),
    W(ModuleRegistry, 0x007c3de4), W(ModuleInstanceRegistry, 0x007c3de8), W(MaxModules, 0x007c3dec),
    W(NumModulesRegistered, 0x007c3df0), W(NumModuleInstances, 0x007c3df4), W(CurModule, 0x007c3df8),
    W(CurLibrary, 0x007c3dfc), W(LibraryInstanceRegistry, 0x007c3e00), W(MaxLibraries, 0x007c3e04),
    W(NumProfileLogLines, 0x007c3e0c), W(TotalProfileLogLines, 0x007c3e10), NZ(ProfileLog, 0x007c3e14),
    W(execLineNumber, 0x007c3e20), W(execStatementCount, 0x007c3e40), W(stack, 0x007c3e44), W(tos, 0x007c3e48),
    W(stackFrameBasePtr, 0x007c3e4c), W(StaticDataPtr, 0x007c3e50), W(StaticVariablesSizes, 0x007c3e54),
    W(eternalOffset, 0x007c3e58), W(MaxStaticVariables, 0x007c3e5c), W(NumStaticVariables, 0x007c3e60),
    W(CurModuleHandle, 0x007c3e64), W(CallModuleInit, 0x007c3e6c), W(InOrdersBlock, 0x007c3e70),
    W(AssertEnabled, 0x007c3e74), W(ProfileABL, 0x007c3e78), W(ABLenabled, 0x007c3ed0),
    W(numLibrariesLoaded, 0x007c3ed4), W(PrintEnabled, 0x0078bb88), W(StringFunctionsEnabled, 0x0078bb8c),
    W(MaxLoopIterations, 0x0078bb84), W(MaxWatchesPerModule, 0x0078b1a0), W(MaxBreakPointsPerModule, 0x0078b1a4),
    W(MaxBreaks, 0x0078ab4c), W(MaxWatches, 0x0078ab50), NZ(debugger, 0x007bbdd8), W(errorCount, 0x007c3e1c),
    W(curToken, 0x007d6954),
    {"bufferp", 0x0078c298, [] { return uint32_t(0x007c5938 + (bufferp - sourceBuffer)); }},
    {"tokenp", 0x0078c29c, [] { return uint32_t(0x007c5134 + (tokenp - tokenString)); }},
    W(lineNumber, 0x007d6a68), W(FileNumber, 0x007d6a6c), NZ(sourceFile, 0x007d6a70), W(printFlag, 0x0078c294),
    W(blockFlag, 0x007d6a74), W(blockType, 0x007d6a78), W(DumbGetCharOn, 0x007d6a84), W(NumOpenFiles, 0x007d6a88),
    W(NumSourceFiles, 0x007d6a8c), W(bufferOffset, 0x007d6a90), W(digitCount, 0x007d6a94),
    W(countError, 0x007d6a98), W(pageNumber, 0x007d6a9c), W(lineCount, 0x0078c2a0), W(eofFlag, 0x007d86e0),
    W(CurModuleIdPtr, 0x007d6a7c), W(CurRoutineIdPtr, 0x007d6a80), W(level, 0x007d6a64),
    W(IntegerTypePtr, 0x007d6ab0), W(CharTypePtr, 0x007d6aa0), W(RealTypePtr, 0x007d6b1c),
    W(BooleanTypePtr, 0x007d6b18), W(NumLibrariesUsed, 0x007d6b20), W(IsUnitOrder, 0x007d86c0),
    NZ(CurGroup, 0x007d86c4), NZ(CurObject, 0x007d86c8), W(CurObjectClass, 0x007d86cc), NZ(CurWarrior, 0x007d86d0),
    NZ(CurContact, 0x007d86d4), W(ExitWithReturn, 0x007d86e4), W(ExitFromTacOrder, 0x007d86e8),
    W(dummyCount, 0x007d86f4), W(TacOrderOrigin, 0x0078d324),
};
#undef W
#undef NZ

// The byte areas, each with the original's address and size.
struct Area {
  const char* name;
  uint32_t address;
  const void* data;
  uint32_t size;
};
const Area areas[] = {
    {"curChar", 0x007c5934, &curChar, 1},
    {"curLiteral", 0x007c4528, &curLiteral, sizeof curLiteral},
    {"charTable", 0x007c4d34, charTable, sizeof charTable},
    {"sourceBuffer", 0x007c5938, sourceBuffer, 0x800},
    {"tokenString", 0x007c5134, tokenString, sizeof tokenString},
    {"wordString", 0x007d6154, wordString, sizeof wordString},
    {"SourceFiles", 0x007c6138, SourceFiles, sizeof SourceFiles},
    {"sourceName", 0x007d6958, sourceName, sizeof sourceName},
    {"date", 0x007d6138, date, sizeof date},
    {"SymTableDisplay", 0x007d6aa4, SymTableDisplay, sizeof SymTableDisplay},
    {"DummyType", 0x007d6b28, &DummyType, sizeof DummyType},
    {"LibrariesUsed", 0x007d6ab4, LibrariesUsed, 25 * 4},
    {"ProfileLogBuffer", 0x007bbddc, ProfileLogBuffer, sizeof ProfileLogBuffer},
};
}  // namespace

// Fatal (through AssertTest's dialog) and _exit unwind to the probe call; ABL's printf is kept.
PROBE void probe_abl_hooks() {
  assertHooks.stopMovies = [] {};
  assertHooks.symbolFromAddress = [](uint32_t) { return ""; };
  assertHooks.locationFromAddress = [](uint32_t) { return ""; };
  assertHooks.captureAddress = []() -> uint32_t { return 0; };
  assertHooks.initStackWalk = [] {};
  assertHooks.walkStack = []() -> uint32_t { return 0; };
  assertHooks.processorDetails = [](FixedLengthString&) {};
  assertHooks.machineDetails = [](FixedLengthString&) {};
  assertHooks.gameDetails = [](FixedLengthString&) {};
  assertHooks.hideCursor = [] {};
  assertHooks.showDialog = [](const char* report, uint32_t) {
    stopText = report;
    throw AblStop{1};
  };
  ablExitHook = [](int32_t code) {
    stopText = std::to_string(code);
    throw AblStop{2};
  };
  ablPrintHook = [](const char* text) { printed += text; };
}

// The last stop's text (Fatal's report, or _exit's code), then what ABL printed since the last call.
PROBE void probe_abl_stop_text(char* out, uint32_t size) { std::snprintf(out, size, "%s", stopText.c_str()); }
PROBE void probe_abl_printed(char* out, uint32_t size) {
  std::snprintf(out, size, "%s", printed.c_str());
  printed.clear();
}

// ABLi_init as the game calls it (no print callback, no debug information, no debugger, no profile), its heaps
// from `address` on. sizes: the symbol table, stack and code heaps, the stack, the code buffer, the modules and the
// static variables.
PROBE int probe_abl_init(uint32_t address, const uint32_t* sizes) {
  HeapManager::nextHeapAddress = address;
  return stopping([&] { ABLi_init(sizes[0], sizes[1], sizes[2], sizes[3], sizes[4], sizes[5], sizes[6], nullptr, 0, 0, 0); });
}

// ABLi_preProcess(name, ...) with name in a buffer it may change (it lowercases it): out gets its result and
// numErrors, numLinesProcessed, numFilesProcessed.
PROBE int probe_abl_preprocess(char* name, int32_t* out) {
  out[0] = out[1] = out[2] = out[3] = -0x55555556;
  return stopping([&] { out[0] = ABLi_preProcess(name, &out[1], &out[2], &out[3], 0); });
}

// ABLi_loadLibrary(name, ...) likewise: out gets its result, numErrors and numLinesProcessed (numFilesProcessed
// is passed as 0, as the game does).
PROBE int probe_abl_load_library(char* name, int32_t* out) {
  out[0] = out[1] = out[2] = -0x55555556;
  return stopping([&] { out[0] = ABLi_loadLibrary(name, &out[1], &out[2], nullptr, 0); });
}

// What the game does with a module it compiled (Mission::init for the mission's script, MechWarrior::setBrain
// for a brain): an ABLModule made with its constructor written out (returnVal left as it was), init(handle) and its
// name; the mission's with step set. out gets init's result and the module's address.
PROBE int probe_abl_start_module(int32_t handle, const char* name, int scenario, uint32_t* out) {
  out[0] = out[1] = 0;
  return stopping([&] {
    AblAddr module = ABLModule::operator_new(sizeof(ABLModule));
    out[1] = module;
    if (module == 0) return;
    ABLModule* m = ABLModule::at(module);
    m->id = -1;
    m->name[0] = 0;
    m->handle = -1;
    m->staticData = 0;
    m->initCalled = 0;
    m->watchManager = m->breakPointManager = 0;
    m->trace = m->step = m->traceEntry = m->traceExit = 0;
    out[0] = uint32_t(m->init(handle));
    if (out[0] == 0) m->setName(name);
    if (scenario) m->step = 1;
  });
}

// An instance's 0x48 bytes (ABLModule, in systemHeap).
PROBE const void* probe_abl_module(uint32_t address) { return ABLModule::at(address); }

PROBE int probe_abl_close() {
  return stopping([] { ABLi_close(); });
}

// After a stop the game is over; the test carries on with the next script, its files left as they were but none
// counted open, on both sides.
PROBE void probe_abl_set_open_files(int32_t n) { NumOpenFiles = n; }

// The heaps: 0 the symbol table's, 1 the stack's, 2 the code's.
PROBE UserHeap* probe_abl_heap(int32_t which) {
  return which == 0 ? AblSymTableHeap : which == 1 ? AblStackHeap : AblCodeHeap;
}

PROBE int32_t probe_abl_global_count() { return int32_t(sizeof globals / sizeof globals[0]); }
PROBE uint32_t probe_abl_global(int32_t i, const char** name, uint32_t* address) {
  *name = globals[i].name;
  *address = globals[i].address;
  return globals[i].value();
}

PROBE int32_t probe_abl_area_count() { return int32_t(sizeof areas / sizeof areas[0]); }
PROBE const void* probe_abl_area(int32_t i, const char** name, uint32_t* address, uint32_t* size) {
  *name = areas[i].name;
  *address = areas[i].address;
  *size = areas[i].size;
  return areas[i].data;
}

// openFiles[i]: its name (256 bytes) into name; its file number, last line number and whether it has a file.
PROBE void probe_abl_open_file(int32_t i, char* name, int32_t* out) {
  std::memcpy(name, openFiles[i].fileName, 256);
  out[0] = openFiles[i].fileNumber;
  out[1] = openFiles[i].lastLineNumber;
  out[2] = openFiles[i].filePtr != nullptr;
}
