// The original's L:\mcx\Object\Gvehicl.cpp (the type). docs/objects.md.
#include "Object/gvehicl.h"

#include <cstring>

#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/gvehdyn.h"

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
GameObject* GroundVehicleType::createInstance() { return hookCreateInstance(this); }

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
