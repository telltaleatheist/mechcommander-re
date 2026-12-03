// abl\Ablenv: the module and library registries, ABLModule, and the profile log (the original's
// L:\mcx\abl\Ablenv.cpp). MC1-49 ports all but ABLModule's execute, findSymbol, findFunction and the static
// setters (the run side, MC1-50). docs/abl.md, "Modules".
#include <cstdio>
#include <cstring>

#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "abl/ablgen.h"

UserHeap* AblSymTableHeap = nullptr;   // 0x007d6a58
UserHeap* AblStackHeap = nullptr;      // 0x007d6a5c
UserHeap* AblCodeHeap = nullptr;       // 0x007d6a60
int32_t NumModules = 0;                // 0x007c3de0
AblAddr ModuleRegistry = 0;            // 0x007c3de4
AblAddr ModuleInstanceRegistry = 0;    // 0x007c3de8
int32_t MaxModules = 0;                // 0x007c3dec
int32_t NumModulesRegistered = 0;      // 0x007c3df0
int32_t NumModuleInstances = 0;        // 0x007c3df4
AblAddr CurModule = 0;                 // 0x007c3df8
AblAddr CurLibrary = 0;                // 0x007c3dfc
AblAddr LibraryInstanceRegistry = 0;   // 0x007c3e00
int32_t MaxLibraries = 0;              // 0x007c3e04
int32_t NumProfileLogLines = 0;        // 0x007c3e0c
int32_t TotalProfileLogLines = 0;      // 0x007c3e10
File* ProfileLog = nullptr;            // 0x007c3e14
int32_t execLineNumber = 0;            // 0x007c3e20
int32_t execStatementCount = 0;        // 0x007c3e40
AblAddr stack = 0;                     // 0x007c3e44
AblAddr tos = 0;                       // 0x007c3e48
AblAddr stackFrameBasePtr = 0;         // 0x007c3e4c
AblAddr StaticDataPtr = 0;             // 0x007c3e50
AblAddr StaticVariablesSizes = 0;      // 0x007c3e54
int32_t eternalOffset = 0;             // 0x007c3e58
int32_t MaxStaticVariables = 0;        // 0x007c3e5c
int32_t NumStaticVariables = 0;        // 0x007c3e60
int32_t CurModuleHandle = 0;           // 0x007c3e64
int32_t CallModuleInit = 0;            // 0x007c3e6c
int32_t InOrdersBlock = 0;             // 0x007c3e70
int32_t AssertEnabled = 0;             // 0x007c3e74
int32_t ProfileABL = 0;                // 0x007c3e78
int32_t ABLenabled = 0;                // 0x007c3ed0
int32_t numLibrariesLoaded = 0;        // 0x007c3ed4
int32_t PrintEnabled = 0;              // 0x0078bb88
int32_t StringFunctionsEnabled = 1;    // 0x0078bb8c
int32_t MaxLoopIterations = 100001;    // 0x0078bb84
int32_t MaxWatchesPerModule = 0x14;    // 0x0078b1a0
int32_t MaxBreakPointsPerModule = 0x14;  // 0x0078b1a4
int32_t MaxBreaks = 0x32;              // 0x0078ab4c (abl\Abldbug's)
int32_t MaxWatches = 0x32;             // 0x0078ab50 (abl\Abldbug's)
void* debugger = nullptr;              // 0x007bbdd8 (abl\Abldbug's)
char ProfileLogBuffer[256][0x80];      // 0x007bbddc

