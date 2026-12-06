// abl\Abldecl: the declarations, constants, types and variables (the original's L:\mcx\abl\Abldecl.cpp). MC1-49.
// docs/abl.md, "Declarations".
#include <cstring>

#include "Lib/aError.h"
#include "abl/ablgen.h"

const TokenCodeType followRoutineList[] = {TKN_SEMICOLON, TKN_EOF, TKN_NONE};                 // 0x0078afd8
const TokenCodeType followDeclarationList[] = {TKN_SEMICOLON, TKN_IDENTIFIER, TKN_EOF, TKN_NONE};  // 0x0078afe4
const TokenCodeType followVariablesList[] = {TKN_SEMICOLON, TKN_IDENTIFIER, TKN_EOF, TKN_NONE};    // 0x0078aff4
const TokenCodeType followVarBlockList[] = {TKN_FUNCTION, TKN_CODE, TKN_EOF, TKN_NONE};        // 0x0078b004
const TokenCodeType followDimensionList[] = {TKN_COMMA, TKN_RBRACKET, TKN_EOF, TKN_NONE};      // 0x0078b014
const TokenCodeType indexTypeStartList[] = {TKN_IDENTIFIER, TKN_NUMBER, TKN_NONE};             // 0x0078b024
const TokenCodeType followIndexesList[] = {TKN_OF,   TKN_IDENTIFIER, TKN_LPAREN,    TKN_PLUS, TKN_MINUS,
                                           TKN_NUMBER, TKN_SEMICOLON, TKN_EOF, TKN_NONE};  // 0x0078b030

// MCX.EXE 2.99.7.2601 @ 0x00621170 ?ifTokenGet@@YAXW4TokenCodeType@@@Z (ifTokenGet)
void ifTokenGet(TokenCodeType tokenCode) {
  if (curToken == tokenCode) getToken();
}

// MCX.EXE 2.99.7.2601 @ 0x00621190 ?ifTokenGetElseError@@YAXW4TokenCodeType@@W4SyntaxErrorType@@@Z (ifTokenGetElseError)
void ifTokenGetElseError(TokenCodeType tokenCode, SyntaxErrorType errCode) {
  if (curToken == tokenCode) {
    getToken();
    return;
  }
  syntaxError(errCode);
}

namespace {
int32_t negate(int32_t v) { return static_cast<int32_t>(0u - static_cast<uint32_t>(v)); }

void endDefinition() {
  if (curToken == TKN_SEMICOLON) {
    getToken();
  } else if (tokenIn(declarationStartList) || tokenIn(statementStartList)) {
    syntaxError(ABL_ERR_SYNTAX_MISSING_SEMICOLON);
  }
}
}

