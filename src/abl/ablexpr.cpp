// abl\Ablexpr: the expressions' parse and type checks (the original's L:\mcx\abl\Ablexpr.cpp). MC1-49.
// docs/abl.md, "Expressions".
#include <cstring>

#include "Lib/aError.h"
#include "abl/ablgen.h"

const TokenCodeType relationalOperatorList[] = {TKN_LT, TKN_LE, TKN_EQUALEQUAL, TKN_NE, TKN_GE, TKN_GT,
                                                TKN_NONE};                                   // 0x0078bc08
const TokenCodeType addOperatorList[] = {TKN_PLUS, TKN_MINUS, TKN_OR, TKN_NONE};             // 0x0078bc24
const TokenCodeType multiplyOperatorList[] = {TKN_STAR, TKN_FSLASH, TKN_DIV, TKN_MOD, TKN_AND,
                                              TKN_NONE};                                     // 0x0078bc34

// MCX.EXE 2.99.7.2601 @ 0x006237b0 ?baseType@@YAPAU_Type@@PAU1@@Z (baseType)
// The type itself (no subranges in ABL).
AblAddr baseType(AblAddr typePtr) { return typePtr; }

// MCX.EXE 2.99.7.2601 @ 0x006237c0 ?checkRelationalOpTypes@@YAXPAU_Type@@0@Z (checkRelationalOpTypes)
// Compared: one scalar or enumeration type with itself, an integer with a real, or two strings of one length.
void checkRelationalOpTypes(AblAddr type1, AblAddr type2) {
  if (type1 == type2 && (typ(type1)->form == FRM_SCALAR || typ(type1)->form == FRM_ENUM)) return;
  if (type1 == IntegerTypePtr && type2 == RealTypePtr) return;
  if (type2 == IntegerTypePtr && type1 == RealTypePtr) return;
  Type* t1 = typ(type1);
  Type* t2 = typ(type2);
  if (t1->form == FRM_ARRAY && t2->form == FRM_ARRAY && t1->info.array.elementTypePtr == CharTypePtr &&
      t2->info.array.elementTypePtr == CharTypePtr && t1->info.array.elementCount == t2->info.array.elementCount)
    return;
  syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
}

// MCX.EXE 2.99.7.2601 @ 0x00623840 ?isAssignTypeCompatible@@YAHPAU_Type@@0@Z (isAssignTypeCompatible)
// The same type, an integer into a real, or a string into one at least as long.
int isAssignTypeCompatible(AblAddr type1, AblAddr type2) {
  type1 = baseType(type1);
  type2 = baseType(type2);
  if (type1 == type2) return 1;
  if (type1 == RealTypePtr && type2 == IntegerTypePtr) return 1;
  Type* t1 = typ(type1);
  Type* t2 = typ(type2);
  if (t1->form == FRM_ARRAY && t2->form == FRM_ARRAY && t1->info.array.elementTypePtr == CharTypePtr &&
      t2->info.array.elementTypePtr == CharTypePtr && t2->info.array.elementCount <= t1->info.array.elementCount)
    return 1;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006238c0 ?variable@@YAPAU_Type@@PAU_SymTableNode@@W4UseType@@@Z (variable)
// A variable (or a parameter, or a function's name as its return value), with its subscripts. A '(' after it is
// error 15 and a parameter list; a '.' (a record field) ends the program (_exit(666)).
AblAddr variable(AblAddr variableIdPtr, UseType /*use*/) {
  AblAddr typePtr = sym(variableIdPtr)->typePtr;
  int32_t defnKey = sym(variableIdPtr)->defnKey;
  crunchSymTableNodePtr(variableIdPtr);
  switch (defnKey) {
    case DFN_UNDEFINED:
    case DFN_VAR:
    case DFN_VALPARAM:
    case DFN_REFPARAM:
    case DFN_FUNCTION:
      break;
    default:
      typePtr = kDummyType;
      syntaxError(ABL_ERR_SYNTAX_INVALID_IDENTIFIER_USAGE);
  }
  getToken();
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_UNEXPECTED_TOKEN);
    actualParamList(variableIdPtr, 0);
  } else {
    while (curToken == TKN_LBRACKET) typePtr = arraySubscriptList(typePtr);
    if (curToken == TKN_PERIOD) ablExit(0x29a);
  }
  return typePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00623960 ?arraySubscriptList@@YAPAU_Type@@PAU1@@Z (arraySubscriptList)
