// The original's L:\mcx\Object\artlry.cpp (the types). docs/objects.md.
#include "Object/artlry.h"

#include <cstdio>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "sprite/sprtmgr.h"

// MCX.EXE 2.99.7.2601 @ 0x0064e120 ?createInstance@ArtilleryType@@UAEPAVBaseObject@@XZ (ArtilleryType::createInstance)
GameObject* ArtilleryType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x0064f5b0 ?handleCollision@ArtilleryType@@UAEHPAVGameObject@@0@Z (ArtilleryType::handleCollision)
int32_t ArtilleryType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0064ef20 ?destroy@ArtilleryType@@UAEXXZ (ArtilleryType::destroy)
void ArtilleryType::destroy() {
  spriteManager->freeShapeRAM(shape);
  shape = nullptr;
  systemHeap->free(explosionOffsetX);
  explosionOffsetX = nullptr;
  systemHeap->free(explosionOffsetY);
  explosionOffsetY = nullptr;
  systemHeap->free(explosionDelay);
  explosionDelay = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0064ef80 ?init@ArtilleryType@@UAEJPAVFile@@K@Z (ArtilleryType::init)
// The Artillery block; with damage, its explosions (each one's delay and offset). The shape file goes in the sprite
// manager's shape RAM, its least recently used shapes let go first when there isn't room.
int32_t ArtilleryType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  char spriteName[80];
  if ((result = fit.seekBlock("Artillery")) != 0) return result;
  if ((result = fit.readIdString("ArtillerySpriteName", spriteName, 79)) != 0) return result;
  if ((result = fit.readIdULong("FrameCount", frameCount)) != 0) return result;
  if ((result = fit.readIdULong("StartFrame", startFrame)) != 0) return result;
  if ((result = fit.readIdFloat("FrameRate", frameRate)) != 0) return result;
  if ((result = fit.readIdFloat("NominalTimeToImpact", nominalTimeToImpact)) != 0) return result;
  if (fit.readIdFloat("NominalTimeToLaunch", nominalTimeToLaunch) != 0) {
    nominalTimeToLaunch = float(double(nominalTimeToImpact) - 10.0);
  }
  if ((result = fit.readIdFloat("NominalDamage", nominalDamage)) != 0) return result;
  if ((result = fit.readIdFloat("NominalMajorRange", nominalMajorRange)) != 0) return result;
  if ((result = fit.readIdFloat("NominalMajorHits", nominalMajorHits)) != 0) return result;
  if ((result = fit.readIdFloat("NominalMinorRange", nominalMinorRange)) != 0) return result;
  if ((result = fit.readIdFloat("NominalMinorHits", nominalMinorHits)) != 0) return result;
  if ((result = fit.readIdFloat("NominalSensorTime", nominalSensorTime)) != 0) return result;
  if ((result = fit.readIdFloat("NominalSensorRange", nominalSensorRange)) != 0) return result;
  if ((result = fit.readIdFloat("fontScale", fontScale)) != 0) return result;
  if ((result = fit.readIdFloat("fontXOffset", fontXOffset)) != 0) return result;
  if ((result = fit.readIdFloat("fontYOffset", fontYOffset)) != 0) return result;
  if ((result = fit.readIdULong("fontColor", fontColor)) != 0) return result;
  if (nominalDamage == 0.0f) {
    explosionDelay = nullptr;
    explosionOffsetY = nullptr;
    explosionOffsetX = nullptr;
  } else {
    if ((result = fit.readIdLong("NumExplosions", numExplosions)) != 0) return result;
    const int32_t count = numExplosions;
    const uint32_t size = uint32_t(count) * 4;
    explosionOffsetX = static_cast<float*>(systemHeap->malloc(size));
    explosionOffsetY = static_cast<float*>(systemHeap->malloc(size));
    explosionDelay = static_cast<float*>(systemHeap->malloc(size));
    char key[52];
    for (int32_t i = 0; i < count; i++) {
      std::snprintf(key, sizeof key, "ExplosionDelay%d", i);
      if ((result = fit.readIdFloat(key, explosionDelay[i])) != 0) return result;
      std::snprintf(key, sizeof key, "ExplosionOffsetX%d", i);
      if ((result = fit.readIdFloat(key, explosionOffsetX[i])) != 0) return result;
      std::snprintf(key, sizeof key, "ExplosionOffsetY%d", i);
      if ((result = fit.readIdFloat(key, explosionOffsetY[i])) != 0) return result;
    }
    if ((result = fit.readIdLong("ExplosionsPerExplosion", explosionsPerExplosion)) != 0) return result;
    if ((result = fit.readIdLong("ExplosionRandomOffsetX", explosionRandomOffsetX)) != 0) return result;
    if ((result = fit.readIdLong("ExplosionRandomOffsetY", explosionRandomOffsetY)) != 0) return result;
    if (fit.readIdLong("MinArtilleryHeadRange", minArtilleryHeadRange) != 0) minArtilleryHeadRange = 5;
  }
  FullPathFileName name;
  name.init(shapesPath, spriteName, ".shp");
  File file;
  if ((result = file.open(name.fullName, READ, 50)) != 0) return result;
  const uint32_t size = file.fileSize();
  shape = spriteManager->mallocShapeRAM(size);
  if (shape == nullptr) {
    spriteManager->dumpLRU(size);
    shape = spriteManager->mallocShapeRAM(size);
    if (shape == nullptr) return int32_t(0xdefd0001);
  }
  file.read(shape, int32_t(size));
  file.close();
  return ObjectType::init(&fit);
}

// MCX.EXE 2.99.7.2601 @ 0x00650bc0 ?createInstance@CameraDroneType@@UAEPAVBaseObject@@XZ (CameraDroneType::createInstance)
GameObject* CameraDroneType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00650e90 ?handleDestruction@CameraDroneType@@UAEHPAVGameObject@@0@Z (CameraDroneType::handleDestruction)
// The drone's +0x30 set to 2 (an object's field: MC1-56's).
int32_t CameraDroneType::handleDestruction(GameObject* collidee, GameObject* collider) {
  return hookDestruction(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x00650dd0 ?init@CameraDroneType@@UAEJPAVFile@@K@Z (CameraDroneType::init)
// Its extent radius is always -1, whatever the FIT says.
int32_t CameraDroneType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("General")) != 0) return result;
  if ((result = fit.readIdFloat("maxVelocity", maxVelocity)) != 0) return result;
  if ((result = fit.readIdLong("maxDamage", maxDamage)) != 0) return result;
  if (fit.readIdLong("BRValue", brValue) != 0) brValue = 0;
  result = ObjectType::init(&fit);
  extentRadius = -1.0f;
  return result;
}
