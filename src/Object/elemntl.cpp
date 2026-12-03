// The original's L:\mcx\Object\Elemntl.cpp (the type). docs/objects.md.
#include "Object/elemntl.h"

#include <cstring>

#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Object/elemdyn.h"

// MCX.EXE 2.99.7.2601 @ 0x0065b4b0 ?createInstance@ElementalType@@UAEPAVBaseObject@@XZ (ElementalType::createInstance)
GameObject* ElementalType::createInstance() { return hookCreateInstance(this); }

// MCX.EXE 2.99.7.2601 @ 0x0065ac00 ?handleCollision@ElementalType@@UAEHPAVGameObject@@0@Z (ElementalType::handleCollision)
int32_t ElementalType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0065b3b0 ?handleDestruction@ElementalType@@UAEHPAVGameObject@@0@Z (ElementalType::handleDestruction)
int32_t ElementalType::handleDestruction(GameObject* collidee, GameObject* collider) {
  return hookDestruction(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0065a920 ?destroy@ElementalType@@UAEXXZ (ElementalType::destroy)
void ElementalType::destroy() {
  if (name != nullptr) {
    systemHeap->free(name);
    name = nullptr;
  }
  if (dynamics != nullptr) {
    dynamics->DynamicsType::destroy();
    delete dynamics;
    dynamics = nullptr;
  }
  ObjectType::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x0065a980 ?init@ElementalType@@UAEJPAVFile@@K@Z (ElementalType::init)
// Header's FileType must be "ElementalType" (else -1); Dynamics' Type must be 3 (else -0x5fffd).
int32_t ElementalType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("Header")) != 0) return result;
  char fileType[128];
  if ((result = fit.readIdString("FileType", fileType, 127)) != 0) return result;
  if (std::strcmp(fileType, "ElementalType") != 0) return -1;
  if ((result = fit.seekBlock("General")) != 0) return result;
  if ((result = fit.readIdULong("ID", id)) != 0) return result;
  if (fit.readIdBoolean("CanJump", canJump) != 0) canJump = 1;
  uint8_t type = 0;
  if ((result = fit.readIdUChar("Type", type)) != 0) return result;
  alignment = unitAlignmentByte(type);
  // FIX (A): the original copies its uninitialized buffer when Name is missing (every unit on the disc has one).
  char unitName[128] = {};
  fit.readIdString("Name", unitName, 127);
  name = copyUnitName(unitName);
  if ((result = fit.readIdUChar("MaxHealth", maxHealth)) != 0) return result;
  if ((result = fit.seekBlock("Dynamics")) != 0) return result;
  uint32_t dynamicsType = 0;
  if ((result = fit.readIdULong("Type", dynamicsType)) != 0) return result;
  if (dynamicsType != 3) return -0x5fffd;
  dynamics = new (0x10) ElementalDynamicsType;
  if (dynamics == nullptr) return -0x5fffe;
  if ((result = dynamics->init(&fit)) != 0) return result;
  return ObjectType::init(&fit);
}
