// abl\Ablexec, the compile half: the "crunched" code written to the code buffer as the parser goes, and each
// routine's code segment made from it (the original's L:\mcx\abl\Ablexec.cpp). MC1-49; the run half is MC1-50.
// docs/abl.md, "The compiled code".
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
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
