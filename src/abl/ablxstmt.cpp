// abl\Ablxstmt: the interpreter's statements and routine calls (the original's L:\mcx\abl\Ablxstmt.cpp). MC1-50.
// docs/abl.md, "Running a module".
#include <cstdio>
#include <cstring>

#include "Lib/aError.h"
#include "abl/abldbug.h"
#include "abl/ablgen.h"

int32_t ProfileLogFunctionTimeLimit = 5;  // 0x0078b1a8

// MCX.EXE 2.99.7.2601 @ 0x006374c0 ?execStatement@@YAXXZ (execStatement)
// One statement. An orders block runs to its end (0x27, or 0x28 / 0x29 by whether a library was being compiled
// last: CurLibrary is the compiler's).
// With the debugger, it's told before each statement (its breakpoints, its step mode).
void execStatement() {
  if (codeToken == TKN_STATEMENT_MARKER) {
    execLineNumber = getCodeStatementMarker();
    execStatementCount++;
    statementStartPtr = codeSegmentPtr;
    if (debugger != nullptr) debugger->traceStatementExecution();
    getCodeToken();
  }
  int32_t wasInOrdersBlock = InOrdersBlock;
  switch (codeToken) {
  case TKN_IDENTIFIER: {
    AblAddr idPtr = getCodeSymTableNodePtr();
    if (sym(idPtr)->defnKey == DFN_FUNCTION) {
      if (execRoutineCall(idPtr) != 0) pop();
    } else {
      execAssignmentStatement(idPtr);
    }
    break;
  }
  case 0xe:
  case 0x23:
  case 0x37:
    break;
  case 0x1a: {
    InOrdersBlock = 0;
    getCodeToken();
    int32_t end = (CurLibrary != 0) + 0x28;
    while (codeToken != 0x27 && codeToken != end) execStatement();
    getCodeToken();
    InOrdersBlock = wasInOrdersBlock;
    break;
  }
  case 0x1d: execSwitchStatement(); break;
  case 0x2e: execForStatement(); break;
  case 0x30: execIfStatement(); break;
  case 0x34: execRepeatStatement(); break;
  case 0x3a: execWhileStatement(); break;
  default: runtimeError(3); break;
  }
  while (codeToken == 0xe) getCodeToken();
}

// MCX.EXE 2.99.7.2601 @ 0x00637650 ?execAssignmentStatement@@YAXPAU_SymTableNode@@@Z (execAssignmentStatement)
// target = expression: an integer into a real converted, an array copied whole (its type's size), a char's one
// byte, anything else the word.
// With the debugger, the store is traced (a watched variable's).
void execAssignmentStatement(AblAddr idPtr) {
  AblAddr targetType = execVariable(idPtr, USE_TARGET);
  AblAddr target = static_cast<AblAddr>(ablGet32(tos));
  pop();
  AblAddr targetBase = baseType(targetType);
  getCodeToken();
  AblAddr exprType = execExpression();
  if (targetType == RealTypePtr && baseType(exprType) == IntegerTypePtr) {
    ablPutReal(target, static_cast<float>(ablGet32(tos)));
  } else if (typ(targetType)->form == FRM_ARRAY) {
    uint32_t size = static_cast<uint32_t>(typ(targetType)->size);
    AblAddr src = static_cast<AblAddr>(ablGet32(tos));
    for (uint32_t i = 0; i < size; i++) ablByte(target + i) = ablByte(src + i);  // (rep movs, forward)
  } else if (targetBase == IntegerTypePtr || typ(targetType)->form == FRM_ENUM) {
    ablPut32(target, ablGet32(tos));
  } else if (targetBase == CharTypePtr) {
    ablByte(target) = ablByte(tos);
  } else {
    ablPut32(target, ablGet32(tos));
  }
  pop();
  if (debugger != nullptr) debugger->traceDataStore(idPtr, sym(idPtr)->typePtr, target, targetType);
}

