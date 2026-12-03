// The original's L:\mcx\sprite\puactor.cpp: PUAppearanceType. PUAppearance is MC1-48's. docs/appearance.md.
#include "sprite/puactor.h"

#include <cmath>
#include <cstdio>

#include "Camera/camera.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "crt/ftol.h"
#include "gui/events.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

// MCX.EXE 2.99.7.2601 @ 0x006405c0 ?init@PUAppearanceType@@UAEJPAVFile@@KJ@Z (PUAppearanceType::init)
int32_t PUAppearanceType::init(PacketFile* file, uint32_t size, int32_t keepIt) {
  const int32_t result = loadIniFile(file, size);
  if (result != 0) return result;
  keep = keepIt;
  numShapes = uint32_t(spriteManager->getShapePackets(appearanceNum & 0xffffff));
  if (!shapes.make(spriteManager->dataHeap, numShapes * 4)) return -0x1525fff4;
  for (uint32_t i = 0; i < (numShapes & 0x3fffffff); ++i) shapes.words[i] = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00640640 ?removeShape@PUAppearanceType@@UAEXPAVShape@@@Z (PUAppearanceType::removeShape)
void PUAppearanceType::removeShape(Shape* shape) {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    if (shapes[i] == shape) shapes.set(i, nullptr);
  }
  for (AppearanceUser* u = usersHead; u != nullptr; u = u->next) {
    auto* a = static_cast<PUAppearance*>(u->appearance);
    if (a->currentShape == shape) a->currentShape = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00640690 ?loadIniFile@PUAppearanceType@@QAEJPAVFile@@K@Z (PUAppearanceType::loadIniFile)
// Main Info, then States: NumStates must be 6 (else -0x1525fff2), Scaled (0 when missing), and each State<n>'s
// State, NumFrames, FrameRate, BasePacketNumber, NumRotations. The table isn't cleared.
int32_t PUAppearanceType::loadIniFile(PacketFile* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  result = fit.seekBlock("Main Info");
  if (result != 0) return result;
  states = static_cast<PUActorData*>(spriteManager->mallocDataRAM(0x78));
  if (states == nullptr) return -0x1525fff4;
  result = fit.seekBlock("States");
  if (result != 0) return result;
  uint8_t count = 0;
  result = fit.readIdUChar("NumStates", count);
  if (result != 0) return result;
  if (count != 6) return -0x1525fff2;
  if (fit.readIdUChar("Scaled", scaled) != 0) scaled = 0;
  for (int32_t i = 0; i < 6; ++i) {
    char name[20];
    std::snprintf(name, sizeof(name), "State%d", i);
    uint8_t value = 0;
    result = fit.seekBlock(name);
    if (result == 0) result = fit.readIdUChar("State", value);
    if (result != 0) return result;
    PUActorData& s = states[i];
    s.state = value;
    result = fit.readIdULong("NumFrames", s.numFrames);
    if (result == 0) result = fit.readIdFloat("FrameRate", s.frameRate);
    if (result == 0) result = fit.readIdULong("BasePacketNumber", s.basePacket);
    if (result == 0) result = fit.readIdUChar("NumRotations", s.numRotations);
    if (result != 0) return result;
  }
  fit.close();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006408b0 ?getShape@PUAppearanceType@@QAEPAVShape@@W4PUActorState@@JJAAM@Z (PUAppearanceType::getShape)
// Part `part`'s frame for `state` facing `rotation` degrees (a negative one taken as 360 more); zoomed out, a
// scaled type takes the frame NumRotations further on. Read when first asked for.
Shape* PUAppearanceType::getShape(int32_t state, int32_t rotation, int32_t part, float& frameRate) {
  PUActorData& d = states[state];
  if (d.numFrames == 0) return nullptr;
  if (double(rotation) < 0.0) rotation = crt_ftol(double(rotation) + 360.0);
  const uint32_t rotations = d.numRotations;
  frameRate = d.frameRate;
  const int32_t steps = int32_t(rotations * uint32_t(rotation));
  const int32_t frame = int16_t(crt_ftol(std::floor(double(steps) * (1.0 / 360.0))));
  int32_t packet = int32_t(d.basePacket);
  if (part > 0) packet += int32_t(rotations * uint32_t(part));
  packet += frame;
  float scale = 1.0f;
  if (eye != nullptr) scale = eye->cameraScale == 1 ? 0.5f : 1.0f;
  if (scale != 1.0f && scaled != 0) packet += int32_t(rotations);
  if (packet >= int32_t(numShapes)) return nullptr;
  // FIX (A): a packet before the table (a rotation of -360 or less) is none; the original reads the heap block's
  // header as a frame.
  if (packet < 0) return nullptr;
  Shape* shape = shapes[packet];
  if (shape != nullptr) {
    shape->lastTurnUsed = uint32_t(events.turn);
    return shape;
  }
  dynamicFrameTiming = 0;
  shape = spriteManager->getShapeData(appearanceNum & 0xffffff, uint32_t(packet), events.turn, this,
                                      scale != 1.0f ? 1 : 0);
  shapes.set(packet, shape);
  return shape;
}

// MCX.EXE 2.99.7.2601 @ 0x00640a00 ?destroy@PUAppearanceType@@UAEXXZ (PUAppearanceType::destroy)
void PUAppearanceType::destroy() {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    spriteManager->clearOwnerAt(shapes.words[i]);
  }
  spriteManager->freeDataRAM(shapes.words);
  shapes.words = nullptr;
  shapes.forget();
  spriteManager->freeDataRAM(states);
  states = nullptr;
}
