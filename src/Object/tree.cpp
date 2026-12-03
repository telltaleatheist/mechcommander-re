// The original's L:\mcx\Object\tree.cpp (the type). docs/objects.md.
#include "Object/tree.h"

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Inifile.h"
#include "gui/asystem.h"

// Written out in each reader in the original.
int32_t readTypeShape(const char* shapeName, uint8_t*& data) {
  FullPathFileName name;
  name.init(spritePath, shapeName, ".shp");
  File file;
  const int32_t result = file.open(name.fullName, READ, 50);
  if (result != 0) return result;
  const uint32_t size = file.fileSize();
  data = typeHeapMalloc(size);
  file.read(data, int32_t(size));
  file.close();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0069c500 ?createInstance@TreeType@@UAEPAVBaseObject@@XZ (TreeType::createInstance)
GameObject* TreeType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x0069ca10 ?handleCollision@TreeType@@UAEHPAVGameObject@@0@Z (TreeType::handleCollision)
int32_t TreeType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0069c7b0 ?destroy@TreeType@@UAEXXZ (TreeType::destroy)
void TreeType::destroy() {
  typeHeapFree(normalShadow);
  normalShadow = nullptr;
  typeHeapFree(destroyedShadow);
  destroyedShadow = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0069c7f0 ?init@TreeType@@UAEJPAVFile@@K@Z (TreeType::init)
int32_t TreeType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("TreeData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  if (fit.readIdFloat("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0.0f;
  if (fit.readIdFloat("ExplosionDamage", explosionDamage) != 0) explosionDamage = 0.0f;
  char shadow[80];
  if (fit.readIdString("NormalShadow", shadow, 79) == 0) {
    if ((result = readTypeShape(shadow, normalShadow)) != 0) return result;
  }
  char destroyed[80];
  if (fit.readIdString("DestroyedShadow", destroyed, 79) == 0) {
    if ((result = readTypeShape(destroyed, destroyedShadow)) != 0) return result;
  }
  return ObjectType::init(&fit);
}
