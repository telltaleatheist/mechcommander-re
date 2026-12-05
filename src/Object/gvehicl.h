#pragma once
// object\gvehicl: a ground vehicle's type (the original's L:\mcx\Object\Gvehicl.cpp, the type). docs/objects.md.
#include "Object/objtype.h"

class DynamicsType;

// How vehicles avoid crashing into each other, when their type's MovementSystem block doesn't say.
extern int32_t DefaultGroundVehicleCrashAvoidSelf;  // 0x007903ec 1
extern int32_t DefaultGroundVehicleCrashAvoidPath;  // 0x007903f0 1
extern int32_t DefaultGroundVehicleCrashBlockSelf;  // 0x007903f4 1
extern int32_t DefaultGroundVehicleCrashBlockPath;  // 0x007903f8 1
extern float DefaultGroundVehicleCrashYieldTime;    // 0x007903fc 2.0
// A ground vehicle's speed when its orders say walk (WalkSpeed in the game system file, not ported yet: 0 until).
extern float gvWalkSpeed;                           // 0x007de51c
// The buildings' marines (Building and TreeBuilding::createBuildingMarines): the type each is made from (the
// ElementalType "Hicks"), its profile's name in profilePath, and the marines made so far (each one's part id is
// 0xfff less it).
extern int32_t DefaultPilotId;                      // 0x0078fcfc 653
extern char marineProfileName[80];                  // 0x0078fd00 "PEM00001"
extern int32_t NumMarines;                          // 0x007de524

class GroundVehicleType : public ObjectType {
 public:
  uint32_t id = 0;                    // +0x30 General's ID
  char* name = nullptr;               // +0x34 in systemHeap
  uint8_t alignment = 0;              // +0x38 Alignment: 1 Inner Sphere, 0xff Clan (unitAlignmentByte)
  uint8_t chassis = 0;                // +0x39
  float tonnageClass = 0;             // +0x3c
  int32_t field40 = 0;                // +0x40 (set by the constructor only)
  int32_t field44 = 0;                // +0x44 (set by the constructor only)
  int32_t field48 = 0;                // +0x48 (set by the constructor only)
  uint8_t internalStructure[5] = {};  // +0x4c Front, Left, Right, Rear, Turret (unset by the constructor)
  int32_t field54 = 0;                // +0x54 (set by the constructor only)
  int32_t field58 = 0;                // +0x58 (unset by the constructor)
  DynamicsType* dynamics = nullptr;   // +0x5c a GroundVehicleDynamicsType (unset by the constructor)
  int32_t field60 = 0;                // +0x60 (set by the constructor only)
  int32_t crashAvoidSelf = 0;         // +0x64
  int32_t crashAvoidPath = 0;         // +0x68
  int32_t crashBlockSelf = 0;         // +0x6c
  int32_t crashBlockPath = 0;         // +0x70
  float crashYieldTime = 0;           // +0x74
  float explosionDamage = 0;          // +0x78
  float explosionRadius = 0;          // +0x7c
  int32_t refitPoints = 0;            // +0x80
  int32_t ammoTruck = 0;              // +0x84
  int32_t mineSweeper = 0;            // +0x88
  int32_t minesToLay = 0;             // +0x8c
  int32_t elementalCarrier = 0;       // +0x90
  uint8_t seats = 0;                  // +0x94 below 5

  GroundVehicleType() { init(); }
  void init();
  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690700 ??_EGroundVehicleType@@UAEPAXI@Z (GroundVehicleType::`vector deleting destructor')
  ~GroundVehicleType() override { GroundVehicleType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  int32_t handleDestruction(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x0066a210 ?loadHotSpots@GroundVehicleType@@QAEJPAVFitIniFile@@@Z (GroundVehicleType::loadHotSpots)
  // Never called; preserved.
  int32_t loadHotSpots(FitIniFile*) { return 0; }
};
