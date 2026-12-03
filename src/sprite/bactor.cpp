// The original's L:\mcx\sprite\Bactor.cpp: VFXBuildingAppearanceType. VFXBuildingAppearance is MC1-48's.
// docs/appearance.md.
#include "sprite/bactor.h"

#include <cstdio>

#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "gui/events.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

// MCX.EXE 2.99.7.2601 @ 0x00639d50 ?init@VFXBuildingAppearanceType@@UAEJPAVFile@@KJ@Z (VFXBuildingAppearanceType::init)
int32_t VFXBuildingAppearanceType::init(PacketFile* file, uint32_t size, int32_t keepIt) {
  const int32_t result = loadIniFile(file, size);
  if (result != 0) return result;
  keep = keepIt;
  numShapes = uint32_t(spriteManager->getShapePackets(appearanceNum & 0xffffff));
  if (!shapes.make(spriteManager->dataHeap, numShapes * 4)) return -0x4152fffe;
  for (uint32_t i = 0; i < (numShapes & 0x3fffffff); ++i) shapes.words[i] = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00639dd0 ?removeShape@VFXBuildingAppearanceType@@UAEXPAVShape@@@Z (VFXBuildingAppearanceType::removeShape)
void VFXBuildingAppearanceType::removeShape(Shape* shape) {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    if (shapes[i] == shape) shapes.set(i, nullptr);
  }
  for (AppearanceUser* u = usersHead; u != nullptr; u = u->next) {
    auto* a = static_cast<VFXBuildingAppearance*>(u->appearance);
    if (a->currentShape == shape) a->currentShape = nullptr;
    if (a->tileShape == shape) a->tileShape = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00639e20 ?loadIniFile@VFXBuildingAppearanceType@@QAEJPAVFile@@K@Z (VFXBuildingAppearanceType::loadIniFile)
// Main Info's NumFrames; AnimationInfo's NumAnimStates and each AnimState<n>'s numFrames and frameRate (none
// when the block is missing).
int32_t VFXBuildingAppearanceType::loadIniFile(PacketFile* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  result = fit.seekBlock("Main Info");
  if (result == 0) result = fit.readIdULong("NumFrames", numFrames);
  if (result != 0) return result;
  if (fit.seekBlock("AnimationInfo") == 0) {
    result = fit.readIdULong("NumAnimStates", numAnimStates);
    if (result != 0) return result;
    const uint32_t count = numAnimStates;
    animStates = static_cast<BuildingAnimData*>(spriteManager->mallocDataRAM(count * 8));
    if (animStates == nullptr) return -0x4152ffff;
    for (int32_t i = 0; i < int32_t(count); ++i) {
      char name[20];
      std::snprintf(name, sizeof(name), "AnimState%d", i);
      result = fit.seekBlock(name);
      if (result == 0) result = fit.readIdULong("numFrames", animStates[i].numFrames);
      if (result == 0) result = fit.readIdFloat("frameRate", animStates[i].frameRate);
      if (result != 0) return result;
    }
  } else {
    numAnimStates = 0;
    animStates = nullptr;
  }
  fit.close();
  return 0;
}

// A packet's frame, read when first asked for (getShape and getTileShape's common end).
Shape* VFXBuildingAppearanceType::frameAt(uint32_t packet) {
  Shape* shape = shapes[int32_t(packet)];
  if (shape != nullptr) {
    shape->lastTurnUsed = uint32_t(events.turn);
    return shape;
  }
  dynamicFrameTiming = 0;
  shape = spriteManager->getShapeData(appearanceNum & 0xffffff, packet, events.turn, this, 0);
  shapes.set(int32_t(packet), shape);
  return shape;
}

// MCX.EXE 2.99.7.2601 @ 0x00639fc0 ?getShape@VFXBuildingAppearanceType@@QAEPAVShape@@K@Z (VFXBuildingAppearanceType::getShape)
// Frame `frame` of the building itself: packet 12 on (the first 12 are its tile frames).
Shape* VFXBuildingAppearanceType::getShape(uint32_t frame) {
  const uint32_t packet = frame + 0xc;
  if (numShapes <= packet) return nullptr;
  return frameAt(packet);
}

// MCX.EXE 2.99.7.2601 @ 0x0063a030 ?getTileShape@VFXBuildingAppearanceType@@QAEPAVShape@@K@Z (VFXBuildingAppearanceType::getTileShape)
// Tile frame `tile` (0 to 9).
Shape* VFXBuildingAppearanceType::getTileShape(uint32_t tile) {
  if (tile > 9) return nullptr;
  if (numShapes <= tile) return nullptr;
  return frameAt(tile);
}

// MCX.EXE 2.99.7.2601 @ 0x0063a0b0 ?destroy@VFXBuildingAppearanceType@@UAEXXZ (VFXBuildingAppearanceType::destroy)
// Quirk (kept): the animation states' block stays taken.
void VFXBuildingAppearanceType::destroy() {
  for (int32_t i = 0; i < int32_t(numShapes); ++i) {
    spriteManager->clearOwnerAt(shapes.words[i]);
  }
  spriteManager->freeDataRAM(shapes.words);
  shapes.words = nullptr;
  shapes.forget();
}
