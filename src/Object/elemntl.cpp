// The original's L:\mcx\Object\Elemntl.cpp (the type). docs/objects.md.
#include "Object/elemntl.h"

#include <cstdio>
#include <cstring>

#include "Appear/apprtype.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/aictrl.h"
#include "Object/artlry.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/elemctrl.h"
#include "Object/elemdyn.h"
#include "Object/plyrctrl.h"
#include "Object/warrior.h"
#include "Object/wchunk.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "crt/ftol.h"
#include "sprite/lactor.h"

ElementalHooks elementalHooks;

float elmDamageOnImpact = 0.0f;
const uint32_t weaponFXTable[32] = {455, 461, 462, 188, 467, 468, 0xffffffff, 458, 14,  190, 191,
                                    192, 456, 463, 464, 457, 465, 466,        459, 460, 879, 880,
                                    881, 882, 883, 884, 885, 886, 887,        888, 889, 890};

// MCX.EXE 2.99.7.2601 @ 0x0065b4b0 ?createInstance@ElementalType@@UAEPAVBaseObject@@XZ (ElementalType::createInstance)
// A new elemental (its constructors inline), init(type) run; its id given. When init fails: none, its block left in
// objectCache (as the original).
GameObject* ElementalType::createInstance() {
  auto* object = new (0x8d8) Elemental;
  if (object == nullptr) return nullptr;
  object->BaseObject::init();
  object->GameObject::init();  // (GameObject's constructor: the same fields)
  object->BigGameObject::init();
  object->frame.resetToWorldFrame();
  object->statusChunk.init();
  object->moveChunk.init();
  object->Mover::init();
  object->Elemental::init();
  if (object->init(this) != 0) return nullptr;
  object->field08 = int32_t(NextIdNumber++);
  return object;
}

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

// ---- Elemental. docs/elementals.md.

