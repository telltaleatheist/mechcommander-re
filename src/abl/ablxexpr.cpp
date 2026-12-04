// abl\Ablxexpr: the interpreter's expressions (the original's L:\mcx\abl\Ablxexpr.cpp). Each leaves its value on
// the stack and returns its type. MC1-50. docs/abl.md, "Running a module".
//
// The reals are worked as the original's x87 does them at 53-bit precision (docs/exe.md): one operation on two
// floats, rounded to a float when stored, which a float operation here gives exactly; a NaN one makes is the
// x87's (crt/x87.h).
#include <cmath>
#include <cstring>

#include "abl/abldbug.h"
#include "abl/ablgen.h"
#include "crt/x87.h"

namespace {
uint32_t bits(float f) {
  uint32_t b;
  memcpy(&b, &f, 4);
  return b;
}
int32_t at(AblAddr a) { return ablGet32(a); }
float real(AblAddr a) { return ablGetReal(a); }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0062e4e0 ?execField@@YAPAU_Type@@XZ (execField)
// Never called; preserved (a record's field: ABL has no records, "No record types").
AblAddr execField() {
  getCodeToken();
  AblAddr fieldIdPtr = getCodeSymTableNodePtr();
  ablPut32(tos, at(tos) + sym(fieldIdPtr)->defn.data.offset);
  getCodeToken();
  return sym(fieldIdPtr)->typePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062e510 ?execSubscripts@@YAPAU_Type@@PAU1@@Z (execSubscripts)
// "[i, j]" or "[i][j]": the address on the stack moved to the element. An index outside the array is runtime
// error 4. Returns the element's type.
AblAddr execSubscripts(AblAddr typePtr) {
  if (codeToken != TKN_LBRACKET) return typ(typePtr)->info.array.elementTypePtr;
  AblAddr arrayTypePtr;
  for (;;) {
    do {
      arrayTypePtr = typePtr;
      getCodeToken();
      execExpression();
      int32_t index = at(tos);
      pop();
      if (index < 0 || index >= typ(arrayTypePtr)->info.array.elementCount) runtimeError(4);
      typePtr = typ(arrayTypePtr)->info.array.elementTypePtr;
      ablPut32(tos, static_cast<int32_t>(static_cast<uint32_t>(at(tos)) +
                                         static_cast<uint32_t>(typ(typePtr)->size) * static_cast<uint32_t>(index)));
    } while (codeToken == TKN_COMMA);
    getCodeToken();
    if (codeToken != TKN_LBRACKET) break;
    typePtr = typ(arrayTypePtr)->info.array.elementTypePtr;
  }
  return typ(arrayTypePtr)->info.array.elementTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062e5a0 ?execConstant@@YAPAU_Type@@PAU_SymTableNode@@@Z (execConstant)
// A named constant's value: a char's as an integer (sign-extended), a string's address.
// With the debugger, the read is traced (a watched constant's).
AblAddr execConstant(AblAddr idPtr) {
  SymTableNode* id = sym(idPtr);
  AblAddr typePtr = id->typePtr;
  if (baseType(typePtr) == IntegerTypePtr || typ(typePtr)->form == FRM_ENUM) {
    pushInteger(id->defn.constant.integer);
  } else if (typePtr == RealTypePtr) {
    pushReal(id->defn.constant.real);
  } else if (typePtr == CharTypePtr) {
    pushInteger(static_cast<int8_t>(id->defn.constant.character));
  } else if (typ(typePtr)->form == FRM_ARRAY) {
    pushAddress(id->defn.constant.stringPtr);
  }
  if (debugger != nullptr) debugger->traceDataFetch(idPtr, typePtr, tos);
  getCodeToken();
  return typePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062e630 ?execVariable@@YAPAU_Type@@PAU_SymTableNode@@W4UseType@@@Z (execVariable)
// A variable's address pushed (a local's through the static links to its level's frame, a static's in its
// module's or library's static data, an eternal's at the stack's bottom), subscripted; as a value (USE_EXPR) the
// address is replaced by what is there, but for an array: a char's only in the item's low byte.
// With the debugger, a value's read is traced (a watched variable's; an array's item holds its address).
AblAddr execVariable(AblAddr idPtr, UseType use) {
  SymTableNode* id = sym(idPtr);
  int32_t varType = id->defn.data.varType;
  AblAddr typePtr = id->typePtr;
  AblAddr address;
  if (varType == VAR_TYPE_NORMAL) {
    int32_t delta = level - id->level;
    AblAddr frame = stackFrameBasePtr;
    for (; delta > 0; delta--) frame = static_cast<AblAddr>(at(frame + 4));
    address = frame + static_cast<AblAddr>(id->defn.data.offset * 4);
  } else if (varType == VAR_TYPE_STATIC) {
    AblAddr library = id->library;
    if (library != 0 && library != CurModule) StaticDataPtr = ABLModule::at(library)->staticData;
    address = StaticDataPtr + static_cast<AblAddr>(id->defn.data.offset * 4);
    if (library != 0 && library != CurModule) StaticDataPtr = ABLModule::at(CurModule)->staticData;
  } else {
    address = idPtr;  // (no other kind is made)
    if (varType == VAR_TYPE_ETERNAL) address = stack + static_cast<AblAddr>(id->defn.data.offset * 4);
  }
  // A reference parameter's item, and an array's, hold the address of the data.
  if (id->defnKey == DFN_REFPARAM || typ(typePtr)->form == FRM_ARRAY) address = static_cast<AblAddr>(at(address));
  pushAddress(address);
  getCodeToken();
  while (codeToken == TKN_LBRACKET) typePtr = execSubscripts(typePtr);
  AblAddr base = baseType(typePtr);
  if (use != USE_TARGET && use != USE_REFPARAM && typ(typePtr)->form != FRM_ARRAY) {
    AblAddr data = static_cast<AblAddr>(at(tos));
    if (base == IntegerTypePtr || typ(typePtr)->form == FRM_ENUM)
      ablPut32(tos, at(data));
    else if (base == CharTypePtr)
      ablByte(tos) = ablByte(data);
    else
      ablPut32(tos, at(data));
  }
  if (debugger != nullptr && use != USE_TARGET && use != USE_REFPARAM)
    debugger->traceDataFetch(idPtr, typePtr, typ(typePtr)->form == FRM_ARRAY ? static_cast<AblAddr>(at(tos)) : tos);
  return typePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062e780 ?execFactor@@YAPAU_Type@@XZ (execFactor)
// A function call, constant, variable, number, string (one character long: a char), "( expression )" or
// "not factor" (1 - value: true only for exactly 0 or 1).
AblAddr execFactor() {
  switch (codeToken) {
  case TKN_IDENTIFIER: {
    AblAddr idPtr = getCodeSymTableNodePtr();
    AblAddr thisRoutineIdPtr = CurRoutineIdPtr;
    if (sym(idPtr)->defnKey == DFN_FUNCTION) {
      AblAddr t = execRoutineCall(idPtr);
      CurRoutineIdPtr = thisRoutineIdPtr;
      return t;
    }
    if (sym(idPtr)->defnKey == DFN_CONST) return execConstant(idPtr);
    return execVariable(idPtr, USE_EXPR);
  }
  case TKN_NUMBER: {
    AblAddr idPtr = getCodeSymTableNodePtr();
    AblAddr t;
    if (sym(idPtr)->typePtr == IntegerTypePtr) {
      pushInteger(sym(idPtr)->defn.constant.integer);
      t = IntegerTypePtr;
    } else {
      pushReal(sym(idPtr)->defn.constant.real);
      t = RealTypePtr;
    }
    getCodeToken();
    return t;
  }
  case TKN_STRING: {
    AblAddr idPtr = getCodeSymTableNodePtr();
    if (static_cast<int32_t>(strlen(str(sym(idPtr)->name))) > 1) {
      pushAddress(sym(idPtr)->info);
      AblAddr t = sym(idPtr)->typePtr;
      getCodeToken();
      return t;
    }
    pushByte(*str(sym(idPtr)->name));
    getCodeToken();
    return CharTypePtr;
  }
  case TKN_LPAREN: {
    getCodeToken();
    AblAddr t = execExpression();
    getCodeToken();
    return t;
  }
  case TKN_NOT: {
    getCodeToken();
    AblAddr t = execFactor();
    ablPut32(tos, static_cast<int32_t>(1u - static_cast<uint32_t>(at(tos))));
    return t;
  }
  default:
    // FIX (bug): the original returns whatever ECX held; the compiler writes no other token here.
    return 0;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0062e930 ?execTerm@@YAPAU_Type@@XZ (execTerm)
// factor { * / div mod and factor }. Two integers stay integers ("/" too: integer division); a real makes both
// real. Dividing by 0 (or a real by NaN) gives 0. "and" is 1 unless either is 0, and doesn't skip the second.
AblAddr execTerm() {
  AblAddr resultType = execFactor();
  for (;;) {
    int32_t op = codeToken;
    if (op != TKN_STAR && op != TKN_FSLASH && op != TKN_DIV && op != TKN_MOD && op != TKN_AND) return resultType;
    AblAddr operand1Type = baseType(resultType);
    getCodeToken();
    resultType = execFactor();
    AblAddr operand2Type = baseType(resultType);
    AblAddr a = tos - 4, b = tos;
    if (op == TKN_AND) {
      ablPut32(a, (at(a) == 0 || at(b) == 0) ? 0 : 1);
      pop();
      resultType = BooleanTypePtr;
      continue;
    }
    resultType = IntegerTypePtr;
    switch (op) {
    case TKN_STAR:
      if (operand1Type == IntegerTypePtr) {
        if (operand2Type == IntegerTypePtr) {
          ablPut32(a, static_cast<int32_t>(static_cast<uint32_t>(at(b)) * static_cast<uint32_t>(at(a))));
          pop();
          break;
        }
        ablPutReal(a, static_cast<float>(at(a)));
      }
      if (operand2Type == IntegerTypePtr) ablPutReal(b, static_cast<float>(at(b)));
      resultType = RealTypePtr;
      // FIX (A): a NaN made is the x87's (crt/x87.h)
      ablPutReal(a, x87Result(real(b) * real(a), real(b), real(a)));
      pop();
      break;
    case TKN_FSLASH:
      if (operand1Type == IntegerTypePtr) {
        if (operand2Type == IntegerTypePtr) {
          if (at(b) == 0) {
            ablPut32(a, 0);
          } else if (at(b) == -1) {
            // FIX (A): the x87's idiv traps on INT_MIN / -1; here it wraps.
            ablPut32(a, static_cast<int32_t>(0u - static_cast<uint32_t>(at(a))));
          } else {
            ablPut32(a, at(a) / at(b));
          }
          pop();
          break;
        }
        ablPutReal(a, static_cast<float>(at(a)));
      }
      if (operand2Type == IntegerTypePtr) ablPutReal(b, static_cast<float>(at(b)));
      resultType = RealTypePtr;
      if (real(b) == 0.0f || std::isnan(real(b)))  // (fcomp: equal or unordered)
        ablPut32(a, 0);
      else
        ablPutReal(a, x87Result(real(a) / real(b), real(a), real(b)));
      pop();
      break;
    case TKN_DIV:
    case TKN_MOD: {
      int32_t divisor = at(b);
      if (divisor == 0) {
        ablPut32(a, 0);
      } else if (divisor == -1) {
        // FIX (A): as above (div gives -x wrapped, mod 0).
        ablPut32(a, op == TKN_DIV ? static_cast<int32_t>(0u - static_cast<uint32_t>(at(a))) : 0);
      } else {
        ablPut32(a, op == TKN_DIV ? at(a) / divisor : at(a) % divisor);
      }
      pop();
      break;
    }
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0062eb40 ?execSimpleExpression@@YAPAU_Type@@XZ (execSimpleExpression)
// [+ -] term { + - or term }. "or" is 0 only when both are 0.
AblAddr execSimpleExpression() {
  int32_t unaryOp = TKN_PLUS;
  if (codeToken == TKN_PLUS || codeToken == TKN_MINUS) {
    unaryOp = codeToken;
    getCodeToken();
  }
  AblAddr resultType = execTerm();
  if (unaryOp == TKN_MINUS) {
    if (resultType == IntegerTypePtr)
      ablPut32(tos, static_cast<int32_t>(0u - static_cast<uint32_t>(at(tos))));
    else
      ablPut32(tos, static_cast<int32_t>(bits(real(tos)) ^ 0x80000000u));  // (fchs)
  }
  for (;;) {
    int32_t op = codeToken;
    if (op != TKN_PLUS && op != TKN_MINUS && op != TKN_OR) return resultType;
    AblAddr operand1Type = baseType(resultType);
    getCodeToken();
    resultType = execTerm();
    AblAddr operand2Type = baseType(resultType);
    AblAddr a = tos - 4, b = tos;
    if (op == TKN_OR) {
      ablPut32(a, (at(a) == 0 && at(b) == 0) ? 0 : 1);
      pop();
      resultType = BooleanTypePtr;
      continue;
    }
    resultType = IntegerTypePtr;
    if (operand1Type == IntegerTypePtr) {
      if (operand2Type == IntegerTypePtr) {
        uint32_t x = static_cast<uint32_t>(at(a)), y = static_cast<uint32_t>(at(b));
        ablPut32(a, static_cast<int32_t>(op == TKN_PLUS ? x + y : x - y));
        pop();
        continue;
      }
      ablPutReal(a, static_cast<float>(at(a)));
    }
    if (operand2Type == IntegerTypePtr) ablPutReal(b, static_cast<float>(at(b)));
    resultType = RealTypePtr;
    if (op == TKN_PLUS)
      // FIX (A): a NaN made is the x87's (crt/x87.h)
      ablPutReal(a, x87Result(real(b) + real(a), real(b), real(a)));
    else
      ablPutReal(a, x87Result(real(a) - real(b), real(a), real(b)));
    pop();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0062ec80 ?execExpression@@YAPAU_Type@@XZ (execExpression)
// simpleExpression [relation simpleExpression], a boolean. Two strings always compare true; reals compare as the
// x87 does (with a NaN, < <= and == are true, > >= and <> false). docs/abl.md, "Running a module".
AblAddr execExpression() {
  AblAddr resultType = execSimpleExpression();
  int32_t op = codeToken;
  if (op != TKN_EQUALEQUAL && op != TKN_LT && op != TKN_GT && op != TKN_NE && op != TKN_LE && op != TKN_GE)
    return resultType;
  AblAddr operand1Type = baseType(resultType);
  getCodeToken();
  resultType = execSimpleExpression();
  AblAddr operand2Type = baseType(resultType);
  AblAddr a = tos - 4, b = tos;
  int result = 0;
  if ((operand1Type == IntegerTypePtr && operand2Type == IntegerTypePtr) || typ(operand1Type)->form == FRM_ENUM) {
    int32_t x = at(a), y = at(b);
    switch (op) {
    case TKN_LT: result = x < y; break;
    case TKN_GT: result = x > y; break;
    case TKN_EQUALEQUAL: result = x == y; break;
    case TKN_LE: result = x <= y; break;
    case TKN_GE: result = x >= y; break;
    case TKN_NE: result = x != y; break;
    }
  } else if (operand1Type == CharTypePtr) {
    uint8_t x = ablByte(a), y = ablByte(b);
    switch (op) {
    case TKN_LT: result = x < y; break;
    case TKN_GT: result = x > y; break;
    case TKN_EQUALEQUAL: result = x == y; break;
    case TKN_LE: result = x <= y; break;
    case TKN_GE: result = x >= y; break;
    case TKN_NE: result = x != y; break;
    }
  } else if (typ(operand1Type)->form == FRM_ARRAY && typ(operand1Type)->info.array.elementTypePtr == CharTypePtr) {
    result = 1;
  } else if (operand1Type == RealTypePtr || operand2Type == RealTypePtr) {
    if (operand1Type == IntegerTypePtr) ablPutReal(a, static_cast<float>(at(a)));
    if (operand2Type == IntegerTypePtr) ablPutReal(b, static_cast<float>(at(b)));
    float x = real(a), y = real(b);
    bool unordered = std::isnan(x) || std::isnan(y);
    switch (op) {
    case TKN_LT: result = unordered || x < y; break;
    case TKN_GT: result = !unordered && x > y; break;
    case TKN_EQUALEQUAL: result = unordered || x == y; break;
    case TKN_LE: result = unordered || x <= y; break;
    case TKN_GE: result = !unordered && x >= y; break;
    case TKN_NE: result = !unordered && x != y; break;
    }
  } else {
    // FIX (bug): two other types (arrays of a type not char): the original's answer is whatever ECX held when it
    // was called. Here false.
    result = 0;
  }
  ablPut32(a, result);
  pop();
  return BooleanTypePtr;
}
