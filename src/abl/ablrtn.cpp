// abl\Ablrtn: ABL's interface (init, preProcess, libraries, parameter lists) and the routines' parse (the
// original's L:\mcx\abl\Ablrtn.cpp). MC1-49 ports all but ABLi_execute (the run side, MC1-50). docs/abl.md.
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "abl/abldbug.h"
#include "abl/ablgen.h"

AblAddr CurModuleIdPtr = 0;   // 0x007d6a7c
AblAddr CurRoutineIdPtr = 0;  // 0x007d6a80

const TokenCodeType followHeaderList[] = {TKN_SEMICOLON, TKN_EOF, TKN_NONE};                          // 0x0078bc84
const TokenCodeType followModuleIdList[] = {TKN_LPAREN, TKN_COLON, TKN_SEMICOLON, TKN_EOF, TKN_NONE};    // 0x0078bc90
const TokenCodeType followFunctionIdList[] = {TKN_LPAREN, TKN_COLON, TKN_SEMICOLON, TKN_EOF, TKN_NONE};  // 0x0078bca4
const TokenCodeType followParamsList[] = {TKN_RPAREN, TKN_COMMA, TKN_EOF, TKN_NONE};                    // 0x0078bcb8
const TokenCodeType followParamList[] = {TKN_COMMA, TKN_RPAREN, TKN_NONE};                              // 0x0078bcc8
const TokenCodeType followModuleDeclsList[] = {TKN_SEMICOLON, TKN_CODE, TKN_EOF, TKN_NONE};             // 0x0078bcd4
const TokenCodeType followRoutineDeclsList[] = {TKN_SEMICOLON, TKN_CODE, TKN_EOF, TKN_NONE};            // 0x0078bce4
const TokenCodeType followDeclsList[] = {TKN_SEMICOLON, TKN_EOF, TKN_NONE};                             // 0x0078bcf4