// MCX.EXE 2.99.7.2601 @ 0x0065bcb0 ?init@Elemental@@UAEXXZ (Elemental::init)
void Elemental::init() {
  objectClass = 4;
  jumpRange = 0.0f;
  field8a4 = -100.0f;
  jumping = 0;
  jumpGoal = {0.0f, 0.0f, 0.0f};
  field8b8 = 0;
  maxHealth = 11;
  curHealth = 11;
  field8c8 = 0;
  typeCanJump = 1;
  carrier = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0065bd10 ?init@Elemental@@UAEJPAVObjectType@@@Z (Elemental::init)
// From its type: its side, health and jumping, its dynamics and its appearance (an ElementalActor on the type's
// elemental appearance, class 8; else -0x5fff6). The dynamics' or appearance's own failure is its answer.
int32_t Elemental::init(ObjectType* objType) {
  int32_t result = GameObject::init(objType);
  if (result != 0) return result;
  auto* type = static_cast<ElementalType*>(objType);
  alignment = type->alignment;
  field24 = 1;
  maxHealth = type->maxHealth;
  control = nullptr;
  DynamicsType* dynamicsType = type->dynamics;
  dynamics = dynamicsType->createInstance();
  if (dynamics == nullptr) return -0x5fff8;
  if ((result = dynamics->init(dynamicsType, this)) != 0) return result;
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType == nullptr) return -0x2fff7;
  auto* actor = new ElementalActor;
  appearance = actor;
  if (actor == nullptr) return -0x2ffff;
  if ((appType->appearanceNum & 0xff000000) != 0x8000000) return -0x5fff6;
  if ((result = actor->init(appType, this)) != 0) return result;
  objectClass = 4;
  field7c8 = 1000.0f;
  field8d0 = 0;
  typeCanJump = type->canJump;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0065bf00 ?setControl@Elemental@@UAEJKK@Z (Elemental::setControl)
// Its control: 1 the player's, 2 the AI's (the old one let go), 3 the one it has; its orders an ElementalControlData
// (dataType 3, else -0x5fff9). The control's or orders' init answers.
int32_t Elemental::setControl(uint32_t controlType, uint32_t dataType, int32_t) {
  // The old control let go as a plain Control (its own destroy, then its block).
  auto dropControl = [this]() {
    if (control != nullptr) {
      control->Control::destroy();
      Control::operator delete(static_cast<void*>(control));
    }
  };
  int32_t result = 0;
  if (controlType == 1) {
    dropControl();
    control = new (0xc) PlayerControl;
    if (control == nullptr) return -0x5fffc;
    if ((result = control->init(this, 0)) != 0) return result;
  } else if (controlType == 2) {
    dropControl();
    auto* ai = new (0x14) ElementalAIControl;
    control = ai;
    if (ai == nullptr) return -0x5fffc;
    if ((result = ai->init(this)) != 0) return result;
  } else if (controlType != 3) {
    return -0x5fffb;
  }
  if (dataType != 3) return -0x5fff9;
  // FIX (A): kept (3) with no control, the orders go nowhere (the original writes them through address 8).
  if (control == nullptr) return -0x5fffa;
  ControlData* data = new (0x14) ElementalControlData;
  control->data = data;
  if (data == nullptr) return -0x5fffa;
  return data->init(0);
}

namespace {

// An inventory item's fields that init(FitIniFile) sets the same for every kind (the rest left as the block has
// them): health from its part, working, an amount of 1, no ammo type.
void startItem(MoverInventoryItem& item) {
  item.health = uint8_t(MasterComponentList[item.masterId].health);
  item.broken = 0;
  item.amount = 1;
  item.ammoType = -1;
  item.readyTime = 0.0f;
  item.field14 = 0xff;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0065c0b0 ?init@Elemental@@UAEJPAVFitIniFile@@@Z (Elemental::init)
// From its profile (FileType "ElementalProfile", else -1): its name, tonnage, health, icon, speed and jump range;
// then its inventory (the other items, the weapons, the ammo, each "Item:<n>"), the ammo totals, its weapons' ranges
// and effectiveness and its combat values (50000 for a marine). A missing entry's error is the answer; -2 with no
// memory for the inventory. docs/elementals.md, "The profile".
int32_t Elemental::init(FitIniFile* file) {
  int32_t result = file->seekBlock("Header");
  if (result != 0) return result;
  char text[128];
  if ((result = file->readIdString("FileType", text, 0x7f)) != 0) return result;
  if (std::strcmp(text, "ElementalProfile") != 0) return -1;
  if ((result = file->seekBlock("General")) != 0) return result;
  // FIX (A): the original copies its uninitialized buffer when Name is missing (every profile on the disc has one).
  char unitName[128] = {};
  file->readIdString("Name", unitName, 0x7f);
  ifaceName = static_cast<char*>(systemHeap->malloc(uint32_t(std::strlen(unitName) + 1)));
  if (ifaceName != nullptr) std::strcpy(ifaceName, unitName);  // FIX (A): no memory, no name (the original copies to 0)
  if ((result = file->readIdFloat("CurTonnage", tonnage)) != 0) return result;
  if ((result = file->readIdLong("CurHealth", curHealth)) != 0) return result;
  if ((result = file->readIdString("icon", name, 0x13)) != 0) return result;
  if ((result = file->seekBlock("Engine")) != 0) return result;
  uint8_t speed = 0;
  if ((result = file->readIdUChar("MaxMoveSpeed", speed)) != 0) return result;
  maxMoveSpeed = float(speed);
  if ((result = file->readIdFloat("JumpRange", jumpRange)) != 0) return result;
  if ((result = file->seekBlock("InventoryInfo")) != 0) return result;
  if ((result = file->readIdUChar("NumOther", numOther)) != 0) return result;
  if ((result = file->readIdUChar("NumWeapons", numWeapons)) != 0) return result;
  if ((result = file->readIdUChar("NumAmmo", numAmmos)) != 0) return result;
  const int32_t count = numOther + numWeapons + numAmmos;
  void* block = heapObjectNew(objectCache, sizeof(MoverInventoryItem) * size_t(count), uint32_t(count * 0x1c));
  if (block == nullptr) {
    inventory = nullptr;  // as the original: an inventory it had is let go of, not freed
    return -2;
  }
  inventory = new (block) MoverInventoryItem[size_t(count)];
  uint8_t& numAntiMissiles = field150[0];  // +0x150, then their inventory indices from +0x151
  auto addAntiMissile = [&](int32_t i) {
    if (numAntiMissiles == 0x10) Fatal(0, "Too many Anti-Missile Systems");
    // Past the 31st the list runs on through the fields after it, and from the 128th (the count read as a signed
    // byte) through those before it: kept, as the original (docs/elementals.md). Its padding holds nothing here.
    if (uint8_t* at = originalByte(0x151 + int32_t(int8_t(numAntiMissiles)))) *at = uint8_t(i);
    ++numAntiMissiles;
  };
  auto isAntiMissile = [](int32_t id) {
    return id == MasterClanAntiMissileSystemID || id == MasterInnerSphereAntiMissileSystemID;
  };
  numAntiMissiles = 0;
  char blockName[128];
  int32_t i = 0;
  for (; i < numOther; ++i) {
    std::snprintf(blockName, sizeof blockName, "Item:%d", i);
    if ((result = file->seekBlock(blockName)) != 0) return result;
    MoverInventoryItem& item = inventory[i];
    if ((result = file->readIdUChar("MasterID", item.masterId)) != 0) return result;
    startItem(item);
    item.data = nullptr;
    const MasterComponent& part = MasterComponentList[item.masterId];
    switch (part.form) {
      case 1:
        field134[0] = uint8_t(i);
        break;
      case 2: {
        field134[3] = uint8_t(i);
        SensorSystem* newSensor = sensorSystemManager->newSensor();
        sensor = newSensor;
        if (newSensor == nullptr) break;  // FIX (A): no sensor left, none set (the original writes through 0)
        newSensor->owner = this;
        newSensor->setRange(MasterComponentList[inventory[i].masterId].sensor.range);
        break;
      }
      case 4:
        field134[1] = uint8_t(i);
        break;
      case 8:
        if (isAntiMissile(item.masterId)) addAntiMissile(i);
        break;
      case 0xd:
        field134[2] = uint8_t(i);
        break;
      case 0x10:
        ecmItem = uint8_t(i);
        break;
      case 0x11:
        field139 = uint8_t(i);
        break;
    }
  }
  for (; i < numOther + numWeapons; ++i) {
    std::snprintf(blockName, sizeof blockName, "Item:%d", i);
    if ((result = file->seekBlock(blockName)) != 0) return result;
    MoverInventoryItem& item = inventory[i];
    if ((result = file->readIdUChar("MasterID", item.masterId)) != 0) return result;
    if ((result = file->readIdUChar("FacesForward", item.facesForward)) != 0) return result;
    startItem(item);
    const MasterComponent& part = MasterComponentList[item.masterId];
    // Its damage over its recycle time, then that times its long range over 24 (docs/elementals.md).
    item.effectiveness = int16_t(crt_ftol(double(part.weapon.damage) * 10.0 / double(part.weapon.recycleTime)));
    item.effectiveness = int16_t(crt_ftol(double(part.weapon.range[3]) * double(item.effectiveness) *
                                          double(float(1.0 / 24.0))));
    void* ratings = objectCache->malloc(uint32_t(NumRangeRatings * 8));
    item.data = ratings;
    if (ratings == nullptr) Fatal(0, " No RAM for Weapon Range Ratings ");
    else std::memset(ratings, 0, size_t(NumRangeRatings) * 8);  // FIX (A): none, nothing cleared
    if (part.form == 8 && isAntiMissile(item.masterId)) addAntiMissile(i);
    // FIX (A): an effect number outside the table loads nothing (the original reads past it).
    const int32_t fx = int8_t(MasterComponentList[inventory[i].masterId].weapon.field);
    if (fx >= 0 && fx < int32_t(sizeof weaponFXTable / sizeof weaponFXTable[0]))
      objectTypeManager->load(int32_t(weaponFXTable[fx]), 1);
  }
  for (; i < count; ++i) {
    std::snprintf(blockName, sizeof blockName, "Item:%d", i);
    if ((result = file->seekBlock(blockName)) != 0) return result;
    MoverInventoryItem& item = inventory[i];
    if ((result = file->readIdUChar("MasterID", item.masterId)) != 0) return result;
    int32_t amount = 0;
    if (file->readIdLong("Amount", amount) != 0) {
      uint8_t small = 0;
      if ((result = file->readIdUChar("Amount", small)) != 0) return result;
      amount = small;
    }
    if (amount == -1) amount = MasterComponentList[item.masterId].count.amount;
    item.amount = int16_t(amount);
    item.startAmount = int16_t(amount);
    item.ammoType = -1;
    item.health = uint8_t(MasterComponentList[item.masterId].health);
    item.broken = 0;
    item.readyTime = 0.0f;
    item.field14 = 0xff;
    item.data = nullptr;
  }
  calcAmmoTotals();
  // Each weapon's ammo type, and each anti-missile system's.
  auto findAmmoType = [this](MoverInventoryItem& item) {
    const uint8_t ammo = MasterComponentList[item.masterId].weapon.ammoMasterId;
    // FIX (A): no table (calcAmmoTotals had no room), no match; the original reads near address 0. docs/fixes.md.
    for (int32_t k = 0; ammoTypeTotals != nullptr && k < numAmmoTypes; ++k) {
      if (ammoTypeTotals[k * 3] == ammo) {
        item.ammoType = int16_t(k);
        break;
      }
    }
  };
  for (int32_t w = numOther; w < numOther + numWeapons; ++w) findAmmoType(inventory[w]);
  for (int32_t o = 0; o < numOther; ++o)
    if (isAntiMissile(inventory[o].masterId)) findAmmoType(inventory[o]);
  calcLongestRangeWeapon();
  calcWeaponEffectiveness(1);
  calcWeaponEffectiveness(0);
  maxCV = calcCV(1);
  curCV = calcCV(0);
  if (typeCanJump == 0) curCV = maxCV = 50000;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0065c9c0 ?calcCV@Elemental@@UAEJH@Z (Elemental::calcCV)
// Its combat value, its whole one with maximum (else what still works): its weapons' values times its speed's factor
// ((speed - 18) / 18 + 1), plus its health, the float in its icon name's bytes 0x1c to 0x1f (a kept quirk), ten
// times the target-movement modifier for its speed, and its other items' values. docs/elementals.md, "Combat value".
int32_t Elemental::calcCV(int maximum) {
  const MasterComponent* parts = MasterComponentList;
  double weapons = 0.0;
  for (int32_t i = numOther; i < numOther + numWeapons; ++i)
    if (maximum != 0 || inventory[i].broken == 0) weapons += double(parts[inventory[i].masterId].CV);
  const double speedFactor = (double(maxMoveSpeed) - 18.0) * (1.0 / 18.0) + 1.0;
  const double weaponValue = weapons * speedFactor;
  float nameBytes;
  std::memcpy(&nameBytes, name + 0x1c, 4);  // (+0xe4: inside the name, never a number of its own)
  double value = double(maximum != 0 ? maxHealth : curHealth) + double(nameBytes);
  int32_t row = 0;
  while (row < 5 && !(double(TargetMoveModifierTable[row][0]) >= double(maxMoveSpeed))) ++row;
  // FIX (A): a speed past the table's last row (or NaN) reads the word after it, MechClassWeights[1]'s bits (the
  // original's next global); the port reads that global by name.
  int32_t modifier;
  if (row < 5)
    modifier = TargetMoveModifierTable[row][1];
  else
    std::memcpy(&modifier, &MechClassWeights[1], 4);
  value += double(int32_t(uint32_t(modifier) * 10u));
  for (int32_t i = 0; i < numOther; ++i)
    if (maximum != 0 || inventory[i].broken == 0) value += double(parts[inventory[i].masterId].CV);
  return crt_ftol(value + weaponValue);
}

// MCX.EXE 2.99.7.2601 @ 0x0065caf0 ?isJumping@Elemental@@UAEHPAVvector_3d@@@Z (Elemental::isJumping)
int32_t Elemental::isJumping(vector_3d* goal) {
  if (goal != nullptr) *goal = jumpGoal;
  return jumping;
}

// MCX.EXE 2.99.7.2601 @ 0x0065cb20 ?getJumpRange@Elemental@@UAEMPAJ0@Z (Elemental::getJumpRange)
// One whose type can jump: 32 offsets at a cost of 20, a vertex's width; else 0 (the counts left).
float Elemental::getJumpRange(int32_t* numOffsets, int32_t* jumpCost) {
  if (typeCanJump == 0) return 0.0f;
  if (numOffsets != nullptr) *numOffsets = 0x20;
  if (jumpCost != nullptr) *jumpCost = 0x14;
  return float(double(metersPerWorldUnit) * double(Terrain::metersPerVertex));
}

// MCX.EXE 2.99.7.2601 @ 0x0065bbe0 ?getThrottle@Elemental@@UAEJXZ (Elemental::getThrottle)
int32_t Elemental::getThrottle() {
  // FIX (A): no control or orders, 0 (the original reads through 0).
  if (control == nullptr || control->data == nullptr) return 0;
  return static_cast<ElementalControlData*>(control->data)->throttle;
}

// MCX.EXE 2.99.7.2601 @ 0x0065e600 ?handleWeaponHit@Elemental@@UAEJPAU_WeaponShotInfo@@H@Z (Elemental::handleWeaponHit)
// A hit (no shot, no damage, no hit location or already destroyed: nothing) takes its damage off its health; at none
// left its pilot is told, and a marine dies there (the interface lets it go) while a jumper is its type's to destroy.
// Its pilot hears of the hit (alarm 10 for a shot with no weapon, else 1); its combat value is worked out again.
// Answers 0.
int32_t Elemental::handleWeaponHit(_WeaponShotInfo* shot, int32_t) {
  if (shot == nullptr) return 0;
  GameObject* attacker = shot->attacker;
  BadGuy = attacker;
  if (!(shot->damage > 0.0f) || shot->hitLocation == -1) return 0;
  if (isDestroyed() != 0) return 0;
  curHealth = crt_ftol(double(curHealth) - double(shot->damage));
  if (curHealth < 1) {
    // FIX (A): no pilot, none told (the original calls the pilot's functions on address 0).
    if (pilot != nullptr) pilot->handleOwnVehicleIncapacitation(0);
    if (typeCanJump == 0) {
      field794 = 0.0f;
      MechWarrior* told = getPilot();
      if (told != nullptr) told->triggerAlarm(7, 0);  // FIX (A): as above
      field8b8 = 0;
      std::memset(field798, 0, sizeof field798);
      status = 2;
      if (elementalHooks.removeMech) elementalHooks.removeMech(partId);
    } else {
      objectType->handleDestruction(this, nullptr);
    }
  }
  damageRateTally = float(double(shot->damage) + double(damageRateTally));
  field_f4 = float(double(shot->damage) + double(field_f4));
  int32_t alarm = 1;
  uint32_t cause = 0;
  if (attacker != nullptr) {
    cause = uint32_t(attacker->partId);
    if (shot->masterId < 0) alarm = 10;
  }
  if (pilot != nullptr) pilot->triggerAlarm(alarm, cause);  // FIX (A): as above
  curCV = calcCV(0);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0065f720 ?getVitalInfo@Elemental@@UAEJPAX@Z (Elemental::getVitalInfo)
// Mover's record, then its jump range, field8bc and its health, whole and now (each word as it is). Answers the
// size.
int32_t Elemental::getVitalInfo(void* info) {
  const int32_t size = Mover::getVitalInfo(nullptr);
  if (info != nullptr) {
    Mover::getVitalInfo(info);
    uint8_t* tail = static_cast<uint8_t*>(info) + size;
    std::memcpy(tail, &jumpRange, 4);
    std::memcpy(tail + 4, &field8bc, 4);
    std::memcpy(tail + 8, &maxHealth, 4);
    std::memcpy(tail + 0xc, &curHealth, 4);
  }
  return size + 0x10;
}

// MCX.EXE 2.99.7.2601 @ 0x0065e590 ?calcAttackChance@Elemental@@UAEMPAVGameObject@@JMJMPAJPAVvector_3d@@@Z
// A weapon's chance, Mover's (a hook until ported); -1000 for an item that isn't a weapon.
float Elemental::calcAttackChance(GameObject* target, int32_t aimLocation, float range, int32_t weapon,
                                  float modifiers, int32_t* rangeClass, vector_3d* targetPoint) {
  if (weapon >= numOther && weapon < numOther + numWeapons) {
    if (elementalHooks.moverAttackChance == nullptr) return 0.0f;
    return elementalHooks.moverAttackChance(this, target, aimLocation, range, weapon, modifiers, rangeClass,
                                            targetPoint);
  }
  return -1000.0f;
}

// MCX.EXE 2.99.7.2601 @ 0x0065a8b0 ?loadElementalGameSystem@@YAJPAVFitIniFile@@@Z (loadElementalGameSystem)
// gamesys.fit's elemental figures: the damage of a collision and the range under which a target isn't jumped to.
int32_t loadElementalGameSystem(FitIniFile* gameSystemFile) {
  int32_t result = gameSystemFile->seekBlock("Elemental:Collision");
  if (result != 0) return result;
  if ((result = gameSystemFile->readIdFloat("DamageOnImpact", elmDamageOnImpact)) != 0) return result;
  if ((result = gameSystemFile->seekBlock("Elemental:Combat")) != 0) return result;
  result = gameSystemFile->readIdFloat("NoJumpRange", ElementalTargetNoJumpDistance);
  Assert(result == 0, 0, " Unable to find Elemental NoJumpRange in gamesys.fit ");
  return 0;
}
