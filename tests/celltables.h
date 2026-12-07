#pragma once
#include <cstring>

#include "ai/move.h"

// 0x006b93f0 mapTileCellToWorldPos's tables and HalfMapCell, kept and put back; zeroed when asked (a world with no map).
struct CellTablesGuard {
  float tileRow[MAX_MAP_TILES], tileCol[MAX_MAP_TILES], cell[3], half;
  explicit CellTablesGuard(bool zero) {
    std::memcpy(tileRow, tileRowToWorldCoord, sizeof tileRow);
    std::memcpy(tileCol, tileColToWorldCoord, sizeof tileCol);
    std::memcpy(cell, cellToWorldCoord, sizeof cell);
    half = HalfMapCell;
    if (zero) {
      std::memset(tileRowToWorldCoord, 0, sizeof tileRow);
      std::memset(tileColToWorldCoord, 0, sizeof tileCol);
      std::memset(cellToWorldCoord, 0, sizeof cell);
      HalfMapCell = 0.0f;
    }
  }
  ~CellTablesGuard() {
    std::memcpy(tileRowToWorldCoord, tileRow, sizeof tileRow);
    std::memcpy(tileColToWorldCoord, tileCol, sizeof tileCol);
    std::memcpy(cellToWorldCoord, cell, sizeof cell);
    HalfMapCell = half;
  }
};
