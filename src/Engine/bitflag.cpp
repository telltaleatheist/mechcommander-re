// G:\mcx\Engine\Bitflag.cpp: the terrain's bit and byte maps. docs/terrain.md, "The seen maps".
#include "Engine/bitflag.h"

#include <cstring>

#include "Lib/Heap.h"
#include "Lib/Routines.h"
#include "Vfx/vfx.h"

namespace {
// A run of n bits set from the bottom (the original's loop: 1, then n-1 times shifted up and 1 added), in 8 bits.
uint8_t lowBits(int32_t n) {
  uint8_t mask = 1;
  for (int32_t i = n - 1; i > 0; i--) mask = uint8_t((mask << 1) + 1);
  return mask;
}
}  // namespace

uint8_t* BitFlag::bits() { return flagHeap->getHeapPtr(); }

// MCX.EXE 2.99.7.2601 @ 0x00644310 ?init@BitFlag@@QAEJKKK@Z (BitFlag::init)
int32_t BitFlag::init(uint32_t numRows, uint32_t numColumns, uint32_t initialValue) {
  rows = numRows;
  columns = numColumns;
  divValue = 8;
  totalFlags = numRows * numColumns;
  totalRAM = numRows * numColumns >> 3;
  colWidth = numColumns >> 3;
  flagHeap = new HeapManager;  // the original returns -0x60000 when new fails; the port's doesn't
  int32_t result = flagHeap->createHeap(totalRAM);
  if (result == 0) result = flagHeap->commitHeap(0);
  if (result == 0) resetAll(initialValue);
  return result;
}

// 0: all clear; otherwise all set. Either way the bit getFlag tests is 1.
// MCX.EXE 2.99.7.2601 @ 0x006443a0 ?resetAll@BitFlag@@QAEXK@Z (BitFlag::resetAll)
void BitFlag::resetAll(uint32_t value) {
  if (value == 0) {
    memclear(bits(), int(totalRAM));
    maskValue = 1;
    return;
  }
  maskValue = 1;
  std::memset(bits(), 0xff, totalRAM);
}

// MCX.EXE 2.99.7.2601 @ 0x00644400 ?destroy@BitFlag@@QAEXXZ (BitFlag::destroy)
void BitFlag::destroy() {
  delete flagHeap;
  flagHeap = nullptr;
  field04 = 0;
  columns = 0;
  rows = 0;
  maskValue = 0;
  divValue = 1;
  colWidth = 1;
}

// Never called; preserved. Quirk (kept): c may equal columns (the next row's first bit).
// MCX.EXE 2.99.7.2601 @ 0x00644440 ?setFlag@BitFlag@@QAEXKK@Z (BitFlag::setFlag)
void BitFlag::setFlag(uint32_t r, uint32_t c) {
  if (r >= rows || c > columns) return;
  const uint32_t at = (c >> 3) + colWidth * r;
  // FIX (A): past the map's bytes (the last row's column == columns, or a row's spill on a map whose width isn't
  // a multiple of 8) the original wrote into its heap's page slack; dropped here (docs/terrain.md).
  if (at >= totalRAM) return;
  bits()[at] |= uint8_t(1 << ((c % divValue) & 0x1f));
}

// Never called; preserved. length bits from (r, c) on. Quirks (kept): the bounds check is r * c + length against
// the map's flags (r * columns + c was meant), and a run that starts on a byte's first bit and is longer than 8
// fills whole bytes from the next byte on, skipping the first.
// MCX.EXE 2.99.7.2601 @ 0x00644490 ?setGroup@BitFlag@@QAEXKKK@Z (BitFlag::setGroup)
void BitFlag::setGroup(uint32_t r, uint32_t c, uint32_t length) {
  if (length == 0 || r >= rows || c > columns) return;
  if (r * c + length >= columns * rows) return;
  const uint32_t bit = (c % divValue) & 0xff;
  uint32_t at = colWidth * r + (c >> 3);
  uint8_t* p = bits();
  // FIX (A): bytes past the map's (the original's page slack) aren't written (docs/terrain.md).
  auto orAt = [&](uint32_t i, uint8_t v) {
    if (i < totalRAM) p[i] |= v;
  };
  const int32_t room = int32_t(8 - bit);
  int32_t left = int32_t(length);
  if (room >= left) {
    orAt(at, uint8_t(lowBits(left) << bit));
    return;
  }
  if (bit != 0) {
    orAt(at, uint8_t(lowBits(room) << bit));
    left -= room;
  }
  if (uint32_t(left) >= 8) {
    for (uint32_t n = uint32_t(left) >> 3; n != 0; n--) {
      at++;
      left -= 8;
      orAt(at, 0xff);
    }
  }
  if (left != 0) orAt(at + 1, lowBits(left));
}

