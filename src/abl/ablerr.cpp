// abl\Ablerr: the compiler's errors (MC1-49) and the interpreter's (MC1-50) (the original's L:\mcx\abl\Ablerr.cpp).
// docs/abl.md, "Errors".
#include <cstdio>

#include "Lib/aError.h"
#include "abl/abldbug.h"
#include "abl/ablgen.h"

int32_t errorCount = 0;  // 0x007c3e1c

// syntaxErrorMessages (0x0078b3f0) has 62 entries and runtimeErrorMessages (0x0078b4e8) follows it: error 0x42
// (text after a module's end) reads "Value out of range" from the second. One table here, as in memory.
const char* const syntaxErrorMessages[] = {
    "No syntax error", "Syntax error", "Too many errors", "Cannot open source file", "Unexpected end-of-file",
    "Invalid number", "Invalid fraction", "Invalid exponent", "Too many digits", "Real out of range",
    "Integer out of range", "MIssing right parenthesis", "Invalid expression", "Undefined identifier",
    "Redefined identifier", "Unexpected token", "Incompatible types", "Nesting too deep", "Code segment overflow",
    "Missing equal", "Missing semi-colon", "Invalid constant", "Not a constant identifier", "No record types",
    "Missing colon (ouch)", "Not a type identifier", "Invalid type", "Missing end", "Invalid identifier usage",
    "Too many subscripts", "Missing right bracket", "Incompatible assignment", "Missing until", "Missing then",
    "Invalid for control", "Missing identifier", "Missing to", "Missing period", "Missing module", "Missing library",
    "Already forwarded", "Invalid reference parameter", "Wrong number of parameters", "Missing begin",
    "Missing endvar", "No function nesting", "Missing code", "Missing endif", "Missing endwhile", "Missing endfor",
    "Missing endfunction", "Missing endmodule", "Missing endlibrary", "Missing do", "Invalid index type",
    "Missing comma", "Too many static variables", "Missing endcase", "Missing endswitch", "Missing constant",
    "Bad language directive parameter", "Unknown language directive",
    // runtimeErrorMessages
    "Runtime stack overflow", "Infinite Loop", "Nested function call", "Unimplemented feature",
    "Value out of range", "Division by zero", "Invalid function argument", "Invalid case value", "Abort"};
const char* const* const runtimeErrorMessages = syntaxErrorMessages + 62;  // 0x0078b4e8

// MCX.EXE 2.99.7.2601 @ 0x00622d50 ?syntaxError@@YAXJ@Z (syntaxError)
// Fatal with the file, line, number and message; in the game the first error ends it. Past it (a test answering
// Fatal "ignore") a second error is "Way too many syntax errors".
void syntaxError(int32_t errCode) {
  char message[0x200];  // FIX (A): 0x100 in the original, which a long file name runs past
  const char* text = syntaxErrorMessages[errCode];
  snprintf(message, sizeof(message), "SYNTAX ERROR %s [line %d] - (type %d) %s\n", SourceFiles[FileNumber],
           lineNumber, errCode, text);
  Fatal(0, message);
  *tokenp = 0;
  if (++errorCount > 1) {
    snprintf(message, sizeof(message), "Way too many syntax errors. ABL aborted.\n");
    Fatal(0, message);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00622de0 ?runtimeError@@YAXJ@Z (runtimeError)
// Fatal -8 with the file (the game's code has none: "unavailable"), line, number and message.
// With the debugger, the error, module, file and line are printed to it first, and the script stops in its debug
// mode until it's told to continue.
void runtimeError(int32_t errCode) {
  char message[0x200];  // FIX (A): snprintf; the original's sprintf runs past it for a long file name
  if (debugger != nullptr) {
    snprintf(message, sizeof(message), "RUNTIME ERROR:  [%d] %s", errCode, runtimeErrorMessages[errCode]);
    debugger->print(message);
    snprintf(message, sizeof(message), "MODULE %s", ABLModule::at(CurModule)->name);
    debugger->print(message);
    if (FileNumber > -1)
      snprintf(message, sizeof(message), "FILE %s", str(ABLModule::at(CurModule)->getSourceFile(FileNumber)));
    else
      // FIX (A): the original's "FILE %s: unavailable" has no argument for its %s, which reads the caller's esi
      // as the name; here it's empty. docs/fixes.md.
      snprintf(message, sizeof(message), "FILE %s: unavailable", "");
    debugger->print(message);
    snprintf(message, sizeof(message), "LINE %d", execLineNumber);
    debugger->print(message);
    debugger->debugMode();
  }
  const char* file = FileNumber < 0 ? "unavailable" : str(ABLModule::at(CurModule)->getSourceFile(FileNumber));
  snprintf(message, sizeof(message), "ABL RUNTIME ERROR %s [line %d] - (type %d) %s\n", file, execLineNumber,
           errCode, runtimeErrorMessages[errCode]);
  Fatal(static_cast<uint32_t>(-8), message);
}
