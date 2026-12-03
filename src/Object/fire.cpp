// The original's L:\mcx\Object\fire.cpp (the type). docs/objects.md.
#include "Object/fire.h"

#include <cstdio>

#include "Lib/Heap.h"
#include "Lib/Inifile.h"

// MCX.EXE 2.99.7.2601 @ 0x006604b0 ?createInstance@FireType@@UAEPAVBaseObject@@XZ (FireType::createInstance)
GameObject* FireType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00660ad0 ?handleCollision@FireType@@UAEHPAVGameObject@@0@Z (FireType::handleCollision)
int32_t FireType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x00660640 ?destroy@FireType@@UAEXXZ (FireType::destroy)
void FireType::destroy() {
  systemHeap->free(fireOffsetX);
  systemHeap->free(fireOffsetY);
  systemHeap->free(fireDelay);
  fireOffsetX = nullptr;
  fireOffsetY = nullptr;
  fireDelay = nullptr;
  systemHeap->free(fireRandomOffsetX);
  systemHeap->free(fireRandomOffsetY);
  systemHeap->free(fireRandomDelay);
  fireRandomOffsetX = nullptr;
  fireRandomOffsetY = nullptr;
  fireRandomDelay = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006606c0 ?init@FireType@@UAEJPAVFile@@K@Z (FireType::init)
// The FireData block and each of its TotalFireShapes flames' offset and delay (0 when not given).
int32_t FireType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("FireData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
  if (fit.readIdULong("LightObjectId", lightObjectId) != 0) lightObjectId = uint32_t(-1);
  if ((result = fit.readIdULong("startLoopFrame", startLoopFrame)) != 0) return result;
  if ((result = fit.readIdULong("numLoops", numLoops)) != 0) return result;
  if ((result = fit.readIdULong("endLoopFrame", endLoopFrame)) != 0) return result;
  if (fit.readIdFloat("maxExtentRadius", maxExtentRadius) != 0) maxExtentRadius = 0.0f;
  if (fit.readIdFloat("TimeToMaxExtent", timeToMaxExtent) != 0) timeToMaxExtent = 0.0f;
  if (fit.readIdLong("TotalFireShapes", totalFireShapes) != 0) totalFireShapes = 1;
  const int32_t count = totalFireShapes;
  const uint32_t size = uint32_t(count) * 4;
  fireOffsetX = static_cast<float*>(systemHeap->malloc(size));
  fireOffsetY = static_cast<float*>(systemHeap->malloc(size));
  fireDelay = static_cast<float*>(systemHeap->malloc(size));
  fireRandomOffsetX = static_cast<int32_t*>(systemHeap->malloc(size));
  fireRandomOffsetY = static_cast<int32_t*>(systemHeap->malloc(size));
  fireRandomDelay = static_cast<int32_t*>(systemHeap->malloc(size));
  char offsetX[52], offsetY[52], delay[52], randomX[52], randomY[52], randomDelay[52];
  for (int32_t i = 0; i < count; i++) {
    std::snprintf(offsetX, sizeof offsetX, "FireOffsetX%d", i);
    std::snprintf(offsetY, sizeof offsetY, "FireOffsetY%d", i);
    std::snprintf(delay, sizeof delay, "FireDelay%d", i);
    std::snprintf(randomX, sizeof randomX, "FireRandomOffsetX%d", i);
    std::snprintf(randomY, sizeof randomY, "FireRandomOffsetY%d", i);
    std::snprintf(randomDelay, sizeof randomDelay, "FireRandomDelay%d", i);
    if (fit.readIdFloat(offsetX, fireOffsetX[i]) != 0) fireOffsetX[i] = 0.0f;
    if (fit.readIdFloat(offsetY, fireOffsetY[i]) != 0) fireOffsetY[i] = 0.0f;
    if (fit.readIdFloat(delay, fireDelay[i]) != 0) fireDelay[i] = 0.0f;
    if (fit.readIdLong(randomX, fireRandomOffsetX[i]) != 0) fireRandomOffsetX[i] = 0;
    if (fit.readIdLong(randomY, fireRandomOffsetY[i]) != 0) fireRandomOffsetY[i] = 0;
    if (fit.readIdLong(randomDelay, fireRandomDelay[i]) != 0) fireRandomDelay[i] = 0;
  }
  return ObjectType::init(&fit);
}
