// abl\Ablscan: the scanner, from the source's characters to tokens (the original's L:\mcx\abl\Ablscan.cpp). MC1-49.
// docs/abl.md, "Reading the source".
#include <cstdio>
#include <cstring>
#include <ctime>

#include "Lib/File.h"
#include "Lib/aError.h"
#include "abl/ablgen.h"
#include "crt/ftol.h"

char curChar = 0;                    // 0x007c5934
TokenCodeType curToken = TKN_NONE;   // 0x007d6954
Literal curLiteral = {};             // 0x007c4528
int32_t charTable[256] = {};         // 0x007c4d34
// FIX (A): two bytes of slack. readLineEx ends a line of the buffer's full length one byte past it (into the
// SourceFiles table that follows in the original).
char sourceBuffer[0x800 + 2] = {};   // 0x007c5938
char tokenString[0x800] = {};        // 0x007c5134
char wordString[0x800] = {};         // 0x007d6154
char* bufferp = sourceBuffer;        // 0x0078c298
char* tokenp = tokenString;          // 0x0078c29c
int32_t lineNumber = 0;              // 0x007d6a68
int32_t FileNumber = 0;              // 0x007d6a6c
File* sourceFile = nullptr;          // 0x007d6a70
int32_t printFlag = 1;               // 0x0078c294
int32_t blockFlag = 0;               // 0x007d6a74
int32_t blockType = 0;               // 0x007d6a78
int32_t DumbGetCharOn = 0;           // 0x007d6a84
int32_t NumOpenFiles = 0;            // 0x007d6a88
int32_t NumSourceFiles = 0;          // 0x007d6a8c
int32_t bufferOffset = 0;            // 0x007d6a90
int32_t digitCount = 0;              // 0x007d6a94
int32_t countError = 0;              // 0x007d6a98
int32_t pageNumber = 0;              // 0x007d6a9c
int32_t lineCount = 0x32;            // 0x0078c2a0
int32_t eofFlag = 0;                 // 0x007d86e0
char SourceFiles[256][256] = {};     // 0x007c6138
// FIX (A): one slot more than the original's six. closeSourceFile clears the slot above the one it closes, which
// with all six open is past the table (inside curLiteral's string in the original).
SourceFile openFiles[7] = {};        // 0x007c3ee0
char sourceName[256] = {};           // 0x007d6958
char date[28] = {};                  // 0x007d6138

const char* const TokenStrings[NUM_TOKENS] = {  // 0x0078c180
    "{BAD TOKEN}", "{IDENTIFIER}", "{NUMBER}", "{TYPE}", "{STRING}", "*", "(", ")", "-", "+", "=", "[", "]", ":",
    ";", "<", ">", ",", ".", "/", "==", "<=", ">=", "<>", "{EOF}", "{ERROR}", "code", "orders", "and", "switch",
    "case", "const", "div", "do", "of", "else", "endif", "endwhile", "endfor", "endfunction", "endmodule",
    "endlibrary", "endvar", "endcode", "endcase", "endswitch", "for", "function", "if", "mod", "not", "or",
    "repeat", "then", "to", "until", "var", "@", "while", "elsif", "return", "module", "library", "eternal",
    "static", "#", "{UNEXPECTED TOKEN}", "{STATEMENT MARKER}", "{ADDRESS MARKER}"};

