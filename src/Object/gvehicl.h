#pragma once
// object\gvehicl: a ground vehicle and its type (the original's L:\mcx\Object\Gvehicl.cpp). docs/objects.md, docs/vehicles.md.
#include "Object/mover.h"
#include "Object/objtype.h"
#include "gui/awindow.h"

class DynamicsType;
class FitIniFile;
class aObject;
class GroundVehicle;
class MechWarrior;

extern int32_t DefaultGroundVehicleCrashAvoidSelf;  // 0x007903ec 1
extern int32_t DefaultGroundVehicleCrashAvoidPath;  // 0x007903f0 1
extern int32_t DefaultGroundVehicleCrashBlockSelf;  // 0x007903f4 1
extern int32_t DefaultGroundVehicleCrashBlockPath;  // 0x007903f8 1
extern float DefaultGroundVehicleCrashYieldTime;    // 0x007903fc 2.0
extern float gvWalkSpeed;                           // 0x007de51c
extern float TileThrottleMultiplier[177];           // 0x0078fd8c
extern float OverlayThrottleMultiplier[225];        // 0x00790050
extern float gvSweepTime;                           // 0x007de518
extern int32_t GroundVehicleAttackerMoveModifier[4];  // 0x0078fd50 {0, 10, 100, 0}
extern float gvCollisionThreshold;                  // 0x007de508
extern float gvObjectCollisionThreshold;            // 0x007de50c
extern float gvTonnageCollisionThreshold;           // 0x007de510
extern float gvTreeDeflection;                      // 0x007de514
class FitIniFile;
// MCX.EXE 2.99.7.2601 @ 0x00669110 ?loadGroundVehicleGameSystem@@YAJPAVFitIniFile@@@Z (loadGroundVehicleGameSystem)
int32_t loadGroundVehicleGameSystem(FitIniFile* gameSystemFile);
extern float gvHillSpeedFactor;                     // 0x007de520 how much a slope slows a vehicle
extern float WarpFactor;                            // 0x007a9e30 how far a vehicle's move chunk may put it, in meters
extern int32_t MineSweepThrottle;                   // 0x00808fdc
extern int32_t MineLayThrottle;                     // 0x00808ca4
// The buildings' marines (Building and TreeBuilding::createBuildingMarines): the type each is made from (the
// ElementalType "Hicks"), its profile's name in profilePath, and the marines made so far (each one's part id is
// 0xfff less it).
extern int32_t DefaultPilotId;                      // 0x0078fcfc 653
extern char marineProfileName[80];                  // 0x0078fd00 "PEM00001"
extern int32_t NumMarines;                          // 0x007de524
extern int32_t GroundVehicleCriticalHitTable[11];   // 0x0078fd60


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

