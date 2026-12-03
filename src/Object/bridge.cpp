// The original's L:\mcx\Object\bridge.cpp (the type). docs/objects.md.
#include "Object/bridge.h"

#include <cstring>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Terrain/terrain.h"
#include "Terrain/terrtxm.h"
#include "gui/asystem.h"

// MCX.EXE 2.99.7.2601 @ 0x00653740 ?createInstance@MiscTerrainObjectType@@UAEPAVBaseObject@@XZ (MiscTerrainObjectType::createInstance)
GameObject* MiscTerrainObjectType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x00653b60 ?handleCollision@MiscTerrainObjectType@@UAEHPAVGameObject@@0@Z (MiscTerrainObjectType::handleCollision)
int32_t MiscTerrainObjectType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x006538b0 ?init@MiscTerrainObjectType@@UAEJPAVFile@@K@Z (MiscTerrainObjectType::init)
// The BridgeData block, then ForestEdges' shape file (with "x" added when the terrain's tiles aren't the default
// ones) read whole into objectTypeCache.
int32_t MiscTerrainObjectType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("BridgeData")) != 0) return result;
  if ((result = fit.readIdULong("WallDmgLevel", wallDmgLevel)) != 0) return result;
  if (fit.readIdULong("MediumWallDmgLevel", mediumWallDmgLevel) != 0) mediumWallDmgLevel = wallDmgLevel >> 1;
  if (fit.readIdULong("LightWallDmgLevel", lightWallDmgLevel) != 0) lightWallDmgLevel = lightWallDmgLevel >> 1;
  if ((result = fit.readIdULong("BridgeDmgLevel", bridgeDmgLevel)) != 0) return result;
  if ((result = fit.readIdULong("ForestDmgLevel", forestDmgLevel)) != 0) return result;
  if ((result = fit.readIdULong("WallFireFX", wallFireFX)) != 0) return result;
  if ((result = fit.readIdULong("BridgeFireFX", bridgeFireFX)) != 0) return result;
  if ((result = fit.readIdULong("ForestFireFX", forestFireFX)) != 0) return result;
  if ((result = fit.readIdULong("BlownEffectId", blownEffectId)) != 0) return result;
  if ((result = fit.readIdULong("NormalEffectId", normalEffectId)) != 0) return result;
  if ((result = fit.readIdULong("DamageEffectId", damageEffectId)) != 0) return result;
  char edges[252];
  if ((result = fit.readIdString("ForestEdges", edges, 249)) != 0) return result;
  if (Terrain::terrainTiles->notDefaultTiles == 1) std::strcat(edges, "x");
  FullPathFileName name;
  name.init(spritePath, edges, ".shp");
  File file;
  if ((result = file.open(name.fullName, READ, 50)) == 0) {
    uint8_t* data = typeHeapMalloc(file.fileSize());
    forestEdges = data;
    Assert(data != nullptr, 0, " No RAM for Forest Edge Shapes ");
    file.read(data, int32_t(file.fileSize()));
    file.close();
    result = ObjectType::init(&fit);
  }
  return result;
}
