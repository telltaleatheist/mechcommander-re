// The original's L:\mcx\Appear\lineappr.cpp: LineAppearanceType. LineAppearance is MC1-48's. docs/appearance.md.
#include "Appear/lineappr.h"

#include <cstdio>

#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"

// MCX.EXE 2.99.7.2601 @ 0x006acb50 ?init@LineAppearanceType@@UAEJPAVFile@@KJ@Z (LineAppearanceType::init)
// Never called; preserved: the class's vtable holds AppearanceType::init in its place (0x00780308). Only the FIT
// file (the third argument isn't looked at).
int32_t LineAppearanceType::initLine(PacketFile* file, uint32_t size, int32_t) { return loadIniFile(file, size); }

// MCX.EXE 2.99.7.2601 @ 0x006acb70 ?loadIniFile@LineAppearanceType@@QAEJPAVFile@@K@Z (LineAppearanceType::loadIniFile)
// Main Info's Name (8 characters) and HeapSize, a heap of that size for the states, then States: NumStates must
// be 3 (else -0x4152fff5), and each State<n>'s State, StartColor, EndColor, FadeTable, SingleColor.
int32_t LineAppearanceType::loadIniFile(PacketFile* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  result = fit.seekBlock("Main Info");
  if (result != 0) return result;
  char name[12];
  result = fit.readIdString("Name", name, 9);
  if (result != 0) return result;
  uint32_t heapSize = 0;
  result = fit.readIdULong("HeapSize", heapSize);
  if (result != 0) return result;
  lineHeap = new UserHeap;
  if (lineHeap == nullptr) return -0x4152fff7;
  result = lineHeap->init(heapSize, nullptr);
  if (result != 0) return result;
  if (lineHeap->heapSize != 0) states = static_cast<LineStateData*>(lineHeap->malloc(0x3c));
  if (states == nullptr) return -0x4152fff6;
  result = fit.seekBlock("States");
  if (result != 0) return result;
  uint8_t count = 0;
  result = fit.readIdUChar("NumStates", count);
  if (result != 0) return result;
  if (count != 3) return -0x4152fff5;
  for (int32_t i = 0; i < 3; ++i) {
    char block[20];
    std::snprintf(block, sizeof(block), "State%d", i);
    uint8_t value = 0;
    LineStateData& s = states[i];
    result = fit.seekBlock(block);
    if (result == 0) result = fit.readIdUChar("State", value);
    if (result != 0) return result;
    s.state = value;
    result = fit.readIdLong("StartColor", s.startColor);
    if (result == 0) result = fit.readIdLong("EndColor", s.endColor);
    if (result == 0) result = fit.readIdLong("FadeTable", s.fadeTable);
    if (result == 0) result = fit.readIdLong("SingleColor", s.singleColor);
    if (result != 0) return result;
  }
  fit.close();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ace10 ?destroy@LineAppearanceType@@UAEXXZ (LineAppearanceType::destroy)
// Its heap, states and all.
void LineAppearanceType::destroy() {
  if (lineHeap != nullptr) {
    delete lineHeap;
    lineHeap = nullptr;
  }
}