// 1 when the flag is set. Quirk (kept): c may equal columns, the next row's first flag.
// MCX.EXE 2.99.7.2601 @ 0x00644580 ?getFlag@BitFlag@@QAEEKK@Z (BitFlag::getFlag)
uint8_t BitFlag::getFlag(uint32_t r, uint32_t c) {
  if (r >= rows || c > columns) return 0;
  const uint32_t bit = (c % divValue) & 0x1f;
  const uint32_t at = (c >> 3) + colWidth * r;
  // FIX (A): past the map's bytes the original read its heap's page slack, zero unless setFlag had written there
  // (it never is): 0 here (docs/terrain.md).
  if (at >= totalRAM) return 0;
  return uint8_t((bits()[at] & (maskValue << bit)) >> bit);
}

uint8_t* ByteFlag::bytes() { return flagHeap->getHeapPtr(); }

// MCX.EXE 2.99.7.2601 @ 0x006445e0 ?init@ByteFlag@@QAEJKKK@Z (ByteFlag::init)
int32_t ByteFlag::init(uint32_t numRows, uint32_t numColumns, uint32_t initialValue) {
  rows = numRows;
  columns = numColumns;
  totalFlags = numRows * numColumns;
  totalRAM = numRows * numColumns;
  flagHeap = new HeapManager;
  int32_t result = flagHeap->createHeap(totalRAM);
  if (result != 0) return result;
  result = flagHeap->commitHeap(0);
  if (result != 0) return result;
  resetAll(initialValue);
  flagPane = new PANE{};
  flagWindow = new WINDOW{};
  flagPane->x0 = 0;
  flagPane->y0 = 0;
  flagPane->x1 = int32_t(numColumns);
  flagPane->y1 = int32_t(numRows);
  flagPane->window = flagWindow;
  flagWindow->buffer = flagHeap->getHeapPtr();
  flagWindow->x_max = int32_t(numColumns - 1);
  flagWindow->y_max = int32_t(numRows - 1);
  flagWindow->stencil = nullptr;
  flagWindow->shadow = nullptr;
  return 0;
}

// A filled circle of 0xff around (x, y): x the column, y the row.
// MCX.EXE 2.99.7.2601 @ 0x006446b0 ?setCircle@ByteFlag@@QAEXKKK@Z (ByteFlag::setCircle)
void ByteFlag::setCircle(uint32_t x, uint32_t y, uint32_t radius) {
  VFX_ellipse_fill(flagPane, int32_t(x), int32_t(y), int32_t(radius), int32_t(radius), 0xff);
}

// 0: all clear; otherwise all set.
// MCX.EXE 2.99.7.2601 @ 0x006446e0 ?resetAll@ByteFlag@@QAEXK@Z (ByteFlag::resetAll)
void ByteFlag::resetAll(uint32_t value) {
  if (value == 0) {
    memclear(bytes(), int(totalRAM));
    return;
  }
  std::memset(bytes(), 0xff, totalRAM);
}

// MCX.EXE 2.99.7.2601 @ 0x00644730 ?destroy@ByteFlag@@QAEXXZ (ByteFlag::destroy)
void ByteFlag::destroy() {
  delete flagHeap;
  flagHeap = nullptr;
  delete flagPane;
  flagPane = nullptr;
  delete flagWindow;
  columns = 0;
  rows = 0;
  flagPane = nullptr;
  flagWindow = nullptr;
}

// Never called; preserved. Quirk (kept): c may equal columns.
// MCX.EXE 2.99.7.2601 @ 0x00644780 ?setFlag@ByteFlag@@QAEXKK@Z (ByteFlag::setFlag)
void ByteFlag::setFlag(uint32_t r, uint32_t c) {
  if (r >= rows || c > columns) return;
  const uint32_t at = columns * r + c;
  if (at >= totalRAM) return;  // FIX (A): the original's page slack, as BitFlag::setFlag
  bytes()[at] = 0xff;
}

// Never called; preserved. Quirk (kept): the bounds check is r * c + length, as BitFlag's.
// MCX.EXE 2.99.7.2601 @ 0x006447c0 ?setGroup@ByteFlag@@QAEXKKK@Z (ByteFlag::setGroup)
void ByteFlag::setGroup(uint32_t r, uint32_t c, uint32_t length) {
  if (length == 0 || r >= rows || c > columns) return;
  if (r * c + length >= columns * rows) return;
  const uint32_t at = columns * r + c;
  // FIX (A): the run cut at the map's end (the original's ran on into its heap's slack, or past it).
  const uint32_t n = at >= totalRAM ? 0 : (length < totalRAM - at ? length : totalRAM - at);
  std::memset(bytes() + at, 0xff, n);
}

// 1 when the flag is 0xff. Quirk (kept): c may equal columns.
// MCX.EXE 2.99.7.2601 @ 0x00644830 ?getFlag@ByteFlag@@QAEEKK@Z (ByteFlag::getFlag)
uint8_t ByteFlag::getFlag(uint32_t r, uint32_t c) {
  if (r >= rows || c > columns) return 0;
  const uint32_t at = columns * r + c;
  if (at >= totalRAM) return 0;  // FIX (A): the original's page slack, as BitFlag::getFlag
  return bytes()[at] == 0xff;
}
