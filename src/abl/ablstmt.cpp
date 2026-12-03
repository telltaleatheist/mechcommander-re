// abl\Ablstmt: the statements' parse (the original's L:\mcx\abl\Ablstmt.cpp). MC1-49. docs/abl.md, "Statements".
#include "Lib/aError.h"
#include "abl/ablgen.h"

const TokenCodeType FollowSwitchExpressionList[] = {TKN_CASE, TKN_SEMICOLON, TKN_NONE};  // 0x0078c544
const TokenCodeType FollowCaseLabelList[] = {TKN_COLON, TKN_SEMICOLON, TKN_NONE};        // 0x0078c550
const TokenCodeType CaseLabelStartList[] = {TKN_IDENTIFIER, TKN_NUMBER, TKN_PLUS, TKN_MINUS, TKN_STRING,
                                            TKN_NONE};  // 0x0078c55c

namespace {
// Statements up to (not past) one of the two ends, each followed by any number of ';'. At least one is parsed
// unless the end is already there; a token that starts no statement stops the run.
void statementsUntil(TokenCodeType end1, TokenCodeType end2) {
  if (curToken == end1 || curToken == end2) return;
  do {
    statement();
    while (curToken == TKN_SEMICOLON) getToken();
  } while (curToken != end1 && curToken != end2 && tokenIn(statementStartList));
}

// x86 NEG: wraps.
int32_t negate(int32_t v) { return static_cast<int32_t>(0u - static_cast<uint32_t>(v)); }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0062c570 ?assignmentStatement@@YAXPAU_SymTableNode@@@Z (assignmentStatement)
void assignmentStatement(AblAddr varIdPtr) {
  AblAddr varType = variable(varIdPtr, USE_TARGET);
  ifTokenGetElseError(TKN_EQUAL, ABL_ERR_SYNTAX_MISSING_EQUAL);
  AblAddr exprType = expression();
  if (!isAssignTypeCompatible(varType, exprType)) syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_ASSIGNMENT);
}

// MCX.EXE 2.99.7.2601 @ 0x0062c5b0 ?repeatStatement@@YAXXZ (repeatStatement)
void repeatStatement() {
  getToken();
  statementsUntil(TKN_UNTIL, TKN_UNTIL);
  ifTokenGetElseError(TKN_UNTIL, ABL_ERR_SYNTAX_MISSING_UNTIL);
  if (expression() != BooleanTypePtr) syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
}

// MCX.EXE 2.99.7.2601 @ 0x0062c620 ?whileStatement@@YAXXZ (whileStatement)
void whileStatement() {
  getToken();
  AblAddr loopEndLocation = crunchAddressMarker(0);
  if (expression() != BooleanTypePtr) syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
  ifTokenGetElseError(TKN_DO, ABL_ERR_SYNTAX_MISSING_DO);
  statementsUntil(TKN_END_WHILE, TKN_END_WHILE);
  ifTokenGetElseError(TKN_END_WHILE, ABL_ERR_SYNTAX_MISSING_END_WHILE);
  fixupAddressMarker(loopEndLocation);
}

// MCX.EXE 2.99.7.2601 @ 0x0062c6b0 ?ifStatement@@YAXXZ (ifStatement)
// No "elsif" here: it ends a statement (statementEndList) but nothing parses it, so it is an error.
void ifStatement() {
  getToken();
  AblAddr falseLocation = crunchAddressMarker(0);
  if (expression() != BooleanTypePtr) syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
  ifTokenGetElseError(TKN_THEN, ABL_ERR_SYNTAX_MISSING_THEN);
  statementsUntil(TKN_END_IF, TKN_ELSE);
  fixupAddressMarker(falseLocation);
  if (curToken == TKN_ELSE) {
    getToken();
    AblAddr ifEndLocation = crunchAddressMarker(0);
    statementsUntil(TKN_END_IF, TKN_END_IF);
    fixupAddressMarker(ifEndLocation);
  }
  ifTokenGetElseError(TKN_END_IF, ABL_ERR_SYNTAX_MISSING_END_IF);
}

// MCX.EXE 2.99.7.2601 @ 0x0062c7b0 ?forStatement@@YAXXZ (forStatement)
void forStatement() {
  getToken();
  AblAddr loopEndLocation = crunchAddressMarker(0);
  AblAddr controlType;
  if (curToken == TKN_IDENTIFIER) {
    AblAddr controlIdPtr = 0;
    searchAndFindAllSymTables(controlIdPtr);
    crunchSymTableNodePtr(controlIdPtr);
    if (sym(controlIdPtr)->defnKey != DFN_VAR) syntaxError(ABL_ERR_SYNTAX_INVALID_FOR_CONTROL);
    controlType = baseType(sym(controlIdPtr)->typePtr);
    getToken();
    if (controlType != IntegerTypePtr && typ(controlType)->form != FRM_ENUM)
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
  } else {
    syntaxError(ABL_ERR_SYNTAX_MISSING_IDENTIFIER);
    controlType = kDummyType;
  }
  ifTokenGetElseError(TKN_EQUAL, ABL_ERR_SYNTAX_MISSING_EQUAL);
  if (!isAssignTypeCompatible(controlType, expression())) syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
  if (curToken == TKN_TO)
    getToken();
  else
    syntaxError(ABL_ERR_SYNTAX_MISSING_TO);
  if (!isAssignTypeCompatible(controlType, expression())) syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
  ifTokenGetElseError(TKN_DO, ABL_ERR_SYNTAX_MISSING_DO);
  statementsUntil(TKN_END_FOR, TKN_END_FOR);
  ifTokenGetElseError(TKN_END_FOR, ABL_ERR_SYNTAX_MISSING_END_FOR);
  fixupAddressMarker(loopEndLocation);
}