// MCX.EXE 2.99.7.2601 @ 0x006211c0 ?declarations@@YAXPAU_SymTableNode@@H@Z (declarations)
void declarations(AblAddr routineIdPtr, int allowFunctions) {
  if (curToken == TKN_CONST) {
    getToken();
    constDefinitions();
  }
  if (curToken == TKN_TYPE) {
    getToken();
    typeDefinitions();
  }
  if (curToken == TKN_VAR) {
    getToken();
    varDeclarations(routineIdPtr);
  }
  if (!allowFunctions) {
    if (curToken == TKN_FUNCTION) syntaxError(ABL_ERR_SYNTAX_NO_FUNCTION_NESTING);
    return;
  }
  while (curToken == TKN_FUNCTION) {
    routine();
    synchronize(followRoutineList, declarationStartList, statementStartList);
    endDefinition();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00621290 ?constDefinitions@@YAXXZ (constDefinitions)
void constDefinitions() {
  AblAddr constantIdPtr = 0;
  while (curToken == TKN_IDENTIFIER) {
    searchAndEnterLocalSymTable(constantIdPtr);
    sym(constantIdPtr)->defnKey = DFN_CONST;
    sym(constantIdPtr)->library = CurLibrary;
    getToken();
    ifTokenGetElseError(TKN_EQUAL, ABL_ERR_SYNTAX_MISSING_EQUAL);
    doConst(constantIdPtr);
    synchronize(followDeclarationList, declarationStartList, statementStartList);
    endDefinition();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00621340 ?makeStringType@@YAPAU_Type@@J@Z (makeStringType)
AblAddr makeStringType(int32_t length) {
  AblAddr stringTypePtr = createType();
  if (stringTypePtr == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc stringType ");
  Type* t = typ(stringTypePtr);
  t->size = length;
  t->form = FRM_ARRAY;
  t->info.array.elementCount = length + 1;
  t->typeIdPtr = 0;
  t->info.array.indexTypePtr = IntegerTypePtr;
  t->info.array.elementTypePtr = CharTypePtr;
  return stringTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00621390 ?doConst@@YAXPAU_SymTableNode@@@Z (doConst)
void doConst(AblAddr constantIdPtr) {
  SymTableNode* c = sym(constantIdPtr);
  TokenCodeType sign = TKN_PLUS;
  bool sawSign = false;
  if (curToken == TKN_PLUS || curToken == TKN_MINUS) {
    sign = curToken;
    sawSign = true;
    getToken();
  }
  if (curToken == TKN_NUMBER) {
    if (curLiteral.type == LIT_INTEGER) {
      c->defn.constant.integer = sign == TKN_PLUS ? curLiteral.integer : negate(curLiteral.integer);
      c->typePtr = setType(IntegerTypePtr);
    } else {
      c->defn.constant.real = sign == TKN_PLUS ? curLiteral.real : -curLiteral.real;
      c->typePtr = setType(RealTypePtr);
    }
  } else if (curToken == TKN_IDENTIFIER) {
    AblAddr idPtr = 0;
    searchAllSymTables(idPtr);
    if (idPtr == 0) {
      syntaxError(ABL_ERR_SYNTAX_UNDEFINED_IDENTIFIER);
    } else if (sym(idPtr)->defnKey != DFN_CONST) {
      syntaxError(ABL_ERR_SYNTAX_NOT_A_CONSTANT_IDENTIFIER);
    } else {
      SymTableNode* id = sym(idPtr);
      AblAddr idType = id->typePtr;
      if (idType == IntegerTypePtr) {
        c->defn.constant.integer = sign == TKN_PLUS ? id->defn.constant.integer : negate(id->defn.constant.integer);
        c->typePtr = setType(IntegerTypePtr);
      } else if (idType == CharTypePtr) {
        if (sawSign) syntaxError(ABL_ERR_SYNTAX_INVALID_CONSTANT);
        c->defn.constant.character = id->defn.constant.character;
        c->typePtr = setType(CharTypePtr);
      } else if (idType == RealTypePtr) {
        c->defn.constant.real = sign == TKN_PLUS ? id->defn.constant.real : -id->defn.constant.real;
        c->typePtr = setType(RealTypePtr);
      } else if (typ(idType)->form == FRM_ENUM || typ(idType)->form == FRM_ARRAY) {
        if (sawSign) syntaxError(ABL_ERR_SYNTAX_INVALID_CONSTANT);
        c->defn.constant.integer = id->defn.constant.integer;
        c->typePtr = setType(id->typePtr);
      } else {
        c->typePtr = 0;
        syntaxError(ABL_ERR_SYNTAX_INVALID_CONSTANT);
      }
    }
  } else if (curToken == TKN_STRING) {
    if (sawSign) syntaxError(ABL_ERR_SYNTAX_INVALID_CONSTANT);
    size_t length = strlen(curLiteral.string);
    if (length == 1) {
      c->defn.constant.character = curLiteral.string[0];
      c->typePtr = setType(CharTypePtr);
    } else {
      AblAddr copy = ablMalloc(AblSymTableHeap, static_cast<uint32_t>(length + 1));
      c = sym(constantIdPtr);
      c->defn.constant.stringPtr = copy;
      if (copy == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc array string constant ");
      memcpy(str(copy), curLiteral.string, length + 1);
      c->typePtr = makeStringType(static_cast<int32_t>(length));
    }
  } else {
    c->typePtr = 0;
    syntaxError(ABL_ERR_SYNTAX_INVALID_CONSTANT);
  }
  getToken();
}

// MCX.EXE 2.99.7.2601 @ 0x006216e0 ?typeDefinitions@@YAXXZ (typeDefinitions)
void typeDefinitions() {
  AblAddr typeIdPtr = 0;
  while (curToken == TKN_IDENTIFIER) {
    searchAndEnterLocalSymTable(typeIdPtr);
    sym(typeIdPtr)->defnKey = DFN_TYPE;
    sym(typeIdPtr)->library = CurLibrary;
    getToken();
    ifTokenGetElseError(TKN_EQUAL, ABL_ERR_SYNTAX_MISSING_EQUAL);
    sym(typeIdPtr)->typePtr = doType();
    // FIX (A): doType's null (an error) is not looked at in the original, which reads at address 0x0c.
    AblAddr t = sym(typeIdPtr)->typePtr;
    if (t && typ(t)->typeIdPtr == 0) typ(t)->typeIdPtr = typeIdPtr;
    synchronize(followDeclarationList, declarationStartList, statementStartList);
    endDefinition();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006217a0 ?doType@@YAPAU_Type@@XZ (doType)
AblAddr doType() {
  switch (curToken) {
    case TKN_IDENTIFIER:
      break;
    case TKN_NUMBER:
    case TKN_STRING:
    case TKN_MINUS:
    case TKN_PLUS:
      ablExit(0x29a);
    case TKN_LPAREN:
      return enumerationType();
    default:
      syntaxError(ABL_ERR_SYNTAX_INVALID_TYPE);
      return 0;
  }
  AblAddr idPtr = 0;
  searchAllSymTables(idPtr);
  if (idPtr == 0) {
    syntaxError(ABL_ERR_SYNTAX_UNDEFINED_IDENTIFIER);
    return 0;
  }
  if (sym(idPtr)->defnKey != DFN_TYPE) {
    syntaxError(ABL_ERR_SYNTAX_NOT_A_TYPE_IDENTIFIER);
    return 0;
  }
  AblAddr elementTypePtr = setType(identifierType(idPtr));
  if (curToken != TKN_LBRACKET) return elementTypePtr;
  AblAddr arrayTypePtr = createType();
  if (arrayTypePtr == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc array type ");
  AblAddr typePtr = arrayTypePtr;
  do {
    getToken();
    bool bad = false;
    SyntaxErrorType error = ABL_ERR_SYNTAX_INVALID_INDEX_TYPE;
    if (!tokenIn(indexTypeStartList)) {
      bad = true;
    } else {
      Type* t = typ(typePtr);
      t->form = FRM_ARRAY;
      t->size = 0;
      t->typeIdPtr = 0;
      AblAddr indexType = setType(IntegerTypePtr);
      typ(typePtr)->info.array.indexTypePtr = indexType;
      if (curToken == TKN_IDENTIFIER) {
        AblAddr constIdPtr = 0;
        searchAllSymTables(constIdPtr);
        if (constIdPtr == 0) {
          syntaxError(ABL_ERR_SYNTAX_UNDEFINED_IDENTIFIER);
        } else if (sym(constIdPtr)->defnKey != DFN_CONST || sym(constIdPtr)->typePtr != IntegerTypePtr) {
          bad = true;
        } else {
          typ(typePtr)->info.array.elementCount = sym(constIdPtr)->defn.constant.integer;
        }
      } else if (curToken != TKN_NUMBER || curLiteral.type != LIT_INTEGER) {
        bad = true;
      } else {
        typ(typePtr)->info.array.elementCount = curLiteral.integer;
      }
    }
    if (bad) {
      Type* t = typ(typePtr);
      t->form = FRM_NONE;
      t->size = 0;
      t->typeIdPtr = 0;
      t->info.array.indexTypePtr = 0;
      syntaxError(error);
    }
    getToken();
    synchronize(followDimensionList, nullptr, nullptr);
    if (curToken != TKN_COMMA) break;
    AblAddr next = createType();
    typ(typePtr)->info.array.elementTypePtr = next;
    typePtr = next;
    if (typePtr == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc array element Type ");
  } while (curToken == TKN_COMMA);
  ifTokenGetElseError(TKN_RBRACKET, ABL_ERR_SYNTAX_MISSING_RBRACKET);
  typ(typePtr)->info.array.elementTypePtr = elementTypePtr;
  typ(arrayTypePtr)->size = arraySize(arrayTypePtr);
  return arrayTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00621990 ?identifierType@@YAPAU_Type@@PAU_SymTableNode@@@Z (identifierType)
AblAddr identifierType(AblAddr idPtr) {
  getToken();
  return sym(idPtr)->typePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006219a0 ?enumerationType@@YAPAU_Type@@XZ (enumerationType)
AblAddr enumerationType() {
  AblAddr constantIdPtr = 0;
  AblAddr newTypePtr = createType();
  if (newTypePtr == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc enumeration type ");
  int32_t constantValue = -1;
  Type* t = typ(newTypePtr);
  t->form = FRM_ENUM;
  t->size = 4;
  t->typeIdPtr = 0;
  getToken();
  AblAddr lastIdPtr = 0;
  while (curToken == TKN_IDENTIFIER) {
    searchAndEnterLocalSymTable(constantIdPtr);
    SymTableNode* c = sym(constantIdPtr);
    c->defnKey = DFN_CONST;
    c->defn.constant.integer = ++constantValue;
    c->typePtr = newTypePtr;
    c->library = CurLibrary;
    if (lastIdPtr == 0) {
      typ(newTypePtr)->info.enumeration.constIdPtr = constantIdPtr;
    } else {
      sym(lastIdPtr)->next = constantIdPtr;
    }
    getToken();
    ifTokenGet(TKN_COMMA);
    lastIdPtr = constantIdPtr;
  }
  ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
  typ(newTypePtr)->info.enumeration.max = constantValue;
  return newTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00621a70 ?subrangeType@@YAPAU_Type@@XZ (subrangeType)
AblAddr subrangeType() { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x00621a80 ?getSubrangeLimit@@YAXPAU_SymTableNode@@PAJPAPAU_Type@@@Z (getSubrangeLimit)
void getSubrangeLimit(AblAddr, int32_t*, AblAddr*) {}

// MCX.EXE 2.99.7.2601 @ 0x00621a90 ?arraySize@@YAJPAU_Type@@@Z (arraySize)
int32_t arraySize(AblAddr typePtr) {
  AblAddr elementType = typ(typePtr)->info.array.elementTypePtr;
  if (typ(elementType)->size == 0) {
    int32_t size = arraySize(elementType);
    typ(elementType)->size = size;
  }
  Type* t = typ(typePtr);
  if (t->info.array.elementCount == -1) return t->size = typ(elementType)->size;
  return t->size = typ(elementType)->size * t->info.array.elementCount;
}

// MCX.EXE 2.99.7.2601 @ 0x00621ad0 ?varDeclarations@@YAXPAU_SymTableNode@@@Z (varDeclarations)
void varDeclarations(AblAddr routineIdPtr) {
  varOrFieldDeclarations(routineIdPtr, 0, sym(routineIdPtr)->defn.routine.paramCount + 4);
}

// MCX.EXE 2.99.7.2601 @ 0x00621af0 ?varOrFieldDeclarations@@YAXPAU_SymTableNode@@PAU_Type@@J@Z (varOrFieldDeclarations)
void varOrFieldDeclarations(AblAddr routineIdPtr, AblAddr /*recordTypePtr*/, int32_t offset) {
  bool varFlag = routineIdPtr != 0;
  AblAddr idPtr = 0;
  AblAddr prevIdPtr = 0;
  AblAddr prevLastIdPtr = 0;
  int32_t totalSize = 0;
  TokenCodeType token = curToken;
  for (;;) {
    if (token != TKN_IDENTIFIER && token != TKN_ETERNAL && token != TKN_STATIC) {
      synchronize(followVarBlockList, nullptr, nullptr);
      if (varFlag) sym(routineIdPtr)->defn.routine.totalLocalSize = totalSize;
      return;
    }
    int32_t varType = VAR_TYPE_NORMAL;
    if (token == TKN_ETERNAL || token == TKN_STATIC) {
      varType = token == TKN_ETERNAL ? VAR_TYPE_ETERNAL : VAR_TYPE_STATIC;
      getToken();
      if (curToken != TKN_IDENTIFIER) syntaxError(ABL_ERR_SYNTAX_MISSING_IDENTIFIER);
    }
    AblAddr firstIdPtr = 0;
    AblAddr typePtr = doType();
    token = curToken;
    // FIX (A): doType's null (after an error) is read through in the original (address 8); here the size is 0.
    int32_t size = 0;
    if (typePtr) {
      size = typ(typePtr)->size;
      typ(typePtr)->numInstances--;
    }
    int32_t savedLevel = level;
    while (token == TKN_IDENTIFIER) {
      if (varFlag) {
        if (varType == VAR_TYPE_ETERNAL) {
          level = 0;
          searchAndEnterThisTable(idPtr, SymTableDisplay[0]);
          level = savedLevel;
        } else {
          searchAndEnterLocalSymTable(idPtr);
        }
        sym(idPtr)->library = CurLibrary;
        sym(idPtr)->defnKey = DFN_VAR;
      } else {
        syntaxError(ABL_ERR_SYNTAX_NO_RECORD_TYPES);
      }
      sym(idPtr)->labelIndex = 0;
      if (firstIdPtr == 0) {
        firstIdPtr = idPtr;
        if (varFlag && varType != VAR_TYPE_ETERNAL && sym(routineIdPtr)->defn.routine.locals == 0)
          sym(routineIdPtr)->defn.routine.locals = idPtr;
      } else {
        sym(prevIdPtr)->next = idPtr;
      }
      getToken();
      ifTokenGet(TKN_COMMA);
      token = curToken;
      savedLevel = level;
      prevIdPtr = idPtr;
    }
    level = savedLevel;
    for (idPtr = firstIdPtr; idPtr != 0; idPtr = sym(idPtr)->next) {
      sym(idPtr)->typePtr = setType(typePtr);
      SymTableNode* id = sym(idPtr);
      if (varFlag) {
        id->defn.data.varType = varType;
        if (varType == VAR_TYPE_NORMAL) {
          totalSize += size;
          id->defn.data.offset = offset++;
        } else if (varType == VAR_TYPE_STATIC) {
          if (NumStaticVariables == MaxStaticVariables) syntaxError(ABL_ERR_SYNTAX_TOO_MANY_STATIC_VARS);
          id->defn.data.offset = NumStaticVariables;
          ablWord(StaticVariablesSizes + 4 * NumStaticVariables++) =
              typePtr && typ(typePtr)->form == FRM_ARRAY ? size : 0;
        } else if (varType == VAR_TYPE_ETERNAL) {
          id->defn.data.offset = eternalOffset;
          if (typePtr && typ(typePtr)->form == FRM_ARRAY) {
            AblAddr dataPtr = ablMalloc(AblStackHeap, static_cast<uint32_t>(size));
            ablWord(stack + 4 * eternalOffset) = static_cast<int32_t>(dataPtr);
            if (dataPtr == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc eternal array ");
            memset(ablAt(dataPtr), 0, static_cast<size_t>(size));
          } else {
            ablWord(stack + 4 * eternalOffset) = 0;
          }
          eternalOffset++;
        }
      } else {
        id->defn.data.varType = VAR_TYPE_NORMAL;
        id->defn.data.offset = offset;
        offset += size;
      }
      token = curToken;
    }
    AblAddr nextLast = prevLastIdPtr;
    if (varType != VAR_TYPE_ETERNAL) {
      nextLast = prevIdPtr;
      if (prevLastIdPtr != 0) sym(prevLastIdPtr)->next = firstIdPtr;
    }
    prevLastIdPtr = nextLast;
    if (varFlag) {
      synchronize(followVariablesList, declarationStartList, statementStartList);
      token = curToken;
    }
    if (token == TKN_SEMICOLON) {
      getToken();
      token = curToken;
    } else if (varFlag && (tokenIn(declarationStartList) || tokenIn(statementStartList))) {
      syntaxError(ABL_ERR_SYNTAX_MISSING_SEMICOLON);
      token = curToken;
    }
  }
}
