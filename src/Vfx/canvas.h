#pragma once
// The game's C++ sprite routines (vfx_translatedraw.cpp and the rest, docs/sprites.md) write through a window's
// buffer with their own clipping, which can reach a row or a column past the window. This is the buffer they write
// to, with positions as offsets from its start. FIX (A): a pixel outside the buffer is neither written nor read;
// the original would touch whatever memory lies there (docs/sprites.md).
#include <cstdint>
#include <cstring>

#include "Vfx/vfx.h"

namespace sprites {

struct Canvas {
  uint8_t* buffer;
  int64_t size;  // the window's width times its height, 0 when either is 0 or less
  explicit Canvas(const WINDOW* w) : buffer(w->buffer), size(0) {
    const int64_t width = int64_t(w->x_max) + 1, height = int64_t(w->y_max) + 1;
    if (width > 0 && height > 0) size = width * height;
  }
  bool inside(int64_t p) const { return p >= 0 && p < size; }
  void put(int64_t p, uint8_t v) const {
    if (inside(p)) buffer[p] = v;
  }
  // The pixel there, or 0 outside (where nothing is written either).
  uint8_t get(int64_t p) const { return inside(p) ? buffer[p] : 0; }
};

inline uint32_t u32at(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return v;
}
inline uint16_t u16at(const uint8_t* p) {
  uint16_t v;
  std::memcpy(&v, p, 2);
  return v;
}
// An address the original forms in 32 bits (a buffer plus an offset that may wrap): the offset as a signed number.
inline int64_t off32(uint32_t v) { return int64_t(int32_t(v)); }

// ---- Shape tables, read only inside their data (FIX (A), docs/sprites.md "Damaged shapes").
//
// The original trusts a table's offsets and a shape's tokens, so a damaged shape (some of the game's tables hold
// shapes whose data runs past the table's end) reads past the table and paints past its box. The port reads tables
// through TPtr: a position in a table that whoever loaded it registered (registerTable, kept by a TableHold), which
// reads 0 outside it. A table nobody registered reads as all 0s: its shapes draw nothing.

// Registers [base, base + size) as a table's data. A range overlapping one already registered is a block freed
// without forgetTable: it is reported (stderr; an assert in debug and sanitizer builds unless the tests turned it
// off) and replaces the old one.
void registerTable(const void* base, size_t size);
// Drops one registration of the range starting at base (a range registered twice needs two).
void forgetTable(const void* base);
// Drops every registration starting in [base, base + size): a heap of tables let go whole.
void forgetTablesIn(const void* base, size_t size);
// How many stale ranges registerTable has found, and whether it asserts on one (the tests count them instead).
uint32_t staleTables();
bool assertOnStaleTables(bool on);  // returns what it was

// A position in a registered table. Reads outside its range are 0; it moves as a pointer does.
struct TPtr {
  const uint8_t* base = nullptr;  // the range's start
  int64_t size = 0;               // its length (0: no range)
  int64_t off = 0;                // the position, from base

  uint8_t at(int64_t k) const {
    const int64_t i = off + k;
    return i >= 0 && i < size ? base[i] : 0;
  }
  uint8_t operator*() const { return at(0); }
  uint8_t operator[](int64_t k) const { return at(k); }
  TPtr& operator++() {
    ++off;
    return *this;
  }
  TPtr operator++(int) {
    TPtr t = *this;
    ++off;
    return t;
  }
  TPtr& operator+=(int64_t n) {
    off += n;
    return *this;
  }
  TPtr& operator-=(int64_t n) {
    off -= n;
    return *this;
  }
  TPtr operator+(int64_t n) const { return TPtr{base, size, off + n}; }
  TPtr operator-(int64_t n) const { return TPtr{base, size, off - n}; }
  int64_t operator-(const TPtr& o) const { return off - o.off; }
  bool operator==(const TPtr& o) const { return off == o.off; }
  bool operator!=(const TPtr& o) const { return off != o.off; }
  bool operator<(const TPtr& o) const { return off < o.off; }
  // Outside the range (past its end, or before its start): nothing to read there, every row empty.
  bool past() const { return off < 0 || off >= size; }
  // The bytes from here to the range's end (0 when past it or before its start).
  int64_t left() const { return off >= 0 && off < size ? size - off : 0; }
  // Whether [k, k + n) lies inside the range (for writes into a table).
  bool holds(int64_t k, int64_t n) const { return off + k >= 0 && n >= 0 && off + k + n <= size; }
  uint8_t* writable(int64_t k) const { return const_cast<uint8_t*>(base) + off + k; }
};

// The registered range holding p, as a TPtr at p (an empty one when none holds it). The last range found is kept,
// since a frame draws many shapes from one table.
TPtr tableAt(const void* p);

inline uint32_t u32at(const TPtr& p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
inline uint16_t u16at(const TPtr& p) { return uint16_t(p[0] | p[1] << 8); }

// A shape's data in a shape table: the entry's offset added in 32 bits, as the original's are.
inline TPtr shapeData(const void* table, int32_t shape) {
  const TPtr t = tableAt(table);
  return t + u32at(t + int32_t(uint32_t(shape) * 8 + 8));
}

// Holds a table's registration for as long as it lives (or until release or another hold).
class TableHold {
 public:
  TableHold() = default;
  TableHold(const TableHold&) = delete;
  TableHold& operator=(const TableHold&) = delete;
  ~TableHold() { release(); }
  void hold(const void* base, size_t size) {
    release();
    registerTable(base, size);
    base_ = base;
  }
  void release() {
    if (base_) forgetTable(base_);
    base_ = nullptr;
  }

 private:
  const void* base_ = nullptr;
};

}  // namespace sprites
