// The original's L:\mcx\Object\smoke.cpp (the type). docs/objects.md.
#include "Object/smoke.h"

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "ai/move.h"

// MCX.EXE 2.99.7.2601 @ 0x00693630 ?createInstance@SmokeType@@UAEPAVBaseObject@@XZ (SmokeType::createInstance)
GameObject* SmokeType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00693760 ?destroy@SmokeType@@UAEXXZ (SmokeType::destroy)
void SmokeType::destroy() {
  UserHeap* heap = objectTypeHooks.smokeHeap ? objectTypeHooks.smokeHeap() : nullptr;
  if (heap != nullptr) heap->free(shape);
}

// MCX.EXE 2.99.7.2601 @ 0x00693780 ?init@SmokeType@@UAEJPAVFile@@K@Z (SmokeType::init)
// Without a smoke manager the shape isn't kept (left as it was).
int32_t SmokeType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("SmokeData")) != 0) return result;
  if ((result = fit.readIdFloat("zVelocity", zVelocity)) != 0) return result;
  if ((result = fit.readIdLong("Duration", duration)) != 0) return result;
  if ((result = fit.readIdFloat("SmokePerSecond", smokePerSecond)) != 0) return result;
  if ((result = fit.readIdULong("MaxSmokeSpheres", maxSmokeSpheres)) != 0) return result;
  if ((result = fit.readIdFloat("SlowDownPercent", slowDownPercent)) != 0) return result;
  if ((result = fit.readIdFloat("randomVelX", randomVelX)) != 0) return result;
  if ((result = fit.readIdFloat("randomVelY", randomVelY)) != 0) return result;
  if ((result = fit.readIdFloat("randomVelZ", randomVelZ)) != 0) return result;
  if ((result = fit.readIdFloat("randomPosX", randomPosX)) != 0) return result;
  if ((result = fit.readIdFloat("randomPosY", randomPosY)) != 0) return result;
  if ((result = fit.readIdFloat("randomPosZ", randomPosZ)) != 0) return result;
  if (fit.readIdFloat("FrameRate", frameRate) != 0) frameRate = 15.0f;
  if (fit.readIdBoolean("HasRotation", hasRotation) == 0) {
    if ((result = fit.readIdLong("NumRotations", numRotations)) != 0) return result;
  } else {
    hasRotation = 0;
  }
  char shapeName[80];
  if ((result = fit.readIdString("SmokeShape", shapeName, 79)) != 0) return result;
  FullPathFileName name;
  name.init(shapesPath, shapeName, ".shp");
  File file;
  if ((result = file.open(name.fullName, READ, 50)) != 0) return result;
  const uint32_t size = file.fileSize();
  if (size != 0) {
    UserHeap* heap = objectTypeHooks.smokeHeap ? objectTypeHooks.smokeHeap() : nullptr;
    if (heap != nullptr) shape = static_cast<uint8_t*>(heap->malloc(size));
    if (shape != nullptr) file.read(shape, int32_t(size));
  }
  zVelocity = worldUnitsPerMeter * zVelocity;
  return ObjectType::init(&fit);
}
