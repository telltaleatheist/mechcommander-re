// The original's L:\mcx\Object\Mech.cpp (the type). docs/objects.md.
#include "Object/mech.h"

#include <cstdio>
#include <cstring>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "Object/mechdyn.h"
#include "Object/team.h"
#include "Object/warrior.h"

int32_t DefaultMechCrashAvoidSelf = 1;
int32_t DefaultMechCrashAvoidPath = 1;
int32_t DefaultMechCrashBlockSelf = 1;
int32_t DefaultMechCrashBlockPath = 1;
float DefaultMechCrashYieldTime = 2.0f;
float MaxVelocityMag = 0.0f;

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
GameObject* BattleMechType::createInstance() { return hookCreateInstance(this); }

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
