// abl\Ablexec (the original's L:\mcx\abl\Ablexec.cpp). The compile half (MC1-49): the "crunched" code written to
// the code buffer as the parser goes, and each routine's code segment made from it (docs/abl.md, "The compiled
// code"). The run half (MC1-50): reading that code back, the stack, and a routine's entry and exit (docs/abl.md,
// "Running a module").
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "abl/abldbug.h"
#include "abl/ablgen.h"

int32_t Crunch = 1;               // 0x0078bb94
int32_t IncludeDebugInfo = 1;     // 0x0078bb90
AblAddr codeBuffer = 0;           // 0x007c3e2c
AblAddr codeBufferPtr = 0;        // 0x007c3e30
AblAddr codeSegmentPtr = 0;       // 0x007c3e34
AblAddr codeSegmentLimit = 0;     // 0x007c3e38
AblAddr statementStartPtr = 0;    // 0x007c3e3c
int32_t MaxCodeBufferSize = 0;    // 0x007c3e68

namespace {
// The buffer full (within 100 bytes of its end): error 18 and the program ends.
void checkCodeBuffer() {
  if (codeBufferPtr >= codeBuffer + MaxCodeBufferSize - 100) {
    syntaxError(ABL_ERR_SYNTAX_CODE_SEGMENT_OVERFLOW);
    ablExit(-0x12);
  }
}
void put32(AblAddr at, uint32_t value) { memcpy(&ablByte(at), &value, 4); }
uint32_t get32(AblAddr at) {
  uint32_t value;
  memcpy(&value, &ablByte(at), 4);
  return value;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00622f40 ?crunchToken@@YAXXZ (crunchToken)
void crunchToken() {
  if (Crunch) {
    checkCodeBuffer();
    ablByte(codeBufferPtr++) = static_cast<uint8_t>(curToken);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00622f90 ?crunchSymTableNodePtr@@YAXPAU_SymTableNode@@@Z (crunchSymTableNodePtr)
void crunchSymTableNodePtr(AblAddr nodePtr) {
  if (Crunch) {
    checkCodeBuffer();
    put32(codeBufferPtr, nodePtr);
    codeBufferPtr += 4;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00622fe0 ?crunchStatementMarker@@YAXXZ (crunchStatementMarker)
// A statement marker ('C') goes in before the token just crunched; with IncludeDebugInfo, then the file number
// (a byte) and the line (4 bytes).
void crunchStatementMarker() {
  int32_t debugInfo = IncludeDebugInfo;
  if (Crunch) {
    checkCodeBuffer();
    uint8_t token = ablByte(codeBufferPtr - 1);
    ablByte(codeBufferPtr - 1) = TKN_STATEMENT_MARKER;
    if (debugInfo) {
      ablByte(codeBufferPtr) = static_cast<uint8_t>(FileNumber);
      put32(codeBufferPtr + 1, static_cast<uint32_t>(lineNumber));
      codeBufferPtr += 5;
    }
    ablByte(codeBufferPtr++) = token;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00623050 ?uncrunchStatementMarker@@YAXXZ (uncrunchStatementMarker)
// Takes back a marker and its token (statement's calls to print, assert and concat when they are off).
void uncrunchStatementMarker() { codeBufferPtr -= IncludeDebugInfo ? 7 : 2; }

// MCX.EXE 2.99.7.2601 @ 0x00623070 ?crunchAddressMarker@@YAPADPAD@Z (crunchAddressMarker)
// An address marker ('D') before the token just crunched, then 4 bytes (address, for fixupAddressMarker to
// replace with an offset), then the token again. Returns where the 4 bytes are.
AblAddr crunchAddressMarker(AblAddr address) {
  if (!Crunch) return 0;
  checkCodeBuffer();
  uint8_t token = ablByte(codeBufferPtr - 1);
  ablByte(codeBufferPtr - 1) = TKN_ADDRESS_MARKER;
  AblAddr markerPtr = codeBufferPtr;
  put32(codeBufferPtr, address);
  ablByte(codeBufferPtr + 4) = token;
  codeBufferPtr += 5;
  return markerPtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006230d0 ?fixupAddressMarker@@YAPADPAD@Z (fixupAddressMarker)
// The marker's 4 bytes become the offset from them to the buffer's end; returns what they held.
AblAddr fixupAddressMarker(AblAddr address) {
  if (!Crunch) return 0;
  AblAddr oldAddress = get32(address);
  put32(address, codeBufferPtr - address);
  return oldAddress;
}

// MCX.EXE 2.99.7.2601 @ 0x00623100 ?crunchInteger@@YAXJ@Z (crunchInteger)
void crunchInteger(int32_t value) {
  if (Crunch) {
    checkCodeBuffer();
    put32(codeBufferPtr, static_cast<uint32_t>(value));
    codeBufferPtr += 4;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00623150 ?crunchOffset@@YAXPAD@Z (crunchOffset)
void crunchOffset(AblAddr address) {
  if (Crunch) {
    checkCodeBuffer();
    put32(codeBufferPtr, address - codeBufferPtr);
    codeBufferPtr += 4;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006231a0 ?createCodeSegment@@YAPADXZ (createCodeSegment)
// The buffer's code copied to a segment of its own in AblCodeHeap, and the buffer emptied. codeSegmentPtr is
// left at the segment's end.
AblAddr createCodeSegment() {
  uint32_t size = codeBufferPtr - codeBuffer;
  AblAddr segment = ablMalloc(AblCodeHeap, size);
  if (segment == 0) Fatal(0, " ABL: Unable to AblCodeHeap->malloc code segment ");
  codeSegmentPtr = segment;
  codeSegmentLimit = segment + size;
  if (segment != codeSegmentLimit) {
    memcpy(&ablByte(segment), &ablByte(codeBuffer), size);
    codeBufferPtr = codeBuffer;
    codeSegmentPtr = segment + size;
    return segment;
  }
  codeBufferPtr = codeBuffer;
  return segment;
}

// ===== The run half.

int32_t codeToken = 0;       // 0x007c3e28
int32_t NumExecutions = 0;   // 0x007c3ed8
int32_t CallStackLevel = 0;  // 0x007c3e08
int32_t returnValue = 0;     // 0x007d6b44

// MCX.EXE 2.99.7.2601 @ 0x00623230 ?getCodeSymTableNodePtr@@YAPAU_SymTableNode@@XZ (getCodeSymTableNodePtr)
AblAddr getCodeSymTableNodePtr() {
  AblAddr nodePtr = static_cast<AblAddr>(ablGet32(codeSegmentPtr));
  codeSegmentPtr += 4;
  return nodePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00623250 ?getCodeStatementMarker@@YAJXZ (getCodeStatementMarker)
// The statement's file and line when the code has them (IncludeDebugInfo; the game's has not), else -1.
int32_t getCodeStatementMarker() {
  int32_t lineNum = -1;
  if (codeToken == TKN_STATEMENT_MARKER && IncludeDebugInfo) {
    FileNumber = ablByte(codeSegmentPtr);
    lineNum = ablGet32(codeSegmentPtr + 1);
    codeSegmentPtr += 5;
  }
  return lineNum;
}

// MCX.EXE 2.99.7.2601 @ 0x00623290 ?getCodeAddressMarker@@YAPADXZ (getCodeAddressMarker)
// The address a marker's offset leads to (fixupAddressMarker's): one before the place it names, so that the
// getCodeToken after it reads that place's token.
AblAddr getCodeAddressMarker() {
  AblAddr address = 0;
  if (codeToken == TKN_ADDRESS_MARKER) {
    address = codeSegmentPtr + static_cast<AblAddr>(ablGet32(codeSegmentPtr)) - 1;
    codeSegmentPtr += 4;
  }
  return address;
}

// MCX.EXE 2.99.7.2601 @ 0x006232c0 ?getCodeInteger@@YAJXZ (getCodeInteger)
int32_t getCodeInteger() {
  int32_t value = ablGet32(codeSegmentPtr);
  codeSegmentPtr += 4;
  return value;
}

// MCX.EXE 2.99.7.2601 @ 0x006232e0 ?getCodeAddress@@YAPADXZ (getCodeAddress)
AblAddr getCodeAddress() {
  AblAddr address = codeSegmentPtr + static_cast<AblAddr>(ablGet32(codeSegmentPtr)) - 1;
  codeSegmentPtr += 4;
  return address;
}

// MCX.EXE 2.99.7.2601 @ 0x00623300 ?pop@@YAXXZ (pop)
void pop() { tos -= 4; }

// MCX.EXE 2.99.7.2601 @ 0x00623310 ?getCodeToken@@YAXXZ (getCodeToken)
void getCodeToken() {
  codeToken = static_cast<int8_t>(ablByte(codeSegmentPtr));
  codeSegmentPtr++;
}

// The pushes check for 0xa000 bytes of stack, but the game's is system.cfg's 20479 (rounded down to 20476): a
// deeper stack runs on into the AblStackHeap blocks after it, which stays in the heap, as in the original. Past
// 0xa000, runtimeError(0); the item is still written. docs/abl.md, "The interpreter".
// MCX.EXE 2.99.7.2601 @ 0x00623330 ?pushInteger@@YAXJ@Z (pushInteger)
void pushInteger(int32_t value) {
  tos += 4;
  if (tos >= stack + 0xa000) runtimeError(0);
  ablPut32(tos, value);
}

// MCX.EXE 2.99.7.2601 @ 0x00623370 ?pushReal@@YAXM@Z (pushReal)
void pushReal(float value) {
  tos += 4;
  if (tos >= stack + 0xa000) runtimeError(0);
  ablPutReal(tos, value);
}

// MCX.EXE 2.99.7.2601 @ 0x006233b0 ?pushByte@@YAXD@Z (pushByte)
// Only the item's low byte is written: the other three keep what the stack held there.
void pushByte(char value) {
  tos += 4;
  if (tos >= stack + 0xa000) runtimeError(0);
  ablByte(tos) = static_cast<uint8_t>(value);
}

// MCX.EXE 2.99.7.2601 @ 0x006233f0 ?pushAddress@@YAXPAD@Z (pushAddress)
void pushAddress(AblAddr address) {
  tos += 4;
  if (tos >= stack + 0xa000) runtimeError(0);
  ablPut32(tos, static_cast<int32_t>(address));
}

// MCX.EXE 2.99.7.2601 @ 0x00623430 ?pushStackFrameHeader@@YAXJJ@Z (pushStackFrameHeader)
// The return value (0), the static link (the frame of the routine one level out: none for -1, the caller's for a
// routine one deeper, the caller's static link for one at the caller's level), the dynamic link (the caller's
// frame), and the return address (0, set by the caller).
void pushStackFrameHeader(int32_t oldLevel, int32_t newLevel) {
  pushInteger(0);
  AblAddr staticLink;
  if (newLevel == -1) {
    staticLink = 0;
  } else if (newLevel == oldLevel + 1) {
    staticLink = stackFrameBasePtr;
  } else if (newLevel == oldLevel) {
    staticLink = static_cast<AblAddr>(ablGet32(stackFrameBasePtr + 4));
  } else {
    runtimeError(2);
    ablExit(-2);
  }
  pushAddress(staticLink);
  pushAddress(stackFrameBasePtr);
  pushAddress(0);
}

// MCX.EXE 2.99.7.2601 @ 0x006234a0 ?allocLocal@@YAXPAU_Type@@@Z (allocLocal)
// A local's stack item: 0 for an integer, real, boolean, char or enumeration (a boolean's and char's only in the
// low byte), a fresh block of the array's size in AblStackHeap for an array.
void allocLocal(AblAddr typePtr) {
  if (typePtr == IntegerTypePtr) {
    pushInteger(0);
  } else if (typePtr == RealTypePtr) {
    pushReal(0.0f);
  } else if (typePtr == BooleanTypePtr || typePtr == CharTypePtr) {
    pushByte(0);
  } else if (typ(typePtr)->form == FRM_ENUM) {
    pushInteger(0);
  } else if (typ(typePtr)->form == FRM_ARRAY) {
    AblAddr array = ablMalloc(AblStackHeap, static_cast<uint32_t>(typ(typePtr)->size));
    if (array == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc local array ");
    pushAddress(array);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00623540 ?freeLocal@@YAXPAU_SymTableNode@@@Z (freeLocal)
// An array local's or value parameter's block back to AblStackHeap (a reference parameter's is the caller's).
void freeLocal(AblAddr idPtr) {
  SymTableNode* id = sym(idPtr);
  if (typ(id->typePtr)->form == FRM_ARRAY && id->defnKey != DFN_REFPARAM) {
    AblAddr item = stackFrameBasePtr + static_cast<AblAddr>(id->defn.data.offset * 4);
    if (id->defn.data.varType != VAR_TYPE_NORMAL || item == 0) {
      runtimeError(0);
      return;
    }
    ablFree(AblStackHeap, static_cast<AblAddr>(ablGet32(item)));
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00623590 ?routineEntry@@YAXPAU_SymTableNode@@@Z (routineEntry)
void routineEntry(AblAddr routineIdPtr) {
  if (debugger != nullptr) debugger->traceRoutineEntry(routineIdPtr);
  SymTableNode* routine = sym(routineIdPtr);
  codeSegmentPtr = routine->defn.routine.codeSegment;
  returnValue = 0;
  for (AblAddr local = routine->defn.routine.locals; local != 0; local = sym(local)->next)
    if (sym(local)->defn.data.varType == VAR_TYPE_NORMAL) allocLocal(sym(local)->typePtr);
}

// MCX.EXE 2.99.7.2601 @ 0x006235e0 ?routineExit@@YAXPAU_SymTableNode@@@Z (routineExit)
// The arrays freed, the caller's code and frame back; a function's return value stays on the stack.
void routineExit(AblAddr routineIdPtr) {
  if (debugger != nullptr) debugger->traceRoutineExit(routineIdPtr);
  SymTableNode* routine = sym(routineIdPtr);
  for (AblAddr param = routine->defn.routine.params; param != 0; param = sym(param)->next) freeLocal(param);
  for (AblAddr local = routine->defn.routine.locals; local != 0; local = sym(local)->next)
    if (sym(local)->defn.data.varType == VAR_TYPE_NORMAL) freeLocal(local);
  codeSegmentPtr = static_cast<AblAddr>(ablGet32(stackFrameBasePtr + 0xc));
  if (sym(routineIdPtr)->typePtr != 0)
    tos = stackFrameBasePtr;
  else
    tos = stackFrameBasePtr - 4;
  stackFrameBasePtr = static_cast<AblAddr>(ablGet32(stackFrameBasePtr + 8));
}

// MCX.EXE 2.99.7.2601 @ 0x00623670 ?execute@@YAXPAU_SymTableNode@@@Z (execute)
// Runs a routine's code (its frame pushed already). A module's first run calls its "init" function first.
void execute(AblAddr routineIdPtr) {
  AblAddr thisRoutineIdPtr = CurRoutineIdPtr;
  CurRoutineIdPtr = routineIdPtr;
  routineEntry(routineIdPtr);
  if (CallModuleInit) {
    CallModuleInit = 0;
    const ModuleEntry* e = ablPtr<ModuleEntry>(ModuleRegistry + sizeof(ModuleEntry) * ABLModule::at(CurModule)->handle);
    AblAddr initFunction = searchSymTable("init", sym(e->moduleIdPtr)->defn.routine.localSymTable);
    if (initFunction != 0) {
      execRoutineCall(initFunction);
      codeSegmentPtr--;
    }
  }
  getCodeToken();
  execStatement();
  ExitWithReturn = 0;
  ExitFromTacOrder = 0;
  routineExit(routineIdPtr);
  CurRoutineIdPtr = thisRoutineIdPtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00623710 ?executeChild@@YAXPAU_SymTableNode@@0PAUABLParam@@@Z (executeChild)
// One function of a module (an alarm's handler) called in the module's frame, after "init" on the first run;
// not again when it is "init". The parameter list is not used.
void executeChild(AblAddr routineIdPtr, AblAddr childRoutineIdPtr, AblAddr /*paramList*/) {
  AblAddr thisRoutineIdPtr = CurRoutineIdPtr;
  CurRoutineIdPtr = routineIdPtr;
  routineEntry(routineIdPtr);
  AblAddr initFunction = 0;
  if (CallModuleInit) {
    CallModuleInit = 0;
    initFunction = searchSymTable("init", sym(routineIdPtr)->defn.routine.localSymTable);
    if (initFunction != 0) {
      execRoutineCall(initFunction);
      codeSegmentPtr--;
    }
  }
  if (initFunction != childRoutineIdPtr) {
    execRoutineCall(childRoutineIdPtr);
    codeSegmentPtr--;
  }
  ExitWithReturn = 0;
  ExitFromTacOrder = 0;
  routineExit(routineIdPtr);
  CurRoutineIdPtr = thisRoutineIdPtr;
}