// "[i, j]": each subscript an expression the index type takes; too many is error 29 and a skip to the ']'.
AblAddr arraySubscriptList(AblAddr typePtr) {
  AblAddr elementTypePtr;
  do {
    if (typ(typePtr)->form == FRM_ARRAY) {
      elementTypePtr = typ(typePtr)->info.array.elementTypePtr;
      getToken();
      AblAddr indexTypePtr = expression();
      if (!isAssignTypeCompatible(typ(typePtr)->info.array.indexTypePtr, indexTypePtr))
        syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    } else {
      syntaxError(ABL_ERR_SYNTAX_TOO_MANY_SUBSCRIPTS);
      elementTypePtr = typePtr;
      while (curToken != TKN_RBRACKET && !tokenIn(statementEndList)) getToken();
    }
    typePtr = elementTypePtr;
  } while (curToken == TKN_COMMA);
  ifTokenGetElseError(TKN_RBRACKET, ABL_ERR_SYNTAX_MISSING_RBRACKET);
  return elementTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006239f0 ?factor@@YAPAU_Type@@XZ (factor)
// A name (constant, function call or variable), a number or string (entered in the literals' table,
// SymTableDisplay[1], once per spelling: the last one's value wins), "(expression)", or "not" and a factor (not
// checked for a boolean). docs/abl.md, "Expressions".
AblAddr factor() {
  switch (curToken) {
    case TKN_IDENTIFIER: {
      AblAddr idPtr = 0;
      searchAndFindAllSymTables(idPtr);
      int32_t defnKey = sym(idPtr)->defnKey;
      if (defnKey == DFN_CONST) {
        crunchSymTableNodePtr(idPtr);
        getToken();
        return sym(idPtr)->typePtr;
      }
      if (defnKey != DFN_FUNCTION) return variable(idPtr, USE_EXPR);
      crunchSymTableNodePtr(idPtr);
      getToken();
      return routineCall(idPtr, 1);
    }
    case TKN_NUMBER: {
      AblAddr nodePtr = searchSymTable(tokenString, SymTableDisplay[1]);
      if (nodePtr == 0) nodePtr = enterSymTable(tokenString, &SymTableDisplay[1]);
      SymTableNode* node = sym(nodePtr);
      AblAddr typePtr;
      if (curLiteral.type == LIT_INTEGER) {
        node->typePtr = typePtr = IntegerTypePtr;
        node->defn.constant.integer = curLiteral.integer;
      } else {
        node->typePtr = typePtr = RealTypePtr;
        node->defn.constant.real = curLiteral.real;
      }
      crunchSymTableNodePtr(nodePtr);
      getToken();
      return typePtr;
    }
    case TKN_STRING: {
      int32_t length = static_cast<int32_t>(strlen(curLiteral.string));
      AblAddr nodePtr = searchSymTable(tokenString, SymTableDisplay[1]);
      if (nodePtr == 0) nodePtr = enterSymTable(tokenString, &SymTableDisplay[1]);
      AblAddr typePtr = CharTypePtr;
      if (length == 1) {
        // (a one-character string's node keeps whatever type it had: none when new)
        sym(nodePtr)->defn.constant.character = curLiteral.string[0];
      } else {
        typePtr = makeStringType(length);
        sym(nodePtr)->typePtr = typePtr;
        AblAddr copy = ablMalloc(AblSymTableHeap, static_cast<uint32_t>(length + 1));
        sym(nodePtr)->info = copy;
        if (copy == 0) Fatal(0, " ABL: Unable to AblSymTableHeap->malloc string literal ");
        memcpy(str(copy), curLiteral.string, static_cast<size_t>(length) + 1);
      }
      crunchSymTableNodePtr(nodePtr);
      getToken();
      return typePtr;
    }
    case TKN_LPAREN: {
      getToken();
      AblAddr typePtr = expression();
      ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
      return typePtr;
    }
    case TKN_NOT:
      getToken();
      return factor();
    default:
      syntaxError(ABL_ERR_SYNTAX_INVALID_EXPRESSION);
      return kDummyType;
  }
}

namespace {
// '*', '/', '+' and '-': integer with integer is an integer, either with a real a real, anything else error 16.
AblAddr arithmeticResult(AblAddr left, AblAddr right) {
  if (left == IntegerTypePtr && right == IntegerTypePtr) return IntegerTypePtr;
  if ((left == RealTypePtr && (right == RealTypePtr || right == IntegerTypePtr)) ||
      (left == IntegerTypePtr && right == RealTypePtr))
    return RealTypePtr;
  syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
  return kDummyType;
}

// "and", "or", "div" and "mod": both of one type, else error 16 (the result that type all the same).
AblAddr sameTypeResult(AblAddr left, AblAddr right, AblAddr want) {
  if (left != want || right != want) syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
  return want;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00623c50 ?term@@YAPAU_Type@@XZ (term)
// '/' of two integers is an integer, as '*' (docs/discoveries.md).
AblAddr term() {
  AblAddr resultType = factor();
  while (tokenIn(multiplyOperatorList)) {
    TokenCodeType op = curToken;
    AblAddr left = baseType(resultType);
    getToken();
    AblAddr right = baseType(factor());
    resultType = left;
    switch (op) {
      case TKN_STAR:
      case TKN_FSLASH:
        resultType = arithmeticResult(left, right);
        break;
      case TKN_AND:
        resultType = sameTypeResult(left, right, BooleanTypePtr);
        break;
      case TKN_DIV:
      case TKN_MOD:
        resultType = sameTypeResult(left, right, IntegerTypePtr);
        break;
      default:
        break;
    }
  }
  return resultType;
}

// MCX.EXE 2.99.7.2601 @ 0x00623dd0 ?simpleExpression@@YAPAU_Type@@XZ (simpleExpression)
AblAddr simpleExpression() {
  bool usedUnaryOp = false;
  if (curToken == TKN_PLUS || curToken == TKN_MINUS) {
    usedUnaryOp = true;
    getToken();
  }
  AblAddr resultType = term();
  if (usedUnaryOp && baseType(resultType) != IntegerTypePtr && resultType != RealTypePtr)
    syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
  while (tokenIn(addOperatorList)) {
    TokenCodeType op = curToken;
    AblAddr left = baseType(resultType);
    getToken();
    AblAddr right = baseType(term());
    resultType = left;
    if (op == TKN_PLUS || op == TKN_MINUS)
      resultType = arithmeticResult(left, right);
    else if (op == TKN_OR)
      resultType = sameTypeResult(left, right, BooleanTypePtr);
  }
  return resultType;
}

// MCX.EXE 2.99.7.2601 @ 0x00623ef0 ?expression@@YAPAU_Type@@XZ (expression)
AblAddr expression() {
  AblAddr resultType = simpleExpression();
  if (!tokenIn(relationalOperatorList)) return resultType;
  AblAddr left = baseType(resultType);
  getToken();
  AblAddr right = baseType(simpleExpression());
  checkRelationalOpTypes(left, right);
  return BooleanTypePtr;
}