namespace {
struct ReservedWord {
  const char* string;
  TokenCodeType tokenCode;
};
// The reserved words by length (reservedWordTable, 0x0078c0f8, each list ending in a null word). No "orders", "of",
// "div", "endvar", "endcode", "elsif" or "return": they scan as identifiers (docs/abl.md, "Tokens").
const ReservedWord rw2[] = {{"if", TKN_IF}, {"or", TKN_OR}, {"do", TKN_DO}, {"to", TKN_TO}, {nullptr, TKN_NONE}};
const ReservedWord rw3[] = {{"and", TKN_AND}, {"for", TKN_FOR}, {"mod", TKN_MOD}, {"not", TKN_NOT},
                            {"var", TKN_VAR}, {nullptr, TKN_NONE}};
const ReservedWord rw4[] = {{"else", TKN_ELSE}, {"then", TKN_THEN}, {"case", TKN_CASE}, {"code", TKN_CODE},
                            {"type", TKN_TYPE}, {nullptr, TKN_NONE}};
const ReservedWord rw5[] = {{"const", TKN_CONST}, {"until", TKN_UNTIL}, {"while", TKN_WHILE},
                            {"endif", TKN_END_IF}, {nullptr, TKN_NONE}};
const ReservedWord rw6[] = {{"module", TKN_MODULE}, {"repeat", TKN_REPEAT}, {"endfor", TKN_END_FOR},
                            {"switch", TKN_SWITCH}, {"static", TKN_STATIC}, {nullptr, TKN_NONE}};
const ReservedWord rw7[] = {{"endcase", TKN_END_CASE}, {"eternal", TKN_ETERNAL}, {"library", TKN_LIBRARY},
                            {nullptr, TKN_NONE}};
const ReservedWord rw8[] = {{"function", TKN_FUNCTION}, {"endwhile", TKN_END_WHILE}, {nullptr, TKN_NONE}};
const ReservedWord rw9[] = {{"endswitch", TKN_END_SWITCH}, {"endmodule", TKN_END_MODULE}, {nullptr, TKN_NONE}};
const ReservedWord rw10[] = {{"endlibrary", TKN_END_LIBRARY}, {nullptr, TKN_NONE}};
const ReservedWord rw11[] = {{"endfunction", TKN_END_FUNCTION}, {nullptr, TKN_NONE}};
const ReservedWord* const reservedWordTable[12] = {nullptr, nullptr, rw2, rw3, rw4,  rw5,
                                                   rw6,     rw7,     rw8, rw9, rw10, rw11};

// FIX (A): the original indexes charTable with a signed char, so a byte of 0x80 or more reads the 512 bytes before
// the table. Here it reads the table's own entry for it (3, special). No script on the disc has such a byte.
inline int32_t charCode(char c) { return charTable[static_cast<uint8_t>(c)]; }

// The table as ABLi_init and initScanner fill it: 3 (special) but for digits 1, letters 0, '"' 2 and 0x7f 4 (EOF).
void fillCharTable() {
  for (int32_t& c : charTable) c = CHR_SPECIAL;
  for (int i = '0'; i <= '9'; i++) charTable[i] = CHR_DIGIT;
  for (int i = 'A'; i <= 'Z'; i++) charTable[i] = CHR_LETTER;
  for (int i = 'a'; i <= 'z'; i++) charTable[i] = CHR_LETTER;
  charTable['"'] = CHR_DQUOTE;
  charTable[0x7f] = CHR_EOF;
}
}  // namespace

const TokenCodeType statementStartList[] = {TKN_FOR, TKN_IF, TKN_REPEAT, TKN_WHILE, TKN_SWITCH, TKN_IDENTIFIER,
                                            TKN_NONE};  // 0x0078c128
const TokenCodeType statementEndList[] = {TKN_SEMICOLON,    TKN_END_IF, TKN_END_WHILE, TKN_END_FOR, TKN_END_SWITCH,
                                          TKN_END_FUNCTION, TKN_ELSE,   TKN_ELSIF,     TKN_UNTIL,   TKN_EOF,
                                          TKN_NONE};  // 0x0078c144
const TokenCodeType declarationStartList[] = {TKN_CONST, TKN_VAR, TKN_FUNCTION, TKN_NONE};  // 0x0078c170

void ablFillCharTable() { fillCharTable(); }