// MCX.EXE 2.99.7.2601 @ 0x00637740 ?execRoutineCall@@YAPAU_Type@@PAU_SymTableNode@@@Z (execRoutineCall)
AblAddr execRoutineCall(AblAddr routineIdPtr) {
  if (sym(routineIdPtr)->defn.routine.key == 0) return execDeclaredRoutineCall(routineIdPtr);
  return execStandardRoutineCall(routineIdPtr);
}

// MCX.EXE 2.99.7.2601 @ 0x00637770 ?execDeclaredRoutineCall@@YAPAU_Type@@PAU_SymTableNode@@@Z (execDeclaredRoutineCall)
// A script's own function or procedure: its frame, its arguments, its code. One in a library other than the
// caller's runs with that library as the current module (its static data, its "init" on its first call).
// With a profile log open, a call over ProfileLogFunctionTimeLimit ms is written to it.
// With the debugger, it follows the module both ways.
AblAddr execDeclaredRoutineCall(AblAddr routineIdPtr) {
  AblAddr oldTos = tos;
  int32_t newLevel = sym(routineIdPtr)->level;
  CallStackLevel++;
  AblAddr newFrameBase = tos + 4;
  int32_t oldLevel = level;
  AblAddr library = sym(routineIdPtr)->library;
  bool otherLibrary = !(library == 0 || library == sym(CurRoutineIdPtr)->library);
  if (otherLibrary)
    pushStackFrameHeader(-1, -1);
  else
    pushStackFrameHeader(level, newLevel + 1);
  getCodeToken();
  if (codeToken == TKN_LPAREN) {
    execActualParams(routineIdPtr);
    getCodeToken();
  }
  stackFrameBasePtr = newFrameBase;
  level = newLevel + 1;
  ablPut32(oldTos + 0x10, static_cast<int32_t>(codeSegmentPtr - 1));
  AblAddr callerModule = 0;
  if (otherLibrary) {
    callerModule = CurModule;
    CurModuleHandle = ABLModule::at(library)->handle;
    CurModule = library;
    if (debugger != nullptr) debugger->setModule(CurModule);
    StaticDataPtr = ABLModule::at(CurModule)->staticData;
    int32_t wasCalled = ABLModule::at(CurModule)->initCalled;
    ABLModule::at(CurModule)->initCalled = 1;
    CallModuleInit = wasCalled == 0;
  }
  if (ProfileLog == nullptr) {
    execute(routineIdPtr);
  } else {
    uint32_t start = ablGameState.timeGetTime();
    execute(routineIdPtr);
    int32_t time = static_cast<int32_t>(ablGameState.timeGetTime() - start);
    if (ProfileLogFunctionTimeLimit < time) {
      // (the original's two 512-byte buffers; the indents and the name fit, to a call depth of about 480)
      char line[512];
      char entry[512];
      snprintf(line, sizeof(line), "[%08d] ", NumExecutions);
      for (int32_t i = CallStackLevel; i > 0; i--) strncat(line, " ", sizeof(line) - strlen(line) - 1);
      snprintf(entry, sizeof(entry), "%s [%d]", str(sym(routineIdPtr)->name), time);
      strncat(line, entry, sizeof(line) - strlen(line) - 1);
      ABL_AddToProfileLog(line);
    }
  }
  if (otherLibrary) {
    CurModuleHandle = ABLModule::at(callerModule)->handle;
    CurModule = callerModule;
    if (debugger != nullptr) debugger->setModule(callerModule);
    StaticDataPtr = ABLModule::at(CurModule)->staticData;
  }
  level = oldLevel;
  getCodeToken();
  CallStackLevel--;
  return sym(routineIdPtr)->typePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006379c0 ?setOpenArray@@YAXPAU_Type@@J@Z (setOpenArray)
// Never called; preserved. An open array's type given a size: the innermost dimension's count from it.
void setOpenArray(AblAddr typePtr, int32_t size) {
  int32_t oldSize = typ(typePtr)->size;
  typ(typePtr)->size = size;
  AblAddr element = typ(typePtr)->info.array.elementTypePtr;
  if (typ(element)->form == FRM_ARRAY) {
    AblAddr inner;
    do {
      inner = element;
      element = typ(inner)->info.array.elementTypePtr;
    } while (typ(element)->form == FRM_ARRAY);
    typ(inner)->info.array.elementCount = size / oldSize;
    return;
  }
  typ(typePtr)->info.array.elementCount = size / oldSize;
}

// MCX.EXE 2.99.7.2601 @ 0x00637a00 ?execActualParams@@YAXPAU_SymTableNode@@@Z (execActualParams)
// The arguments pushed: a value parameter's expression (an integer for a real converted; an array copied into a
// fresh AblStackHeap block, freed by routineExit), a reference parameter's variable's address.
void execActualParams(AblAddr routineIdPtr) {
  for (AblAddr formal = sym(routineIdPtr)->defn.routine.params; formal != 0; formal = sym(formal)->next) {
    AblAddr formalType = sym(formal)->typePtr;
    getCodeToken();
    if (sym(formal)->defnKey == DFN_VALPARAM) {
      AblAddr t = execExpression();
      if (formalType == RealTypePtr && baseType(t) == IntegerTypePtr)
        ablPutReal(tos, static_cast<float>(ablGet32(tos)));
      if (typ(formalType)->form == FRM_ARRAY) {
        uint32_t size = static_cast<uint32_t>(typ(formalType)->size);
        AblAddr src = static_cast<AblAddr>(ablGet32(tos));
        AblAddr dest = ablMalloc(AblStackHeap, size);
        if (dest == 0) {
          char message[256];
          snprintf(message, sizeof(message),
                   " ABL: Unable to AblStackHeap->malloc actual array param in module %s)",
                   ABLModule::at(CurModule)->name);
          Fatal(0, message);
        }
        for (uint32_t i = 0; i < size; i++) ablByte(dest + i) = ablByte(src + i);
        ablPut32(tos, static_cast<int32_t>(dest));
      }
    } else {
      execVariable(getCodeSymTableNodePtr(), USE_REFPARAM);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00637af0 ?execSwitchStatement@@YAXXZ (execSwitchStatement)
// The value (an integer's or enumeration's word, else its byte) looked up in the case table (count, then value
// and address pairs); none matching skips the switch.
void execSwitchStatement() {
  getCodeToken();
  AblAddr caseTable = getCodeAddressMarker();
  getCodeToken();
  AblAddr t = execExpression();
  uint32_t value;
  if (t == IntegerTypePtr || typ(t)->form == FRM_ENUM)
    value = static_cast<uint32_t>(ablGet32(tos));
  else
    value = ablByte(tos);
  pop();
  codeSegmentPtr = caseTable;
  getCodeToken();
  int32_t count = getCodeInteger();
  AblAddr branch = 0;
  int32_t left;
  for (;;) {
    left = count - 1;
    if (count == 0) break;
    uint32_t caseValue = static_cast<uint32_t>(getCodeInteger());
    branch = getCodeAddress();
    count = left;
    if (caseValue == value) break;
  }
  if (left < 0) {
    getCodeToken();
    getCodeToken();
    return;
  }
  codeSegmentPtr = branch;
  getCodeToken();
  while (codeToken != 0x2c) {
    execStatement();
    if (ExitWithReturn != 0) return;
  }
  getCodeToken();
  getCodeToken();
  codeSegmentPtr = getCodeAddressMarker();
  getCodeToken();
}

// MCX.EXE 2.99.7.2601 @ 0x00637bd0 ?execForStatement@@YAXXZ (execForStatement)
// for v = a to (or downto) b: v set each pass (a char's byte); the bounds compared signed. A loop's
// MaxLoopIterations-th pass is runtime error 1.
void execForStatement() {
  getCodeToken();
  AblAddr loopEnd = getCodeAddressMarker();
  getCodeToken();
  AblAddr controlType = execVariable(getCodeSymTableNodePtr(), USE_TARGET);
  AblAddr control = static_cast<AblAddr>(ablGet32(tos));
  pop();
  getCodeToken();
  execExpression();
  uint32_t value = controlType == IntegerTypePtr ? static_cast<uint32_t>(ablGet32(tos)) : ablByte(tos);
  pop();
  bool down = codeToken != 0x36;
  getCodeToken();
  execExpression();
  uint32_t last = controlType == IntegerTypePtr ? static_cast<uint32_t>(ablGet32(tos)) : ablByte(tos);
  pop();
  AblAddr body = codeSegmentPtr;
  int32_t passes = 0;
  for (;;) {
    if (down ? static_cast<int32_t>(value) < static_cast<int32_t>(last)
             : static_cast<int32_t>(last) < static_cast<int32_t>(value))
      break;
    codeSegmentPtr = body;
    if (controlType == IntegerTypePtr)
      ablPut32(control, static_cast<int32_t>(value));
    else
      ablByte(control) = static_cast<uint8_t>(value);
    getCodeToken();
    while (codeToken != 0x26) {
      execStatement();
      if (ExitWithReturn != 0) return;
    }
    passes++;
    if (passes == MaxLoopIterations) runtimeError(1);
    value = down ? value - 1 : value + 1;
  }
  codeSegmentPtr = loopEnd;
  getCodeToken();
}

// MCX.EXE 2.99.7.2601 @ 0x00637d90 ?execIfStatement@@YAXXZ (execIfStatement)
// The then part runs only when the condition is exactly 1 (a number other than 0 or 1 runs the else part).
void execIfStatement() {
  getCodeToken();
  AblAddr elseAddress = getCodeAddressMarker();
  getCodeToken();
  execExpression();
  int32_t condition = ablGet32(tos);
  pop();
  if (condition == 1) {
    getCodeToken();
    while (codeToken != 0x24) {
      if (codeToken == 0x23) {
        getCodeToken();
        codeSegmentPtr = getCodeAddressMarker();
        getCodeToken();
        break;
      }
      execStatement();
      if (ExitWithReturn != 0) return;
    }
  } else {
    codeSegmentPtr = elseAddress;
    getCodeToken();
    if (codeToken == 0x23) {
      getCodeToken();
      getCodeAddressMarker();
      getCodeToken();
      while (codeToken != 0x24) {
        execStatement();
        if (ExitWithReturn != 0) return;
      }
    }
  }
  getCodeToken();
}

// MCX.EXE 2.99.7.2601 @ 0x00637e80 ?execRepeatStatement@@YAXXZ (execRepeatStatement)
// repeat ... until c: again while c is 0.
void execRepeatStatement() {
  AblAddr body = codeSegmentPtr;
  int32_t passes = 0;
  do {
    getCodeToken();
    while (codeToken != 0x37) {
      execStatement();
      if (ExitWithReturn != 0) return;
    }
    passes++;
    if (passes == MaxLoopIterations) runtimeError(1);
    getCodeToken();
    execExpression();
    if (ablGet32(tos) == 0) codeSegmentPtr = body;
    pop();
  } while (codeSegmentPtr == body);
}

// MCX.EXE 2.99.7.2601 @ 0x00637f00 ?execWhileStatement@@YAXXZ (execWhileStatement)
// while c do ...: again until c is 0.
void execWhileStatement() {
  getCodeToken();
  AblAddr loopEnd = getCodeAddressMarker();
  AblAddr test = codeSegmentPtr;
  int32_t passes = 0;
  for (;;) {
    getCodeToken();
    execExpression();
    bool done = ablGet32(tos) == 0;
    if (done) codeSegmentPtr = loopEnd;
    pop();
    if (done) break;
    getCodeToken();
    while (codeToken != 0x25) {
      execStatement();
      if (ExitWithReturn != 0) return;
    }
    passes++;
    codeSegmentPtr = test;
    if (passes == MaxLoopIterations) runtimeError(1);
  }
  getCodeToken();
}
