// The original's L:\mcx\sprite\Gvactor.cpp: GVAppearanceType. GVAppearance is MC1-48's. docs/appearance.md.
#include "sprite/gvactor.h"

#include <cmath>
#include <cstdio>

#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "crt/ftol.h"
#include "gui/events.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

// MCX.EXE 2.99.7.2601 @ 0x0063b200 ?init@GVAppearanceType@@UAEJPAVFile@@KJ@Z (GVAppearanceType::init)
// The FIT file, then a cleared table for each frame of its shape packet. Nothing is read ahead.
int32_t GVAppearanceType::init(PacketFile* file, uint32_t size, int32_t keepIt) {
  const int32_t result = loadIniFile(file, size);
  if (result != 0) return result;
  keep = keepIt;
  numShapes = uint32_t(spriteManager->getShapePackets(appearanceNum & 0xffffff));
  if (!shapes.make(spriteManager->dataHeap, numShapes * 4)) return -0x1525fff4;
  for (uint32_t i = 0; i < (numShapes & 0x3fffffff); ++i) shapes.words[i] = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0063b280 ?removeShape@GVAppearanceType@@UAEXPAVShape@@@Z (GVAppearanceType::removeShape)
void GVAppearanceType::removeShape(Shape* shape) {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    if (shapes[i] == shape) shapes.set(i, nullptr);
  }
  for (AppearanceUser* u = usersHead; u != nullptr; u = u->next) {
    auto* a = static_cast<GVAppearance*>(u->appearance);
    if (a->bodyShape == shape) a->bodyShape = nullptr;
    if (a->turretShape == shape) a->turretShape = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0063b2d0 ?loadIniFile@GVAppearanceType@@QAEJPAVFile@@K@Z (GVAppearanceType::loadIniFile)
// Main Info's NumParts and TurretOffset, then States: NumStates must be 3 or 4 (else -0x1525fff2), and each
// State<n>'s State, NumFrames, FrameRate, BasePacketNumber, NumRotations. The table (4 states) isn't cleared.
int32_t GVAppearanceType::loadIniFile(PacketFile* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  result = fit.seekBlock("Main Info");
  if (result == 0) result = fit.readIdULong("NumParts", numParts);
  if (result == 0) result = fit.readIdFloat("TurretOffset", turretOffset);
  if (result != 0) return result;
  states = static_cast<GVActorData*>(spriteManager->mallocDataRAM(0x50));
  if (states == nullptr) return -0x1525fff4;
  result = fit.seekBlock("States");
  if (result != 0) return result;
  uint8_t count = 0;
  result = fit.readIdUChar("NumStates", count);
  if (result != 0) return result;
  if (count == 4) {
    fourStates = 1;
  } else {
    if (count != 3) return -0x1525fff2;
    fourStates = 0;
  }
  for (int32_t i = 0; i < count; ++i) {
    GVActorData& s = states[i];
    char name[20];
    std::snprintf(name, sizeof(name), "State%d", i);
    uint8_t value = 0;
    result = fit.seekBlock(name);
    if (result == 0) result = fit.readIdUChar("State", value);
    if (result != 0) return result;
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

// MCX.EXE 2.99.7.2601 @ 0x0063b540 ?getShape@GVAppearanceType@@QAEPAVShape@@W4GVActorState@@JJAAM@Z (GVAppearanceType::getShape)
// Part `part`'s frame (0 the body; part n's frames follow the body's, NumRotations of them each) for `state`
// facing `rotation` degrees, brought into 0-359 first. nullptr for a part past NumParts, a state of no frames or
// a packet past the shape packet's.
Shape* GVAppearanceType::getShape(int32_t state, int32_t rotation, int32_t part, float& frameRate) {
  if (part >= int32_t(numParts)) return nullptr;
  GVActorData& d = states[state];
  if (d.numFrames == 0) return nullptr;
  if (rotation > 180) rotation -= int32_t((uint32_t(rotation) + 179) / 360) * 360;
  if (rotation < -180) rotation += int32_t((179 - uint32_t(rotation)) / 360) * 360;
  if (rotation < 0) rotation += 360;
  const uint32_t rotations = d.numRotations;
  frameRate = d.frameRate;
  const int32_t steps = int32_t(rotations * uint32_t(rotation));
  const int32_t frame = int16_t(crt_ftol(std::floor(double(steps) * (1.0 / 360.0))));
  int32_t packet = int32_t(d.basePacket);
  if (part > 0) packet += int32_t(rotations * uint32_t(part));
  packet += frame;
  if (packet >= int32_t(numShapes)) return nullptr;
  Shape* shape = shapes[packet];
  if (shape != nullptr) {
    shape->lastTurnUsed = uint32_t(events.turn);
    return shape;
  }
  dynamicFrameTiming = 0;
  shape = spriteManager->getShapeData(appearanceNum & 0xffffff, uint32_t(packet), events.turn, this, 1);
  shapes.set(packet, shape);
  return shape;
}

// MCX.EXE 2.99.7.2601 @ 0x0063b690 ?destroy@GVAppearanceType@@UAEXXZ (GVAppearanceType::destroy)
// Its frames are left to the sprite manager, ownerless; its tables freed.
void GVAppearanceType::destroy() {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    spriteManager->clearOwnerAt(shapes.words[i]);
  }
  spriteManager->freeDataRAM(shapes.words);
  shapes.words = nullptr;
  shapes.forget();
  spriteManager->freeDataRAM(states);
  states = nullptr;
}