// MCX.EXE 2.99.7.2601 @ 0x0062c900 ?caseLabel@@YAPAU_Type@@AAPAUCaseItem@@0AAJ@Z (caseLabel)
// A case's label, as a new item at the list's tail (in AblStackHeap, 12 bytes): a number (entered in the literals'
// table, crunched, but its value not set there), an integer, char or enumeration constant's name, or a string (no
// error; the label's value left as the heap had it). A real number is error 21. Returns the label's type.
AblAddr caseLabel(AblAddr& caseItemHead, AblAddr& caseItemTail, int32_t& caseLabelCount) {
  AblAddr newItem = ablMalloc(AblStackHeap, sizeof(CaseItem));
  bool sawSign = false;
  if (newItem == 0) Fatal(0, " ABL: Unable to AblStackHeap->malloc case item ");
  if (caseItemHead == 0) {
    caseItemHead = caseItemTail = newItem;
  } else {
    reinterpret_cast<CaseItem*>(ablAt(caseItemTail))->next = newItem;
    caseItemTail = newItem;
  }
  CaseItem* item = reinterpret_cast<CaseItem*>(ablAt(newItem));
  item->next = 0;
  caseLabelCount++;
  TokenCodeType sign = TKN_PLUS;
  if (curToken == TKN_PLUS || curToken == TKN_MINUS) {
    sign = curToken;
    sawSign = true;
    getToken();
  }
  if (curToken == TKN_NUMBER) {
    AblAddr nodePtr = searchSymTable(tokenString, SymTableDisplay[1]);
    if (nodePtr == 0) nodePtr = enterSymTable(tokenString, &SymTableDisplay[1]);
    crunchSymTableNodePtr(nodePtr);
    if (curLiteral.type == LIT_INTEGER)
      item->labelValue = sign == TKN_PLUS ? curLiteral.integer : negate(curLiteral.integer);
    else
      syntaxError(ABL_ERR_SYNTAX_INVALID_CONSTANT);
    return IntegerTypePtr;
  }
  if (curToken == TKN_IDENTIFIER) {
    AblAddr labelIdPtr = 0;
    searchAllSymTables(labelIdPtr);
    crunchSymTableNodePtr(labelIdPtr);
    if (labelIdPtr == 0) {
      syntaxError(ABL_ERR_SYNTAX_UNDEFINED_IDENTIFIER);
      return kDummyType;
    }
    SymTableNode* label = sym(labelIdPtr);
    if (label->defnKey != DFN_CONST) {
      syntaxError(ABL_ERR_SYNTAX_NOT_A_CONSTANT_IDENTIFIER);
      return kDummyType;
    }
    if (label->typePtr == IntegerTypePtr) {
      item->labelValue = sign == TKN_PLUS ? label->defn.constant.integer : negate(label->defn.constant.integer);
      return IntegerTypePtr;
    }
    if (label->typePtr == CharTypePtr) {
      if (sawSign) syntaxError(ABL_ERR_SYNTAX_INVALID_CONSTANT);
      item->labelValue = static_cast<signed char>(label->defn.constant.character);
      return CharTypePtr;
    }
    if (typ(label->typePtr)->form == FRM_ENUM) {
      if (sawSign) syntaxError(ABL_ERR_SYNTAX_INVALID_CONSTANT);
      item->labelValue = label->defn.constant.integer;
      return label->typePtr;
    }
    return kDummyType;  // a real or string constant: no error here
  }
  if (curToken != TKN_STRING) syntaxError(ABL_ERR_SYNTAX_INVALID_CONSTANT);
  return kDummyType;
}

