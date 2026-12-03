// The original's L:\mcx\Appear\lineappr.cpp: LineAppearanceType. LineAppearance is MC1-48's. docs/appearance.md.
#include "Appear/lineappr.h"

#include <cmath>
#include <cstdio>

#include "Camera/camera.h"
#include "Color/Color.h"
#include "Engine/ceglist.h"
#include "Engine/elements.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "Object/objstandin.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"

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

// ---------------------------------------------------------------------------------------------------------------
// LineAppearance: never called; preserved (nothing in the exe makes one).

int32_t LineAppearance::init(AppearanceType* t, GameObject* obj) {
  object = static_cast<ObjectStandIn*>(obj);  // the objects drawn are stand-ins until their classes come
  appearanceClass = 0x70000000;
  field08 = 0;
  type = static_cast<LineAppearanceType*>(t);
  state = 0;
  return 0;
}

namespace {
// A point in the world on the eye's screen, as the line's recalcBounds turns it: from the eye's position, scaled,
// then x from their sum by the cosine and y from their difference by the sine (the map's 45 degrees, where the two
// are equal), less the height.
vector_2d lineScreenPoint(const vector_3d& p) {
  Camera* e = eye;
  const vector_3d at = e->position;
  const float scale = e->getScaleFactor();
  const vector_3d d = (p - at) * scale;
  const float x = float((double(d.y) * e->projCos + double(d.x) * e->projCos) + e->halfWidth);
  const float y = float(((double(d.x) * e->projSin + e->halfHeight) - double(d.y) * e->projSin) - d.z);
  return {x, y};
}
}  // namespace

// Both ends on the eye's screen; the bounds from the end further left (or the end when level or not a number).
// 1 when on the camera's screen.
int32_t LineAppearance::recalcBounds(Camera* camera) {
  if (camera == nullptr) return 0;
  screenStart = lineScreenPoint(start);
  screenEnd = lineScreenPoint(end);
  const bool startFirst = !(screenStart.x >= screenEnd.x);
  const vector_2d& a = startFirst ? screenStart : screenEnd;
  const vector_2d& b = startFirst ? screenEnd : screenStart;
  upperLeftX = a.x;
  upperLeftY = a.y;
  lowerRightX = b.x;
  lowerRightY = b.y;
  if (!(lowerRightX >= 0.0f) || !(lowerRightY >= 0.0f)) return 0;
  if (!(float(int16_t(crt_ftol(std::floor(double(camera->width))))) >= upperLeftX)) return 0;
  if (!(float(int16_t(crt_ftol(std::floor(double(camera->height))))) >= upperLeftY)) return 0;
  return 1;
}

// Only when +0x08 is set: the line from its start's screen y as the depth, in the state's colors and fade table.
int32_t LineAppearance::render(int32_t /*depth*/) {
  if (field08 == 0) return 0;
  const int32_t depth = crt_ftol(screenStart.y);
  ElementList->openGroup(depth, 1);
  const LineStateData& st = type->states[state];
  uint8_t* table = nullptr;
  if (st.fadeTable != -1 && st.fadeTable >= 0) {
    const uint32_t offset = (uint32_t(st.fadeTable) + uint32_t(gamePalette->numBitmapHazeLevels) * 2) << 8;
    // FIX (A): a table past the fade tables draws with none; the original reads past them there.
    if (offset < gamePalette->numFadeTables * 0x100u) table = gamePalette->fadeTables + offset;
  }
  ElementList->add(new LineElement(screenStart, screenEnd, st.startColor, table, depth, st.endColor));
  if (object != nullptr && object->selected != 0) recalcBounds(eye);
  return 0;
}

void LineAppearance::destroy() { appearanceTypeList->removeAppearance(type); }
