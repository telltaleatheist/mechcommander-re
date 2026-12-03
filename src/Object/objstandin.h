#pragma once
// What the appearances and actors read of the objects that are still to come (Mover, BattleMech, GroundVehicle,
// Turret and their types, MechWarrior): one stand-in object, a BigGameObject (gameobj.h, the real base) with those
// classes' fields at their original offsets and the answers of their virtual functions. Each later story replaces
// its part with the real class. docs/appearance.md, "The objects drawn".
#include <cstdint>

#include "Object/gameobj.h"

// An object's type, as the appearances read it (the movers' and buildings' types, still to come).
struct ObjectTypeStandIn {
  int32_t objectTypeNum = 0;  // +0x04 its number (an arm's crash-report name: "%i")
  int32_t damageLevel = 0;    // +0x30 the damage that destroys it (the health bars' full length)
  int32_t field44 = 0;        // +0x44 a train car's type's: its bar's full length (GVAppearance::drawBars)
  // +0x7c a mech's type's: a height table for each hot spot, a value a frame (the jump's, getting up's); or none.
  float** hotSpotHeights = nullptr;
};

// A mover's pilot (MechWarrior), as MechActor reads it.
struct MechWarriorStandIn {
  int32_t field964 = 0;  // +0x964 while 4, the jump sets +0xa74
  uint8_t fieldA74 = 0;  // +0xa74 2 at a jump's start, 3 at its landing
};

// A mover's path (MovePath), as MechActor::setMovePath reads it.
class MovePath {
 public:
  uint8_t field00[0x18] = {};
  int32_t numSteps = 0;  // +0x18
  int32_t field1c = 0;
  int32_t curStep = 0;   // +0x20
};

class ObjectStandIn : public BigGameObject {
 public:
  ObjectTypeStandIn* typeStandIn = nullptr;  // the type the appearances read (the real one is objectType, +0x14)
  int32_t drawOffsetX = 0;    // +0x8c a BigGameObject subclass's: added to where it is drawn (classes 0x15-0x17, 0x1b)
  int32_t drawOffsetY = 0;    // +0x90
  int32_t field94 = 0;        // +0x94 a camera drone's: its bar full while more than 0, else empty
  float turretFacing = 0;     // +0xd8 a turret's facing, degrees (Turret)
  int32_t fieldE4 = 0;        // +0xe4 a turret's: its bar drawn only while not 0 (PUAppearance::drawBars)
  float field144 = 0;         // +0x144 a Mover's: a pop-up's bar drawn only while +0x148 is from 0 to this
  float field148 = 0;         // +0x148 a Mover's
  const uint8_t* field10c = nullptr;  // +0x10c a Mover's: a block whose byte +0x24 is a refit vehicle's full load
  float turretRotation = 0;   // +0x8ac a Mover's: its turret's angle from its body, degrees (GroundVehicle)
  int32_t refitVehicle = 0;   // +0x8c8 a GroundVehicle's: not 0 for a refit vehicle (its bar shows its refit points)
  float torsoRotation = 0;    // +0x8e0 a mech's: its torso's turn from its legs, degrees (MechActor)
  float rightArmRotation = 0; // +0x8e4 its arms' (the part-3 arm's, then the part-2 arm's)
  float leftArmRotation = 0;  // +0x8e8
  float field934 = 0;         // +0x934 a mech's: drawTargetDamage's damage scale

  // A stand-in is no object of the world's: ordinary memory, not objectCache.
  static void* operator new(size_t size) { return ::operator new(size); }
  static void operator delete(void* p) noexcept { ::operator delete(p); }

  // The type, as the appearances read it (getObjectType, +0x10, on the classes still to come).
  ObjectTypeStandIn* standInType() { return typeStandIn; }
  // The subclasses' answers the appearances call (each on its class's vtable).
  // getTeam's +0x04, the one word read of the team (MechActor::drawTargetDamage).
  virtual int32_t getTeamWord4() { return 0; }
  // Mover::getPilot (0x0065b890, +0x110), as MechActor reads it.
  virtual MechWarriorStandIn* standInPilot() { return nullptr; }
  // Mover::getTotalEffectiveness (+0x274): the bars of movers only.
  virtual float getTotalEffectiveness() { return 0.0f; }
  // MCX.EXE 2.99.7.2601 @ 0x0067e690 ?handleFall@BattleMech@@UAEHH@Z (slot 0x37c; a BattleMech's)
  virtual int32_t handleFall(int32_t /*forward*/) { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00682bd0 ?calcExpectedTargetDamage@BattleMech@@UAEMPAVGameObject@@@Z (slot 0x384)
  virtual float calcExpectedTargetDamage(GameObject* /*target*/) { return 0.0f; }
  // BattleMech::createJumpFX (0x0067b140, a direct call): the jump's jets. Nothing in the stand-in.
  virtual void createJumpFX() {}
};
