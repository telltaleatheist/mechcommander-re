// The original's L:\mcx\sprite\Actor.cpp: VFXAppearanceType. VFXAppearance is MC1-48's. docs/appearance.md.
#include "sprite/actor.h"

#include <cmath>
#include <cstdio>

#include "Camera/camera.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "Lib/Routines.h"
#include "crt/ftol.h"
#include "gui/events.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

// MCX.EXE 2.99.7.2601 @ 0x00637fa0 ?init@VFXAppearanceType@@UAEJPAVFile@@KJ@Z (VFXAppearanceType::init)
// The FIT file, then a table for each frame of its shape packet; a type to keep has its first frame (the full
// size one when scaled) read now.
int32_t VFXAppearanceType::init(PacketFile* file, uint32_t size, int32_t keepIt) {
  int32_t result = loadIniFile(file, size);
  if (result != 0) return result;
  const uint32_t id = appearanceNum;
  numShapes = int16_t(spriteManager->getShapePackets(id & 0xffffff));
  const uint32_t bytes = uint32_t(int32_t(numShapes) << 2);
  if (!shapes.make(spriteManager->dataHeap, bytes)) return -0x4152fffe;
  memclear(shapes.words, int(bytes));
  keep = keepIt;
  if (keepIt != 0) {
    const int32_t first = scaled != 0 ? 1 : 0;
    shapes.set(first, spriteManager->getShapeData(id & 0xffffff, uint32_t(first), 1, this, 0));
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00638040 ?removeShape@VFXAppearanceType@@UAEXPAVShape@@@Z (VFXAppearanceType::removeShape)
// A frame let go: out of the table, and off every appearance showing it.
void VFXAppearanceType::removeShape(Shape* shape) {
  for (int32_t i = 0; i < numShapes; ++i) {
    if (shapes[i] == shape) shapes.set(i, nullptr);
  }
  for (AppearanceUser* u = usersHead; u != nullptr; u = u->next) {
    auto* a = static_cast<VFXAppearance*>(u->appearance);
    if (a->currentShape == shape) a->currentShape = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00638090 ?loadIniFile@VFXAppearanceType@@QAEJPAVFile@@K@Z (VFXAppearanceType::loadIniFile)
// Main Info's delta (0 when missing), States' NumStates and Scaled (0 when missing), then each State<n>: State,
// SubStates (0 when missing), NumFrames, FrameRate, BasePacketNumber, NumRotations, Symmetrical. The first state
// with sub-states has its Sub<k>State<n> blocks read (those and Sub, Loop): later states' sub-states aren't. The
// states' table holds 6: see docs/appearance.md for more.
int32_t VFXAppearanceType::loadIniFile(PacketFile* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  result = fit.seekBlock("Main Info");
  if (result != 0) return result;
  int32_t d = 0;
  if (fit.readIdLong("delta", d) != 0) d = 0;
  delta = d;
  result = fit.seekBlock("States");
  if (result != 0) return result;
  result = fit.readIdUChar("NumStates", numStates);
  if (result != 0) return result;
  if (fit.readIdUChar("Scaled", scaled) != 0) scaled = 0;
  states = static_cast<ActorData*>(spriteManager->mallocDataRAM(0x78));
  if (states == nullptr) return -0x4152fffe;
  memclear(states, 0x78);
  const int32_t count = numStates;
  for (int32_t i = 0; i < count; ++i) {
    ActorData& s = states[i];
    char name[20];
    std::snprintf(name, sizeof(name), "State%d", i);
    uint8_t value = 0;
    result = fit.seekBlock(name);
    if (result == 0) result = fit.readIdUChar("State", value);
    if (result != 0) return result;
    s.state = value;
    uint8_t subCount = 0;
    if (fit.readIdUChar("SubStates", subCount) != 0) subCount = 0;
    result = fit.readIdULong("NumFrames", s.numFrames);
    if (result == 0) result = fit.readIdFloat("FrameRate", s.frameRate);
    if (result == 0) result = fit.readIdULong("BasePacketNumber", s.basePacket);
    if (result == 0) result = fit.readIdUChar("NumRotations", s.numRotations);
    if (result == 0) result = fit.readIdUChar("Symmetrical", s.symmetrical);
    if (result != 0) return result;
    if (subCount != 0 && subStates == nullptr) {
      subStates = static_cast<ActorData*>(spriteManager->mallocDataRAM(uint32_t(subCount) * 0x14));
      if (subStates == nullptr) return -0x4152fffe;
      memclear(subStates, int(subCount) * 0x14);
      for (int32_t k = 0; k < subCount; ++k) {
        ActorData& sub = subStates[k];
        std::snprintf(name, sizeof(name), "Sub%dState%d", k, i);
        result = fit.seekBlock(name);
        if (result == 0) result = fit.readIdUChar("State", value);
        if (result != 0) return result;
        sub.state = value;
        result = fit.readIdUChar("Sub", sub.subState);
        if (result == 0) result = fit.readIdULong("NumFrames", sub.numFrames);
        if (result == 0) result = fit.readIdFloat("FrameRate", sub.frameRate);
        if (result == 0) result = fit.readIdULong("BasePacketNumber", sub.basePacket);
        if (result == 0) result = fit.readIdUChar("NumRotations", sub.numRotations);
        if (result == 0) result = fit.readIdUChar("Symmetrical", sub.symmetrical);
        if (result == 0) result = fit.readIdUChar("Loop", sub.loop);
        if (result != 0) return result;
      }
    }
  }
  fit.close();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006384e0 ?getShape@VFXAppearanceType@@QAEPAVShape@@W4ActorState@@EJJAAMAAH@Z (VFXAppearanceType::getShape)
// The frame for `state` (or its sub-state, when not 0xff) facing `rotation` degrees: one of NumRotations steps of
// the circle, rounded down. A symmetrical state draws a negative rotation as the positive one mirrored (`flip`
// 1); another adds 360. A scaled type takes the odd packet, the half size frame, when the camera is zoomed out.
// Read when first asked for; nullptr for a state of no frames or a packet past the shape packet's.
Shape* VFXAppearanceType::getShape(int32_t state, uint8_t subState, int32_t rotation, int32_t, float& frameRate,
                                   int32_t& flip) {
  ActorData& d = states[state];
  flip = 0;
  if (d.numFrames == 0) return nullptr;
  int32_t mirrored = 0;
  if (double(rotation) < 0.0 && d.symmetrical != 0) {
    mirrored = 1;
    rotation = -rotation;
  } else if (double(rotation) < 0.0 && d.symmetrical == 0) {
    rotation += 360;
  }
  flip = mirrored;
  frameRate = d.frameRate;
  const int32_t steps = int32_t(uint32_t(d.numRotations) * uint32_t(rotation));
  const int32_t frame = int16_t(crt_ftol(std::floor(double(steps) * (1.0 / 360.0))));
  uint32_t packet = d.basePacket;
  if (subState != 0xff && subStates != nullptr) {
    packet = subStates[subState].basePacket;
    frameRate = subStates[subState].frameRate;
  }
  float scale = 1.0f;
  if (eye != nullptr) scale = eye->cameraScale == 1 ? 0.5f : 1.0f;
  packet += uint32_t(scaled != 0 ? frame << 1 : frame);
  if (scale != 1.0f && scaled != 0) packet += 1;
  if (int32_t(packet) >= numShapes) return nullptr;
  // FIX (A): a packet before the table (a rotation of -360 or less, not symmetrical) is none; the original reads
  // the heap block's header as a frame.
  if (int32_t(packet) < 0) return nullptr;
  Shape* shape = shapes[int32_t(packet)];
  if (shape != nullptr) {
    shape->lastTurnUsed = uint32_t(events.turn);
    return shape;
  }
  dynamicFrameTiming = 0;
  shape = spriteManager->getShapeData(appearanceNum & 0xffffff, packet, events.turn, this, scale != 1.0f ? 1 : 0);
  shapes.set(int32_t(packet), shape);
  return shape;
}

// MCX.EXE 2.99.7.2601 @ 0x00638670 ?destroy@VFXAppearanceType@@UAEXXZ (VFXAppearanceType::destroy)
// Its frames are left to the sprite manager, ownerless. Quirk (kept): only the first node of the users' list is
// freed (the rest stay taken), and usersTail keeps naming it.
void VFXAppearanceType::destroy() {
  for (int32_t i = 0; i < numShapes; ++i) {
    spriteManager->clearOwnerAt(shapes.words[i]);
  }
  heapObjectDelete(spriteManager->dataHeap, usersHead);
  usersHead = nullptr;
  spriteManager->freeDataRAM(shapes.words);
  shapes.words = nullptr;
  shapes.forget();
  spriteManager->freeDataRAM(states);
  states = nullptr;
}
