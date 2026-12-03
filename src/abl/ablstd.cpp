// abl\Ablstd: the standard routines' parse, ABL's built-in functions and the game's (the original's
// L:\mcx\abl\Ablstd.cpp). Each checks its arguments' types and gives its result's type; the code for a call is the
// routine's node and the arguments' (Ablxstd runs them, MC1-50). Written out from the decompile one function for
// one, as the original has them (no shared helper). docs/abl.md, "Standard routines".
#include "abl/ablgen.h"

// The game's state for the routines (set by ABLi_init; the run side uses them).
int32_t IsUnitOrder = 0;       // 0x007d86c0
void* CurGroup = nullptr;      // 0x007d86c4 a MoverGroup
void* CurObject = nullptr;     // 0x007d86c8 a GameObject
int32_t CurObjectClass = 0;    // 0x007d86cc
void* CurWarrior = nullptr;    // 0x007d86d0 a MechWarrior
void* CurContact = nullptr;    // 0x007d86d4 a GameObject
int32_t ExitWithReturn = 0;    // 0x007d86e4
int32_t ExitFromTacOrder = 0;  // 0x007d86e8
int32_t dummyCount = 0;        // 0x007d86f4
int32_t TacOrderOrigin = 1;    // 0x0078d324

// MCX.EXE 2.99.7.2601 @ 0x00626890 ?stdReturn@@YAXXZ (stdReturn)
void stdReturn() {
  AblAddr t;
  AblAddr t2;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    t2 = baseType(sym(CurRoutineIdPtr)->typePtr);
    if (t != t2) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  if (sym(CurRoutineIdPtr)->typePtr != 0) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006268f0 ?stdPrint@@YAXXZ (stdPrint)
void stdPrint() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((((t != IntegerTypePtr) && (t != RealTypePtr)) && (t != CharTypePtr)) &&
       ((typ(t)->form != FRM_ARRAY || (typ(t)->info.array.elementTypePtr != CharTypePtr)))) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00626960 ?stdConcat@@YAPAU_Type@@XZ (stdConcat)
AblAddr stdConcat() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != CharTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((((t != IntegerTypePtr) && (t != RealTypePtr)) && (t != CharTypePtr)) &&
       ((typ(t)->form != FRM_ARRAY || (typ(t)->info.array.elementTypePtr != CharTypePtr)))) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626a10 ?stdAbs@@YAPAU_Type@@XZ (stdAbs)
AblAddr stdAbs() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626a70 ?stdRound@@YAPAU_Type@@XZ (stdRound)
AblAddr stdRound() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626ad0 ?stdTrunc@@YAPAU_Type@@XZ (stdTrunc)
AblAddr stdTrunc() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((t != RealTypePtr) && (t != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626b30 ?stdSqrt@@YAPAU_Type@@XZ (stdSqrt)
AblAddr stdSqrt() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((t != RealTypePtr) && (t != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626b90 ?stdRandom@@YAPAU_Type@@XZ (stdRandom)
AblAddr stdRandom() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626bf0 ?stdGetModHandle@@YAPAU_Type@@XZ (stdGetModHandle)
AblAddr stdGetModHandle() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626c10 ?stdGetModName@@YAPAU_Type@@XZ (stdGetModName)
AblAddr stdGetModName() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00626c30 ?stdSetModName@@YAXXZ (stdSetModName)
void stdSetModName() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != CharTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00626c90 ?stdSetMaxLoops@@YAPAU_Type@@XZ (stdSetMaxLoops)
AblAddr stdSetMaxLoops() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return 0;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00626ce0 ?stdFatal@@YAPAU_Type@@XZ (stdFatal)
AblAddr stdFatal() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != CharTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return 0;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00626d70 ?stdAssert@@YAPAU_Type@@XZ (stdAssert)
AblAddr stdAssert() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != CharTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return 0;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00626e30 ?stdHandle@@YAPAU_Type@@XZ (stdHandle)
AblAddr stdHandle() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626e50 ?hbSetMode@@YAXXZ (hbSetMode)
void hbSetMode() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00626ea0 ?hbSetUpdateTime@@YAXXZ (hbSetUpdateTime)
void hbSetUpdateTime() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00626ef0 ?hbGetId@@YAPAU_Type@@XZ (hbGetId)
AblAddr hbGetId() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626f10 ?hbGetTime@@YAPAU_Type@@XZ (hbGetTime)
AblAddr hbGetTime() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626f30 ?hbGetTimeLeft@@YAPAU_Type@@XZ (hbGetTimeLeft)
AblAddr hbGetTimeLeft() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626f50 ?hbGetTarget@@YAPAU_Type@@XZ (hbGetTarget)
AblAddr hbGetTarget() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00626fb0 ?hbSetTarget@@YAXXZ (hbSetTarget)
void hbSetTarget() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00627030 ?hbGetContacts@@YAPAU_Type@@XZ (hbGetContacts)
AblAddr hbGetContacts() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006270f0 ?hbGetEnemyCount@@YAPAU_Type@@XZ (hbGetEnemyCount)
AblAddr hbGetEnemyCount() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627150 ?hbGetWeapons@@YAPAU_Type@@XZ (hbGetWeapons)
AblAddr hbGetWeapons() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006271e0 ?hbGetWeaponShots@@YAPAU_Type@@XZ (hbGetWeaponShots)
AblAddr hbGetWeaponShots() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627240 ?hbGetWeaponRanges@@YAPAU_Type@@XZ (hbGetWeaponRanges)
AblAddr hbGetWeaponRanges() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return 0;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006272d0 ?hbGetMemoryInteger@@YAPAU_Type@@XZ (hbGetMemoryInteger)
AblAddr hbGetMemoryInteger() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627330 ?hbGetMemoryReal@@YAPAU_Type@@XZ (hbGetMemoryReal)
AblAddr hbGetMemoryReal() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627390 ?hbGetAlarmTriggers@@YAPAU_Type@@XZ (hbGetAlarmTriggers)
AblAddr hbGetAlarmTriggers() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006273f0 ?hbStartFieldScan@@YAPAU_Type@@XZ (hbStartFieldScan)
AblAddr hbStartFieldScan() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627450 ?hbStartVehicleScan@@YAPAU_Type@@XZ (hbStartVehicleScan)
AblAddr hbStartVehicleScan() {
  if (curToken != TKN_SEMICOLON) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627470 ?hbStartContactScan@@YAPAU_Type@@XZ (hbStartContactScan)
AblAddr hbStartContactScan() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006274d0 ?hbStartMovePath@@YAPAU_Type@@XZ (hbStartMovePath)
AblAddr hbStartMovePath() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627580 ?hbSetMoveGoal@@YAXXZ (hbSetMoveGoal)
void hbSetMoveGoal() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00627600 ?hbSetMemoryInteger@@YAXXZ (hbSetMemoryInteger)
void hbSetMemoryInteger() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00627680 ?hbSetMemoryReal@@YAXXZ (hbSetMemoryReal)
void hbSetMemoryReal() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00627700 ?hbGetChallenger@@YAPAU_Type@@XZ (hbGetChallenger)
AblAddr hbGetChallenger() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627760 ?hbGetFireRanges@@YAXXZ (hbGetFireRanges)
void hbGetFireRanges() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x006277c0 ?hbGetAttackers@@YAPAU_Type@@XZ (hbGetAttackers)
AblAddr hbGetAttackers() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627850 ?hbGetAttackerInfo@@YAPAU_Type@@XZ (hbGetAttackerInfo)
AblAddr hbGetAttackerInfo() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006278b0 ?hbGetTimeWithoutOrders@@YAPAU_Type@@XZ (hbGetTimeWithoutOrders)
AblAddr hbGetTimeWithoutOrders() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006278d0 ?hbSetChallenger@@YAPAU_Type@@XZ (hbSetChallenger)
AblAddr hbSetChallenger() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627950 ?hbSelectUnit@@YAPAU_Type@@XZ (hbSelectUnit)
AblAddr hbSelectUnit() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006279b0 ?hbSelectObject@@YAPAU_Type@@XZ (hbSelectObject)
AblAddr hbSelectObject() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627a10 ?hbSelectWarrior@@YAPAU_Type@@XZ (hbSelectWarrior)
AblAddr hbSelectWarrior() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627a70 ?hbGetWarriorStatus@@YAPAU_Type@@XZ (hbGetWarriorStatus)
AblAddr hbGetWarriorStatus() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627ad0 ?hbSelectContact@@YAPAU_Type@@XZ (hbSelectContact)
AblAddr hbSelectContact() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627b50 ?hbIsContact@@YAPAU_Type@@XZ (hbIsContact)
AblAddr hbIsContact() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627c00 ?hbGetContactStatus@@YAPAU_Type@@XZ (hbGetContactStatus)
AblAddr hbGetContactStatus() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627c60 ?hbGetContactId@@YAPAU_Type@@XZ (hbGetContactId)
AblAddr hbGetContactId() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627c80 ?hbGetContactRelativePosition@@YAPAU_Type@@XZ (hbGetContactRelativePosition)
AblAddr hbGetContactRelativePosition() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627d00 ?hbSetPotentialContact@@YAPAU_Type@@XZ (hbSetPotentialContact)
AblAddr hbSetPotentialContact() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627d80 ?hbSetGuardObjective@@YAPAU_Type@@XZ (hbSetGuardObjective)
AblAddr hbSetGuardObjective() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627de0 ?hbSetGuardPoint@@YAPAU_Type@@XZ (hbSetGuardPoint)
AblAddr hbSetGuardPoint() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627e40 ?hbSetGuardRadii@@YAPAU_Type@@XZ (hbSetGuardRadii)
AblAddr hbSetGuardRadii() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    getToken();
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627ed0 ?hbGetGuardObjective@@YAPAU_Type@@XZ (hbGetGuardObjective)
AblAddr hbGetGuardObjective() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627ef0 ?hbGetGuardPoint@@YAPAU_Type@@XZ (hbGetGuardPoint)
AblAddr hbGetGuardPoint() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627f50 ?hbGetGuardRadii@@YAPAU_Type@@XZ (hbGetGuardRadii)
AblAddr hbGetGuardRadii() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00627fd0 ?hbGetGuardDistanceTo@@YAPAU_Type@@XZ (hbGetGuardDistanceTo)
AblAddr hbGetGuardDistanceTo() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628030 ?hbHasMoveGoal@@YAPAU_Type@@XZ (hbHasMoveGoal)
AblAddr hbHasMoveGoal() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628050 ?hbHasMovePath@@YAPAU_Type@@XZ (hbHasMovePath)
AblAddr hbHasMovePath() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628070 ?hbSortWeapons@@YAXXZ (hbSortWeapons)
void hbSortWeapons() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00628120 ?hbTimeToImpact@@YAPAU_Type@@XZ (hbTimeToImpact)
AblAddr hbTimeToImpact() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006281a0 ?hbFireWeapon@@YAPAU_Type@@XZ (hbFireWeapon)
AblAddr hbFireWeapon() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628200 ?hbGetObjectPosition@@YAPAU_Type@@XZ (hbGetObjectPosition)
AblAddr hbGetObjectPosition() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628290 ?hbGetMoveOrder@@YAPAU_Type@@XZ (hbGetMoveOrder)
AblAddr hbGetMoveOrder() {
  if (curToken != TKN_SEMICOLON) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006282b0 ?hbGetAttackOrder@@YAPAU_Type@@XZ (hbGetAttackOrder)
AblAddr hbGetAttackOrder() {
  if (curToken != TKN_SEMICOLON) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006282d0 ?hbGetVisualRange@@YAPAU_Type@@XZ (hbGetVisualRange)
AblAddr hbGetVisualRange() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628330 ?hbGetTacOrder@@YAPAU_Type@@XZ (hbGetTacOrder)
AblAddr hbGetTacOrder() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006283f0 ?hbGetLastTacOrder@@YAPAU_Type@@XZ (hbGetLastTacOrder)
AblAddr hbGetLastTacOrder() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006284b0 ?hbGetUnitMates@@YAPAU_Type@@XZ (hbGetUnitMates)
AblAddr hbGetUnitMates() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628540 ?hbSetOrderMode@@YAPAU_Type@@XZ (hbSetOrderMode)
AblAddr hbSetOrderMode() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006285a0 ?hbWait@@YAPAU_Type@@XZ (hbWait)
AblAddr hbWait() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628620 ?hbMoveToPoint@@YAPAU_Type@@XZ (hbMoveToPoint)
AblAddr hbMoveToPoint() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006286b0 ?hbMoveToObject@@YAPAU_Type@@XZ (hbMoveToObject)
AblAddr hbMoveToObject() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628730 ?hbMoveToContact@@YAPAU_Type@@XZ (hbMoveToContact)
AblAddr hbMoveToContact() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_COMMA);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628790 ?hbOrderPowerUp@@YAPAU_Type@@XZ (hbOrderPowerUp)
AblAddr hbOrderPowerUp() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006287b0 ?hbOrderPowerDown@@YAPAU_Type@@XZ (hbOrderPowerDown)
AblAddr hbOrderPowerDown() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006287d0 ?hbOrderFormation@@YAPAU_Type@@XZ (hbOrderFormation)
AblAddr hbOrderFormation() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628830 ?hbGetFormation@@YAPAU_Type@@XZ (hbGetFormation)
AblAddr hbGetFormation() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628890 ?hbUseSpeed@@YAPAU_Type@@XZ (hbUseSpeed)
AblAddr hbUseSpeed() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006288f0 ?hbOrderAttackObject@@YAPAU_Type@@XZ (hbOrderAttackObject)
AblAddr hbOrderAttackObject() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628a00 ?hbOrderAttackContact@@YAPAU_Type@@XZ (hbOrderAttackContact)
AblAddr hbOrderAttackContact() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628ae0 ?hbAttackThreat@@YAPAU_Type@@XZ (hbAttackThreat)
AblAddr hbAttackThreat() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628c10 ?hbOpenFire@@YAPAU_Type@@XZ (hbOpenFire)
AblAddr hbOpenFire() {
  if (curToken != TKN_SEMICOLON) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628c30 ?hbUseFireRange@@YAPAU_Type@@XZ (hbUseFireRange)
AblAddr hbUseFireRange() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628c90 ?hbUseFireOdds@@YAPAU_Type@@XZ (hbUseFireOdds)
AblAddr hbUseFireOdds() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628cf0 ?hbDamageObject@@YAPAU_Type@@XZ (hbDamageObject)
AblAddr hbDamageObject() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628e50 ?hbSetAttackRadius@@YAPAU_Type@@XZ (hbSetAttackRadius)
AblAddr hbSetAttackRadius() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628eb0 ?hbOrderTest@@YAPAU_Type@@XZ (hbOrderTest)
AblAddr hbOrderTest() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628f10 ?hbPlaySmacker@@YAPAU_Type@@XZ (hbPlaySmacker)
AblAddr hbPlaySmacker() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00628f70 ?hbObjectChangeSides@@YAXXZ (hbObjectChangeSides)
void hbObjectChangeSides() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00628ff0 ?hbDistanceToObject@@YAPAU_Type@@XZ (hbDistanceToObject)
AblAddr hbDistanceToObject() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629070 ?hbDistanceToPosition@@YAPAU_Type@@XZ (hbDistanceToPosition)
AblAddr hbDistanceToPosition() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629100 ?hbObjectSuicide@@YAXXZ (hbObjectSuicide)
void hbObjectSuicide() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x00629150 ?hbObjectCreate@@YAPAU_Type@@XZ (hbObjectCreate)
AblAddr hbObjectCreate() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006291b0 ?hbObjectExists@@YAPAU_Type@@XZ (hbObjectExists)
AblAddr hbObjectExists() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629210 ?hbObjectStatus@@YAPAU_Type@@XZ (hbObjectStatus)
AblAddr hbObjectStatus() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629270 ?hbObjectStatusCount@@YAPAU_Type@@XZ (hbObjectStatusCount)
AblAddr hbObjectStatusCount() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return 0;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00629300 ?hbObjectVisible@@YAPAU_Type@@XZ (hbObjectVisible)
AblAddr hbObjectVisible() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629380 ?hbObjectSide@@YAPAU_Type@@XZ (hbObjectSide)
AblAddr hbObjectSide() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006293e0 ?hbObjectCommander@@YAPAU_Type@@XZ (hbObjectCommander)
AblAddr hbObjectCommander() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629440 ?hbObjectClass@@YAPAU_Type@@XZ (hbObjectClass)
AblAddr hbObjectClass() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006294a0 ?hbInArea@@YAPAU_Type@@XZ (hbInArea)
AblAddr hbInArea() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return BooleanTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629590 ?hbSetTimer@@YAPAU_Type@@XZ (hbSetTimer)
AblAddr hbSetTimer() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((t != IntegerTypePtr) && (t != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629620 ?hbChkTimer@@YAPAU_Type@@XZ (hbChkTimer)
AblAddr hbChkTimer() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629680 ?hbEndTimer@@YAXXZ (hbEndTimer)
void hbEndTimer() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x006296d0 ?hbSetObjectiveTimer@@YAPAU_Type@@XZ (hbSetObjectiveTimer)
AblAddr hbSetObjectiveTimer() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((t != IntegerTypePtr) && (t != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629760 ?hbCheckObjectiveTimer@@YAPAU_Type@@XZ (hbCheckObjectiveTimer)
AblAddr hbCheckObjectiveTimer() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006297c0 ?hbSetObjectiveStatus@@YAPAU_Type@@XZ (hbSetObjectiveStatus)
AblAddr hbSetObjectiveStatus() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629840 ?hbCheckObjectiveStatus@@YAPAU_Type@@XZ (hbCheckObjectiveStatus)
AblAddr hbCheckObjectiveStatus() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006298a0 ?hbSetObjectiveType@@YAPAU_Type@@XZ (hbSetObjectiveType)
AblAddr hbSetObjectiveType() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629920 ?hbCheckObjectiveType@@YAPAU_Type@@XZ (hbCheckObjectiveType)
AblAddr hbCheckObjectiveType() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629980 ?hbPlayDigitalMusic@@YAPAU_Type@@XZ (hbPlayDigitalMusic)
AblAddr hbPlayDigitalMusic() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006299e0 ?hbStopMusic@@YAPAU_Type@@XZ (hbStopMusic)
AblAddr hbStopMusic() {
  if (curToken == TKN_LPAREN) {
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629a10 ?hbPlaySoundEffect@@YAPAU_Type@@XZ (hbPlaySoundEffect)
AblAddr hbPlaySoundEffect() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629a70 ?hbPlayVideo@@YAPAU_Type@@XZ (hbPlayVideo)
AblAddr hbPlayVideo() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629ad0 ?hbFileExists@@YAPAU_Type@@XZ (hbFileExists)
AblAddr hbFileExists() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != CharTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return BooleanTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629b30 ?hbPlaySpeech@@YAPAU_Type@@XZ (hbPlaySpeech)
AblAddr hbPlaySpeech() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629bb0 ?hbPlayBetty@@YAPAU_Type@@XZ (hbPlayBetty)
AblAddr hbPlayBetty() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629c10 ?hbSetRadio@@YAPAU_Type@@XZ (hbSetRadio)
AblAddr hbSetRadio() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629c90 ?hbSetObjActive@@YAPAU_Type@@XZ (hbSetObjActive)
AblAddr hbSetObjActive() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629d10 ?hbObjWithdraw@@YAPAU_Type@@XZ (hbObjWithdraw)
AblAddr hbObjWithdraw() {
  if (curToken != TKN_SEMICOLON) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629d30 ?hbObjInWithdraw@@YAPAU_Type@@XZ (hbObjInWithdraw)
AblAddr hbObjInWithdraw() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629d90 ?hbObjTypeId@@YAPAU_Type@@XZ (hbObjTypeId)
AblAddr hbObjTypeId() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629df0 ?hbTerrainObjectId@@YAPAU_Type@@XZ (hbTerrainObjectId)
AblAddr hbTerrainObjectId() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629e70 ?hbVehicleId@@YAPAU_Type@@XZ (hbVehicleId)
AblAddr hbVehicleId() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629ef0 ?hbGetWeaponAmmo@@YAPAU_Type@@XZ (hbGetWeaponAmmo)
AblAddr hbGetWeaponAmmo() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629f70 ?hbGetSensors@@YAPAU_Type@@XZ (hbGetSensors)
AblAddr hbGetSensors() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00629fd0 ?hbGetBRValue@@YAPAU_Type@@XZ (hbGetBRValue)
AblAddr hbGetBRValue() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a030 ?hbSetBRValue@@YAXXZ (hbSetBRValue)
void hbSetBRValue() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062a0b0 ?hbGetArmor@@YAPAU_Type@@XZ (hbGetArmor)
AblAddr hbGetArmor() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a110 ?hbGetMaxArmor@@YAPAU_Type@@XZ (hbGetMaxArmor)
AblAddr hbGetMaxArmor() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a170 ?hbGetPilotId@@YAPAU_Type@@XZ (hbGetPilotId)
AblAddr hbGetPilotId() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a1d0 ?hbGetPilotWounds@@YAPAU_Type@@XZ (hbGetPilotWounds)
AblAddr hbGetPilotWounds() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a230 ?hbSetPilotWounds@@YAXXZ (hbSetPilotWounds)
void hbSetPilotWounds() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062a2b0 ?hbGetObjActive@@YAPAU_Type@@XZ (hbGetObjActive)
AblAddr hbGetObjActive() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a310 ?hbGetObjDamage@@YAPAU_Type@@XZ (hbGetObjDamage)
AblAddr hbGetObjDamage() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a370 ?hbGetObjDmgPts@@YAPAU_Type@@XZ (hbGetObjDmgPts)
AblAddr hbGetObjDmgPts() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a3d0 ?hbGetObjMaxDmg@@YAPAU_Type@@XZ (hbGetObjMaxDmg)
AblAddr hbGetObjMaxDmg() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a430 ?hbSetObjDamage@@YAXXZ (hbSetObjDamage)
void hbSetObjDamage() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062a4b0 ?hbSetObjectivePos@@YAXXZ (hbSetObjectivePos)
void hbSetObjectivePos() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((t != IntegerTypePtr) && (t != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((t != IntegerTypePtr) && (t != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((t != IntegerTypePtr) && (t != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062a5a0 ?hbGetGlobalValue@@YAPAU_Type@@XZ (hbGetGlobalValue)
AblAddr hbGetGlobalValue() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a600 ?hbSetGlobalValue@@YAXXZ (hbSetGlobalValue)
void hbSetGlobalValue() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((t != IntegerTypePtr) && (t != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062a680 ?hbSetSensorRange@@YAPAU_Type@@XZ (hbSetSensorRange)
AblAddr hbSetSensorRange() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a700 ?hbSetTonnage@@YAXXZ (hbSetTonnage)
void hbSetTonnage() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062a780 ?hbSetExplDmg@@YAXXZ (hbSetExplDmg)
void hbSetExplDmg() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062a800 ?hbSetExplRad@@YAXXZ (hbSetExplRad)
void hbSetExplRad() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062a880 ?hbSetSalvage@@YAPAU_Type@@XZ (hbSetSalvage)
AblAddr hbSetSalvage() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return BooleanTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a930 ?hbSetSalvageStatus@@YAPAU_Type@@XZ (hbSetSalvageStatus)
AblAddr hbSetSalvageStatus() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return BooleanTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062a9b0 ?hbSetAnimation@@YAXXZ (hbSetAnimation)
void hbSetAnimation() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062aa50 ?hbPlayWave@@YAXXZ (hbPlayWave)
void hbPlayWave() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062aad0 ?hbSetRevealed@@YAXXZ (hbSetRevealed)
void hbSetRevealed() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((t != IntegerTypePtr) && (t != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062ab90 ?hbGetSalvage@@YAXXZ (hbGetSalvage)
void hbGetSalvage() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != IntegerTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062ac80 ?hbRefit@@YAXXZ (hbRefit)
void hbRefit() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062ad00 ?hbCaptureObject@@YAXXZ (hbCaptureObject)
void hbCaptureObject() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062ad80 ?hbSetCaptured@@YAXXZ (hbSetCaptured)
void hbSetCaptured() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062add0 ?hbSetCaptureable@@YAXXZ (hbSetCaptureable)
void hbSetCaptureable() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062ae50 ?hbIsCaptured@@YAPAU_Type@@XZ (hbIsCaptured)
AblAddr hbIsCaptured() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062aeb0 ?hbIsCapturable@@YAPAU_Type@@XZ (hbIsCapturable)
AblAddr hbIsCapturable() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return BooleanTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062af10 ?hbWasEverCapturable@@YAPAU_Type@@XZ (hbWasEverCapturable)
AblAddr hbWasEverCapturable() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return BooleanTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062af70 ?hbSetBuildingName@@YAXXZ (hbSetBuildingName)
void hbSetBuildingName() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062aff0 ?hbCallStrike@@YAXXZ (hbCallStrike)
void hbCallStrike() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b120 ?hbCallStrikeEx@@YAXXZ (hbCallStrikeEx)
void hbCallStrikeEx() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != BooleanTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b270 ?hbLoadElementals@@YAXXZ (hbLoadElementals)
void hbLoadElementals() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b2c0 ?hbDeployElementals@@YAXXZ (hbDeployElementals)
void hbDeployElementals() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b310 ?hbAddPrisoner@@YAPAU_Type@@XZ (hbAddPrisoner)
AblAddr hbAddPrisoner() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062b390 ?hbSetTrainSpeed@@YAXXZ (hbSetTrainSpeed)
void hbSetTrainSpeed() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b410 ?hbLockGateOpen@@YAXXZ (hbLockGateOpen)
void hbLockGateOpen() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b460 ?hbLockGateClosed@@YAXXZ (hbLockGateClosed)
void hbLockGateClosed() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b4b0 ?hbReleaseGateLock@@YAXXZ (hbReleaseGateLock)
void hbReleaseGateLock() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b500 ?hbIsGateOpen@@YAPAU_Type@@XZ (hbIsGateOpen)
AblAddr hbIsGateOpen() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return BooleanTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062b560 ?hbGetRelPosPoint@@YAXXZ (hbGetRelPosPoint)
void hbGetRelPosPoint() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b670 ?hbGetUnitStatus@@YAPAU_Type@@XZ (hbGetUnitStatus)
AblAddr hbGetUnitStatus() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return RealTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062b6d0 ?hbGetRelPosObject@@YAXXZ (hbGetRelPosObject)
void hbGetRelPosObject() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if ((typ(t)->form != FRM_ARRAY) || (typ(t)->info.array.elementTypePtr != RealTypePtr)) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b7e0 ?hbRepair@@YAXXZ (hbRepair)
void hbRepair() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != RealTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062b860 ?hbGetFixed@@YAPAU_Type@@XZ (hbGetFixed)
AblAddr hbGetFixed() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062b910 ?hbGetRepairState@@YAPAU_Type@@XZ (hbGetRepairState)
AblAddr hbGetRepairState() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062b970 ?hbIsTeamTargeting@@YAPAU_Type@@XZ (hbIsTeamTargeting)
AblAddr hbIsTeamTargeting() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return BooleanTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062ba20 ?hbSendMessage@@YAPAU_Type@@XZ (hbSendMessage)
AblAddr hbSendMessage() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return 0;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0062baa0 ?hbGetMessage@@YAPAU_Type@@XZ (hbGetMessage)
AblAddr hbGetMessage() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062bb00 ?hbGetHomeTeam@@YAPAU_Type@@XZ (hbGetHomeTeam)
AblAddr hbGetHomeTeam() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062bb20 ?hbGetStrikes@@YAPAU_Type@@XZ (hbGetStrikes)
AblAddr hbGetStrikes() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return IntegerTypePtr;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062bba0 ?hbSetStrikes@@YAXXZ (hbSetStrikes)
void hbSetStrikes() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062bc40 ?hbAddStrikes@@YAXXZ (hbAddStrikes)
void hbAddStrikes() {
  AblAddr t;
  if (curToken == TKN_LPAREN) {
    getToken();
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_COMMA, ABL_ERR_SYNTAX_MISSING_COMMA);
    t = expression();
    t = baseType(t);
    if (t != IntegerTypePtr) {
      syntaxError(ABL_ERR_SYNTAX_INCOMPATIBLE_TYPES);
    }
    ifTokenGetElseError(TKN_RPAREN, ABL_ERR_SYNTAX_MISSING_RPAREN);
    return;
  }
  syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
}

// MCX.EXE 2.99.7.2601 @ 0x0062bce0 ?hbIsServer@@YAPAU_Type@@XZ (hbIsServer)
AblAddr hbIsServer() {
  if (curToken == TKN_LPAREN) {
    syntaxError(ABL_ERR_SYNTAX_WRONG_NUMBER_OF_PARAMS);
  }
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062bd00 ?standardRoutineCall@@YAPAU_Type@@PAU_SymTableNode@@@Z (standardRoutineCall)
AblAddr standardRoutineCall(AblAddr routineIdPtr) {
  AblAddr t;
  switch (sym(routineIdPtr)->defn.routine.key) {
  case 2:
    stdReturn();
    break;
  case 3:
    stdPrint();
    return 0;
  case 4:
    t = stdConcat();
    return t;
  case 5:
    t = stdAbs();
    return t;
  case 6:
    t = stdRound();
    return t;
  case 7:
    t = stdSqrt();
    return t;
  case 8:
    t = stdTrunc();
    return t;
  case 9:
    t = stdRandom();
    return t;
  case 10:
    t = stdSetMaxLoops();
    return t;
  case 0xb:
    t = stdFatal();
    return t;
  case 0xc:
    t = stdAssert();
    return t;
  case 0xd:
  case 0x10:
  case 0x11:
  case 0x12:
    t = stdGetModHandle();
    return t;
  case 0xe:
    t = stdGetModName();
    return t;
  case 0xf:
    stdSetModName();
    return 0;
  case 0x13:
    t = hbGetId();
    return t;
  case 0x14:
    t = hbGetTime();
    return t;
  case 0x15:
    t = hbGetTimeLeft();
    return t;
  case 0x16:
    t = hbGetWarriorStatus();
    return t;
  case 0x18:
    t = hbSelectWarrior();
    return t;
  case 0x19:
    t = hbSelectObject();
    return t;
  case 0x1a:
    t = hbGetContacts();
    return t;
  case 0x1b:
    t = hbGetEnemyCount();
    return t;
  case 0x1c:
    t = hbSelectContact();
    return t;
  case 0x1d:
    t = hbGetContactId();
    return t;
  case 0x1e:
    t = hbIsContact();
    return t;
  case 0x1f:
    t = hbGetContactStatus();
    return t;
  case 0x20:
    t = hbGetContactRelativePosition();
    return t;
  case 0x21:
    t = hbSetGuardObjective();
    return t;
  case 0x22:
    t = hbSetGuardPoint();
    return t;
  case 0x23:
    t = hbSetGuardRadii();
    return t;
  case 0x24:
    t = hbGetGuardObjective();
    return t;
  case 0x25:
    t = hbGetGuardPoint();
    return t;
  case 0x26:
    t = hbGetGuardRadii();
    return t;
  case 0x27:
    t = hbGetGuardDistanceTo();
    return t;
  case 0x28:
    t = hbGetTarget();
    return t;
  case 0x29:
    hbSetTarget();
    return 0;
  case 0x2a:
  case 0x2b:
  case 0x2c:
    t = hbGetWeapons();
    return t;
  case 0x2d:
    t = hbGetWeaponShots();
    return t;
  case 0x2e:
    t = hbGetWeaponRanges();
    return t;
  case 0x2f:
    t = hbGetObjectPosition();
    return t;
  case 0x30:
    t = hbGetMemoryInteger();
    return t;
  case 0x31:
    t = hbGetMemoryReal();
    return t;
  case 0x32:
    t = hbGetAlarmTriggers();
    return t;
  case 0x33:
    t = hbGetChallenger();
    return t;
  case 0x34:
    hbGetFireRanges();
    return 0;
  case 0x35:
    t = hbGetAttackers();
    return t;
  case 0x36:
    t = hbGetAttackerInfo();
    return t;
  case 0x37:
    t = hbSetChallenger();
    return t;
  case 0x38:
    t = hbGetTimeWithoutOrders();
    return t;
  case 0x39:
    t = hbSetRadio();
    return t;
  case 0x3a:
  case 0x3b:
  case 0x3c:
    hbSetMode();
    return 0;
  case 0x3d:
    hbSetUpdateTime();
    return 0;
  case 0x3e:
    hbSetMoveGoal();
    return 0;
  case 0x3f:
    hbSetMemoryInteger();
    return 0;
  case 0x40:
    hbSetMemoryReal();
    return 0;
  case 0x43:
    t = hbStartFieldScan();
    return t;
  case 0x44:
  case 0x45:
    t = hbStartContactScan();
    return t;
  case 0x46:
    t = hbStartMovePath();
    return t;
  case 0x47:
    t = hbStartVehicleScan();
    return t;
  case 0x48:
    t = hbHasMoveGoal();
    return t;
  case 0x49:
    t = hbHasMovePath();
    return t;
  case 0x4a:
    hbSortWeapons();
    return 0;
  case 0x4b:
    t = hbTimeToImpact();
    return t;
  case 0x4c:
    t = hbFireWeapon();
    return t;
  case 0x4d:
    t = hbGetVisualRange();
    return t;
  case 0x4e:
    t = hbGetUnitMates();
    return t;
  case 0x4f:
    t = hbGetTacOrder();
    return t;
  case 0x50:
    t = hbGetLastTacOrder();
    return t;
  case 0x51:
    t = hbSetOrderMode();
    return t;
  case 0x53:
    t = hbWait();
    return t;
  case 0x54:
    t = hbMoveToPoint();
    return t;
  case 0x55:
    t = hbMoveToObject();
    return t;
  case 0x56:
    t = hbMoveToContact();
    return t;
  case 0x59:
    t = hbOrderPowerUp();
    return t;
  case 0x5a:
    t = hbOrderPowerDown();
    return t;
  case 0x5b:
    t = hbOrderAttackObject();
    return t;
  case 0x5c:
    t = hbOrderAttackContact();
    return t;
  case 0x5d:
    t = hbAttackThreat();
    return t;
  case 0x61:
    t = hbObjWithdraw();
    return t;
  case 99:
    t = hbOpenFire();
    return t;
  case 0x65:
    t = hbDamageObject();
    return t;
  case 0x66:
    t = hbSetAttackRadius();
    return t;
  case 0x67:
    t = hbOrderTest();
    return t;
  case 0x68:
    t = hbPlaySmacker();
    return t;
  case 0x69:
    t = hbFileExists();
    return t;
  case 0x6a:
    hbObjectChangeSides();
    return 0;
  case 0x6b:
    t = hbDistanceToObject();
    return t;
  case 0x6c:
    t = hbDistanceToPosition();
    return t;
  case 0x6d:
    hbObjectSuicide();
    return 0;
  case 0x6e:
    t = hbObjectCreate();
    return t;
  case 0x6f:
    t = hbObjectExists();
    return t;
  case 0x70:
    t = hbObjectStatus();
    return t;
  case 0x71:
    t = hbObjectVisible();
    return t;
  case 0x72:
    t = hbObjectClass();
    return t;
  case 0x73:
    t = hbObjectSide();
    return t;
  case 0x74:
    t = hbObjectCommander();
    return t;
  case 0x75:
    t = hbSetTimer();
    return t;
  case 0x76:
    t = hbChkTimer();
    return t;
  case 0x77:
    hbEndTimer();
    return 0;
  case 0x78:
    t = hbSetObjectiveTimer();
    return t;
  case 0x79:
    t = hbCheckObjectiveTimer();
    return t;
  case 0x7a:
    t = hbSetObjectiveStatus();
    return t;
  case 0x7b:
    t = hbCheckObjectiveStatus();
    return t;
  case 0x7c:
    t = hbSetObjectiveType();
    return t;
  case 0x7d:
    t = hbCheckObjectiveType();
    return t;
  case 0x7e:
    t = hbPlayDigitalMusic();
    return t;
  case 0x7f:
    t = hbStopMusic();
    return t;
  case 0x80:
    t = hbPlaySoundEffect();
    return t;
  case 0x81:
    t = hbPlayVideo();
    return t;
  case 0x82:
    t = hbPlaySpeech();
    return t;
  case 0x83:
    t = hbPlayBetty();
    return t;
  case 0x84:
    t = hbSetObjActive();
    return t;
  case 0x85:
    t = hbObjInWithdraw();
    return t;
  case 0x86:
    t = hbObjTypeId();
    return t;
  case 0x87:
    t = hbTerrainObjectId();
    return t;
  case 0x88:
    t = hbVehicleId();
    return t;
  case 0x89:
    t = hbGetWeaponAmmo();
    return t;
  case 0x8a:
    t = hbObjectStatusCount();
    return t;
  case 0x8b:
    t = hbInArea();
    return t;
  case 0x8c:
    hbGetRelPosPoint();
    return 0;
  case 0x8d:
    hbGetRelPosObject();
    return 0;
  case 0x8e:
    t = hbGetSensors();
    return t;
  case 0x8f:
    t = hbGetBRValue();
    return t;
  case 0x90:
    hbGetBRValue();
    return 0;
  case 0x91:
    t = hbGetArmor();
    return t;
  case 0x92:
    t = hbGetMaxArmor();
    return t;
  case 0x93:
    t = hbGetPilotId();
    return t;
  case 0x94:
    t = hbGetPilotWounds();
    return t;
  case 0x95:
    hbSetPilotWounds();
    return 0;
  case 0x96:
    t = hbGetObjActive();
    return t;
  case 0x97:
    t = hbGetObjDmgPts();
    return t;
  case 0x98:
    t = hbGetObjMaxDmg();
    return t;
  case 0x99:
    t = hbGetObjDamage();
    return t;
  case 0x9a:
    hbSetObjDamage();
    return 0;
  case 0x9b:
    t = hbGetGlobalValue();
    return t;
  case 0x9c:
    hbSetGlobalValue();
    return 0;
  case 0x9d:
    hbSetObjectivePos();
    return 0;
  case 0xa0:
    t = hbSetPotentialContact();
    return t;
  case 0xa1:
    t = hbSetSensorRange();
    return t;
  case 0xa2:
    hbSetTonnage();
    return 0;
  case 0xa3:
    hbPlayWave();
    return 0;
  case 0xa4:
    hbSetExplDmg();
    return 0;
  case 0xa5:
    hbSetExplRad();
    return 0;
  case 0xa6:
    hbGetSalvage();
    return 0;
  case 0xa7:
    t = hbSetSalvage();
    return t;
  case 0xa8:
    t = hbSetSalvageStatus();
    return t;
  case 0xa9:
    hbSetAnimation();
    return 0;
  case 0xaa:
    hbSetRevealed();
    return 0;
  case 0xab:
    hbRefit();
    return 0;
  case 0xac:
    hbCaptureObject();
    return 0;
  case 0xad:
    hbSetCaptured();
    return 0;
  case 0xae:
    hbSetCaptureable();
    return 0;
  case 0xaf:
    t = hbIsCaptured();
    return t;
  case 0xb0:
    t = hbIsCapturable();
    return t;
  case 0xb1:
    t = hbWasEverCapturable();
    return t;
  case 0xb2:
    hbSetBuildingName();
    return 0;
  case 0xb3:
    hbCallStrike();
    return 0;
  case 0xb4:
    hbLoadElementals();
    return 0;
  case 0xb5:
    hbDeployElementals();
    return 0;
  case 0xb6:
    hbAddPrisoner();
    return 0;
  case 0xb7:
    hbSetTrainSpeed();
    return 0;
  case 0xb8:
    hbLockGateOpen();
    return 0;
  case 0xb9:
    hbLockGateClosed();
    return 0;
  case 0xba:
    hbReleaseGateLock();
    return 0;
  case 0xbb:
    t = hbIsGateOpen();
    return t;
  case 0xbc:
    hbCallStrikeEx();
    return 0;
  case 0xbd:
    t = hbGetUnitStatus();
    return t;
  case 0xbe:
    hbRepair();
    return 0;
  case 0xbf:
    t = hbGetFixed();
    return t;
  case 0xc0:
    t = hbGetRepairState();
    return t;
  case 0xc1:
    t = hbIsTeamTargeting();
    return t;
  case 0xc2:
    t = hbSendMessage();
    return t;
  case 0xc3:
    t = hbGetMessage();
    return t;
  case 0xc4:
    t = hbGetHomeTeam();
    return t;
  case 0xc5:
    hbSetStrikes();
    return 0;
  case 0xc6:
    t = hbGetStrikes();
    return t;
  case 199:
    t = hbIsServer();
    return t;
  case 200:
    hbAddStrikes();
    return 0;
  }
  return 0;
}