// MCX.EXE 2.99.7.2601 @ 0x0062cac0 ?caseBranch@@YAXAAPAUCaseItem@@0AAJPAU_Type@@@Z (caseBranch)
// "case a, b: statements endcase;": each label must have the switch's type; the new items take the branch's
// place in the code.
void caseBranch(AblAddr& caseItemHead, AblAddr& caseItemTail, int32_t& caseLabelCount, AblAddr exprType) {
  AblAddr oldCaseItemTail = caseItemTail;
  for (;;) {
    if (caseLabel(caseItemHead, caseItemTail, caseLabelCount) != exprType)
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    getToken();
    if (curToken != TKN_COMMA) break;
    getToken();
    if (!tokenIn(CaseLabelStartList)) {
      syntaxError(ABL_ERR_SYNTAX_MISSING_CONSTANT);
      break;
    }
  }
  synchronize(FollowCaseLabelList, statementStartList, nullptr);
  ifTokenGetElseError(TKN_COLON, ABL_ERR_SYNTAX_MISSING_COLON);
  AblAddr branchLocation = codeBufferPtr;
  AblAddr item = oldCaseItemTail == 0 ? caseItemHead
                                      : reinterpret_cast<CaseItem*>(ablAt(oldCaseItemTail))->next;
  for (; item != 0; item = reinterpret_cast<CaseItem*>(ablAt(item))->next)
    reinterpret_cast<CaseItem*>(ablAt(item))->branchLocation = branchLocation;
  statementsUntil(TKN_END_CASE, TKN_END_CASE);
  ifTokenGetElseError(TKN_END_CASE, ABL_ERR_SYNTAX_MISSING_END_CASE);
  ifTokenGetElseError(TKN_SEMICOLON, ABL_ERR_SYNTAX_MISSING_SEMICOLON);
}

// MCX.EXE 2.99.7.2601 @ 0x0062cbc0 ?switchStatement@@YAXXZ (switchStatement)
// The code: the switch's address marker (to the table), each branch followed by a marker chained to the last
// (all fixed up to the switch's end), then the table: the label count, and each label's value and offset.
void switchStatement() {
  getToken();
  AblAddr branchTableLocation = crunchAddressMarker(0);
  AblAddr caseItemHead = 0;
  AblAddr caseItemTail = 0;
  int32_t caseLabelCount = 0;
  AblAddr exprType = expression();
  if ((typ(exprType)->form != FRM_SCALAR && typ(exprType)->form != FRM_ENUM) || exprType == RealTypePtr)
    syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
  synchronize(FollowSwitchExpressionList, nullptr, nullptr);
  AblAddr prevCaseBranchLocation = 0;
  while (curToken == TKN_CASE) {
    getToken();
    if (tokenIn(CaseLabelStartList)) caseBranch(caseItemHead, caseItemTail, caseLabelCount, exprType);
    prevCaseBranchLocation = crunchAddressMarker(prevCaseBranchLocation);
  }
  fixupAddressMarker(branchTableLocation);
  crunchInteger(caseLabelCount);
  AblAddr item = caseItemHead;
  while (item != 0) {
    CaseItem* c = reinterpret_cast<CaseItem*>(ablAt(item));
    crunchInteger(c->labelValue);
    crunchOffset(c->branchLocation);
    AblAddr next = c->next;
    ablFree(AblStackHeap, item);
    item = next;
  }
  ifTokenGetElseError(TKN_END_SWITCH, ABL_ERR_SYNTAX_MISSING_END_SWITCH);
  while (prevCaseBranchLocation != 0) prevCaseBranchLocation = fixupAddressMarker(prevCaseBranchLocation);
}

// MCX.EXE 2.99.7.2601 @ 0x0062cce0 ?statement@@YAXXZ (statement)
// A statement marker before every statement but "code". A call to assert, print or concat while its directive is
// off (#assert_off, #print_off, #stringfuncs_off) is parsed but leaves no code. docs/abl.md.
void statement() {
  if (curToken != TKN_CODE) crunchStatementMarker();
  switch (curToken) {
    case TKN_IDENTIFIER: {
      AblAddr idPtr = 0;
      searchAndFindAllSymTables(idPtr);
      if (sym(idPtr)->defnKey == DFN_FUNCTION) {
        int32_t key = sym(idPtr)->defn.routine.key;
        if ((key == RTN_ASSERT && AssertEnabled == 0) || (key == RTN_PRINT && PrintEnabled == 0) ||
            (key == RTN_CONCAT && StringFunctionsEnabled == 0)) {
          uncrunchStatementMarker();
          Crunch = 0;
        }
        crunchSymTableNodePtr(idPtr);
        getToken();
        AblAddr savedRoutineIdPtr = CurRoutineIdPtr;
        routineCall(idPtr, 1);
        Crunch = 1;
        CurRoutineIdPtr = savedRoutineIdPtr;
      } else {
        assignmentStatement(idPtr);
      }
      break;
    }
    case TKN_SWITCH:
      switchStatement();
      break;
    case TKN_FOR:
      forStatement();
      break;
    case TKN_IF:
      ifStatement();
      break;
    case TKN_REPEAT:
      repeatStatement();
      break;
    case TKN_WHILE:
      whileStatement();
      break;
    default:
      break;
  }
  synchronize(statementEndList, nullptr, nullptr);
  if (tokenIn(statementStartList)) syntaxError(ABL_ERR_SYNTAX_MISSING_SEMICOLON);
}
