#pragma once
// object\gvehicl: a ground vehicle and its type (the original's L:\mcx\Object\Gvehicl.cpp). docs/objects.md, docs/vehicles.md.
#include "Object/mover.h"
#include "Object/objtype.h"

class DynamicsType;
class FitIniFile;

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

// ---- GroundVehicle: class 3, 0x948 bytes, vtable 0x0077e208. docs/vehicles.md.
class GroundVehicle : public Mover {
 public:
  int32_t field8a0 = 0;                      // +0x8a0
  int32_t field8a4 = 1;                      // +0x8a4
  int32_t field8a8 = 1;                      // +0x8a8
  float turretRotation = 0;                  // +0x8ac
  int32_t field8b0 = 0;                      // +0x8b0
  int32_t field8b4 = 1;                      // +0x8b4 init(type) writes it with field8b8
  int32_t field8b8 = 0;                      // +0x8b8 1 a GVAppearance, 0 a PUAppearance
  int32_t statusWindow = 0;                  // +0x8bc
  GameObject* smoke = nullptr;               // +0x8c0
  int32_t field8c4 = 0;                      // +0x8c4
  int32_t canRefit = 0;                      // +0x8c8
  int32_t refitting = 0;                     // +0x8cc
  int32_t mineSweeper = 0;                   // +0x8d0 its type's MineSweeper
  float field8d4 = -1.0f;                    // +0x8d4
  int32_t layingMines = 0;                   // +0x8d8
  int32_t minesToLay = 0;                    // +0x8dc its type's MinesToLay
  int32_t field8e0 = -1;                     // +0x8e0
  int32_t field8e4 = -1;                     // +0x8e4
  int32_t canCarry = 0;                      // +0x8e8
  GameObject* carried[10] = {};              // +0x8ec
  MechWarrior* seatPilots[4] = {};           // +0x914
  uint8_t seats = 0;                         // +0x924
  char* crew = nullptr;                      // +0x928 in systemHeap
  int32_t notMineYet = 0;                    // +0x92c
  Mover* marine = nullptr;                   // +0x930 the pilot createVehiclePilot made
  int32_t field934 = 0;                      // +0x934
  int32_t battleRating = 0;                  // +0x938 the profile's BattleRating (-1 none)
  int32_t descIndex = 0;                     // +0x93c
  int32_t nameIndex = 0;                     // +0x940
  int32_t field944 = 0;                      // +0x944

  GroundVehicle() { objectClass = 3; }
  // MCX.EXE 2.99.7.2601 @ 0x0066a3f0 ??_EGroundVehicle@@UAEPAXI@Z (GroundVehicle's vector deleting destructor)
  ~GroundVehicle() override { GroundVehicle::destroy(); }

  int32_t init(ObjectType* type) override;  // +0x00
  void init() override;                     // +0x04
  void destroy() override;                  // +0x08
  // +0x28 MCX.EXE 2.99.7.2601 @ 0x0066d650 ?getPositionFromHS@GroundVehicle@@UAE?AVvector_3d@@K@Z
  vector_3d getPositionFromHS(uint32_t) override { return position; }
  int32_t init(FitIniFile* file) override;  // +0x48
  int32_t setControl(uint32_t controlType, uint32_t dataType, int32_t id) override;  // +0x60
  // +0x120 MCX.EXE 2.99.7.2601 @ 0x0066a340 ?isCaptureable@GroundVehicle@@UAEHXZ (GroundVehicle::isCaptureable)
  int32_t isCaptureable() override;
  // +0x1b0 MCX.EXE 2.99.7.2601 @ 0x0066a390 ?getRefitPoints@GroundVehicle@@UAEMXZ (GroundVehicle::getRefitPoints)
  float getRefitPoints() override;
  // +0x1b4 MCX.EXE 2.99.7.2601 @ 0x0066a3b0 ?burnRefitPoints@GroundVehicle@@UAEHM@Z (GroundVehicle::burnRefitPoints)
  int32_t burnRefitPoints(float points) override;
  int32_t calcCV(int maximum) override;     // +0x268
  float getTotalEffectiveness() override;   // +0x274
  void disable(int32_t cause) override;     // +0x30c
  // +0x368 MCX.EXE 2.99.7.2601 @ 0x0066a380 ?getIfaceName@GroundVehicle@@UAEPADXZ (GroundVehicle::getIfaceName)
  const char* getIfaceName() override { return ifaceName; }
  // MCX.EXE 2.99.7.2601 @ 0x0066dc40 ?createVehiclePilot@GroundVehicle@@QAEXXZ (GroundVehicle::createVehiclePilot)
  void createVehiclePilot();
};