// The vehicle's status window: an aTitleWindow, 0x4c4 bytes, vtable 0x0077e5f0. docs/vehicles.md.
class GroundVehicleStatusWindow : public aTitleWindow {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c4); }
  // MCX.EXE 2.99.7.2601 @ 0x00672480 ??_EGroundVehicleStatusWindow@@UAEPAXI@Z (GroundVehicleStatusWindow::`vector deleting destructor')
  ~GroundVehicleStatusWindow() override = default;
  using aTitleWindow::init;
  void init(int32_t x, int32_t y, int32_t w, int32_t h, GroundVehicle* forVehicle);
  void resize(int32_t w, int32_t h) override;
  void draw() override;
  void handleEvent(aEvent* event) override;
  void display() override;
  // +0x134 MCX.EXE 2.99.7.2601 @ 0x00672470 ?getVehicle@GroundVehicleStatusWindow@@UAEPAVGroundVehicle@@XZ
  // (GroundVehicleStatusWindow::getVehicle)
  virtual GroundVehicle* getVehicle() { return vehicle; }

  GroundVehicle* vehicle = nullptr;  // +0x4c0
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
  aObject* statusWindow = nullptr;           // +0x8bc its GroundVehicleStatusWindow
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
  float mineWaitTime = 0;                    // +0x944 the time on its tile while it lays mines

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

  // +0x40 MCX.EXE 2.99.7.2601 @ 0x0066a460 ?handleStaticCollision@GroundVehicle@@UAEXXZ (GroundVehicle::handleStaticCollision)
  void handleStaticCollision() override;
  // +0x228 MCX.EXE 2.99.7.2601 @ 0x0066d890 ?crashAvoidanceSystem@GroundVehicle@@UAEHXZ (GroundVehicle::crashAvoidanceSystem)
  int32_t crashAvoidanceSystem() override;

  // MCX.EXE 2.99.7.2601 @ 0x0066d080 ?netUpdateMovePath@GroundVehicle@@QAEHAAD0AAMAAJ22@Z (GroundVehicle::netUpdateMovePath)
  int32_t netUpdateMovePath(int8_t& steer, int8_t& throttle, float& turn, int32_t& newMode, int32_t& low, int32_t& high);
  // +0x370 MCX.EXE 2.99.7.2601 @ 0x0066d470 ?netUpdateMovement@GroundVehicle@@UAEXXZ (GroundVehicle::netUpdateMovement)
  virtual void netUpdateMovement();
  // +0x230 MCX.EXE 2.99.7.2601 @ 0x0066b8f0 ?mineCheck@GroundVehicle@@UAEXXZ (GroundVehicle::mineCheck)
  void mineCheck() override;

  // ---- The network's chunks (docs/vehicles.md).
  // +0x270 MCX.EXE 2.99.7.2601 @ 0x0066a310 ?getBodyState@GroundVehicle@@UAEJXZ (GroundVehicle::getBodyState)
  int32_t getBodyState() override;
  // +0x254 MCX.EXE 2.99.7.2601 @ 0x0066fb60 ?buildStatusChunk@GroundVehicle@@UAEJXZ (GroundVehicle::buildStatusChunk)
  int32_t buildStatusChunk() override;
  // +0x258 MCX.EXE 2.99.7.2601 @ 0x0066fd90 ?handleStatusChunk@GroundVehicle@@UAEJJK@Z (GroundVehicle::handleStatusChunk)
  int32_t handleStatusChunk(int32_t, uint32_t word) override;
  // +0x260 MCX.EXE 2.99.7.2601 @ 0x0066fea0 ?buildMoveChunk@GroundVehicle@@UAEJXZ (GroundVehicle::buildMoveChunk)
  int32_t buildMoveChunk() override;
  // +0x264 MCX.EXE 2.99.7.2601 @ 0x0066ff80 ?handleMoveChunk@GroundVehicle@@UAEJK@Z (GroundVehicle::handleMoveChunk)
  int32_t handleMoveChunk(uint32_t word) override;

  // ---- Each turn and on screen (docs/vehicles.md).
  // +0x18 MCX.EXE 2.99.7.2601 @ 0x0066df10 ?update@GroundVehicle@@UAEJXZ (GroundVehicle::update)
  int32_t update() override;
  // +0x1c MCX.EXE 2.99.7.2601 @ 0x0066ea70 ?render@GroundVehicle@@UAEXXZ (GroundVehicle::render)
  void render() override;
  // +0x4c MCX.EXE 2.99.7.2601 @ 0x0066d670 ?onScreen@GroundVehicle@@UAEHXZ (GroundVehicle::onScreen)
  int32_t onScreen() override;
  // +0xf0 MCX.EXE 2.99.7.2601 @ 0x006723d0 ?openStatusWindow@GroundVehicle@@UAEJJJJJ@Z (GroundVehicle::openStatusWindow)
  int32_t openStatusWindow(int32_t x, int32_t y, int32_t w, int32_t h) override;
  // +0xf4 MCX.EXE 2.99.7.2601 @ 0x006724b0 ?closeStatusWindow@GroundVehicle@@UAEJXZ (GroundVehicle::closeStatusWindow)
  int32_t closeStatusWindow() override;
  // +0x1cc MCX.EXE 2.99.7.2601 @ 0x006724e0 ?getVitalInfo@GroundVehicle@@UAEJPAX@Z (GroundVehicle::getVitalInfo)
  int32_t getVitalInfo(void* info) override;

  // ---- Hits and damage (docs/vehicles.md).
  // +0xe8 MCX.EXE 2.99.7.2601 @ 0x0066f730 ?relFacingTo@GroundVehicle@@UAEMVvector_3d@@J@Z (GroundVehicle::relFacingTo)
  float relFacingTo(vector_3d goal, int32_t isMover) override;
  // +0xec MCX.EXE 2.99.7.2601 @ 0x0066a2e0 ?relViewFacingTo@GroundVehicle@@UAEMVvector_3d@@@Z (GroundVehicle::relViewFacingTo)
  float relViewFacingTo(vector_3d goal) override;
  // +0x290 MCX.EXE 2.99.7.2601 @ 0x006700a0 ?weaponLocked@GroundVehicle@@UAEMJVvector_3d@@@Z (GroundVehicle::weaponLocked)
  float weaponLocked(int32_t weapon, vector_3d goal) override;
  // +0x300 MCX.EXE 2.99.7.2601 @ 0x0066f790 ?calcAttackChance@GroundVehicle@@UAEMPAVGameObject@@JMJMPAJPAVvector_3d@@@Z
  float calcAttackChance(GameObject* target, int32_t aimLocation, float range, int32_t weapon, float modifiers,
                         int32_t* rangeClass, vector_3d* targetPoint) override;
  // +0x328 MCX.EXE 2.99.7.2601 @ 0x006703a0 ?fireWeapon@GroundVehicle@@UAEJPAVGameObject@@MJJJPAVvector_3d@@@Z
  // 1 not able (its status), 2 not a weapon, 3 not ready, 4 no shot (sight, range, line of fire, no shots left), 5 no
  // crew (+0x8b4), 0 fired. docs/vehicles.md, "Firing".
  int32_t fireWeapon(GameObject* target, float range, int32_t weapon, int32_t attackType, int32_t aimLocation,
                     vector_3d* targetPoint) override;
  // +0x32c MCX.EXE 2.99.7.2601 @ 0x006719a0 ?handleWeaponFire@GroundVehicle@@UAEJJPAVGameObject@@PAVvector_3d@@HMJJJJ@Z
  // A shot another machine's chunk says was fired: the same effects, with the hit, the missiles and the location given.
  int32_t handleWeaponFire(int32_t weapon, GameObject* target, vector_3d* targetPoint, int hit, float entryAngle,
                           int32_t numMissiles, int32_t numMissilesHit, int32_t numAntiMissiles,
                           int32_t hitLocation) override;
  // +0x50 MCX.EXE 2.99.7.2601 @ 0x0066f7e0 ?calcHitLocation@GroundVehicle@@UAEJPAVGameObject@@JJJ@Z (GroundVehicle::calcHitLocation)
  int32_t calcHitLocation(GameObject* attacker, int32_t weapon, int32_t attackSource, int32_t attackType) override;
  // +0x5c MCX.EXE 2.99.7.2601 @ 0x006700d0 ?handleWeaponHit@GroundVehicle@@UAEJPAU_WeaponShotInfo@@H@Z (GroundVehicle::handleWeaponHit)
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) override;
  // +0x308 MCX.EXE 2.99.7.2601 @ 0x0066f8e0 ?hitInventoryItem@GroundVehicle@@UAEHJH@Z (GroundVehicle::hitInventoryItem)
  int32_t hitInventoryItem(int32_t item, int amount) override;
  // +0x318 MCX.EXE 2.99.7.2601 @ 0x0066f900 ?destroyBodyLocation@GroundVehicle@@UAEXJ@Z (GroundVehicle::destroyBodyLocation)
  void destroyBodyLocation(int32_t) override {}
  // +0x320 MCX.EXE 2.99.7.2601 @ 0x0066fad0 ?injureBodyLocation@GroundVehicle@@UAEHJM@Z (GroundVehicle::injureBodyLocation)
  int32_t injureBodyLocation(int32_t location, float damage) override;
  // +0x374 MCX.EXE 2.99.7.2601 @ 0x0066f910 ?calcCriticalHitV@GroundVehicle@@UAEHAAJ@Z (GroundVehicle::calcCriticalHitV)
  virtual int32_t calcCriticalHitV(int32_t& critical);
  // +0x36c MCX.EXE 2.99.7.2601 @ 0x0066b8a0 ?pilotingCheck@GroundVehicle@@UAEXXZ (GroundVehicle::pilotingCheck)
  using Mover::pilotingCheck;
  virtual void pilotingCheck() {}

  // ---- Movement (docs/vehicles.md).
  // +0x1d4 MCX.EXE 2.99.7.2601 @ 0x0066c4e0 ?getSpeedState@GroundVehicle@@UAEJXZ (GroundVehicle::getSpeedState)
  int32_t getSpeedState() override;
  // +0x234 MCX.EXE 2.99.7.2601 @ 0x0066cf10 ?updateMovement@GroundVehicle@@UAEXXZ (GroundVehicle::updateMovement)
  void updateMovement() override;
  // +0x338 MCX.EXE 2.99.7.2601 @ 0x0066a320 ?canMove@GroundVehicle@@UAEHXZ (GroundVehicle::canMove)
  int32_t canMove() override { return field8a4; }
  // +0x378 MCX.EXE 2.99.7.2601 @ 0x0066a330 ?getThrottle@GroundVehicle@@UAEJXZ (GroundVehicle::getThrottle)
  virtual int32_t getThrottle();
  // MCX.EXE 2.99.7.2601 @ 0x0066bd90 ?pivotTo@GroundVehicle@@QAEHXZ (GroundVehicle::pivotTo)
  int32_t pivotTo();
  // MCX.EXE 2.99.7.2601 @ 0x0066c3f0 ?calcThrottleLimits@GroundVehicle@@QAEXAAJ0@Z (GroundVehicle::calcThrottleLimits)
  void calcThrottleLimits(int32_t& low, int32_t& high);
  // MCX.EXE 2.99.7.2601 @ 0x0066c500 ?updateMoveStateGoal@GroundVehicle@@QAEXXZ (GroundVehicle::updateMoveStateGoal)
  void updateMoveStateGoal();
  // MCX.EXE 2.99.7.2601 @ 0x0066c6f0 ?updateMovePath@GroundVehicle@@QAEHAAD0AAMAAJ22@Z (GroundVehicle::updateMovePath)
  int32_t updateMovePath(int8_t& steer, int8_t& throttle, float& turn, int32_t& newMode, int32_t& low, int32_t& high);
  // MCX.EXE 2.99.7.2601 @ 0x0066cca0 ?setNextMovePath@GroundVehicle@@QAEXAAD@Z (GroundVehicle::setNextMovePath)
  void setNextMovePath(int8_t& throttle);
  // MCX.EXE 2.99.7.2601 @ 0x0066ccf0 ?setControlSettings@GroundVehicle@@QAEXAAD0AAMAAJ2@Z (GroundVehicle::setControlSettings)
  void setControlSettings(int8_t& steer, int8_t& throttle, float& turn, int32_t& low, int32_t& high);
  // MCX.EXE 2.99.7.2601 @ 0x0066cdb0 ?updateTurret@GroundVehicle@@QAEXM@Z (GroundVehicle::updateTurret)
  void updateTurret(float yawDelta);
};
