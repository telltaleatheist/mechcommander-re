// The original's L:\mcx\Object\Mech.cpp (the type). docs/objects.md.
#include "Object/mech.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Appear/apprtype.h"
#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Object/aictrl.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/elemntl.h"
#include "Object/mechctrl.h"
#include "Object/mechdyn.h"
#include "Object/netctrl.h"
#include "Object/plyrctrl.h"
#include "Object/team.h"
#include "Object/warrior.h"
#include "crt/ftol.h"
#include "crt/x87cmp.h"
#include "gui/aobject.h"
#include "main.h"
#include "sprite/mactor.h"

int32_t DefaultMechCrashAvoidSelf = 1;
int32_t DefaultMechCrashAvoidPath = 1;
int32_t DefaultMechCrashBlockSelf = 1;
int32_t DefaultMechCrashBlockPath = 1;
float DefaultMechCrashYieldTime = 2.0f;
float MaxVelocityMag = 0.0f;
BattleMechHooks battleMechHooks;

// MCX.EXE 2.99.7.2601 @ 0x00674db0 ?init@BattleMechType@@QAEXXZ (BattleMechType::init)
void BattleMechType::init() {
  rightArmPiece = uint32_t(-1);
  leftArmPiece = uint32_t(-1);
  destroyedPiece = uint32_t(-1);
  crashAvoidSelf = DefaultMechCrashAvoidSelf;
  crashAvoidPath = DefaultMechCrashAvoidPath;
  crashBlockSelf = DefaultMechCrashBlockSelf;
  crashBlockPath = DefaultMechCrashBlockPath;
  id = 0;
  name = nullptr;
  alignment = 0;
  chassis = 0;
  tonnageClass = 0;
  endoSteel = 0;
  internalStructureTonnage = 0;
  field50 = 0;
  hotSpotTable = nullptr;
  hotSpots = nullptr;
  jumpData = nullptr;
  footprintType = 1;
  outlines = nullptr;
  weapons = nullptr;
  numFramesPerHotSpot = nullptr;
  numWeapons = 0;
  numOthers = 0;
  numHotSpotPackets = 0;
  dynamics = nullptr;
  crashYieldTime = DefaultMechCrashYieldTime;
  explosionDamage = 0;
  explosionRadius = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00676820 ?createInstance@BattleMechType@@UAEPAVBaseObject@@XZ (BattleMechType::createInstance)
GameObject* BattleMechType::createInstance() {
  auto* object = new (0x958) BattleMech;
  if (object == nullptr) return nullptr;
  object->BaseObject::init();
  object->GameObject::init();
  object->BigGameObject::init();
  object->frame.resetToWorldFrame();
  object->statusChunk.init();
  object->moveChunk.init();
  object->Mover::init();
  object->BattleMech::init();
  if (object->init(this) != 0) return nullptr;
  object->field08 = int32_t(NextIdNumber++);
  return object;
}

// MCX.EXE 2.99.7.2601 @ 0x00675380 ?handleCollision@BattleMechType@@UAEHPAVGameObject@@0@Z (BattleMechType::handleCollision)
int32_t BattleMechType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x00675f80 ?handleDestruction@BattleMechType@@UAEHPAVGameObject@@0@Z (BattleMechType::handleDestruction)
int32_t BattleMechType::handleDestruction(GameObject* collidee, GameObject* collider) {
  return hookDestruction(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x00675330 ?destroy@BattleMechType@@UAEXXZ (BattleMechType::destroy)
// The hot spot data stays in the types' heap (the heap goes with the table).
void BattleMechType::destroy() {
  if (name != nullptr) {
    systemHeap->free(name);
    name = nullptr;
  }
  if (dynamics != nullptr) {
    dynamics->DynamicsType::destroy();
    delete dynamics;
  }
  dynamics = nullptr;
  ObjectType::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x00674e50 ?init@BattleMechType@@UAEJPAVFile@@K@Z (BattleMechType::init)
// Header's FileType must be "MechType" (else -1); Dynamics' Type must be 1 (else -0x5fffd). A CrashYieldTime read
// is replaced by the last crash number read (docs/discoveries.md; no mech on the disc has a MovementSystem block).
int32_t BattleMechType::init(File* objFile, uint32_t fileSize) {
  static const char* const kStructure[8] = {"Head",    "CenterTorso", "LeftTorso", "RightTorso",
                                            "LeftArm", "RightArm",    "LeftLeg",   "RightLeg"};
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("Header")) != 0) return result;
  char fileType[128];
  if ((result = fit.readIdString("FileType", fileType, 127)) != 0) return result;
  if (std::strcmp(fileType, "MechType") != 0) return -1;
  if ((result = fit.seekBlock("General")) != 0) return result;
  if ((result = fit.readIdULong("ID", id)) != 0) return result;
  uint8_t type = 0;
  if ((result = fit.readIdUChar("Type", type)) != 0) return result;
  alignment = unitAlignmentByte(type);
  // FIX (A): the original copies its uninitialized buffer when Name is missing (every unit on the disc has one).
  char unitName[128] = {};
  fit.readIdString("Name", unitName, 127);
  name = copyUnitName(unitName);
  if ((result = fit.readIdUChar("Chassis", chassis)) != 0) return result;
  if ((result = fit.readIdFloat("TonnageClass", tonnageClass)) != 0) return result;
  if (fit.readIdFloat("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0.0f;
  if (fit.readIdFloat("ExplosionDamage", explosionDamage) != 0) explosionDamage = 0.0f;
  uint8_t endo = 0;
  if ((result = fit.readIdUChar("EndoSteel", endo)) != 0) return result;
  endoSteel = endo;
  if ((result = fit.readIdFloat("InternalStructureTonnage", internalStructureTonnage)) != 0) return result;
  if ((result = fit.seekBlock("InternalStructure")) != 0) return result;
  for (int i = 0; i < 8; i++) {
    if ((result = fit.readIdUChar(kStructure[i], internalStructure[i])) != 0) return result;
  }
  if ((result = fit.seekBlock("Debris")) != 0) return result;
  if ((result = fit.readIdULong("RightArmPiece", rightArmPiece)) != 0) return result;
  if ((result = fit.readIdULong("LeftArmPiece", leftArmPiece)) != 0) return result;
  if ((result = fit.readIdULong("DestroyedPiece", destroyedPiece)) != 0) return result;
  if ((result = fit.seekBlock("Dynamics")) != 0) return result;
  uint32_t dynamicsType = 0;
  if ((result = fit.readIdULong("Type", dynamicsType)) != 0) return result;
  if (dynamicsType != 1) return -0x5fffd;
  dynamics = new (0x28) MechDynamicsType;
  if (dynamics == nullptr) return -0x5fffe;
  if ((result = dynamics->init(&fit)) != 0) return result;
  if (fit.seekBlock("MovementSystem") == 0) {
    int32_t value = 0;
    if (fit.readIdLong("CrashAvoidSelf", value) == 0) crashAvoidSelf = value;
    if (fit.readIdLong("CrashAvoidPath", value) == 0) crashAvoidPath = value;
    if (fit.readIdLong("CrashBlockSelf", value) == 0) crashBlockSelf = value;
    if (fit.readIdLong("CrashBlockPath", value) == 0) crashBlockPath = value;
    float yield = 0.0f;
    if (fit.readIdFloat("CrashYieldTime", yield) == 0) crashYieldTime = float(value);
  }
  if ((result = loadHotSpots(&fit)) != 0) return result;
  return ObjectType::init(&fit);
}

// MCX.EXE 2.99.7.2601 @ 0x006760a0 ?loadHotSpots@BattleMechType@@QAEJPAVFitIniFile@@@Z (BattleMechType::loadHotSpots)
// HotSpots' HotSpotFileName names four files in shapesPath: .hsp (a packet per gesture, then the gestures' table),
// .out (a packet per gesture), .inf (Info and Gesture%d blocks) and .jmp (read whole). docs/objects.md.
int32_t BattleMechType::loadHotSpots(FitIniFile* mechFile) {
  if (mechFile == nullptr) return 0;
  int32_t result = mechFile->seekBlock("HotSpots");
  if (result != 0) return result;
  char fileName[80];
  if ((result = mechFile->readIdString("HotSpotFileName", fileName, 79)) != 0) return result;
  int32_t footprint = 0;
  if ((result = mechFile->readIdLong("FootprintType", footprint)) != 0) return result;
  footprintType = footprint;
  FullPathFileName hspName, outName, infName, jmpName;
  hspName.init(shapesPath, fileName, ".hsp");
  outName.init(shapesPath, fileName, ".out");
  infName.init(shapesPath, fileName, ".inf");
  jmpName.init(shapesPath, fileName, ".jmp");
  PacketFile hsp;
  if ((result = hsp.open(hspName.fullName, READ, 50)) != 0) return result;
  PacketFile out;
  if ((result = out.open(outName.fullName, READ, 50)) != 0) return result;
  FitIniFile inf;
  if ((result = inf.open(infName.fullName, READ, 50)) != 0) return result;
  File jmp;
  if ((result = jmp.open(jmpName.fullName, READ, 50)) != 0) return result;
  if ((result = inf.seekBlock("Info")) != 0) return result;
  if ((result = inf.readIdULong("numHotSpotPackets", numHotSpotPackets)) != 0) return result;
  if ((result = inf.readIdULong("numWeapons", numWeapons)) != 0) return result;
  if ((result = inf.readIdULong("numOthers", numOthers)) != 0) return result;

  const int32_t weaponCount = int32_t(numWeapons);
  weapons = reinterpret_cast<uint32_t*>(typeHeapMalloc(numWeapons * 4));
  if (weapons == nullptr) return -0x5fff4;
  char key[20];
  for (int32_t i = 0; i < weaponCount; i++) {
    std::snprintf(key, sizeof key, "weapon%d", i);
    if ((result = mechFile->readIdULong(key, weapons[i])) != 0) return result;
  }

  const uint32_t tableSize = numHotSpotPackets << 5;
  hotSpotTable = typeHeapMalloc(tableSize);
  if (hotSpotTable == nullptr) return -0x5fff5;
  std::memset(hotSpotTable, 0, tableSize);
  const int32_t gestures = int32_t(numHotSpotPackets);
  if (hsp.seekPacket(gestures) == 0) {
    if (uint32_t(hsp.getPacketSize()) != tableSize) return -0x5fff3;
    hsp.readPacket(gestures, hotSpotTable);
  }
  const uint32_t listSize = uint32_t(gestures) * 4 + 4;
  hotSpots = reinterpret_cast<uint32_t*>(typeHeapMalloc(listSize));
  if (hotSpots == nullptr) return -0x5fff4;
  std::memset(hotSpots, 0, listSize);
  outlines = reinterpret_cast<uint32_t*>(typeHeapMalloc(numHotSpotPackets * 4 + 4));
  if (outlines == nullptr) return -0x5fff1;
  std::memset(outlines, 0, numHotSpotPackets * 4 + 4);
  numFramesPerHotSpot = reinterpret_cast<uint32_t*>(typeHeapMalloc(numHotSpotPackets * 4 + 4));
  // FIX (A): the original doesn't test this one and writes through null when the heap is full. docs/fixes.md.
  if (numFramesPerHotSpot == nullptr && numHotSpotPackets != 0) return -0x5fff4;
  for (int32_t i = 0; i < int32_t(numHotSpotPackets); i++) {
    std::snprintf(key, sizeof key, "Gesture%d", i);
    if ((result = inf.seekBlock(key)) != 0) return result;
    if ((result = inf.readIdULong("numFramesPerHotSpot", numFramesPerHotSpot[i])) != 0) return result;
    if (hsp.seekPacket(i) != 0) return -0x5fff2;
    uint8_t* packet = typeHeapMalloc(uint32_t(hsp.getPacketSize()));
    hotSpots[i] = ObjectTypeManager::objectTypeCache->addressOf(packet);
    if (packet == nullptr) return -0x5fff4;
    hsp.readPacket(i, packet);
    if (out.seekPacket(i) == 0 && out.getPacketSize() != 0) {
      uint8_t* outline = typeHeapMalloc(uint32_t(out.getPacketSize()));
      outlines[i] = ObjectTypeManager::objectTypeCache->addressOf(outline);
      if (outline == nullptr) return -0x5fff1;
      out.readPacket(i, outline);
    }
  }
  const uint32_t jumpSize = jmp.fileSize();
  jumpData = typeHeapMalloc(jumpSize);
  if (jumpData == nullptr) return -0x5fff4;
  std::memset(jumpData, 0, jmp.fileSize());
  jmp.read(jumpData, int32_t(jmp.fileSize()));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006785b0 ?calcLegStatus@BattleMech@@QAEJXZ (BattleMech::calcLegStatus)
// The legs' state from the two leg locations (6 and 7): both destroyed 3 (and the pilot's alarm 6, only with a pilot:
// 0x6785dd), one 2 and the radio message 0x1e. With location 7 the one destroyed the message is said once (the
// original tests the state 2 first, 0x6785f4); with only location 6 destroyed it is said on every call (0x678617
// skips that test). FIX (A): no pilot, no radio message (the original calls it through 0, 0x6785fc).
int32_t BattleMech::calcLegStatus() {
  if (body == nullptr) return legStatus;  // FIX (A): no body (init() had no memory; 0x6785bc reads through 0)
  const uint8_t left = body[6].state, right = body[7].state;
  if (right == 2) {
    if (left == 2) {
      legStatus = 3;
      if (pilot != nullptr) pilot->triggerAlarm(6, 0x42);
      return legStatus;
    }
    if (legStatus == 2) return legStatus;
  } else {
    if (left != 2) {
      legStatus = 0;
      return legStatus;
    }
  }
  if (pilot != nullptr) pilot->radioMessage(0x1e, 0);
  legStatus = 2;
  return 2;
}

// MCX.EXE 2.99.7.2601 @ 0x00678630 ?calcTorsoStatus@BattleMech@@QAEJXZ (BattleMech::calcTorsoStatus)
// 1 when the center torso's structure is damaged (location 1's state 1), else 0.
int32_t BattleMech::calcTorsoStatus() {
  if (body == nullptr) return torsoStatus;  // FIX (A): no body (0x678639 reads through 0)
  torsoStatus = body[1].state == 1 ? 1 : 0;
  return torsoStatus;
}

// MCX.EXE 2.99.7.2601 @ 0x00682a80 ?isCaptureable@BattleMech@@UAEHXZ (BattleMech::isCaptureable)
// Left whole for salvage, on the home team's side, and not destroyed. FIX (A): no home team, no capture (the
// original reads it through 0).
int32_t BattleMech::isCaptureable() {
  if (captureable != 0 && homeTeam != nullptr && alignment == homeTeam->alignment && isDestroyed() == 0) return 1;
  return 0;
}

namespace {

uint8_t* nameAt(Mover* m, int32_t offset) { return reinterpret_cast<uint8_t*>(m->name) + (offset - 0xc8); }
int32_t& caseOf(MoverBodyLocation& location) { return *reinterpret_cast<int32_t*>(location.field00); }
int32_t& spacesUsed(MoverBodyLocation& location) { return *reinterpret_cast<int32_t*>(location.field00 + 4); }

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00676b60 ?init@BattleMech@@UAEXXZ (BattleMech::init)
void BattleMech::init() {
  objectClass = 2;
  body = static_cast<MoverBodyLocation*>(heapObjectNew(objectCache, sizeof(MoverBodyLocation) * 8, 0xa0));
  numBodyLocations = 8;
  for (int32_t i = 0; body != nullptr && i < 8; ++i) {  // FIX (A): no body, none cleared (0x676b8e writes through 0)
    caseOf(body[i]) = 0;
    spacesUsed(body[i]) = 0;
    body[i].data = nullptr;
    body[i].curStructure = 0.0f;
    body[i].field10 = 0;
    body[i].maxStructure = 0;
    body[i].state = 0;
  }
  armor = objectCache->malloc(0x58);
  numArmorLocations = 0xb;
  mechClass = 1;
  legStatus = 0;
  torsoStatus = 0;
  numJumpJets = 0;
  field8b0 = -100.0f;
  field8b4 = 0;
  field8c0 = 0;
  field8bc = 0;
  field8b8 = 0;
  field8c4 = -1.0f;
  field8c8 = 0;
  field8cc = 0;
  torsoRotation = 0.0f;
  leftArmRotation = 0.0f;
  rightArmRotation = 0.0f;
  field8d0 = 0;
  field8d4 = 0;
  field8d8 = 0;
  field8dc = 0;
  field8ec = 0;
  field8f0 = 0;
  statusWindow = nullptr;
  field78 = 0;
  overlayWeightClass = 1;
  captureable = 0;
  field948 = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00676c70 ?init@BattleMech@@UAEJPAVObjectType@@@Z (BattleMech::init)
int32_t BattleMech::init(ObjectType* objType) {
  int32_t result = GameObject::init(objType);
  if (result != 0) return result;
  auto* type = static_cast<BattleMechType*>(objType);
  field24 = 1;
  for (int32_t i = 0; body != nullptr && i < 8; ++i)  // FIX (A): no body, none set (0x676c9d)
    body[i].maxStructure = type->internalStructure[i];
  *nameAt(this, 0xdc) = type->chassis;
  alignment = type->alignment;
  std::memcpy(nameAt(this, 0xe0), &type->endoSteel, 4);
  std::memcpy(nameAt(this, 0xe8), &type->internalStructureTonnage, 4);
  std::memcpy(nameAt(this, 0xe4), &type->tonnageClass, 4);
  crashAvoidSelf = type->crashAvoidSelf;
  crashBlockSelf = type->crashBlockSelf;
  crashAvoidPath = type->crashAvoidPath;
  crashBlockPath = type->crashBlockPath;
  crashYieldTime = type->crashYieldTime;
  control = nullptr;
  DynamicsType* dynamicsType = type->dynamics;
  dynamics = dynamicsType != nullptr ? dynamicsType->createInstance() : nullptr;  // FIX (A): 0x676d1f, no type
  if (dynamics == nullptr) return -0x5fff8;
  if ((result = dynamics->init(dynamicsType, this)) != 0) return result;
  // FIX (A): no appearance type list (0x676d56).
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType == nullptr) return -0x5fff7;
  auto* actor = new MechActor;
  appearance = actor;
  if (actor == nullptr) return -0x5ffff;
  actor->mech = this;
  if ((appType->appearanceNum & 0xff000000) != 0x1000000) return -0x5fff6;
  if ((result = actor->init(appType, this)) != 0) return result;
  objectClass = 2;
  for (int32_t& word : field8fc) word = 0;
  field930 = 0;
  field92c = 0;
  field7c8 = 1000.0f;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00676eb0 ?setControl@BattleMech@@UAEJKKJ@Z (BattleMech::setControl)
int32_t BattleMech::setControl(uint32_t controlType, uint32_t dataType, int32_t) {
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
    auto* ai = new (0x14) MechAIControl;
    control = ai;
    if (ai == nullptr) return -0x5fffc;
    if ((result = ai->init(this)) != 0) return result;
  } else if (controlType == 3) {
    dropControl();
    auto* net = new (0x14) MechNetControl;
    control = net;
    if (net == nullptr) return -0x5fffc;
    if ((result = net->init(this)) != 0) return result;
  } else {
    return -0x5fffb;
  }
  if (dataType != 1 && dataType != 0xffffffff) return -0x5fff9;
  ControlData* data = new (0x28) MechControlData;
  control->data = data;
  if (data == nullptr) return -0x5fffa;
  return data->init(0);
}

// MCX.EXE 2.99.7.2601 @ 0x006770c0 ?init@BattleMech@@UAEJPAVFitIniFile@@@Z (BattleMech::init)
int32_t BattleMech::init(FitIniFile* file) {
  static const char* const kLocations[8] = {"Head",    "CenterTorso", "LeftTorso", "RightTorso",
                                            "LeftArm", "RightArm",    "LeftLeg",   "RightLeg"};
  static const char* const kPlates[11] = {"Head",      "CenterTorso",     "LeftTorso",     "RightTorso",
                                          "LeftArm",   "RightArm",        "LeftLeg",       "RightLeg",
                                          "RearCenterTorso", "RearLeftTorso", "RearRightTorso"};
  int32_t result = file->seekBlock("Header");
  if (result != 0) return result;
  char text[128];
  if ((result = file->readIdString("FileType", text, 0x7f)) != 0) return result;
  if (std::strcmp(text, "MechProfile") != 0) return -1;
  if ((result = file->seekBlock("General")) != 0) return result;
  // FIX (A): the buffer starts empty (the original's is uninitialized, 0x6771a8).
  char mechName[128] = {};
  file->readIdString("Name", mechName, 0x7f);
  ifaceName = static_cast<char*>(systemHeap->malloc(uint32_t(std::strlen(mechName) + 1)));
  if (ifaceName != nullptr) std::strcpy(ifaceName, mechName);  // FIX (A): no test of 0x6771c3's answer
  if (file->readIdLong("ChassisBR", chassisBR) != 0) chassisBR = 100;
  if ((result = file->readIdFloat("CurTonnage", tonnage)) != 0) return result;
  if (file->readIdLong("DescIndex", descIndex) != 0) descIndex = -1;
  char desc[256] = {};
  cLoadString(nullptr, uint32_t(descIndex + 300), desc, 0xfe);
  ifaceString = static_cast<char*>(systemHeap->malloc(uint32_t(std::strlen(desc) + 1)));
  if (ifaceString != nullptr) std::strcpy(ifaceString, desc);  // FIX (A): no test of 0x677282's answer
  if ((result = file->readIdLong("NameIndex", nameIndex)) != 0) return result;
  if ((result = file->readIdLong("NameVariant", nameVariant)) != 0) return result;
  if (file->readIdLong("Pilot", pilotId) != 0) pilotId = -1;
  status = 0;
  if ((result = file->readIdString("icon", name, 0x13)) != 0) return result;
  if (file->readIdBoolean("NotMineYet", notMineYet) != 0) notMineYet = 1;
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
  if ((result = file->readIdUChar("MaxRunSpeed", speed)) != 0) return result;
  maxMoveSpeed = float(speed);
  if (file->seekBlock("MovementSystem") == 0) {
    int32_t value = 0;
    if (file->readIdLong("CrashAvoidSelf", value) == 0) crashAvoidSelf = value;
    if (file->readIdLong("CrashAvoidPath", value) == 0) crashAvoidPath = value;
    if (file->readIdLong("CrashBlockSelf", value) == 0) crashBlockSelf = value;
    if (file->readIdLong("CrashBlockPath", value) == 0) crashBlockPath = value;
    float yield = 0.0f;
    // 0x677467: the last crash number read, not the yield time (docs/discoveries.md).
    if (file->readIdFloat("CrashYieldTime", yield) == 0) crashYieldTime = float(value);
  }
  if ((result = file->seekBlock("Armor")) != 0) return result;
  if ((result = file->readIdUChar("Type", field104[0])) != 0) return result;
  float armorTonnage = 0.0f;
  std::memcpy(&armorTonnage, field104 + 4, 4);
  result = file->readIdFloat("Tonnage", armorTonnage);
  std::memcpy(field104 + 4, &armorTonnage, 4);
  if (result != 0) return result;
  if ((result = file->seekBlock("MaxArmorPoints")) != 0) return result;
  auto* plates = static_cast<MoverArmorLocation*>(armor);
  MoverArmorLocation spare[11] = {};
  if (plates == nullptr) plates = spare;  // FIX (A): no armor block, the points read into none (0x6774d4)
  for (int32_t k = 0; k < 11; ++k)
    if ((result = file->readIdUChar(kPlates[k], plates[k].max)) != 0) return result;
  if ((result = file->seekBlock("CurArmorPoints")) != 0) return result;
  for (int32_t k = 0; k < 11; ++k) {
    uint8_t points = 0;
    if ((result = file->readIdUChar(kPlates[k], points)) != 0) return result;
    plates[k].cur = float(points);
  }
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
  uint8_t& numAntiMissiles = field150[0];
  numAntiMissiles = 0;
  char blockName[128];
  int32_t i = 0;
  for (; i < numOther; ++i) {
    std::snprintf(blockName, sizeof blockName, "Item:%d", i);
    if ((result = file->seekBlock(blockName)) != 0) return result;
    MoverInventoryItem& item = inventory[i];
    if ((result = file->readIdUChar("MasterID", item.masterId)) != 0) return result;
    item.health = uint8_t(MasterComponentList[item.masterId].health);
    item.broken = 0;
    item.amount = 1;
    item.ammoType = -1;
    item.readyTime = 0.0f;
    item.field14 = 0xff;
    item.data = nullptr;
    if (MasterComponentList[item.masterId].form == COMPONENT_FORM_JUMPJET) ++numJumpJets;
  }
  for (; i < numOther + numWeapons; ++i) {
    std::snprintf(blockName, sizeof blockName, "Item:%d", i);
    if ((result = file->seekBlock(blockName)) != 0) return result;
    MoverInventoryItem& item = inventory[i];
    if ((result = file->readIdUChar("MasterID", item.masterId)) != 0) return result;
    if ((result = file->readIdUChar("FacesForward", item.facesForward)) != 0) return result;
    item.health = uint8_t(MasterComponentList[item.masterId].health);
    item.broken = 0;
    item.amount = 1;
    item.ammoType = -1;
    item.readyTime = 0.0f;
    item.field14 = 0xff;
    const MasterComponent& part = MasterComponentList[item.masterId];
    item.effectiveness = int16_t(crt_ftol(double(part.weapon.damage) * 10.0 / double(part.weapon.recycleTime)));
    item.effectiveness = int16_t(crt_ftol(double(part.weapon.range[3]) * double(item.effectiveness) *
                                          double(float(1.0 / 24.0))));
    void* ratings = objectCache->malloc(uint32_t(NumRangeRatings * 8));
    item.data = ratings;
    if (ratings == nullptr) Fatal(0, " No RAM for Weapon Range Ratings ");
    else std::memset(ratings, 0, size_t(NumRangeRatings) * 8);  // FIX (A): none, nothing cleared (0x677a7c)
    // FIX (A): an effect number outside weaponFXTable loads nothing (0x677aa3).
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
    item.ammoType = -1;
    item.startAmount = item.amount;
    item.health = uint8_t(MasterComponentList[item.masterId].health);
    item.broken = 0;
    item.readyTime = 0.0f;
    item.field14 = 0xff;
    item.data = nullptr;
  }
  auto isAntiMissile = [](int32_t id) {
    return id == MasterClanAntiMissileSystemID || id == MasterInnerSphereAntiMissileSystemID;
  };
  // 0x677d4d: one buffer for every location's arrays, as the original's stack slot (FIX (A): it starts at 0).
  uint8_t pair[2] = {};
  for (int32_t location = 0; location < 8; ++location) {
    if ((result = file->seekBlock(kLocations[location])) != 0) return result;
    uint8_t caseValue = 0;
    if ((result = file->readIdUChar("CASE", caseValue)) != 0) return result;
    // FIX (A): no body (init had no memory): the location read into none (0x677c70).
    MoverBodyLocation none{};
    MoverBodyLocation& spot = body != nullptr ? body[location] : none;
    caseOf(spot) = caseValue;
    uint8_t structure = 0;
    if ((result = file->readIdUChar("CurInternalStructure", structure)) != 0) return result;
    spot.curStructure = float(structure);
    if ((result = file->readIdUChar("HotSpotNumber", spot.field10)) != 0) return result;
    const double fraction = double(spot.curStructure) / double(spot.maxStructure);
    if (x87Equal(fraction, 0.0)) spot.state = 2;  // 0x677cb5
    else if (x87BelowOrEqual(fraction, 0.5)) spot.state = 1;  // 0x677cca
    else spot.state = 0;
    const int32_t spaces = NumLocationCriticalSpaces[location];
    spot.data = objectCache->malloc(uint32_t(spaces * 8));
    spacesUsed(spot) = 0;
    if (spot.data == nullptr) return -3;
    for (int32_t j = 0; j < spaces; ++j) {
      std::snprintf(blockName, sizeof blockName, "Component:%d", j);
      if ((result = file->readIdUCharArray(blockName, pair, 2)) != 0) return result;
      MechCriticalSpace& space = static_cast<MechCriticalSpace*>(spot.data)[j];
      space.item = pair[0];
      space.field04 = pair[1];
      if (pair[0] == 0xff) continue;
      if (pair[0] >= count) continue;  // FIX (A): an item past the inventory, none marked (0x677da9 writes past it)
      MoverInventoryItem& item = inventory[pair[0]];
      item.field14 = uint8_t(location);
      spacesUsed(spot) += MasterComponentList[item.masterId].size;
      const int32_t id = item.masterId;
      switch (MasterComponentList[id].form) {
        case COMPONENT_FORM_COCKPIT:
          field134[0] = pair[0];
          break;
        case COMPONENT_FORM_SENSOR: {
          field134[3] = pair[0];
          SensorSystem* newSensor = sensorSystemManager->newSensor();
          sensor = newSensor;
          if (newSensor == nullptr) break;  // FIX (A): no sensor left, none set (0x677e3e writes through 0)
          newSensor->owner = this;
          newSensor->setRange(MasterComponentList[inventory[field134[3]].masterId].sensor.range);
          break;
        }
        case COMPONENT_FORM_ACTUATOR:
          if (id == MasterArmActuatorID) {
            if (location == 4) armActuator[0] = pair[0];
            else if (location == 5) armActuator[1] = pair[0];
          } else if (id == MasterLegActuatorID) {
            if (location == 6) legActuator[0] = pair[0];
            else if (location == 7) legActuator[1] = pair[0];
          }
          break;
        case COMPONENT_FORM_ENGINE:
          field134[1] = pair[0];
          break;
        case COMPONENT_FORM_HEATSINK:
        case COMPONENT_FORM_WEAPON:
        case COMPONENT_FORM_WEAPON_ENERGY:
        case COMPONENT_FORM_WEAPON_MISSILE:
        case COMPONENT_FORM_AMMO:
          item.field14 = uint8_t(location);
          break;
        case COMPONENT_FORM_WEAPON_BALLISTIC:
          item.field14 = uint8_t(location);
          if (isAntiMissile(id)) {
            if (numAntiMissiles == 0x10) Fatal(0, "Too many Anti-Missile Systems");
            // 0x677ec7: the count read as a signed byte, as Elemental::init's (docs/elementals.md).
            if (uint8_t* at = originalByte(0x151 + int32_t(int8_t(numAntiMissiles)))) *at = pair[0];
            ++numAntiMissiles;
          }
          break;
        case COMPONENT_FORM_LIFESUPPORT:
          field134[2] = pair[0];
          break;
        case COMPONENT_FORM_GYROSCOPE:
          gyro = pair[0];
          break;
        case COMPONENT_FORM_ECM:
          ecmItem = pair[0];
          break;
        case COMPONENT_FORM_PROBE:
          field139 = pair[0];
          break;
        case COMPONENT_FORM_JAMMER:
          jammerItem = pair[0];
          break;
        default:
          break;
      }
    }
  }
  calcAmmoTotals();
  // FIX (A): no ammo totals table, no match (0x678029 reads it unchecked).
  auto findAmmoType = [this](MoverInventoryItem& item, uint32_t ammo) {
    for (int32_t k = 0; ammoTypeTotals != nullptr && k < numAmmoTypes; ++k) {
      if (uint32_t(ammoTypeTotals[k * 3]) == ammo) {
        item.ammoType = int16_t(k);
        break;
      }
    }
  };
  for (int32_t w = numOther; w < numOther + numWeapons; ++w)
    findAmmoType(inventory[w], MasterComponentList[inventory[w].masterId].weapon.ammoMasterId);
  for (int32_t a = numOther + numWeapons; a < numOther + numWeapons + numAmmos; ++a)
    findAmmoType(inventory[a], inventory[a].masterId);
  for (int32_t o = 0; o < numOther; ++o)
    if (isAntiMissile(inventory[o].masterId))
      findAmmoType(inventory[o], MasterComponentList[inventory[o].masterId].weapon.ammoMasterId);
  calcLongestRangeWeapon();
  calcLegStatus();
  calcTorsoStatus();
  maxCV = calcCV(1);
  curCV = calcCV(0);
  maxTargetDamage = calcMaxTargetDamage();
  // FIX (A): no type, no explosion loaded (0x6781a0 reads through 0).
  if (objectType != nullptr && objectType->explosionObject > 0) objectTypeManager->load(objectType->explosionObject, 1);
  mechClass = uint8_t(getMechClass());
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00678230 ?write@BattleMech@@UAEJPAVFile@@@Z (BattleMech::write)
int32_t BattleMech::write(File* file) {
  BigGameObject::write(file);
  file->writeString(ifaceName != nullptr ? ifaceName : "");  // FIX (A): no profile, no name (0x67824d reads 0)
  file->writeString(name);
  file->writeByte(*nameAt(this, 0xdc));
  int32_t word;
  std::memcpy(&word, nameAt(this, 0xe0), 4);
  file->writeLong(word);
  float value;
  std::memcpy(&value, nameAt(this, 0xe4), 4);
  file->writeFloat(value);
  std::memcpy(&value, nameAt(this, 0xe8), 4);
  file->writeFloat(value);
  static const uint8_t kNoSpaces[12 * 8] = {};
  for (int32_t i = 0; body != nullptr && i < 8; ++i) {  // FIX (A): no body, none written (0x6782a5)
    MoverBodyLocation& spot = body[i];
    file->writeLong(caseOf(spot));
    // FIX (A): no critical spaces (no profile read): zeros in their place (0x6782be writes from 0).
    const int32_t length = NumLocationCriticalSpaces[i] * 8;
    if (spot.data != nullptr) file->write(static_cast<const uint8_t*>(spot.data), length);
    else for (int32_t done = 0; done < length; done += int32_t(sizeof kNoSpaces))
      file->write(kNoSpaces, std::min(length - done, int32_t(sizeof kNoSpaces)));
    file->writeFloat(spot.curStructure);
    file->writeByte(spot.maxStructure);
    file->writeByte(spot.field10);
  }
  file->writeByte(field104[0]);
  std::memcpy(&value, field104 + 4, 4);
  file->writeFloat(value);
  if (armor != nullptr) file->write(static_cast<const uint8_t*>(armor), 0x58);  // FIX (A): no armor block (0x67831e)
  else file->write(kNoSpaces, 0x58);
  file->writeLong(numOther);
  file->writeLong(numWeapons);
  file->writeLong(numAmmos);
  // Each group from the first item (0x678363, 0x6783c5, 0x67842b; docs/discoveries.md).
  for (int32_t group : {int32_t(numOther), int32_t(numWeapons), int32_t(numAmmos)}) {
    for (int32_t k = 0; k < group; ++k) {
      const MoverInventoryItem& item = inventory[k];
      file->writeByte(item.masterId);
      file->writeByte(item.health);
      file->writeByte(item.broken == 1 ? 1 : 0);
      file->writeByte(item.facesForward);
      file->writeShort(item.amount);
      file->writeByte(item.field14);
    }
  }
  file->writeByte(field134[0]);
  file->writeByte(field134[1]);
  file->writeByte(field134[2]);
  file->writeByte(field134[3]);
  file->writeByte(ecmItem);
  file->writeByte(field139);
  file->writeByte(jammerItem);
  file->writeByte(field150[0]);
  file->write(field150 + 1, 0x10);
  file->writeFloat(maxMoveSpeed);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00678530 ?calcCV@BattleMech@@UAEJH@Z (BattleMech::calcCV)
int32_t BattleMech::calcCV(int maximum) {
  double value = double(chassisBR);
  const int32_t count = numOther + numWeapons + numAmmos;
  for (int32_t i = 0; i < count; ++i)
    if (maximum != 0 || inventory[i].broken == 0) value += double(MasterComponentList[inventory[i].masterId].CV);
  return crt_ftol(value);
}

// MCX.EXE 2.99.7.2601 @ 0x00678830 ?destroy@BattleMech@@UAEXXZ (BattleMech::destroy)
void BattleMech::destroy() {
  systemHeap->free(ifaceString);
  ifaceString = nullptr;
  if (statusWindow != nullptr) {
    closeStatusWindow();  // 0x67885d, slot +0xf4
    statusWindow = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006768e0 ?getWeaponHeat@BattleMech@@UAEMJ@Z (BattleMech::getWeaponHeat)
float BattleMech::getWeaponHeat(int32_t item) { return MasterComponentList[inventory[item].masterId].weapon.heat; }

// MCX.EXE 2.99.7.2601 @ 0x00682ac0 ?calcMaxTargetDamage@BattleMech@@UAEMXZ (BattleMech::calcMaxTargetDamage)
float BattleMech::calcMaxTargetDamage() {
  double total = 0.0;
  for (int32_t i = numOther; i < numOther + numWeapons; ++i) {
    const MasterComponent& part = MasterComponentList[inventory[i].masterId];
    int32_t clusters = 1, size = 1;
    if (part.form == COMPONENT_FORM_WEAPON_MISSILE) {
      const int32_t missiles = part.weapon.numMissiles / 2;
      if (part.weapon.missileType == 1 || part.weapon.missileType == 2) {
        size = part.weapon.missileType == 1 ? ClusterSizeSRM : ClusterSizeLRM;
        if (size == 0) {
          clusters = 0;  // FIX (A): a cluster size of 0 counts no damage (0x682b4c divides by it)
        } else {
          clusters = missiles / size;
          if (missiles % size != 0) ++clusters;
        }
      }
    }
    const double damage =
        double(int32_t(uint32_t(size) * uint32_t(clusters))) * double(part.weapon.damage) * double(10.0f) /
        double(part.weapon.recycleTime) * double(100.0f);
    if (!x87BelowOrEqual(damage, 0.0)) total += damage;  // 0x682b8d
  }
  maxTargetDamage = float(total);
  return float(total);
}

// MCX.EXE 2.99.7.2601 @ 0x00683000 ?damageLoadedComponents@BattleMech@@QAEXXZ (BattleMech::damageLoadedComponents)
void BattleMech::damageLoadedComponents() {
  for (int32_t location = 0; location < 8; ++location) {
    const int32_t spaces = NumLocationCriticalSpaces[location];
    // FIX (A): no body or critical spaces (no profile read), nothing hit (0x683028 reads through 0).
    if (body == nullptr || body[location].data == nullptr) continue;
    for (int32_t j = 0; j < spaces; ++j) {
      const MechCriticalSpace& space = static_cast<const MechCriticalSpace*>(body[location].data)[j];
      if (space.field04 != 0) hitInventoryItem(space.item, 1);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0067ad50 ?getPositionFromHS@BattleMech@@UAE?AVvector_3d@@K@Z (BattleMech::getPositionFromHS)
vector_3d BattleMech::getPositionFromHS(uint32_t hotSpot) {
  auto* type = static_cast<BattleMechType*>(objectType);
  auto* actor = static_cast<MechActor*>(appearance);
  // FIX (A): no type or appearance (init(ObjectType) failed), or a type with no hot spots: where it stands
  // (0x67ad5d, 0x67ad7c read through 0).
  if (type == nullptr || actor == nullptr || type->hotSpots == nullptr || type->numFramesPerHotSpot == nullptr)
    return position;
  if (hotSpot >= type->numWeapons + type->numOthers) hotSpot = 0;
  const uint32_t gesture = actor->getHotSpotIndex(uint32_t(actor->gesture));
  const uint32_t table = type->hotSpots[gesture];
  const int32_t frames = int32_t(type->numFramesPerHotSpot[gesture]);
  int32_t step = actor->frames[0];
  if (!(step < frames)) step = frames - 1;
  const int32_t index = int32_t(uint32_t(frames) * hotSpot + uint32_t(step));
  vector_3d point;
  std::memcpy(&point, ObjectTypeManager::objectTypeCache->at(table + uint32_t(index) * 12u), sizeof point);
  const float facing =
      float((double(UnitX.z) * double(frame.i.z) + double(UnitX.y) * double(frame.i.y)) +
            double(UnitX.x) * double(frame.i.x));
  double angle = frame.myAcos(facing) * 57.2957795132;
  if (x87Below(frame.i.y, 0.0)) angle = -angle;  // 0x67ae02
  const float angleF = float(angle);
  double turn = angle;
  if (hotSpot < type->numWeapons) {
    switch (type->weapons[hotSpot]) {
      case 1: turn = double(angleF) + double(torsoRotation); break;
      case 2: turn = (double(leftArmRotation) + double(torsoRotation)) + double(angleF); break;
      case 3: turn = (double(rightArmRotation) + double(torsoRotation)) + double(angleF); break;
      default: break;
    }
  } else if (hotSpot < type->numWeapons + 3) {
    turn = double(angleF) + double(torsoRotation);
  }
  const float rotation = float(-(double(crt_ftol(turn * 0.08888888888888889)) * 11.25));
  double sine;
  float cosine;
  if (x87Equal(rotation, 45.0)) {  // 0x67ae88
    sine = double(0.70710677f), cosine = 0.70710677f;
  } else if (x87Equal(rotation, -45.0)) {  // 0x67aea7
    sine = double(-0.70710677f), cosine = 0.70710677f;
  } else {
    const double radians = double(rotation) * 0.0174532925199;
    sine = std::sin(radians);
    cosine = float(std::cos(double(float(radians))));
  }
  const float x = float(double(cosine) * double(point.x) + sine * double(point.y));
  const double y = double(cosine) * double(point.y) - sine * double(point.x);
  const float scaledX = float(double(x) * 20.0);
  const float scaledZ = float(double(point.z) * 20.0);
  return {float(double(scaledX) + double(position.x)), float(y * 20.0 + double(position.y)),
          float(double(scaledZ) + double(position.z))};
}
