#pragma once
// object\mech: a BattleMech's type (the original's L:\mcx\Object\Mech.cpp, the type). docs/objects.md.
#include "Object/mover.h"
#include "Object/objtype.h"

class DynamicsType;

// How mechs avoid crashing into each other, when their type's MovementSystem block doesn't say.
extern int32_t DefaultMechCrashAvoidSelf;  // 0x00790e40 1
extern int32_t DefaultMechCrashAvoidPath;  // 0x00790e44 1
extern int32_t DefaultMechCrashBlockSelf;  // 0x00790e48 1
extern int32_t DefaultMechCrashBlockPath;  // 0x00790e4c 1
extern float DefaultMechCrashYieldTime;    // 0x00790e50 2.0
// The speed the last move step allows the vehicle (updateMovePath's: 100 meters, or what is left of the last step).
extern float MaxVelocityMag;               // 0x007de664

class BattleMechType : public ObjectType {
 public:
  uint32_t id = 0;                         // +0x30 General's ID
  char* name = nullptr;                    // +0x34 in systemHeap
  uint8_t alignment = 0;                   // +0x38 Type: 1 Inner Sphere, 0xff Clan (unitAlignmentByte)
  uint8_t chassis = 0;                     // +0x39
  float tonnageClass = 0;                  // +0x3c
  uint32_t endoSteel = 0;                  // +0x40 read as a byte
  float internalStructureTonnage = 0;      // +0x44
  uint8_t internalStructure[8] = {};       // +0x48 Head, CenterTorso, LeftTorso, RightTorso, LeftArm, RightArm,
                                           //       LeftLeg, RightLeg (unset by the constructor)
  int32_t field50 = 0;                     // +0x50 (set by the constructor only)
  int32_t field54 = 0;                     // +0x54 (unset by the constructor)
  DynamicsType* dynamics = nullptr;        // +0x58 a MechDynamicsType
  // The hot spot files (shapesPath + HotSpotFileName: .hsp, .out, .inf, .jmp), all in objectTypeCache.
  uint8_t* hotSpotTable = nullptr;         // +0x5c the .hsp's packet numHotSpotPackets: 32 bytes per gesture
  uint32_t numHotSpotPackets = 0;          // +0x60 the gestures
  uint32_t numWeapons = 0;                 // +0x64
  uint32_t numOthers = 0;                  // +0x68
  uint32_t* numFramesPerHotSpot = nullptr; // +0x6c per gesture (the .inf's Gesture%d)
  uint32_t* weapons = nullptr;             // +0x70 the mech FIT's HotSpots weapon%d
  uint32_t* hotSpots = nullptr;            // +0x74 per gesture, the .hsp's packet (its address in the heap)
  uint8_t* jumpData = nullptr;             // +0x78 the .jmp whole
  uint32_t* outlines = nullptr;            // +0x7c per gesture, the .out's packet's address (0 when empty)
  int32_t footprintType = 1;               // +0x80
  uint32_t rightArmPiece = -1;             // +0x84 Debris' types
  uint32_t leftArmPiece = -1;              // +0x88
  uint32_t destroyedPiece = -1;            // +0x8c
  int32_t crashAvoidSelf = 0;              // +0x90
  int32_t crashAvoidPath = 0;              // +0x94
  int32_t crashBlockSelf = 0;              // +0x98
  int32_t crashBlockPath = 0;              // +0x9c
  float crashYieldTime = 0;                // +0xa0
  float explosionDamage = 0;               // +0xa4
  float explosionRadius = 0;               // +0xa8

  BattleMechType() { init(); }
  void init();
  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x006903a0 ??_EBattleMechType@@UAEPAXI@Z (BattleMechType::`vector deleting destructor')
  ~BattleMechType() override { BattleMechType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  int32_t handleDestruction(GameObject* collidee, GameObject* collider) override;
  int32_t loadHotSpots(FitIniFile* mechFile);
};

// ---- BattleMech: class 2, vtable 0x0077ecb0. Its leg and torso state and whether it can be captured here
// (MC1-108); the rest of it is the mechs' story. docs/mechs.md.
class BattleMech : public Mover {
 public:
  int8_t legStatus = 0;     // +0x8a8 0 sound, 2 one leg gone, 3 both
  int8_t torsoStatus = 0;   // +0x8a9 1 once the center torso's internal structure is damaged
  int32_t captureable = 0;  // +0x940 set when a mech was left whole for salvage

  BattleMech() { objectClass = 2; }
  // +0x120 MCX.EXE 2.99.7.2601 @ 0x00682a80 ?isCaptureable@BattleMech@@UAEHXZ (BattleMech::isCaptureable)
  int32_t isCaptureable() override;
  // MCX.EXE 2.99.7.2601 @ 0x006785b0 ?calcLegStatus@BattleMech@@QAEJXZ (BattleMech::calcLegStatus)
  int32_t calcLegStatus();
  // MCX.EXE 2.99.7.2601 @ 0x00678630 ?calcTorsoStatus@BattleMech@@QAEJXZ (BattleMech::calcTorsoStatus)
  int32_t calcTorsoStatus();
};
