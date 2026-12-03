#pragma once
// The game world's object, as the appearances reach it (the original's object\gameobj.h; the objects themselves are
// step 5's). A stand-in until then: the fields an appearance reads, at their original offsets, and the virtual
// functions it calls, each answering as GameObject's own does (the objects' classes override them in step 5; the
// tests and the debug start override them here). docs/appearance.md, "The objects drawn".
#include <cstdint>

#include "Lib/cvmath.h"

// An object's type (step 5's ObjectType), as the appearances read it.
struct ObjectTypeStandIn {
  int32_t objectTypeNum = 0;  // +0x04 its number (an arm's crash-report name: "%i")
  int32_t damageLevel = 0;    // +0x30 the damage that destroys it (the health bars' full length)
  int32_t field44 = 0;        // +0x44 a train car's type's: its bar's full length (GVAppearance::drawBars)
};

// The original's frame_of_ref: three unit vectors, the object's own axes (getFrame).
struct frame_of_ref {
  vector_3d i;  // +0x00 the object's facing (the appearances' rotation: its angle from UnitX)
  vector_3d j;  // +0x0c
  vector_3d k;  // +0x18
};

class GameObject {
 public:
  virtual ~GameObject() = default;

  int32_t objectClass = 0;    // +0x04 the object's class (0x15 to 0x17 and 0x1b are drawn shifted by drawOffset)
  ObjectTypeStandIn* objectType = nullptr;  // +0x14 (getObjectType)
  vector_3d position{};       // +0x18 (getPosition)
  int32_t selected = 0;       // +0x28 1 while selected
  int32_t status = 0;         // +0x30 1 or 2 disabled; its low byte 2 when destroyed
  int32_t alignment = 0;      // +0x34 its side (getAlignment)
  int32_t drawOffsetX = 0;    // +0x8c a BigGameObject's: added to where it is drawn (the classes above)
  int32_t drawOffsetY = 0;    // +0x90
  // The subclasses' fields a ground vehicle's appearance reads (GVAppearance), each at its original offset.
  int32_t field94 = 0;        // +0x94 a camera drone's: its bar full while more than 0, else empty
  float turretFacing = 0;     // +0xd8 a turret's facing, degrees (Turret)
  int32_t fieldE4 = 0;        // +0xe4 a turret's: its bar drawn only while not 0 (PUAppearance::drawBars)
  float field144 = 0;         // +0x144 a Mover's: a pop-up's bar drawn only while +0x148 is from 0 to this
  float field148 = 0;         // +0x148 a Mover's
  const uint8_t* field10c = nullptr;  // +0x10c a Mover's: a block whose byte +0x24 is a refit vehicle's full load
  float turretRotation = 0;   // +0x8ac a Mover's: its turret's angle from its body, degrees (GroundVehicle)
  int32_t refitVehicle = 0;   // +0x8c8 a GroundVehicle's: not 0 for a refit vehicle (its bar shows its refit points)

  // The vtable's slots the appearances call, with GameObject's own answers.
  // MCX.EXE 2.99.7.2601 @ 0x0064e3d0 ?getObjectType@GameObject@@UAEPAVObjectType@@XZ (slot 0x10)
  virtual ObjectTypeStandIn* getObjectType() { return objectType; }
  // MCX.EXE 2.99.7.2601 @ 0x0064e480 ?getPosition@GameObject@@UAE?AVvector_3d@@XZ (slot 0x6c)
  virtual vector_3d getPosition() { return position; }
  // MCX.EXE 2.99.7.2601 @ 0x0064e5a0 ?getScreenPos@GameObject@@UAE?AVvector_2d@@J@Z (slot 0xa4)
  virtual vector_2d getScreenPos(int32_t /*camera*/) { return {0.0f, 0.0f}; }
  // MCX.EXE 2.99.7.2601 @ 0x0064e5e0 ?getFrame@GameObject@@UAE?AVframe_of_ref@@XZ (slot 0xac)
  virtual frame_of_ref getFrame() { return {UnitX, UnitY, UnitZ}; }
  // MCX.EXE 2.99.7.2601 @ 0x0064e690 ?isDisabled@GameObject@@UAEHXZ (slot 0xb8)
  virtual int32_t isDisabled() { return status == 1 || status == 2; }
  // MCX.EXE 2.99.7.2601 @ 0x0064e6c0 ?getDamage@GameObject@@UAEMXZ (slot 0xc0)
  virtual float getDamage() { return 0.0f; }
  // MCX.EXE 2.99.7.2601 @ 0x0064e890 ?isCaptured@GameObject@@UAEHXZ (slot 0x144)
  virtual int32_t isCaptured() { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x0064e950 ?getAlignment@GameObject@@UAEJXZ (slot 0x174)
  virtual int32_t getAlignment() { return alignment; }
  // MCX.EXE 2.99.7.2601 @ 0x0064ea10 ?getRefitPoints@GameObject@@UAEMXZ (slot 0x1b0)
  virtual float getRefitPoints() { return 0.0f; }
  // MCX.EXE 2.99.7.2601 @ 0x0064ea50 ?getNumAttackers@GameObject@@UAEJXZ (slot 0x1c0)
  virtual int32_t getNumAttackers() { return 0; }
  // Mover::getTotalEffectiveness (slot 0x274; a Mover's, not GameObject's: the bars of movers only). The stand-in's
  // answer for an object with none.
  virtual float getTotalEffectiveness() { return 0.0f; }
};