namespace {
// After a header: ';', or error 20 when a declaration or statement follows without one.
void endHeader() {
  synchronize(followHeaderList, declarationStartList, statementStartList);
  if (curToken == TKN_SEMICOLON) {
    getToken();
  } else if (tokenIn(declarationStartList) || tokenIn(statementStartList)) {
    syntaxError(ABL_ERR_SYNTAX_MISSING_SEMICOLON);
  }
}

// A block's statements up to its end word (not past it), resynchronizing after each.
void blockStatements(TokenCodeType endToken) {
  if (curToken == endToken) return;
  do {
    statement();
    while (curToken == TKN_SEMICOLON) getToken();
    if (curToken == endToken) break;
    synchronize(statementStartList, nullptr, nullptr);
  } while (tokenIn(statementStartList));
}

ModuleEntry* entry(int32_t index) {
  return reinterpret_cast<ModuleEntry*>(ablAt(ModuleRegistry + sizeof(ModuleEntry) * index));
}

// A copy of a string in AblStackHeap (the registry's names).
AblAddr stackHeapString(const char* s) {
  AblAddr copy = ablMalloc(AblStackHeap, static_cast<uint32_t>(strlen(s) + 1));
  if (copy) memcpy(str(copy), s, strlen(s) + 1);
  return copy;
}

UserHeap* makeHeap(uint32_t size, const char* failure) {
  // (ABLi_init makes each with the C runtime's operator new; failing that the pointer is 0 and init crashes)
  UserHeap* heap = new UserHeap;
  if (heap->init(size, nullptr) != 0) {
    systemHeap->MemoryDump();
    ablPrintf("%s", failure);
    ablExit(0);
  }
  return heap;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00623f40 ?ABLi_init@@YAXKKKKKKKP6AXPAD@ZHHH@Z (ABLi_init)
// Every ABL global to its start, the three heaps, the code buffer, the static variables' sizes, the run-time
// stack, the standard routines, and the registries. The game passes system.cfg's sizes, no debug information, no
// debugger and no profile. docs/abl.md, "Starting ABL".
void ABLi_init(uint32_t symTableHeapSize, uint32_t stackHeapSize, uint32_t codeHeapSize, uint32_t stackSize,
               uint32_t maxCodeBufferSize, uint32_t maxModules, uint32_t maxStaticVariables,
               void (*debugPrintCallback)(char*), int debugInfo, int debugMode, int profile) {
  MaxWatchesPerModule = 0x14;
  MaxBreakPointsPerModule = 0x14;
  ABLenabled = 1;
  MaxBreaks = 0x32;
  MaxWatches = 0x32;
  debugger = nullptr;
  NumModules = 0;
  ModuleRegistry = 0;
  ModuleInstanceRegistry = 0;
  LibraryInstanceRegistry = 0;
  MaxModules = 0;
  MaxLibraries = 0;
  NumModulesRegistered = 0;
  NumModuleInstances = 0;
  CurModule = 0;
  errorCount = 0;
  codeBuffer = 0;
  codeBufferPtr = 0;
  codeSegmentPtr = 0;
  codeSegmentLimit = 0;
  statementStartPtr = 0;
  execStatementCount = 0;
  stack = 0;
  tos = 0;
  stackFrameBasePtr = 0;
  StaticDataPtr = 0;
  StaticVariablesSizes = 0;
  eternalOffset = 0;
  MaxStaticVariables = 0;
  NumStaticVariables = 0;
  CurModuleHandle = 0;
  CallModuleInit = 0;
  InOrdersBlock = 0;
  MaxLoopIterations = 100001;
  AssertEnabled = 0;
  PrintEnabled = 0;
  StringFunctionsEnabled = 1;
  IncludeDebugInfo = 1;
  ProfileABL = profile;
  Crunch = 1;
  AblSymTableHeap = nullptr;
  AblStackHeap = nullptr;
  AblCodeHeap = nullptr;
  level = 0;
  lineNumber = 0;
  FileNumber = 0;
  sourceFile = nullptr;
  printFlag = 1;
  blockFlag = 0;
  blockType = 0;
  CurModuleIdPtr = 0;
  CurRoutineIdPtr = 0;
  DumbGetCharOn = 0;
  NumOpenFiles = 0;
  NumSourceFiles = 0;
  bufferOffset = 0;
  bufferp = sourceBuffer;
  tokenp = tokenString;
  digitCount = 0;
  countError = 0;
  pageNumber = 0;
  lineCount = 0x32;
  IsUnitOrder = 0;
  TacOrderOrigin = 1;
  CurGroup = nullptr;
  CurObject = nullptr;
  CurObjectClass = 0;
  CurWarrior = nullptr;
  CurContact = nullptr;
  eofFlag = 0;
  ExitWithReturn = 0;
  ExitFromTacOrder = 0;
  dummyCount = 0;
  numLibrariesLoaded = 0;

  AblSymTableHeap = makeHeap(symTableHeapSize, "unable to create ABL symbol table heap\n");
  AblStackHeap = makeHeap(stackHeapSize, "unable to create ABL stack heap\n");
  AblCodeHeap = makeHeap(codeHeapSize, "unable to create ABL code heap\n");

  ablFillCharTable();  // (written out inline here in the original, the same table)

  MaxCodeBufferSize = static_cast<int32_t>(maxCodeBufferSize);
  codeBuffer = ablMalloc(AblCodeHeap, maxCodeBufferSize);
  if (codeBuffer == 0) Fatal(0, " ABL: Unable to AblCodeHeap->malloc preprocess code buffer ");
  NumStaticVariables = 0;
  MaxStaticVariables = static_cast<int32_t>(maxStaticVariables);
  StaticDataPtr = 0;
  StaticVariablesSizes = 0;
  if (static_cast<int32_t>(maxStaticVariables) > 0) {
    StaticVariablesSizes = ablMalloc(AblStackHeap, maxStaticVariables << 2);
    if (StaticVariablesSizes == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc StaticVariablesSizes ");
  }
  stack = ablMalloc(AblStackHeap, stackSize & 0xfffffffc);
  if (stack == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc stack ");
  initSymTable();
  initModuleRegistry(static_cast<int32_t>(maxModules));
  initLibraryRegistry(10);
  IncludeDebugInfo = debugInfo;
  if (debugMode != 0) {
    // The debugger (abldbug.h): the game passes 0, so it is never made. docs/abl.md, "The debugger".
    IncludeDebugInfo = 1;
    AblAddr d = Debugger::operator_new(0x30);
    debugger = d != 0 ? Debugger::at(d) : nullptr;
    if (debugger != nullptr)
      *debugger = Debugger{};
    else
      Fatal(0, " Unable to initialize ABL Debugger. ");
    // FIX (A): the original's init writes through the null debugger when Fatal returns. docs/fixes.md.
    if (debugger != nullptr) debugger->init(debugPrintCallback, 0);
  }
  if (ProfileABL != 0) ABL_OpenProfileLog();
}

// MCX.EXE 2.99.7.2601 @ 0x00624390 ?ABLi_preProcess@@YAJPADPAJ11H@Z (ABLi_preProcess)
// Compiles one module (or library: CurLibrary set) and registers it. Returns its registry index: an existing
// one's when the name (lowercased in place) is registered already, else the new one's, or openSourceFile's error.
// docs/abl.md, "Compiling a module".
int32_t ABLi_preProcess(char* sourceFileName, int32_t* numErrors, int32_t* numLinesProcessed,
                        int32_t* numFilesProcessed, int printLines) {
  for (int32_t i = 0; i < NumModulesRegistered; i++) {
    ablStrlwr(sourceFileName);
    if (strcmp(sourceFileName, str(entry(i)->fileName)) == 0) return i;
  }
  PrintEnabled = debugger != nullptr;
  level = 0;
  printFlag = printLines;
  lineNumber = 0;
  FileNumber = 0;
  StringFunctionsEnabled = 1;
  NumSourceFiles = 0;
  NumLibrariesUsed = 0;
  sourceFile = nullptr;
  blockFlag = 0;
  blockType = 0;
  bufferOffset = 0;
  bufferp = sourceBuffer;
  tokenp = tokenString;
  digitCount = 0;
  countError = 0;
  pageNumber = 0;
  errorCount = 0;
  execStatementCount = 0;
  eofFlag = 0;
  NumStaticVariables = 0;
  AssertEnabled = PrintEnabled;
  if (numErrors) *numErrors = 0;
  if (numLinesProcessed) *numLinesProcessed = 0;
  int32_t result = openSourceFile(sourceFileName);
  if (result != 0) return result;

  codeBufferPtr = codeBuffer;
  getToken();
  AblAddr moduleIdPtr = moduleHeader();
  CurModuleIdPtr = moduleIdPtr;
  CurRoutineIdPtr = moduleIdPtr;
  endHeader();
  declarations(moduleIdPtr, 1);
  synchronize(followModuleDeclsList, nullptr, nullptr);
  if (curToken != TKN_CODE) syntaxError(ABL_ERR_SYNTAX_MISSING_CODE);
  crunchToken();
  blockType = 0;
  blockFlag = 1;
  getToken();
  blockStatements(CurLibrary ? TKN_END_LIBRARY : TKN_END_MODULE);
  if (CurLibrary)
    ifTokenGetElseError(TKN_END_LIBRARY, ABL_ERR_SYNTAX_MISSING_END_LIBRARY);
  else
    ifTokenGetElseError(TKN_END_MODULE, ABL_ERR_SYNTAX_MISSING_END_MODULE);
  blockFlag = 0;
  AblAddr localSymTable = exitScope();
  sym(moduleIdPtr)->defn.routine.localSymTable = localSymTable;
  AblAddr codeSegment = createCodeSegment();
  sym(moduleIdPtr)->defn.routine.codeSegment = codeSegment;
  ifTokenGetElseError(TKN_PERIOD, ABL_ERR_SYNTAX_MISSING_PERIOD);
  // Anything after the '.' is error 66 (the runtime table's "Value out of range"), token by token.
  while (curToken != TKN_EOF) {
    syntaxError(0x42);
    getToken();
  }
  closeSourceFile();

  int32_t index = NumModulesRegistered;
  AblAddr fileName = ablMalloc(AblStackHeap, static_cast<uint32_t>(strlen(sourceFileName) + 1));
  entry(index)->fileName = fileName;
  if (fileName == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc module filename ");
  ablStrlwr(sourceFileName);
  memcpy(str(fileName), sourceFileName, strlen(sourceFileName) + 1);
  entry(index)->moduleIdPtr = moduleIdPtr;
  entry(index)->numSourceFiles = NumSourceFiles;
  AblAddr sourceFiles = ablMalloc(AblStackHeap, static_cast<uint32_t>(NumSourceFiles * 4));
  entry(index)->sourceFiles = sourceFiles;
  if (sourceFiles == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc sourceFiles ");
  for (int32_t i = 0; i < NumSourceFiles; i++) {
    // (a failed malloc here goes unchecked in the original: the copy writes to address 0)
    AblAddr name = stackHeapString(SourceFiles[i]);
    ablWord(entry(index)->sourceFiles + 4 * i) = static_cast<int32_t>(name);
  }
  if (NumLibrariesUsed > 0) {
    entry(index)->numLibrariesUsed = NumLibrariesUsed;
    AblAddr libraries = ablMalloc(AblStackHeap, static_cast<uint32_t>(NumLibrariesUsed << 2));
    entry(index)->librariesUsed = libraries;
    if (libraries == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc librariesUsed ");
    for (int32_t i = 0; i < NumLibrariesUsed; i++)
      ablWord(libraries + 4 * i) = static_cast<int32_t>(LibrariesUsed[i]);
  }
  ModuleEntry* e = entry(index);
  e->numStaticVars = NumStaticVariables;
  e->sizeStaticVars = 0;
  e->totalSizeStaticVars = 0;
  if (NumStaticVariables != 0) {
    AblAddr sizes = ablMalloc(AblStackHeap, static_cast<uint32_t>(NumStaticVariables << 2));
    entry(index)->sizeStaticVars = sizes;
    if (sizes == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc module sizeStaticVars ");
    for (int32_t i = 0; i < NumStaticVariables; i++) ablWord(sizes + 4 * i) = ablWord(StaticVariablesSizes + 4 * i);
    e = entry(index);
    e->totalSizeStaticVars = NumStaticVariables << 2;
    for (int32_t i = 0; i < e->numStaticVars; i++) e->totalSizeStaticVars += ablWord(e->sizeStaticVars + 4 * i);
  }
  e->numInstances = 0;
  NumModulesRegistered = index + 1;
  if (numLinesProcessed) *numLinesProcessed = lineNumber;
  if (numFilesProcessed) *numFilesProcessed = FileNumber;
  if (numErrors) *numErrors = errorCount;
  return index;
}

// MCX.EXE 2.99.7.2601 @ 0x00624aa0 ?ABLi_deleteModule@@YAJPAU_SymTableNode@@@Z (ABLi_deleteModule)
// Never called; preserved (does nothing in the original).
int32_t ABLi_deleteModule(AblAddr) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x00624ab0 ?ABLi_close@@YAXXZ (ABLi_close)
void ABLi_close() {
  destroyModuleRegistry();
  destroyLibraryRegistry();
  if (StaticVariablesSizes != 0) {
    ablFree(AblStackHeap, StaticVariablesSizes);
    StaticVariablesSizes = 0;
  }
  if (codeBuffer != 0) {
    ablFree(AblCodeHeap, codeBuffer);
    codeBuffer = 0;
  }
  if (stack != 0) {
    ablFree(AblStackHeap, stack);
    stack = 0;
  }
  if (debugger != nullptr) {
    debugger->destroy();
    Debugger::operator_delete(ablAddress(AblStackHeap, debugger));
    debugger = nullptr;
  }
  delete AblSymTableHeap;
  AblSymTableHeap = nullptr;
  delete AblStackHeap;
  AblStackHeap = nullptr;
  delete AblCodeHeap;
  AblCodeHeap = nullptr;
  ABL_CloseProfileLog();
  ABLenabled = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00624ba0 ?ABLi_loadLibrary@@YAJPADPAJ11H@Z (ABLi_loadLibrary)
// Compiles a library and makes its one instance (the missions load orders.abx and miscfunc.abx, their
// [ABLibraries], before their script). A library compiled before (preProcess returning an older index) is -1.
int32_t ABLi_loadLibrary(char* sourceFileName, int32_t* numErrors, int32_t* numLinesProcessed,
                         int32_t* numFilesProcessed, int printLines) {
  AblAddr library = ABLModule::create();
  if (library == 0) return -0x550fff5;
  CurLibrary = library;
  int32_t index = ABLi_preProcess(sourceFileName, numErrors, numLinesProcessed, numFilesProcessed, printLines);
  ABLModule* lib = ABLModule::at(library);
  if (index < NumModulesRegistered - 1) {
    lib->destroy();
    ABLModule::operator_delete(library);
    CurLibrary = 0;
    return -1;
  }
  int32_t err = lib->init(index);
  if (err != 0) Fatal(err, " Error Loading ABL Library ");  // Assert(err == 0, ...)
  lib->setName(sourceFileName);
  CurLibrary = 0;
  ablWord(LibraryInstanceRegistry + 4 * numLibrariesLoaded) = static_cast<int32_t>(library);
  numLibrariesLoaded++;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00624c80 ?ABLi_createParamList@@YAPAUABLParam@@J@Z (ABLi_createParamList)
// numParameters + 1 parameters of 12 bytes (type, integer, real), zeroed, in AblStackHeap.
AblAddr ABLi_createParamList(int32_t numParameters) {
  if (numParameters == 0) return 0;
  uint32_t words = static_cast<uint32_t>(numParameters) * 3 + 3;
  AblAddr paramList = ablMalloc(AblStackHeap, words * 4);
  if (paramList == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc paramList ");
  memset(ablAt(paramList), 0, (words & 0x3fffffff) * 4);
  return paramList;
}

// MCX.EXE 2.99.7.2601 @ 0x00624ce0 ?ABLi_setIntegerParam@@YAXPAUABLParam@@JJ@Z (ABLi_setIntegerParam)
void ABLi_setIntegerParam(AblAddr paramList, int32_t index, int32_t value) {
  if (paramList == 0) return;
  ablByte(paramList + 12 * index) = 1;
  ablWord(paramList + 12 * index + 4) = value;
}

// MCX.EXE 2.99.7.2601 @ 0x00624d00 ?ABLi_setRealParam@@YAXPAUABLParam@@JM@Z (ABLi_setRealParam)
void ABLi_setRealParam(AblAddr paramList, int32_t index, float value) {
  if (paramList == 0) return;
  ablByte(paramList + 12 * index) = 2;
  memcpy(&ablByte(paramList + 12 * index + 8), &value, 4);
}

// MCX.EXE 2.99.7.2601 @ 0x00624d20 ?ABLi_deleteParamList@@YAXPAUABLParam@@@Z (ABLi_deleteParamList)
void ABLi_deleteParamList(AblAddr paramList) {
  if (paramList != 0) ablFree(AblStackHeap, paramList);
}

// MCX.EXE 2.99.7.2601 @ 0x00624d40 ?ABLi_getModule@@YAPAVABLModule@@J@Z (ABLi_getModule)
AblAddr ABLi_getModule(int32_t id) {
  if (id >= 0 && id < NumModules) return static_cast<AblAddr>(ablWord(ModuleInstanceRegistry + 4 * id));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00624d70 ?ABLi_enabled@@YAHXZ (ABLi_enabled)
int ABLi_enabled() { return ABLenabled; }

// MCX.EXE 2.99.7.2601 @ 0x00624d80 ?moduleHeader@@YAPAU_SymTableNode@@XZ (moduleHeader)
// "module name" (or "library name"), entered in the module's table, then a new scope; optional parameters and
// ": type". A header with no name goes on with a null node (the original writes through it).
AblAddr moduleHeader() {
  AblAddr moduleIdPtr = 0;
  if (CurLibrary)
    ifTokenGetElseError(TKN_LIBRARY, ABL_ERR_SYNTAX_MISSING_LIBRARY);
  else
    ifTokenGetElseError(TKN_MODULE, ABL_ERR_SYNTAX_MISSING_MODULE);
  if (curToken == TKN_IDENTIFIER) {
    searchAndEnterLocalSymTable(moduleIdPtr);
    SymTableNode* m = sym(moduleIdPtr);
    m->defnKey = DFN_MODULE;
    m->defn.routine.key = RTN_DECLARED;
    m->defn.routine.paramCount = 0;
    m->defn.routine.totalParamSize = 0;
    m->defn.routine.totalLocalSize = 0;
    m->defn.routine.params = 0;
    m->defn.routine.locals = 0;
    m->defn.routine.localSymTable = 0;
    m->defn.routine.codeSegment = 0;
    m->library = CurLibrary;
    m->typePtr = kDummyType;
    m->labelIndex = 0;
    getToken();
  } else {
    syntaxError(ABL_ERR_SYNTAX_MISSING_IDENTIFIER);
  }
  synchronize(followModuleIdList, declarationStartList, statementStartList);
  enterScope(0);
  // FIX (A): from here the original writes through the node even when the header had no name (address 0 and
  // up); here those writes are skipped.
  if (curToken == TKN_LPAREN) {
    int32_t paramCount, totalParamSize;
    AblAddr params = formalParamList(&paramCount, &totalParamSize);
    if (moduleIdPtr) {
      sym(moduleIdPtr)->defn.routine.paramCount = paramCount;
      sym(moduleIdPtr)->defn.routine.totalParamSize = totalParamSize;
      sym(moduleIdPtr)->defn.routine.params = params;
    }
  }
  bool colon = curToken == TKN_COLON;
  if (moduleIdPtr) sym(moduleIdPtr)->typePtr = 0;
  if (colon) {
    getToken();
    if (curToken == TKN_IDENTIFIER) {
      AblAddr typeIdPtr = 0;
      searchAndFindAllSymTables(typeIdPtr);
      if (sym(typeIdPtr)->defnKey != DFN_TYPE) syntaxError(ABL_ERR_SYNTAX_INVALID_TYPE);
      if (moduleIdPtr) sym(moduleIdPtr)->typePtr = sym(typeIdPtr)->typePtr;
      getToken();
      return moduleIdPtr;
    }
    syntaxError(ABL_ERR_SYNTAX_MISSING_IDENTIFIER);
    if (moduleIdPtr) sym(moduleIdPtr)->typePtr = kDummyType;
  }
  return moduleIdPtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00624ef0 ?routine@@YAXXZ (routine)
// A function: its header, then "forward" (the last word read, checked before the next token is) or its
// declarations and code up to "endfunction".
void routine() {
  AblAddr routineIdPtr = functionHeader();
  AblAddr savedRoutineIdPtr = CurRoutineIdPtr;
  CurRoutineIdPtr = routineIdPtr;
  endHeader();
  // FIX (A): a function with no name leaves the node 0 here and the original writes at address 0x1c and up.
  if (strcmp(wordString, "forward") == 0) {
    getToken();
    if (routineIdPtr) sym(routineIdPtr)->defn.routine.key = RTN_FORWARD;
  } else {
    if (routineIdPtr) {
      sym(routineIdPtr)->defn.routine.key = RTN_DECLARED;
      sym(routineIdPtr)->defn.routine.locals = 0;
    }
    declarations(routineIdPtr, 0);
    synchronize(followRoutineDeclsList, nullptr, nullptr);
    if (curToken != TKN_CODE) syntaxError(ABL_ERR_SYNTAX_MISSING_CODE);
    crunchToken();
    blockType = 1;
    blockFlag = 1;
    getToken();
    blockStatements(TKN_END_FUNCTION);
    ifTokenGetElseError(TKN_END_FUNCTION, ABL_ERR_SYNTAX_MISSING_END_FUNCTION);
    blockFlag = 0;
    AblAddr codeSegment = createCodeSegment();
    if (routineIdPtr) sym(routineIdPtr)->defn.routine.codeSegment = codeSegment;
  }
  AblAddr localSymTable = exitScope();
  if (routineIdPtr) sym(routineIdPtr)->defn.routine.localSymTable = localSymTable;
  CurRoutineIdPtr = savedRoutineIdPtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00625080 ?functionHeader@@YAPAU_SymTableNode@@XZ (functionHeader)
// "function name(params): type". A name already forwarded takes the body; a forwarded function's header may not
// repeat its parameters or type (error 40). Any other name already in the table is error 14.
AblAddr functionHeader() {
  getToken();
  bool forwardFlag = false;
  AblAddr routineIdPtr = 0;
  if (curToken == TKN_IDENTIFIER) {
    searchLocalSymTable(routineIdPtr);
    if (routineIdPtr == 0) {
      enterLocalSymTable(routineIdPtr);
      SymTableNode* r = sym(routineIdPtr);
      r->defnKey = DFN_FUNCTION;
      r->defn.routine.key = RTN_DECLARED;
      r->defn.routine.paramCount = 0;
      r->defn.routine.totalParamSize = 0;
      r->defn.routine.totalLocalSize = 0;
      r->defn.routine.params = 0;
      r->defn.routine.locals = 0;
      r->defn.routine.localSymTable = 0;
      r->defn.routine.codeSegment = 0;
      r->library = CurLibrary;
      r->typePtr = kDummyType;
      r->labelIndex = 0;
    } else if (sym(routineIdPtr)->defnKey == DFN_FUNCTION && sym(routineIdPtr)->defn.routine.key == RTN_FORWARD) {
      forwardFlag = true;
    } else {
      syntaxError(ABL_ERR_SYNTAX_REDEFINED_IDENTIFIER);
    }
    getToken();
  }
  synchronize(followFunctionIdList, declarationStartList, statementStartList);
  enterScope(0);
  // FIX (A): as moduleHeader, the writes through a missing name's null node are skipped.
  if (curToken == TKN_LPAREN) {
    int32_t paramCount, totalParamSize;
    AblAddr params = formalParamList(&paramCount, &totalParamSize);
    if (forwardFlag) {
      syntaxError(ABL_ERR_SYNTAX_ALREADY_FORWARDED);
    } else if (routineIdPtr) {
      sym(routineIdPtr)->defn.routine.paramCount = paramCount;
      sym(routineIdPtr)->defn.routine.totalParamSize = totalParamSize;
      sym(routineIdPtr)->defn.routine.params = params;
    }
  } else if (!forwardFlag && routineIdPtr) {
    sym(routineIdPtr)->defn.routine.paramCount = 0;
    sym(routineIdPtr)->defn.routine.totalParamSize = 0;
    sym(routineIdPtr)->defn.routine.params = 0;
  }
  // (a forwarded function's type is cleared here and set again only by a repeated ": type", which is an error)
  if (routineIdPtr) sym(routineIdPtr)->typePtr = 0;
  if (curToken == TKN_COLON) {
    getToken();
    if (curToken == TKN_IDENTIFIER) {
      AblAddr typeIdPtr = 0;
      searchAndFindAllSymTables(typeIdPtr);
      if (sym(typeIdPtr)->defnKey != DFN_TYPE) syntaxError(ABL_ERR_SYNTAX_INVALID_TYPE);
      if (!forwardFlag && routineIdPtr) sym(routineIdPtr)->typePtr = sym(typeIdPtr)->typePtr;
      getToken();
    } else {
      syntaxError(ABL_ERR_SYNTAX_MISSING_IDENTIFIER);
      if (routineIdPtr) sym(routineIdPtr)->typePtr = kDummyType;
    }
    if (forwardFlag) syntaxError(ABL_ERR_SYNTAX_ALREADY_FORWARDED);
  }
  return routineIdPtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00625240 ?formalParamList@@YAPAU_SymTableNode@@PAJ0@Z (formalParamList)
// "(type name, ref type name)": each parameter a slot from 4 (after the frame's header). The size returned is
// the count (one slot each).
AblAddr formalParamList(int32_t* count, int32_t* totalSize) {
  AblAddr lastIdPtr = 0;
  AblAddr firstIdPtr = 0;
  int32_t paramCount = 0;
  int32_t paramOffset = 4;
  getToken();
  for (;;) {
    int32_t paramDefn;
    AblAddr paramType;
    if (curToken == TKN_IDENTIFIER || curToken == TKN_REF) {
      paramDefn = DFN_VALPARAM;
      bool haveType = true;
      if (curToken == TKN_REF) {
        paramDefn = DFN_REFPARAM;
        getToken();
        if (curToken != TKN_IDENTIFIER) {
          syntaxError(ABL_ERR_SYNTAX_MISSING_IDENTIFIER);
          paramType = kDummyType;
          haveType = false;
        }
      }
      if (haveType) {
        AblAddr typeIdPtr = 0;  // (left as it was before in the original: unset the first time)
        searchAndFindAllSymTables(typeIdPtr);
        if (sym(typeIdPtr)->defnKey != DFN_TYPE) syntaxError(ABL_ERR_SYNTAX_INVALID_TYPE);
        paramType = sym(typeIdPtr)->typePtr;
        getToken();
      }
    } else {
      ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
      *count = paramCount;
      *totalSize = paramOffset - 4;
      return firstIdPtr;
    }
    if (curToken == TKN_IDENTIFIER) {
      AblAddr paramIdPtr = 0;
      searchAndEnterLocalSymTable(paramIdPtr);
      SymTableNode* p = sym(paramIdPtr);
      p->defnKey = paramDefn;
      p->labelIndex = 0;
      p->typePtr = paramType;
      p->defn.data.offset = paramOffset++;
      paramCount++;
      if (firstIdPtr == 0) firstIdPtr = paramIdPtr;
      if (lastIdPtr != 0) sym(lastIdPtr)->next = paramIdPtr;
      lastIdPtr = paramIdPtr;
      getToken();
    } else {
      syntaxError(ABL_ERR_SYNTAX_MISSING_IDENTIFIER);
    }
    synchronize(followParamsList, nullptr, nullptr);
    ifTokenGet(TKN_COMMA);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00625370 ?routineCall@@YAPAU_Type@@PAU_SymTableNode@@H@Z (routineCall)
AblAddr routineCall(AblAddr routineIdPtr, int callFlag) {
  AblAddr savedRoutineIdPtr = CurRoutineIdPtr;
  AblAddr resultType;
  int32_t key = sym(routineIdPtr)->defn.routine.key;
  if (key != RTN_DECLARED && key != RTN_FORWARD && callFlag != 0)
    resultType = standardRoutineCall(routineIdPtr);
  else
    resultType = declaredRoutineCall(routineIdPtr, callFlag);
  CurRoutineIdPtr = savedRoutineIdPtr;
  return resultType;
}

// MCX.EXE 2.99.7.2601 @ 0x006253c0 ?declaredRoutineCall@@YAPAU_Type@@PAU_SymTableNode@@H@Z (declaredRoutineCall)
AblAddr declaredRoutineCall(AblAddr routineIdPtr, int callFlag) {
  actualParamList(routineIdPtr, callFlag);
  return sym(routineIdPtr)->typePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006253e0 ?actualParamList@@YAXPAU_SymTableNode@@H@Z (actualParamList)
// A call's arguments against the function's parameters: a value parameter takes any expression its type takes,
// a ref parameter a variable of its type exactly (error 41 for anything else). Too many or too few is error 42.
// Without callFlag (a variable followed by '(') the arguments are parsed and their count is not checked.
void actualParamList(AblAddr routineIdPtr, int callFlag) {
  AblAddr formalIdPtr = callFlag ? sym(routineIdPtr)->defn.routine.params : 0;
  int32_t formalDefn = callFlag;          // (the original's registers before the first parameter)
  AblAddr formalType = static_cast<AblAddr>(callFlag);
  if (curToken == TKN_LPAREN) {
    do {
      if (callFlag && formalIdPtr) {
        formalDefn = sym(formalIdPtr)->defnKey;
        formalType = sym(formalIdPtr)->typePtr;
      }
      getToken();
      if (formalIdPtr == 0 || formalDefn == DFN_VALPARAM || callFlag == 0) {
        AblAddr actualType = expression();
        if (callFlag) {
          if (formalIdPtr == 0) {
            syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
          } else {
            if (!isAssignTypeCompatible(formalType, actualType)) syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
            formalIdPtr = sym(formalIdPtr)->next;
          }
        }
      } else {
        if (curToken == TKN_IDENTIFIER) {
          AblAddr idPtr = routineIdPtr;  // (the original reuses its parameter for the search)
          searchAndFindAllSymTables(idPtr);
          if (formalType != variable(idPtr, USE_REFPARAM)) syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
        } else {
          expression();
          syntaxError(ABL_ERR_SYNTAX_INVALID_REF_PARAM);
        }
        formalIdPtr = sym(formalIdPtr)->next;
      }
      synchronize(followParamList, statementEndList, nullptr);
    } while (curToken == TKN_COMMA);
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
  }
  if (callFlag && formalIdPtr) syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00624900 ?ABLi_execute@@YAJPAU_SymTableNode@@0PAUABLParam@@PATStackItem@@@Z (ABLi_execute)
// Never called; preserved. A module run by its node with no ABLModule: no CurModule, static data or init call set
// up (they stay as the last run left them). The function node is not used.
int32_t ABLi_execute(AblAddr moduleIdPtr, AblAddr /*functionIdPtr*/, AblAddr paramList, int32_t* returnVal) {
  NumExecutions++;
  tos = stack + static_cast<AblAddr>(eternalOffset * 4);
  CurModuleIdPtr = 0;
  stackFrameBasePtr = tos + 4;
  CurRoutineIdPtr = 0;
  errorCount = 0;
  execStatementCount = 0;
  level = 1;
  CallStackLevel = 0;
  pushInteger(0);
  pushAddress(0);
  pushAddress(0);
  pushAddress(0);
  if (!ablPushParams(moduleIdPtr, paramList, " ABL: Unable to AblStackHeap->malloc module formal array param "))
    return 0;
  execute(moduleIdPtr);
  if (returnVal != nullptr) *returnVal = returnValue;
  return execStatementCount;
}
