#pragma once
// object\elemntl: an elemental's type (the original's L:\mcx\Object\Elemntl.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class DynamicsType;

class ElementalType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006909e0 ?init@ElementalType@@QAEXXZ (ElementalType::init)
  // The constructor's values: the members' initial values below.
  uint32_t id = 0;                     // +0x30 General's ID
  char* name = nullptr;                // +0x34 in systemHeap
  uint8_t alignment = 0;               // +0x38 Type: 1 Inner Sphere, 0xff Clan (unitAlignmentByte)
  uint8_t maxHealth = 0;               // +0x39
  int32_t field3c = 0;                 // +0x3c (set by the constructor only)
  int32_t field40 = 0;                 // +0x40 (unset by the constructor)
  DynamicsType* dynamics = nullptr;    // +0x44 an ElementalDynamicsType
  int32_t canJump = 1;                 // +0x48
  int32_t field4c = 0;                 // +0x4c (set by the constructor only)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690a00 ??_EElementalType@@UAEPAXI@Z (ElementalType::`vector deleting destructor')
  ~ElementalType() override { ElementalType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  int32_t handleDestruction(GameObject* collidee, GameObject* collider) override;
};
