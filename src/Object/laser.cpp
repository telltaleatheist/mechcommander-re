// The original's L:\mcx\Object\Laser.cpp (the type). docs/objects.md.
#include "Object/laser.h"

#include <cstdio>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "gui/asystem.h"

// MCX.EXE 2.99.7.2601 @ 0x00672f70 ?createInstance@LaserType@@UAEPAVBaseObject@@XZ (LaserType::createInstance)
GameObject* LaserType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x006731e0 ?destroy@LaserType@@UAEXXZ (LaserType::destroy)
// The shape file stays in the heap (the heap itself goes with the table).
void LaserType::destroy() {
  if (typeHeapRunning()) {
    typeHeapFree(stageDuration);
    stageDuration = nullptr;
    typeHeapFree(stageCool);
    stageCool = nullptr;
    typeHeapFree(stageHot);
    stageHot = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00673240 ?init@LaserType@@UAEJPAVFile@@K@Z (LaserType::init)
// The LaserData block, its PPC shape and PPCData when it has one, then each stage's FLaser%d and ELaser%d block.
int32_t LaserType::init(File* objFile, uint32_t fileSize) {
  constexpr int32_t kNoRam = int32_t(0xdcdc0001);
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("LaserData")) != 0) return result;
  if ((result = fit.readIdUChar("PixelWidth", pixelWidth)) != 0) return result;
  if ((result = fit.readIdUChar("NumStages", numStages)) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
  if ((result = fit.readIdULong("LaserHitEffect", hitEffect)) != 0) return result;
  if ((result = fit.readIdULong("LaserMissEffect", missEffect)) != 0) return result;
  char shapeName[80];
  if (fit.readIdString("LaserEffectShape", shapeName, 79) == 0) {
    FullPathFileName name;
    name.init(spritePath, shapeName, ".shp");
    File file;
    if ((result = file.open(name.fullName, READ, 50)) != 0) return result;
    const uint32_t size = file.fileSize();
    effectShape = typeHeapMalloc(size);
    if (effectShape == nullptr) return kNoRam;
    file.read(effectShape, int32_t(size));
    file.close();
    if ((result = fit.seekBlock("PPCData")) != 0) return result;
    if ((result = fit.readIdULong("numPPCFrames", numPPCFrames)) != 0) return result;
    if ((result = fit.readIdULong("tPPC", tPPC)) != 0) return result;
    if ((result = fit.readIdULong("lPPC", lPPC)) != 0) return result;
    if ((result = fit.readIdULong("bPPC", bPPC)) != 0) return result;
    if ((result = fit.readIdULong("rPPC", rPPC)) != 0) return result;
    if ((result = fit.readIdULong("hitPPC", hitPPC)) != 0) return result;
    if ((result = fit.readIdFloat("lengthPPC", lengthPPC)) != 0) return result;
    if ((result = fit.readIdFloat("animPPC", animPPC)) != 0) return result;
  } else {
    effectShape = nullptr;
  }
  const int32_t stages = numStages;
  if (typeHeapRunning()) {
    stageDuration = reinterpret_cast<float*>(typeHeapMalloc(uint32_t(stages) * 8));
    if (stageDuration == nullptr) return kNoRam;
    stageCool = typeHeapMalloc(uint32_t(stages) * 2);
    if (stageCool == nullptr) return kNoRam;
    stageHot = typeHeapMalloc(uint32_t(stages) * 2);
    if (stageHot == nullptr) return kNoRam;
  } else if (stages != 0 && stageDuration == nullptr) {
    // FIX (A): without the types' heap the original writes its stages through null pointers (it can't happen in
    // play: types load only after the heap is made). docs/fixes.md.
    return kNoRam;
  }
  char block[20];
  for (int32_t i = 0; i < stages; i++) {
    std::snprintf(block, sizeof block, "FLaser%d", i);
    if ((result = fit.seekBlock(block)) != 0) return result;
    if ((result = fit.readIdFloat("StageDuration", stageDuration[i])) != 0) return result;
    if ((result = fit.readIdUChar("StageCool", stageCool[i])) != 0) return result;
    if ((result = fit.readIdUChar("StageHot", stageHot[i])) != 0) return result;
  }
  for (int32_t i = 0; i < stages; i++) {
    std::snprintf(block, sizeof block, "ELaser%d", i);
    if ((result = fit.seekBlock(block)) != 0) return result;
    if ((result = fit.readIdFloat("StageDuration", stageDuration[stages + i])) != 0) return result;
    if ((result = fit.readIdUChar("StageCool", stageCool[stages + i])) != 0) return result;
    if ((result = fit.readIdUChar("StageHot", stageHot[stages + i])) != 0) return result;
  }
  result = ObjectType::init(&fit);
  objectTypeManager->load(int32_t(hitEffect), 1);
  objectTypeManager->load(int32_t(missEffect), 1);
  return result;
}
