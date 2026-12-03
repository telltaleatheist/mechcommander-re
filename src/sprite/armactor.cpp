// The original's L:\mcx\sprite\armactor.cpp: ArmAppearanceType. ArmAppearance is MC1-48's. docs/appearance.md.
#include "sprite/armactor.h"

#include <cmath>

#include "Camera/camera.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "crt/ftol.h"
#include "gui/events.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

// MCX.EXE 2.99.7.2601 @ 0x006392e0 ?init@ArmAppearanceType@@UAEJPAVFile@@KJ@Z (ArmAppearanceType::init)
// The FIT file, a cleared table for each frame of its shape packet; a type to keep has every frame read now.
int32_t ArmAppearanceType::init(PacketFile* file, uint32_t size, int32_t keepIt) {
  const int32_t result = loadIniFile(file, size);
  if (result != 0) return result;
  numShapes = uint32_t(spriteManager->getShapePackets(appearanceNum & 0xffffff));
  if (!shapes.make(spriteManager->dataHeap, numShapes * 4)) return -0x1525ffea;
  for (uint32_t i = 0; i < (numShapes & 0x3fffffff); ++i) shapes.words[i] = 0;
  keep = keepIt;
  if (keepIt != 0) preloadGestures();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00639370 ?removeShape@ArmAppearanceType@@UAEXPAVShape@@@Z (ArmAppearanceType::removeShape)
void ArmAppearanceType::removeShape(Shape* shape) {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    if (shapes[i] == shape) shapes.set(i, nullptr);
  }
  for (AppearanceUser* u = usersHead; u != nullptr; u = u->next) {
    auto* a = static_cast<ArmAppearance*>(u->appearance);
    if (a->currentShape == shape) a->currentShape = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006393c0 ?preloadGestures@ArmAppearanceType@@QAEXXZ (ArmAppearanceType::preloadGestures)
// Every frame read, stamped turn 0.
void ArmAppearanceType::preloadGestures() {
  for (int32_t i = 0; i < int32_t(numShapes); ++i)
    shapes.set(i, spriteManager->getShapeData(appearanceNum & 0xffffff, uint32_t(i), 0, this, 0));
}

// MCX.EXE 2.99.7.2601 @ 0x00639400 ?loadIniFile@ArmAppearanceType@@QAEJPAVFile@@K@Z (ArmAppearanceType::loadIniFile)
// The State block's NumFrames, FrameRate, BasePacketNumber, NumRotations, Symmetrical, and CheckForHeader (1 when
// missing).
int32_t ArmAppearanceType::loadIniFile(PacketFile* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  data = static_cast<ArmActorData*>(spriteManager->mallocDataRAM(0x14));
  if (data == nullptr) return -0x1525ffea;
  result = fit.seekBlock("State");
  if (result == 0) result = fit.readIdULong("NumFrames", data->numFrames);
  if (result == 0) result = fit.readIdFloat("FrameRate", data->frameRate);
  if (result == 0) result = fit.readIdULong("BasePacketNumber", data->basePacket);
  if (result == 0) result = fit.readIdUChar("NumRotations", data->numRotations);
  if (result == 0) result = fit.readIdULong("Symmetrical", data->symmetrical);
  if (result != 0) return result;
  if (fit.readIdUChar("CheckForHeader", checkForHeader) != 0) checkForHeader = 1;
  fit.close();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006395a0 ?getShape@ArmAppearanceType@@QAEPAVShape@@JJAAMAAH@Z (ArmAppearanceType::getShape)
// The frame facing `rotation` degrees (brought into -180..180): NumRotations + 1 steps of the circle. A
// symmetrical arm draws a negative rotation as the positive one mirrored (`flip` set to 1, never cleared here);
// another adds 360, and stops at frame 31 past 180.
Shape* ArmAppearanceType::getShape(int32_t rotation, int32_t, float& frameRate, int32_t& flip) {
  ArmActorData& d = *data;
  if (d.numFrames == 0) return nullptr;
  if (double(rotation) > 180.0) {
    rotation = crt_ftol(double(rotation) - 180.0 - 180.0);
  } else if (double(rotation) < -180.0) {
    rotation = crt_ftol(double(rotation) + 180.0 + 180.0);
  }
  const bool symmetrical = d.symmetrical != 0;
  if (double(rotation) < 0.0 && symmetrical) {
    rotation = -rotation;
    flip = 1;
  } else if (double(rotation) < 0.0 && !symmetrical) {
    rotation = crt_ftol(double(rotation) + 360.0);
  }
  frameRate = d.frameRate;
  const int32_t steps = int32_t((uint32_t(d.numRotations) + 1) * uint32_t(rotation));
  int32_t frame = int16_t(crt_ftol(std::floor(double(steps) * (1.0 / 360.0))));
  if (frame >= 32 && double(rotation) > 180.0 && !symmetrical) frame = 31;
  float scale = 1.0f;
  if (eye != nullptr) scale = eye->cameraScale == 1 ? 0.5f : 1.0f;
  const int32_t packet = int32_t(d.basePacket) + frame;
  if (packet >= int32_t(numShapes)) return nullptr;
  // FIX (A): a packet before the table is none; the original reads the heap block's header as a frame.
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

// MCX.EXE 2.99.7.2601 @ 0x00639760 ?destroy@ArmAppearanceType@@UAEXXZ (ArmAppearanceType::destroy)
void ArmAppearanceType::destroy() {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    spriteManager->clearOwnerAt(shapes.words[i]);
  }
  spriteManager->freeDataRAM(shapes.words);
  shapes.words = nullptr;
  shapes.forget();
  spriteManager->freeDataRAM(data);
  data = nullptr;
}
