// The original's L:\mcx\Object\Gvehicl.cpp (the type). docs/objects.md.
#include "Object/gvehicl.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Appear/apprtype.h"
#include "Lib/Cident.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/aictrl.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/elemntl.h"
#include "Object/gvehctrl.h"
#include "Object/gvehdyn.h"
#include "Object/netctrl.h"
#include "Object/object.h"
#include "Object/objque.h"
#include "Object/plyrctrl.h"
#include "Object/smoke.h"
#include "Object/warrior.h"
#include "ai/move.h"
#include "crt/ftol.h"
#include "crt/x87cmp.h"
#include "gui/asystem.h"
#include "main.h"
#include "mission/scenario.h"
#include "sprite/gvactor.h"
#include "sprite/lactor.h"
#include "sprite/puactor.h"

int32_t DefaultGroundVehicleCrashAvoidSelf = 1;
int32_t DefaultGroundVehicleCrashAvoidPath = 1;
int32_t DefaultGroundVehicleCrashBlockSelf = 1;
int32_t DefaultGroundVehicleCrashBlockPath = 1;
float DefaultGroundVehicleCrashYieldTime = 2.0f;
float gvWalkSpeed = 0.0f;  // 0x007de51c
int32_t DefaultPilotId = 653;
char marineProfileName[80] = "PEM00001";
int32_t NumMarines = 0;