namespace {
ModuleEntry* entry(int32_t index) {
  return reinterpret_cast<ModuleEntry*>(ablAt(ModuleRegistry + sizeof(ModuleEntry) * index));
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00621e70 ?DumpProfileLog@@YAXXZ (DumpProfileLog)
void DumpProfileLog() {
  for (int32_t i = 0; i < NumProfileLogLines; i++) ProfileLog->writeString(ProfileLogBuffer[i]);
  NumProfileLogLines = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00621ec0 ?ABL_CloseProfileLog@@YAXXZ (ABL_CloseProfileLog)
void ABL_CloseProfileLog() {
  if (ProfileLog == nullptr) return;
  DumpProfileLog();
  char line[512];
  snprintf(line, sizeof(line), "\nNum Total Lines = %d\n", TotalProfileLogLines);
  ProfileLog->writeString(line);
  ProfileLog->close();
  delete ProfileLog;
  ProfileLog = nullptr;
  NumProfileLogLines = 0;
  TotalProfileLogLines = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00621f50 ?ABL_OpenProfileLog@@YAXXZ (ABL_OpenProfileLog)
// Never reached in play (ABLi_init's profile flag is 0). "abl.log" in the current folder.
void ABL_OpenProfileLog() {
  if (ProfileLog) ABL_CloseProfileLog();
  NumProfileLogLines = 0;
  ProfileLog = new File;
  if (ProfileLog->create("abl.log") != 0) Fatal(0, " unable to create ABL ProfileLog ");
}

// MCX.EXE 2.99.7.2601 @ 0x00621fd0 ?ABL_AddToProfileLog@@YAXPAD@Z (ABL_AddToProfileLog)
void ABL_AddToProfileLog(const char* profileString) {
  if (NumProfileLogLines == 0x100) DumpProfileLog();
  strncpy(ProfileLogBuffer[NumProfileLogLines], profileString, 0x7f);
  ProfileLogBuffer[NumProfileLogLines][0x7f] = 0;
  NumProfileLogLines++;
  TotalProfileLogLines++;
}

// MCX.EXE 2.99.7.2601 @ 0x00622030 ?initModuleRegistry@@YAXJ@Z (initModuleRegistry)
void initModuleRegistry(int32_t maxModules) {
  MaxModules = maxModules;
  ModuleRegistry = ablMalloc(AblStackHeap, static_cast<uint32_t>(maxModules * 0x28));
  if (ModuleRegistry == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc Module Registry ");
  memset(ablAt(ModuleRegistry), 0, (static_cast<uint32_t>(MaxModules * 5) & 0x1fffffff) * 8);
  ModuleInstanceRegistry = ablMalloc(AblStackHeap, static_cast<uint32_t>(MaxModules * 4));
  if (ModuleInstanceRegistry == 0) Fatal(0, " ABL: Unable to malloc AblStackHeap->Module Instance Registry ");
  for (int32_t i = 0; i < MaxModules; i++) ablWord(ModuleInstanceRegistry + 4 * i) = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006220d0 ?destroyModuleRegistry@@YAXXZ (destroyModuleRegistry)
// The source files' names are freed along a diagonal: for every module, entry k's name k for k = 0, 1, ... while
// entry k has more than k files (and each set to 0, so the next module's pass frees nulls). The rest stay in the
// heap, which ABLi_close then destroys. docs/abl.md, "Closing".
void destroyModuleRegistry() {
  if (AblStackHeap == nullptr) return;
  for (int32_t i = 0; i < NumModulesRegistered; i++) {
    ablFree(AblStackHeap, entry(i)->fileName);
    entry(i)->fileName = 0;
    entry(i)->moduleIdPtr = 0;
    if (entry(0)->numSourceFiles > 0) {
      int32_t k = 0;
      do {
        ablFree(AblStackHeap, static_cast<AblAddr>(ablWord(entry(k)->sourceFiles + 4 * k)));
        k++;
        ablWord(entry(k - 1)->sourceFiles + 4 * (k - 1)) = 0;
      } while (k < entry(k)->numSourceFiles);
    }
  }
  ablFree(AblStackHeap, ModuleRegistry);
  ModuleRegistry = 0;
  ablFree(AblStackHeap, ModuleInstanceRegistry);
  ModuleInstanceRegistry = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006221a0 ?initLibraryRegistry@@YAXJ@Z (initLibraryRegistry)
void initLibraryRegistry(int32_t maxLibraries) {
  MaxLibraries = maxLibraries;
  LibraryInstanceRegistry = ablMalloc(AblStackHeap, static_cast<uint32_t>(maxLibraries << 2));
  if (LibraryInstanceRegistry == 0) Fatal(0, " ABL: Unable to malloc AblStackHeap->Library Instance Registry ");
  for (int32_t i = 0; i < MaxLibraries; i++) ablWord(LibraryInstanceRegistry + 4 * i) = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006221f0 ?destroyLibraryRegistry@@YAXXZ (destroyLibraryRegistry)
void destroyLibraryRegistry() {
  if (AblStackHeap == nullptr) return;
  for (int32_t i = 0; i < numLibrariesLoaded; i++) {
    AblAddr library = static_cast<AblAddr>(ablWord(LibraryInstanceRegistry + 4 * i));
    if (library) {
      ABLModule::at(library)->destroy();
      ABLModule::operator_delete(library);
    }
    ablWord(LibraryInstanceRegistry + 4 * i) = 0;
  }
  ablFree(AblStackHeap, LibraryInstanceRegistry);
  LibraryInstanceRegistry = 0;
}

ABLModule* ABLModule::at(AblAddr module) { return static_cast<ABLModule*>(ablAt(module)); }

// MCX.EXE 2.99.7.2601 @ 0x00622260 ??2ABLModule@@SAPAXI@Z (ABLModule::operator_new)
AblAddr ABLModule::operator_new(uint32_t size) {
  if (systemHeap && systemHeap->heapSize != 0) return ablMalloc(systemHeap, size);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00622290 ??3ABLModule@@SAXPAX@Z (ABLModule::operator_delete)
// FIX (A): with systemHeap gone the original hands the block to the C runtime's free, which never made it.
void ABLModule::operator_delete(AblAddr module) {
  if (systemHeap && systemHeap->heapSize != 0) ablFree(systemHeap, module);
}

// The constructor, written out inline where an ABLModule is made (ABLi_loadLibrary here; the game's too).
AblAddr ABLModule::create() {
  AblAddr module = operator_new(sizeof(ABLModule));
  if (module == 0) return 0;
  ABLModule* m = at(module);
  m->id = -1;
  m->name[0] = 0;
  m->handle = -1;
  m->staticData = 0;
  m->initCalled = 0;
  m->watchManager = 0;
  m->breakPointManager = 0;
  m->trace = 0;
  m->step = 0;
  m->traceEntry = 0;
  m->traceExit = 0;
  return module;
}

// MCX.EXE 2.99.7.2601 @ 0x006222c0 ?init@ABLModule@@QAEJJ@Z (ABLModule::init)
// An instance of a registered module: its id, its static variables (an array's memory made now), and its place in
// ModuleInstanceRegistry. An array's failed malloc goes unnoticed: the original checks the table instead.
int32_t ABLModule::init(int32_t moduleHandle) {
  handle = moduleHandle;
  id = NumModules++;
  staticData = 0;
  int32_t numStatics = entry(moduleHandle)->numStaticVars;
  if (numStatics != 0) {
    AblAddr data = ablMalloc(AblStackHeap, static_cast<uint32_t>(numStatics << 2));
    staticData = data;
    char message[256];
    if (data == 0) {
      snprintf(message, sizeof(message), "ABL: Unable to AblStackHeap->malloc staticData [Module %d]", id);
      Fatal(0, message);
    }
    AblAddr sizes = entry(moduleHandle)->sizeStaticVars;
    for (int32_t i = 0; i < numStatics; i++) {
      int32_t size = ablWord(sizes + 4 * i);
      if (size < 1) {
        ablWord(data + 4 * i) = 0;
      } else {
        ablWord(data + 4 * i) = static_cast<int32_t>(ablMalloc(AblStackHeap, static_cast<uint32_t>(size)));
        if (data == 0) {
          snprintf(message, sizeof(message), "ABL: Unable to AblStackHeap->malloc staticData address [Module %d]",
                   id);
          Fatal(0, message);
        }
      }
    }
  }
  int32_t instance = NumModuleInstances++;
  entry(moduleHandle)->numInstances++;
  initCalled = 0;
  ablWord(ModuleInstanceRegistry + 4 * instance) = static_cast<int32_t>(ablAddress(systemHeap, this));
  // (with the debugger on, a WatchManager and a BreakPointManager here: abl\Abldbug, never made in the game)
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006224a0 ?setName@ABLModule@@QAEXPAD@Z (ABLModule::setName)
void ABLModule::setName(const char* newName) {
  strncpy(name, newName, 0x19);
  name[0x19] = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00622bd0 ?getSourceFile@ABLModule@@QAEPADJ@Z (ABLModule::getSourceFile)
// Never called; preserved.
AblAddr ABLModule::getSourceFile(int32_t fileNumber) {
  return static_cast<AblAddr>(ablWord(entry(handle)->sourceFiles + 4 * fileNumber));
}

// MCX.EXE 2.99.7.2601 @ 0x00622bf0 ?getSourceDirectory@ABLModule@@QAEPADJPAD@Z (ABLModule::getSourceDirectory)
// Never called; preserved. The file's name up to its last '\', or null when it has none.
char* ABLModule::getSourceDirectory(int32_t fileNumber, char* directory) {
  const char* fileName = str(static_cast<AblAddr>(ablWord(entry(handle)->sourceFiles + 4 * fileNumber)));
  int32_t curChar = static_cast<int32_t>(strlen(fileName)) - 1;
  while (curChar >= 0 && fileName[curChar] != '\\') curChar--;
  if (curChar == -1) return nullptr;
  strcpy(directory, fileName);
  directory[curChar + 1] = 0;
  return directory;
}

// MCX.EXE 2.99.7.2601 @ 0x00622c70 ?getInfo@ABLModule@@QAEXAAJ0PAJ@Z (ABLModule::getInfo)
// Never called; preserved.
void ABLModule::getInfo(int32_t& numStaticVars, int32_t& totalSizeStaticVars, int32_t* sizeStaticVars) {
  ModuleEntry* e = entry(handle);
  numStaticVars = e->numStaticVars;
  totalSizeStaticVars = e->totalSizeStaticVars;
  if (sizeStaticVars && e->numStaticVars > 0)
    for (int32_t i = 0; i < e->numStaticVars; i++) sizeStaticVars[i] = ablWord(e->sizeStaticVars + 4 * i);
}

// MCX.EXE 2.99.7.2601 @ 0x00622cb0 ?destroy@ABLModule@@QAEXXZ (ABLModule::destroy)
// Out of ModuleInstanceRegistry (the last instance takes its place) and its static data's table freed; an
// array's memory stays in the heap.
void ABLModule::destroy() {
  AblAddr self = ablAddress(systemHeap, this);
  if (id >= 0 && ModuleInstanceRegistry != 0) {
    for (int32_t i = 0; i < NumModuleInstances; i++) {
      if (static_cast<AblAddr>(ablWord(ModuleInstanceRegistry + 4 * i)) == self) {
        NumModuleInstances--;
        ablWord(ModuleInstanceRegistry + 4 * i) = ablWord(ModuleInstanceRegistry + 4 * NumModuleInstances);
        ablWord(ModuleInstanceRegistry + 4 * NumModuleInstances) = 0;
        break;
      }
    }
  }
  // (watchManager and breakPointManager: only with the debugger, never made in the game)
  if (staticData != 0) {
    ablFree(AblStackHeap, staticData);
    staticData = 0;
  }
}