// MCX.EXE 2.99.7.2601 @ 0x006254e0 ?isReservedWord@@YAHXZ (isReservedWord)
int isReservedWord() {
  int32_t wordLength = static_cast<int32_t>(strlen(wordString));
  if (wordLength >= 2 && wordLength <= 11) {
    const ReservedWord* rwp = reservedWordTable[wordLength];
    if (rwp) {
      for (; rwp->string; rwp++) {
        if (strcmp(wordString, rwp->string) == 0) {
          curToken = rwp->tokenCode;
          return 1;
        }
      }
    }
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00625570 ?initScanner@@YAXPAD@Z (initScanner)
// Never called; preserved (ABLi_preProcess opens the source through openSourceFile).
void initScanner(const char* fileName) {
  fillCharTable();
  if (fileName) {
    sourceFile = new File;
    if (sourceFile->open(fileName, READ, 0x32) != 0) {
      syntaxError(ABL_ERR_SYNTAX_SOURCE_FILE_OPEN);
      curToken = TKN_ERROR;
    }
    sourceBuffer[0] = 0;
    bufferp = sourceBuffer;
    getChar();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00625630 ?quitScanner@@YAXXZ (quitScanner)
// Never called; preserved.
void quitScanner() {
  sourceFile->close();
  delete sourceFile;
  sourceFile = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00625670 ?skipLineComment@@YAXXZ (skipLineComment)
void skipLineComment() {
  curChar = ' ';
  *bufferp = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00625680 ?skipBlockComment@@YAXXZ (skipBlockComment)
// An unclosed comment is an error at the end of the file, and then (the error being Fatal) reads on.
void skipBlockComment() {
  DumbGetCharOn = 1;
  getChar();
  getChar();
  for (;;) {
    while (curChar != '*') {
      if (curChar == '\x04') {  // never true: the end of the file is 0x7f, so an unclosed comment never ends
        syntaxError(ABL_ERR_SYNTAX_UNEXPECTED_EOF);
        curToken = TKN_ERROR;
        break;
      }
      getChar();
    }
    getChar();
    if (curChar == '/') {
      curChar = ' ';
      DumbGetCharOn = 0;
      return;
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006256f0 ?skipBlanks@@YAXXZ (skipBlanks)
void skipBlanks() {
  while (curChar == ' ') getChar();
}

// MCX.EXE 2.99.7.2601 @ 0x00625710 ?languageDirective@@YAXXZ (languageDirective)
// '#' and a word: include "file" (as named), include_ "file" (beside the module's first source file), assert_on,
// assert_off, print_on, print_off, stringfuncs_on, stringfuncs_off. docs/abl.md, "Directives".
void languageDirective() {
  char directive[32];
  char fileName[128];
  char fullPath[256];
  DumbGetCharOn = 1;
  getChar();
  int32_t i = 0;
  for (; curChar != ' ' && curChar != '\n' && curChar != '\r' && i < 0x1f; i++) {
    directive[i] = curChar;
    getChar();
  }
  directive[i] = 0;
  const char* openName;
  if (strcmp(directive, "include") == 0) {
    getChar();
    if (curChar != '"') {
      syntaxError(ABL_ERR_SYNTAX_BAD_LANGUAGE_DIRECTIVE_USAGE);
      curToken = TKN_ERROR;
      return;
    }
    getChar();
    for (i = 0; curChar != '"' && i < 0x7f; i++) {
      fileName[i] = curChar;
      getChar();
    }
    fileName[i] = 0;
    DumbGetCharOn = 0;
    openName = fileName;
  } else if (strcmp(directive, "include_") == 0) {
    getChar();
    if (curChar != '"') {
      syntaxError(ABL_ERR_SYNTAX_BAD_LANGUAGE_DIRECTIVE_USAGE);
      curToken = TKN_ERROR;
      return;
    }
    getChar();
    for (i = 0; curChar != '"' && i < 0x7f; i++) {
      fileName[i] = curChar;
      getChar();
    }
    fileName[i] = 0;
    // The directory of the module's own source (the first file), then the name.
    int32_t last = static_cast<int32_t>(strlen(SourceFiles[0])) - 1;
    DumbGetCharOn = 0;
    while (last >= 0 && SourceFiles[0][last] != '\\') last--;
    if (last == -1) {
      strcpy(fullPath, fileName);
    } else {
      strcpy(fullPath, SourceFiles[0]);
      fullPath[last + 1] = 0;
      strcat(fullPath, fileName);
    }
    openName = fullPath;
  } else {
    if (strcmp(directive, "assert_on") == 0) {
      AssertEnabled = 1;
    } else if (strcmp(directive, "assert_off") == 0) {
      AssertEnabled = 0;
    } else if (strcmp(directive, "print_on") == 0) {
      PrintEnabled = 1;
    } else if (strcmp(directive, "print_off") == 0) {
      PrintEnabled = 0;
    } else if (strcmp(directive, "stringfuncs_on") == 0) {
      StringFunctionsEnabled = 1;
    } else if (strcmp(directive, "stringfuncs_off") == 0) {
      StringFunctionsEnabled = 0;
    } else {
      // DumbGetCharOn stays on (so does the include's when the '"' is missing): the error is Fatal in the game.
      syntaxError(ABL_ERR_SYNTAX_UNKNOWN_LANGUAGE_DIRECTIVE);
      curToken = TKN_ERROR;
      return;
    }
    DumbGetCharOn = 0;
    curChar = ' ';
    return;
  }
  if (openSourceFile(openName) != 0) {
    syntaxError(ABL_ERR_SYNTAX_SOURCE_FILE_OPEN);
    curToken = TKN_ERROR;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00625b40 ?getChar@@YAXXZ (getChar)
// At an include's end the include is closed and curChar left as it was; what followed the directive on its line
// is lost (the buffer then held the include's lines). docs/abl.md, "Directives".
void getChar() {
  if (*bufferp == 0) {
    if (!getSourceLine()) {
      if (NumOpenFiles > 1) {
        closeSourceFile();
        return;
      }
      curChar = 0x7f;
      return;
    }
    bufferOffset = 0;
    bufferp = sourceBuffer;
  }
  curChar = *bufferp++;
  if (DumbGetCharOn == 0) {
    switch (curChar) {
      case '\t':
        curChar = ' ';
        bufferOffset += 4 - bufferOffset % 4;
        return;
      case '\n':
      case '\r':
        curChar = ' ';
        bufferOffset++;
        return;
      case '#':
        languageDirective();
        return;
      case '/':
        if (*bufferp == '/') {
          skipLineComment();
          return;
        }
        if (*bufferp == '*') {
          skipBlockComment();
          return;
        }
        break;
    }
  }
  bufferOffset++;
}

// MCX.EXE 2.99.7.2601 @ 0x00625c50 ?downShiftWord@@YAXXZ (downShiftWord)
// tokenString lowercased into wordString (A to Z only).
void downShiftWord() {
  if (static_cast<int32_t>(strlen(wordString)) >= 0x800 || static_cast<int32_t>(strlen(tokenString)) >= 0x800)
    Fatal(0xffffffff, " Boy did Glenn screw the pooch here!! ");
  const char* from = tokenString;
  char* to = wordString;
  char c = *from;
  do {
    if (c > '@' && c < '[') c += ' ';
    *to++ = c;
    c = *++from;
  } while (c != 0);
  *to = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00625cc0 ?getToken@@YAXXZ (getToken)
void getToken() {
  skipBlanks();
  tokenp = tokenString;
  switch (charCode(curChar)) {
    case CHR_LETTER:
      getWord();
      break;
    case CHR_DIGIT:
      getNumber();
      break;
    case CHR_DQUOTE:
      getString();
      break;
    case CHR_EOF:
      curToken = TKN_EOF;
      break;
    default:
      getSpecial();
      break;
  }
  if (blockFlag) crunchToken();
}

// MCX.EXE 2.99.7.2601 @ 0x00625d40 ?getWord@@YAXXZ (getWord)
// A word and a '.' then another word is one identifier ("module.name"), unless the first word is endmodule (or
// endlibrary, compiling a library).
void getWord() {
  while (charCode(curChar) == CHR_LETTER || charCode(curChar) == CHR_DIGIT || curChar == '_') {
    *tokenp++ = curChar;
    getChar();
  }
  *tokenp = 0;
  downShiftWord();
  if (curChar == '.' && strcmp(wordString, TokenStrings[TKN_END_MODULE + (CurLibrary != 0)]) != 0) {
    *tokenp = '.';
    for (;;) {
      tokenp++;
      getChar();
      if (charCode(curChar) != CHR_LETTER && charCode(curChar) != CHR_DIGIT && curChar != '_') break;
      *tokenp = curChar;
    }
    *tokenp = 0;
    downShiftWord();
  }
  if (!isReservedWord()) curToken = TKN_IDENTIFIER;
}

// MCX.EXE 2.99.7.2601 @ 0x00625e40 ?accumulateValue@@YAXPAMW4SyntaxErrorType@@@Z (accumulateValue)
// Each digit as float(value * 10 + digit), the sum at the FPU's precision (53 bits in the game) and rounded to a
// float each time; past 20 digits only counted (countError).
void accumulateValue(float* valuePtr, SyntaxErrorType errCode) {
  float value = *valuePtr;
  if (charCode(curChar) != CHR_DIGIT) {
    syntaxError(errCode);
    curToken = TKN_ERROR;
    return;
  }
  do {
    *tokenp++ = curChar;
    if (++digitCount <= 20) {
      value = static_cast<float>(static_cast<double>(value) * 10.0 + static_cast<double>(curChar - '0'));
    } else {
      countError = 1;
    }
    getChar();
  } while (charCode(curChar) == CHR_DIGIT);
  *valuePtr = value;
}

// MCX.EXE 2.99.7.2601 @ 0x00625ee0 ?getNumber@@YAXXZ (getNumber)
// The exponent never reads: after the 'E' the sign test and accumulateValue look at the 'E' itself, so "1e5" is
// error 7 (invalid exponent). An integer is the float's _ftol, which wraps past 2^31; only 0x80000000 itself is
// out of range. docs/abl.md, "Numbers".
void getNumber() {
  int32_t exponent = 0;
  float numberValue = 0.0f;
  float eValue = 0.0f;
  char exponentSign = '+';
  digitCount = 0;
  countError = 0;
  curToken = TKN_NONE;
  curLiteral.type = LIT_INTEGER;
  accumulateValue(&numberValue, ABL_ERR_SYNTAX_INVALID_NUMBER);
  if (curToken == TKN_ERROR) return;
  int32_t wholePlaces = digitCount;
  if (curChar == '.') {
    getChar();
    *tokenp++ = '.';
    curLiteral.type = LIT_REAL;
    accumulateValue(&numberValue, ABL_ERR_SYNTAX_INVALID_FRACTION);
    if (curToken == TKN_ERROR) return;
    exponent = wholePlaces - digitCount;
  }
  if (curChar == 'E' || curChar == 'e') {
    curLiteral.type = LIT_REAL;
    *tokenp++ = curChar;
    if (curChar == '+' || curChar == '-') {  // never true: curChar is still the 'E'
      exponentSign = curChar;
      *tokenp++ = exponentSign;
      getChar();
    }
    accumulateValue(&eValue, ABL_ERR_SYNTAX_INVALID_EXPONENT);
    if (curToken == TKN_ERROR) return;
    if (exponentSign == '-') eValue = -eValue;
  }
  SyntaxErrorType error;
  if (countError) {
    error = ABL_ERR_SYNTAX_TOO_MANY_DIGITS;
  } else {
    exponent = crt_ftol(static_cast<double>(exponent) + static_cast<double>(eValue));
    if (exponent + wholePlaces < -20 || exponent + wholePlaces > 20) {
      error = ABL_ERR_SYNTAX_REAL_OUT_OF_RANGE;
    } else {
      if (exponent != 0) numberValue = static_cast<float>(ablPow10(exponent) * numberValue);
      if (curLiteral.type != LIT_INTEGER) {
        curLiteral.real = numberValue;
      } else {
        int32_t integer = crt_ftol(numberValue);
        if (integer == INT32_MIN) {
          error = ABL_ERR_SYNTAX_INTEGER_OUT_OF_RANGE;
          syntaxError(error);
          curToken = TKN_ERROR;
          return;
        }
        curLiteral.integer = integer;
      }
      curToken = TKN_NUMBER;
      *tokenp = 0;
      return;
    }
  }
  syntaxError(error);
  curToken = TKN_ERROR;
}

// MCX.EXE 2.99.7.2601 @ 0x00626090 ?getString@@YAXXZ (getString)
// The opening '"' is written to tokenString and then written over by the first character. The string runs to the
// next '"' (or the end of the file), across lines; curChar is then a blank, not the character after it.
void getString() {
  char* stringPtr = curLiteral.string;
  *tokenp = '"';
  getChar();
  while (curChar != 0x7f && curChar != '"') {
    // FIX (A): the original writes on past curLiteral's 256 bytes; here the string stops at 255.
    if (stringPtr < curLiteral.string + sizeof(curLiteral.string) - 1) *stringPtr++ = curChar;
    *tokenp++ = curChar;
    getChar();
  }
  *stringPtr = 0;
  curChar = ' ';
  curToken = TKN_STRING;
  *tokenp = 0;
  curLiteral.type = LIT_STRING;
}

// MCX.EXE 2.99.7.2601 @ 0x00626100 ?getSpecial@@YAXXZ (getSpecial)
void getSpecial() {
  char c = curChar;
  *tokenp++ = curChar;
  switch (c) {
    case '#': curToken = TKN_POUND; break;
    case '(': curToken = TKN_LPAREN; break;
    case ')': curToken = TKN_RPAREN; break;
    case '*': curToken = TKN_STAR; break;
    case '+': curToken = TKN_PLUS; break;
    case ',': curToken = TKN_COMMA; break;
    case '-': curToken = TKN_MINUS; break;
    case '.': curToken = TKN_PERIOD; break;
    case '/': curToken = TKN_FSLASH; break;
    case ':': curToken = TKN_COLON; break;
    case ';': curToken = TKN_SEMICOLON; break;
    case '@': curToken = TKN_REF; break;
    case '[': curToken = TKN_LBRACKET; break;
    case ']': curToken = TKN_RBRACKET; break;
    case '=':
      getChar();
      if (curChar == '=') {
        curToken = TKN_EQUALEQUAL;
        *tokenp++ = '=';
        break;
      }
      curToken = TKN_EQUAL;
      *tokenp = 0;
      return;
    case '>':
      getChar();
      if (curChar == '=') {
        curToken = TKN_GE;
        *tokenp++ = '=';
        break;
      }
      curToken = TKN_GT;
      *tokenp = 0;
      return;
    case '<':
      getChar();
      if (curChar == '=') {
        curToken = TKN_LE;
        *tokenp++ = '=';
        break;
      }
      if (curChar == '>') {
        curToken = TKN_NE;
        *tokenp++ = '>';
        break;
      }
      curToken = TKN_LT;
      *tokenp = 0;
      return;
    default: curToken = TKN_ERROR; break;
  }
  getChar();
  *tokenp = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00626440 ?tokenIn@@YAHPAW4TokenCodeType@@@Z (tokenIn)
int tokenIn(const TokenCodeType* tokenList) {
  if (tokenList) {
    for (; *tokenList != TKN_NONE; tokenList++)
      if (curToken == *tokenList) return 1;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00626470 ?synchronize@@YAXPAW4TokenCodeType@@00@Z (synchronize)
void synchronize(const TokenCodeType* tokenList1, const TokenCodeType* tokenList2,
                 const TokenCodeType* tokenList3) {
  if (tokenIn(tokenList1) || tokenIn(tokenList2) || tokenIn(tokenList3)) return;
  syntaxError(curToken == TKN_EOF ? ABL_ERR_SYNTAX_UNEXPECTED_EOF : ABL_ERR_SYNTAX_UNEXPECTED_TOKEN);
  if (tokenIn(tokenList1)) return;
  while (!tokenIn(tokenList2)) {
    if (tokenIn(tokenList3)) return;
    if (curToken == TKN_EOF) return;
    getToken();
    if (tokenIn(tokenList1)) return;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00626510 ?getSourceLine@@YAHXZ (getSourceLine)
int getSourceLine() {
  char printBuffer[0x80c];
  if (sourceFile->eof()) return 0;
  sourceFile->readLineEx(reinterpret_cast<uint8_t*>(sourceBuffer), 0x800);
  lineNumber++;
  if (printFlag) {
    // FIX (A): snprintf; the original's sprintf of a full line runs past its buffer.
    snprintf(printBuffer, sizeof(printBuffer), "%4d %d: %s", lineNumber, level, sourceBuffer);
    printLine(printBuffer);
  }
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00626590 ?openSourceFile@@YAJPAD@Z (openSourceFile)
// -1 no name, -2 six files open already, -3 256 files read already or the file won't open (whose File is then
// never freed). docs/abl.md, "Directives".
int32_t openSourceFile(const char* sourceFileName) {
  if (!sourceFileName) return -1;
  if (NumOpenFiles == 6) return -2;
  if (NumSourceFiles == 0x100) return -3;
  File* file = new File;
  if (file->open(sourceFileName, READ, 0x32) != 0) return -3;
  sourceFile = file;
  strcpy(SourceFiles[NumSourceFiles], sourceFileName);
  FileNumber = NumSourceFiles;
  NumSourceFiles++;
  SourceFile& slot = openFiles[NumOpenFiles];
  strcpy(slot.fileName, sourceFileName);
  slot.filePtr = file;
  slot.fileNumber = static_cast<uint8_t>(FileNumber);
  slot.lastLineNumber = 0;
  if (NumOpenFiles > 0) openFiles[NumOpenFiles - 1].lastLineNumber = lineNumber;
  NumOpenFiles++;
  lineNumber = 0;
  sourceBuffer[0] = 0;
  bufferp = sourceBuffer;
  getChar();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006266f0 ?closeSourceFile@@YAJXZ (closeSourceFile)
// It clears the File of the slot above the one it closes (openFiles[NumOpenFiles], before the count drops), so the
// closed slot keeps its stale pointer.
int32_t closeSourceFile() {
  if (NumOpenFiles == 0) return -1;
  sourceFile->close();
  delete sourceFile;
  sourceFile = nullptr;
  openFiles[NumOpenFiles].filePtr = nullptr;  // FIX (A): slot 6 exists here (openFiles' slack)
  NumOpenFiles--;
  if (NumOpenFiles > 0) {
    sourceFile = openFiles[NumOpenFiles - 1].filePtr;
    FileNumber = openFiles[NumOpenFiles - 1].fileNumber;
    lineNumber = openFiles[NumOpenFiles - 1].lastLineNumber;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00626790 ?printLine@@YAXPAD@Z (printLine)
// The listing: at most 80 characters of a line to stdout, a page header every 50 lines.
void printLine(char* line) {
  if (++lineCount > 0x32) {
    printPageHeader();
    lineCount = 1;
  }
  char* cut = nullptr;
  char saved = 0;
  if (strlen(line) > 0x50) {
    cut = line + 0x50;
    saved = *cut;
    *cut = 0;
  }
  ablPrintf("%s", line);
  if (cut) *cut = saved;
}

// MCX.EXE 2.99.7.2601 @ 0x00626800 ?initPageHeader@@YAXPAD@Z (initPageHeader)
// Never called; preserved.
void initPageHeader(const char* fileName) {
  strncpy(sourceName, fileName, 0xff);
  time_t timer;
  time(&timer);
  strcpy(date, asctime(localtime(&timer)));
}

// MCX.EXE 2.99.7.2601 @ 0x00626860 ?printPageHeader@@YAXXZ (printPageHeader)
void printPageHeader() {
  pageNumber++;
  ablPrintf("Page %d   %s   %s\n\n", pageNumber, sourceName, date);
}