// MCX.EXE 2.99.7.2601 @ 0x006692e0 ?init@GroundVehicleType@@QAEXXZ (GroundVehicleType::init)
void GroundVehicleType::init() {
  crashAvoidSelf = DefaultGroundVehicleCrashAvoidSelf;
  crashAvoidPath = DefaultGroundVehicleCrashAvoidPath;
  crashBlockSelf = DefaultGroundVehicleCrashBlockSelf;
  crashBlockPath = DefaultGroundVehicleCrashBlockPath;
  id = 0;
  name = nullptr;
  alignment = 0;
  chassis = 0;
  tonnageClass = 0;
  field40 = 0;
  field44 = 0;
  field48 = 0;
  field54 = 0;
  field60 = 0;
  ammoTruck = 0;
  mineSweeper = 0;
  refitPoints = 0;
  minesToLay = 0;
  elementalCarrier = 0;
  crashYieldTime = DefaultGroundVehicleCrashYieldTime;
  seats = 0;
  explosionDamage = 0;
  explosionRadius = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0066a220 ?createInstance@GroundVehicleType@@UAEPAVBaseObject@@XZ (GroundVehicleType::createInstance)
GameObject* GroundVehicleType::createInstance() {
  auto* object = new (0x948) GroundVehicle;
  if (object == nullptr) return nullptr;
  object->BaseObject::init();
  object->GameObject::init();
  object->BigGameObject::init();
  object->frame.resetToWorldFrame();
  object->statusChunk.init();
  object->moveChunk.init();
  object->Mover::init();
  object->GroundVehicle::init();
  if (object->init(this) != 0) return nullptr;
  object->field08 = int32_t(NextIdNumber++);
  return object;
}

// MCX.EXE 2.99.7.2601 @ 0x00669860 ?handleCollision@GroundVehicleType@@UAEHPAVGameObject@@0@Z (GroundVehicleType::handleCollision)
int32_t GroundVehicleType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0066a120 ?handleDestruction@GroundVehicleType@@UAEHPAVGameObject@@0@Z (GroundVehicleType::handleDestruction)
int32_t GroundVehicleType::handleDestruction(GameObject* collidee, GameObject* collider) {
  return hookDestruction(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x00669360 ?destroy@GroundVehicleType@@UAEXXZ (GroundVehicleType::destroy)
void GroundVehicleType::destroy() {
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

// MCX.EXE 2.99.7.2601 @ 0x006693b0 ?init@GroundVehicleType@@UAEJPAVFile@@K@Z (GroundVehicleType::init)
// Header's FileType must be "GroundVehicleType" (else -1); Dynamics' Type must be 2 (else -0x5fffd). The ammo
// truck, refit, mine and carrier keys are read without checking.
int32_t GroundVehicleType::init(File* objFile, uint32_t fileSize) {
  static const char* const kStructure[5] = {"Front", "Left", "Right", "Rear", "Turret"};
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("Header")) != 0) return result;
  char fileType[128];
  if ((result = fit.readIdString("FileType", fileType, 127)) != 0) return result;
  if (std::strcmp(fileType, "GroundVehicleType") != 0) return -1;
  if ((result = fit.seekBlock("General")) != 0) return result;
  if ((result = fit.readIdULong("ID", id)) != 0) return result;
  uint8_t type = 0;
  if ((result = fit.readIdUChar("Alignment", type)) != 0) return result;
  alignment = unitAlignmentByte(type);
  // FIX (A): the original copies its uninitialized buffer when Name is missing (every unit on the disc has one).
  char unitName[128] = {};
  fit.readIdString("Name", unitName, 127);
  name = copyUnitName(unitName);
  if ((result = fit.readIdUChar("Chassis", chassis)) != 0) return result;
  if ((result = fit.readIdFloat("TonnageClass", tonnageClass)) != 0) return result;
  fit.readIdBoolean("AmmoTruck", ammoTruck);
  fit.readIdLong("RefitPoints", refitPoints);
  fit.readIdBoolean("MineSweeper", mineSweeper);
  fit.readIdLong("MinesToLay", minesToLay);
  fit.readIdBoolean("ElementalCarrier", elementalCarrier);
  fit.readIdUChar("Seats", seats);
  Assert(seats < 5, seats, "Too many seats");
  if (fit.readIdFloat("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0.0f;
  if (fit.readIdFloat("ExplosionDamage", explosionDamage) != 0) explosionDamage = 0.0f;
  if ((result = fit.seekBlock("InternalStructure")) != 0) return result;
  for (int i = 0; i < 5; i++) {
    if ((result = fit.readIdUChar(kStructure[i], internalStructure[i])) != 0) return result;
  }
  if ((result = fit.seekBlock("Dynamics")) != 0) return result;
  uint32_t dynamicsType = 0;
  if ((result = fit.readIdULong("Type", dynamicsType)) != 0) return result;
  if (dynamicsType != 2) return -0x5fffd;
  dynamics = new (0x1c) GroundVehicleDynamicsType;
  if (dynamics == nullptr) return -0x5fffe;
  if ((result = dynamics->init(&fit)) != 0) return result;
  if (fit.seekBlock("MovementSystem") == 0) {
    int32_t value = 0;
    if (fit.readIdLong("CrashAvoidSelf", value) == 0) crashAvoidSelf = value;
    if (fit.readIdLong("CrashAvoidPath", value) == 0) crashAvoidPath = value;
    if (fit.readIdLong("CrashBlockSelf", value) == 0) crashBlockSelf = value;
    if (fit.readIdLong("CrashBlockPath", value) == 0) crashBlockPath = value;
    float yield = 0.0f;
    if (fit.readIdFloat("CrashYieldTime", yield) == 0) crashYieldTime = yield;
  }
  return ObjectType::init(&fit);
}

// MCX.EXE 2.99.7.2601 @ 0x0066a340 ?isCaptureable@GroundVehicle@@UAEHXZ (GroundVehicle::isCaptureable)
// One that was captured or leaves salvage, not yet captured and not destroyed.
int32_t GroundVehicle::isCaptureable() {
  if (field8c4 != 0 || salvage != nullptr) {
    if (isCaptured() == 0 && isDestroyed() == 0) return 1;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0066a390 ?getRefitPoints@GroundVehicle@@UAEMXZ (GroundVehicle::getRefitPoints)
// A refit vehicle's points left (its fifth armor location's), none for another. FIX (A): no armor block, none.
float GroundVehicle::getRefitPoints() {
  if (canRefit == 0 || armor == nullptr) return 0.0f;
  return static_cast<const MoverArmorLocation*>(armor)[4].cur;
}

// MCX.EXE 2.99.7.2601 @ 0x0066a3b0 ?burnRefitPoints@GroundVehicle@@UAEHM@Z (GroundVehicle::burnRefitPoints)
// Spends the points when it has that many: 1, else 0 and nothing spent. FIX (A): no armor block, none spent.
int32_t GroundVehicle::burnRefitPoints(float points) {
  if (canRefit == 0 || armor == nullptr) return 0;
  float& left = static_cast<MoverArmorLocation*>(armor)[4].cur;
  if (points > left) return 0;  // (a NaN passes: the x87's flags)
  left = left - points;
  return 1;
}

// ---- GroundVehicle.

namespace {

// The Mover bytes +0xdc, +0xe4 and +0xe8 sit inside its name (+0xc8).
uint8_t* nameAt(Mover* m, int32_t offset) { return reinterpret_cast<uint8_t*>(m->name) + (offset - 0xc8); }

// An item's fields init(FitIniFile) gives every kind alike (0x66b055, 0x66b1f3, 0x66b3da).
void startItem(MoverInventoryItem& item) {
  item.health = uint8_t(MasterComponentList[item.masterId].health);
  item.broken = 0;
  item.amount = 1;
  item.ammoType = -1;
  item.field10 = 0;
  item.field14 = 0xff;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0066a5b0 ?init@GroundVehicle@@UAEXXZ (GroundVehicle::init)
void GroundVehicle::init() {
  objectClass = 3;
  body = static_cast<MoverBodyLocation*>(heapObjectNew(objectCache, sizeof(MoverBodyLocation) * 5, 100));
  numBodyLocations = 5;
  armor = objectCache->malloc(0x28);
  field8a4 = 1;
  field8a8 = 1;
  field8b4 = 1;
  numArmorLocations = 5;
  turretRotation = 0.0f;
  field8b0 = 0;
  smoke = nullptr;
  statusWindow = 0;
  field8c4 = 0;
  std::memset(field7c4, 0, 4);
  refitPartner = nullptr;
  canRefit = 0;
  refitting = 0;
  field8d4 = -1.0f;
  layingMines = 0;
  minesToLay = 0;
  canCarry = 0;
  for (GameObject*& carriedUnit : carried) carriedUnit = nullptr;
  for (MechWarrior*& seatPilot : seatPilots) seatPilot = nullptr;
  seats = 0;
  field78 = 0;
  field8e4 = -1;
  field8e0 = -1;
  field934 = 0;
  field944 = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0066a6b0 ?init@GroundVehicle@@UAEJPAVObjectType@@@Z (GroundVehicle::init)
int32_t GroundVehicle::init(ObjectType* objType) {
  int32_t result = GameObject::init(objType);
  if (result != 0) return result;
  auto* type = static_cast<GroundVehicleType*>(objType);
  field24 = 1;
  for (int32_t i = 0; i < 5; ++i) {
    body[i].maxStructure = type->internalStructure[i];  // 0x66a6da
    *reinterpret_cast<int32_t*>(body[i].field00) = 0;
    body[i].state = 0;
    body[i].data = nullptr;
  }
  alignment = type->alignment;
  *reinterpret_cast<int32_t*>(nameAt(this, 0xe8)) = type->field48;
  crashBlockSelf = type->crashBlockSelf;
  *nameAt(this, 0xdc) = type->chassis;
  std::memcpy(field7c4, &type->ammoTruck, 4);
  crashAvoidSelf = type->crashAvoidSelf;
  std::memcpy(nameAt(this, 0xe4), &type->tonnageClass, 4);
  crashAvoidPath = type->crashAvoidPath;
  crashBlockPath = type->crashBlockPath;
  crashYieldTime = type->crashYieldTime;
  if (type->refitPoints != 0) canRefit = 1;
  mineSweeper = type->mineSweeper;
  minesToLay = type->minesToLay;
  if (minesToLay > 0) layingMines = 1;
  canCarry = type->elementalCarrier;
  seats = type->seats;
  control = nullptr;
  DynamicsType* dynamicsType = type->dynamics;
  dynamics = dynamicsType != nullptr ? dynamicsType->createInstance() : nullptr;  // FIX (A): 0x66a7ab, no type
  if (dynamics == nullptr) return -0x5fff8;
  if ((result = dynamics->init(dynamicsType, this)) != 0) return result;
  // FIX (A): no appearance type list (0x66a7e2).
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType == nullptr) return -0x2fff7;
  const uint32_t appearanceClass = uint32_t(type->appearanceType) & 0xff000000;
  if (appearanceClass == 0x5000000) {
    auto* actor = new GVAppearance;
    appearance = actor;
    if (actor == nullptr) return -0x2ffff;
    if ((appType->appearanceNum & 0xff000000) != 0x5000000) return -0x2fff6;
    if ((result = actor->init(appType, this)) != 0) return result;
    field8b8 = 1;
    field8b4 = 1;
  } else if (appearanceClass == 0x9000000) {
    auto* actor = new PUAppearance;
    appearance = actor;
    if (actor == nullptr) return -0x2ffff;
    if ((appType->appearanceNum & 0xff000000) != 0x9000000) return -0x2fff6;
    if ((result = actor->init(appType, this)) != 0) return result;
    field8b8 = 0;
    field8b4 = 0;
  }
  objectClass = 3;
  field7c8 = 1000.0f;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0066a970 ?setControl@GroundVehicle@@UAEJKKJ@Z (GroundVehicle::setControl)
int32_t GroundVehicle::setControl(uint32_t controlType, uint32_t dataType, int32_t) {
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
    auto* ai = new (0x14) GroundVehicleAIControl;
    control = ai;
    if (ai == nullptr) return -0x5fffc;
    if ((result = ai->init(this)) != 0) return result;
  } else if (controlType == 3) {
    dropControl();
    auto* net = new (0x14) GroundVehicleNetControl;
    control = net;
    if (net == nullptr) return -0x5fffc;
    if ((result = net->init(this)) != 0) return result;
  } else {
    return -0x5fffb;
  }
  if (dataType != 2 && dataType != 0xffffffff) return -0x5fff9;
  ControlData* data = new (0x18) GroundVehicleControlData;
  control->data = data;
  if (data == nullptr) return -0x5fffa;
  return data->init(0);
}

// MCX.EXE 2.99.7.2601 @ 0x0066ab80 ?init@GroundVehicle@@UAEJPAVFitIniFile@@@Z (GroundVehicle::init)
int32_t GroundVehicle::init(FitIniFile* file) {
  static const char* const kBlocks[5] = {"Front", "Left", "Right", "Rear", "Turret"};
  int32_t result = file->seekBlock("Header");
  if (result != 0) return result;
  char text[256];
  if ((result = file->readIdString("FileType", text, 0x7f)) != 0) return result;
  if (std::strcmp(text, "GroundVehicleProfile") != 0) return -1;
  if ((result = file->seekBlock("General")) != 0) return result;
  // FIX (A): the buffer starts empty (the original's is uninitialized, 0x66ac53).
  char crewName[128] = {};
  file->readIdString("Crew", crewName, 0x7f);
  crew = static_cast<char*>(systemHeap->malloc(uint32_t(std::strlen(crewName) + 1)));
  if (crew != nullptr) std::strcpy(crew, crewName);  // FIX (A): no test of 0x66ac6e's answer in the original
  if (file->readIdBoolean("NotMineYet", notMineYet) != 0) notMineYet = 1;
  if (file->readIdLong("DescIndex", descIndex) != 0) descIndex = -1;
  std::memset(text, 0, sizeof text);
  cLoadString(nullptr, uint32_t(descIndex + 700), text, 0xfe);
  ifaceName = static_cast<char*>(systemHeap->malloc(uint32_t(std::strlen(text) + 1)));
  if (ifaceName != nullptr) std::strcpy(ifaceName, text);  // FIX (A): no test of 0x66ad13's answer in the original
  if ((result = file->readIdLong("NameIndex", nameIndex)) != 0) return result;
  if ((result = file->readIdFloat("CurTonnage", tonnage)) != 0) return result;
  char statusByte = 0;
  if ((result = file->readIdChar("Status", statusByte)) != 0) return result;
  status = int32_t(statusByte);
  if ((result = file->readIdString("icon", name, 0x13)) != 0) return result;
  if (file->readIdLong("BattleRating", battleRating) != 0) battleRating = -1;
  if ((result = file->seekBlock("Engine")) != 0) return result;
  float engineTonnage = 0.0f;
  std::memcpy(&engineTonnage, field150 + 0x18, 4);
  result = file->readIdFloat("Tonnage", engineTonnage);
  std::memcpy(field150 + 0x18, &engineTonnage, 4);
  if (result != 0) return result;
  uint32_t rating = 0;
  std::memcpy(&rating, field150 + 0x1c, 4);
  result = file->readIdULong("Rating", rating);
  std::memcpy(field150 + 0x1c, &rating, 4);
  if (result != 0) return result;
  uint8_t speed = 0;
  if ((result = file->readIdUChar("MaxMoveSpeed", speed)) != 0) return result;
  maxMoveSpeed = float(speed);
  if (file->seekBlock("MovementSystem") == 0) {
    int32_t value = 0;
    if (file->readIdLong("CrashAvoidSelf", value) == 0) crashAvoidSelf = value;
    if (file->readIdLong("CrashAvoidPath", value) == 0) crashAvoidPath = value;
    if (file->readIdLong("CrashBlockSelf", value) == 0) crashBlockSelf = value;
    if (file->readIdLong("CrashBlockPath", value) == 0) crashBlockPath = value;
    float yield = 0.0f;
    if (file->readIdFloat("CrashYieldTime", yield) == 0) crashYieldTime = yield;
  }
  if ((result = file->seekBlock("Armor")) != 0) return result;
  if ((result = file->readIdUChar("Type", field104[0])) != 0) return result;
  float armorTonnage = 0.0f;
  std::memcpy(&armorTonnage, field104 + 4, 4);
  result = file->readIdFloat("Tonnage", armorTonnage);
  std::memcpy(field104 + 4, &armorTonnage, 4);
  if (result != 0) return result;
  if ((result = file->seekBlock("InventoryInfo")) != 0) return result;
  if ((result = file->readIdUChar("NumOther", numOther)) != 0) return result;
  if ((result = file->readIdUChar("NumWeapons", numWeapons)) != 0) return result;
  if ((result = file->readIdUChar("NumAmmo", numAmmos)) != 0) return result;
  const int32_t count = numOther + numWeapons + numAmmos;
  void* block = heapObjectNew(objectCache, sizeof(MoverInventoryItem) * size_t(count), uint32_t(count * 0x1c));
  if (block == nullptr) {
    inventory = nullptr;
    return -2;
  }
  inventory = new (block) MoverInventoryItem[size_t(count)];
  field150[0] = 0;
  char blockName[128];
  int32_t i = 0;
  for (; i < numOther; ++i) {
    std::snprintf(blockName, sizeof blockName, "Item:%d", i);
    if ((result = file->seekBlock(blockName)) != 0) return result;
    MoverInventoryItem& item = inventory[i];
    if ((result = file->readIdUChar("MasterID", item.masterId)) != 0) return result;
    startItem(item);
    item.data = nullptr;
    switch (MasterComponentList[item.masterId].form) {
      case 1:
        field134[0] = uint8_t(i);
        break;
      case 2: {
        field134[3] = uint8_t(i);
        SensorSystem* newSensor = sensorSystemManager->newSensor();
        sensor = newSensor;
        if (newSensor == nullptr) break;  // FIX (A): no test of 0x66b0cb's answer in the original
        newSensor->owner = this;
        newSensor->setRange(MasterComponentList[inventory[i].masterId].sensor.range);
        break;
      }
      case 4:
        field134[1] = uint8_t(i);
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
    item.effectiveness = int16_t(crt_ftol(double(part.weapon.damage) * 10.0 / double(part.weapon.recycleTime)));
    item.effectiveness = int16_t(crt_ftol(double(part.weapon.range[3]) * double(item.effectiveness) *
                                          double(float(1.0 / 24.0))));
    void* ratings = objectCache->malloc(uint32_t(NumRangeRatings * 8));
    item.data = ratings;
    if (ratings == nullptr) Fatal(0, " No RAM for Weapon Range Ratings ");
    else std::memset(ratings, 0, size_t(NumRangeRatings) * 8);  // FIX (A): the original goes on after 0x66b293
    // FIX (A): an effect number outside weaponFXTable loads nothing (0x66b2e8).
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
    item.field10 = 0;
    item.field14 = 0xff;
    item.data = nullptr;
  }
  for (int32_t location = 0; location < 5; ++location) {
    if ((result = file->seekBlock(kBlocks[location])) != 0) return result;
    MoverBodyLocation& spot = body[location];
    *reinterpret_cast<int32_t*>(spot.field00) = 0;
    uint8_t structure = 0;
    if ((result = file->readIdUChar("CurInternalStructure", structure)) != 0) return result;
    spot.curStructure = float(structure);
    const double fraction = double(structure) / double(spot.maxStructure);
    if (x87Equal(fraction, 0.0)) spot.state = 2;  // 0x66b4af
    else if (x87Below(0.5, fraction)) spot.state = 0;  // 0x66b4c4
    else spot.state = 1;
    auto* plate = static_cast<MoverArmorLocation*>(armor) + location;
    if ((result = file->readIdUChar("MaxArmorPoints", plate->max)) != 0) return result;
    uint8_t armorPoints = 0;
    if ((result = file->readIdUChar("CurArmorPoints", armorPoints)) != 0) return result;
    plate->cur = float(armorPoints);
    spot.data = nullptr;
  }
  calcAmmoTotals();
  auto findAmmoType = [this](MoverInventoryItem& item) {
    const uint8_t ammo = MasterComponentList[item.masterId].weapon.ammoMasterId;
    // FIX (A): no ammo totals table, no match (0x66b5b6 reads it unchecked).
    for (int32_t k = 0; ammoTypeTotals != nullptr && k < numAmmoTypes; ++k) {
      if (ammoTypeTotals[k * 3] == ammo) {
        item.ammoType = int16_t(k);
        break;
      }
    }
  };
  for (int32_t w = numOther; w < numOther + numWeapons; ++w) findAmmoType(inventory[w]);
  for (int32_t o = 0; o < numOther; ++o)
    if (inventory[o].masterId == MasterClanAntiMissileSystemID ||
        inventory[o].masterId == MasterInnerSphereAntiMissileSystemID)
      findAmmoType(inventory[o]);
  calcLongestRangeWeapon();
  calcWeaponEffectiveness(1);
  calcWeaponEffectiveness(0);
  maxCV = calcCV(1);
  curCV = calcCV(0);
  if (canRefit != 0) {  // 0x66b69e
    const uint8_t points = uint8_t(static_cast<GroundVehicleType*>(objectType)->refitPoints);
    auto* fifth = static_cast<MoverArmorLocation*>(armor) + 4;
    fifth->max = points;
    fifth->cur = float(points);
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0066b8b0 ?destroy@GroundVehicle@@UAEXXZ (GroundVehicle::destroy)
void GroundVehicle::destroy() {
  systemHeap->free(crew);
  crew = nullptr;
  if (statusWindow != 0) {
    closeStatusWindow();  // 0x66b8dd, slot +0xf4
    statusWindow = 0;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0066b710 ?calcCV@GroundVehicle@@UAEJH@Z (GroundVehicle::calcCV)
int32_t GroundVehicle::calcCV(int maximum) {
  if (battleRating != -1) return battleRating;
  const MasterComponent* parts = MasterComponentList;
  double weapons = 0.0;
  for (int32_t i = numOther; i < numOther + numWeapons; ++i)
    if (maximum != 0 || inventory[i].broken == 0) weapons += double(parts[inventory[i].masterId].CV);
  const double speedFactor = (double(maxMoveSpeed) - 18.0) * (1.0 / 18.0) + 1.0;
  const double weaponValue = weapons * speedFactor;
  double value = 0.0;
  for (int32_t k = 0; k < 5; ++k)
    value += maximum != 0 ? double(body[k].maxStructure) : double(body[k].curStructure);
  for (int32_t k = 0; k < 5; ++k) {
    const auto* plate = static_cast<const MoverArmorLocation*>(armor) + k;
    value += maximum != 0 ? double(plate->max) : double(plate->cur);
  }
  float tonnageClass;
  std::memcpy(&tonnageClass, nameAt(this, 0xe4), 4);
  value += double(tonnageClass);
  int32_t row = 0;
  while (row < 5 && x87Below(double(TargetMoveModifierTable[row][0]), double(maxMoveSpeed))) ++row;  // 0x66b824
  // FIX (A): past the table's last row (0x66b82d) the next global's bits, read by name.
  int32_t modifier;
  if (row < 5)
    modifier = TargetMoveModifierTable[row][1];
  else
    std::memcpy(&modifier, &MechClassWeights[1], 4);
  value += double(int32_t(uint32_t(modifier) * 10u));
  for (int32_t k = 0; k < numOther; ++k)
    if (maximum != 0 || inventory[k].broken == 0) value += double(parts[inventory[k].masterId].CV);
  return crt_ftol(value + weaponValue);
}

// MCX.EXE 2.99.7.2601 @ 0x00672520 ?getTotalEffectiveness@GroundVehicle@@UAEMXZ (GroundVehicle::getTotalEffectiveness)
float GroundVehicle::getTotalEffectiveness() {
  if (isDestroyed() != 0 || isDisabled() != 0) return 0.0f;
  static const float kWounds[7] = {1.0f, 0.95f, 0.85f, 0.75f, 0.5f, 0.3f, 0.0f};
  const float speed = x87Equal(double(maxWeaponEffectiveness), 0.0)
                          ? 1.0f
                          : float(double(weaponEffectiveness) / double(maxWeaponEffectiveness));
  const auto* plates = static_cast<const MoverArmorLocation*>(armor);
  float part[5];
  for (int32_t k = 0; k < 4; ++k)
    part[k] = float(double(plates[k].cur) / double(plates[k].max) * 0.6 + 0.4);
  part[4] = 1.0f;
  if (!x87Equal(double(plates[4].max), 0.0)) part[4] = float(double(plates[4].cur) / double(plates[4].max) * 0.6 + 0.4);
  // FIX (A): no pilot (0x672661) and a wounds index outside kWounds (0x67266a) clamp to its ends.
  int32_t index = 0;
  if (MechWarrior* crewPilot = getPilot()) {
    index = crt_ftol(double(crewPilot->wounds));
    if (crewPilot->wounds != crewPilot->wounds) index = 0;
    if (index < 0) index = 0;
    if (index > 6) index = 6;
  }
  return float(double(kWounds[index]) * double(part[4]) * double(part[3]) * double(part[2]) * double(part[1]) *
               double(part[0]) * double(speed));
}

// MCX.EXE 2.99.7.2601 @ 0x0066d830 ?disable@GroundVehicle@@UAEXJ@Z (GroundVehicle::disable)
void GroundVehicle::disable(int32_t cause) {
  Mover::disable(cause);
  field794 = 0.0f;
  smoke = createObject(0x1c2);
  if (smoke != nullptr) {
    auto* puff = static_cast<Smoke*>(smoke);
    puff->setOwner(this);
    puff->setOwnerPosition(position);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0066dc40 ?createVehiclePilot@GroundVehicle@@QAEXXZ (GroundVehicle::createVehiclePilot)
void GroundVehicle::createVehiclePilot() {
  marine = static_cast<Mover*>(createObject(DefaultPilotId));
  if (marine == nullptr) {
    Fatal(uint32_t(-1), " Couldnt create Marine for vehicle ", nullptr);
    return;  // FIX (A): 0x66dc6d is Fatal, the original goes on
  }
  Mover* unit = marine;
  unit->setAwake(1);
  FullPathFileName name;
  name.init(profilePath, marineProfileName, ".fit");
  FitIniFile file;
  if (const int32_t err = file.open(name, READ, 50); err != 0)
    Fatal(uint32_t(err), " Unable to open Vehicle Marine Profile ", nullptr);
  if (static_cast<GameObject*>(unit)->init(&file) != 0) Fatal(uint32_t(-1), " Bad Vehicle Marine Profile File ", nullptr);
  file.close();
  MechWarrior* crewPilot = pilot;
  unit->setPilot(crewPilot);
  if (crewPilot != nullptr) {  // FIX (A): no test of the pilot at 0x66dd04 or at the tail (0x66de75)
    crewPilot->setVehicle(unit);
    crewPilot->lobotomy();
  }
  unit->setControl(2, 3, -1);
  unit->setTeam(getTeam());
  unit->setPosition(position);
  unit->setLastValidPosition(position);
  unit->setFrame(frame);
  if (auto* actor = static_cast<ElementalActor*>(static_cast<Appearance*>(unit->getAppearance()))) {
    actor->setGesture(0);
    actor->paletteIndex = getAlignment() == -1 ? 0x1d : 0x20;
  }
  unit->field08 = field08 + 1000;
  unit->setPartId(0xfff - NumMarines++);
  unit->setAlignment(getAlignment());
  if (ObjectQueueNode* list = getAlignment() == -1 ? clanMechList : innerSphereMechList)
    list->addNode(unit);
  unit->setExists(1);
  unit->setPotentialContact(0);
  GameObjectMap->addObject(unit);
  if (crewPilot != nullptr) {
    crewPilot->clearAttackOrders();
    crewPilot->clearMoveOrders();
    crewPilot->orderMoveToPoint(0, 1, 0, vector_3d{0.0f, 0.0f, 0.0f}, -1, 1);
  }
}
