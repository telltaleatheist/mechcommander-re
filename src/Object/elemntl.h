#pragma once
// object\elemntl: the elementals, armored infantry (and the marines buildings send out), and their type (the
// original's L:\mcx\Object\Elemntl.cpp). docs/objects.md; the elementals: docs/elementals.md.
#include "Object/mover.h"
#include "Object/objtype.h"

class DynamicsType;
class MasterComponent;
class FitIniFile;

class ElementalType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006909e0 ?init@ElementalType@@QAEXXZ (ElementalType::init)
  // The constructor's values: the members' initial values below.
  uint32_t id = 0;                     // +0x30 General's ID
  char* name = nullptr;                // +0x34 in systemHeap
  uint8_t alignment = 0;               // +0x38 Type: 1 Inner Sphere, 0xff Clan (unitAlignmentByte)
  uint8_t maxHealth = 0;               // +0x39
  int32_t field3c = 0;                 // +0x3c (set by the constructor only)
  int32_t field40 = 0;                 // +0x40 (unset by the constructor)
  DynamicsType* dynamics = nullptr;    // +0x44 an ElementalDynamicsType
  int32_t canJump = 1;                 // +0x48
  int32_t field4c = 0;                 // +0x4c (set by the constructor only)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690a00 ??_EElementalType@@UAEPAXI@Z (ElementalType::`vector deleting destructor')
  ~ElementalType() override { ElementalType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  int32_t handleDestruction(GameObject* collidee, GameObject* collider) override;
};

struct ElementalHooks {
  // InterfaceObject::RemoveMech (0x006d05f0): the interface lets a dead marine go (its part id).
  void (*removeMech)(int32_t partId) = nullptr;
};
extern ElementalHooks elementalHooks;

// ---- Elemental: 0x8d8 bytes, vtable 0x0077d424. MC1-109 ports its making, its inits and the
// virtual functions a building's marines need; its movement is MC1-110's, its drawing and firing MC1-111's.
class Elemental : public Mover {
 public:
  float jumpRange = 0;                 // +0x8a0 the profile's JumpRange (canJump: more than 0)
  float field8a4 = -100.0f;            // +0x8a4
  int32_t jumping = 0;                 // +0x8a8 isJumping's answer
  vector_3d jumpGoal{};                // +0x8ac isJumping's point
  int32_t field8b8 = 0;                // +0x8b8 (handleWeaponHit clears it when a marine dies)
  int32_t field8bc = 0;                // +0x8bc (init leaves it; getVitalInfo reads it)
  int32_t maxHealth = 11;              // +0x8c0 the type's MaxHealth
  int32_t curHealth = 11;              // +0x8c4 the profile's CurHealth, less the damage taken
  int32_t field8c8 = 0;                // +0x8c8
  int32_t typeCanJump = 1;             // +0x8cc the type's CanJump: 0 for a building's marine
  int32_t field8d0 = 0;                // +0x8d0
  GameObject* carrier = nullptr;       // +0x8d4 what it rides in (inTransport)

  // MCX.EXE 2.99.7.2601 @ 0x0065bc40 ??_GElemental@@UAEPAXI@Z (Elemental's scalar deleting destructor)
  ~Elemental() override { Elemental::destroy(); }

  int32_t init(ObjectType* type) override;                                // +0x00
  void init() override;                                                   // +0x04
  // +0x08 MCX.EXE 2.99.7.2601 @ 0x0065c9b0 ?destroy@Elemental@@UAEXXZ (Elemental::destroy)
  void destroy() override {}
  // +0x18 MCX.EXE 2.99.7.2601 @ 0x0065dbb0 ?update@Elemental@@UAEJXZ (Elemental::update)
  int32_t update() override;
  // +0x1c MCX.EXE 2.99.7.2601 @ 0x0065e070 ?render@Elemental@@UAEXXZ (Elemental::render)
  void render() override;
  // +0x28 MCX.EXE 2.99.7.2601 @ 0x0065da20 ?getPositionFromHS@Elemental@@UAE?AVvector_3d@@K@Z
  vector_3d getPositionFromHS(uint32_t) override { return position; }
  int32_t init(FitIniFile* file) override;                                // +0x48
  // +0x4c MCX.EXE 2.99.7.2601 @ 0x0065da40 ?onScreen@Elemental@@UAEHXZ (Elemental::onScreen)
  int32_t onScreen() override;
  // +0x50 MCX.EXE 2.99.7.2601 @ 0x0065e5e0 ?calcHitLocation@Elemental@@UAEJPAVGameObject@@JJJ@Z
  int32_t calcHitLocation(GameObject*, int32_t, int32_t, int32_t) override { return 0; }
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) override;  // +0x5c
  int32_t setControl(uint32_t controlType, uint32_t dataType, int32_t) override;      // +0x60
  // +0x11c MCX.EXE 2.99.7.2601 @ 0x0065bc00 ?inTransport@Elemental@@UAEHXZ (Elemental::inTransport)
  int32_t inTransport() override { return carrier != nullptr ? 1 : 0; }
  // +0x1ac MCX.EXE 2.99.7.2601 @ 0x0065bc30 ?isMarine@Elemental@@UAEHXZ (Elemental::isMarine)
  int32_t isMarine() override { return canJump() == 0 ? 1 : 0; }
  int32_t getVitalInfo(void* info) override;                              // +0x1cc
  // +0x1f4 MCX.EXE 2.99.7.2601 @ 0x0065bbf0 ?canFireWeapons@Elemental@@UAEHXZ (Elemental::canFireWeapons)
  int32_t canFireWeapons() override { return isJumping(nullptr) == 0 ? 1 : 0; }
  // +0x218 MCX.EXE 2.99.7.2601 @ 0x0065bbd0 ?updatePathLock@Elemental@@UAEXH@Z (Elemental::updatePathLock)
  void updatePathLock(int32_t) override {}
  // +0x234 MCX.EXE 2.99.7.2601 @ 0x0065d7f0 ?updateMovement@Elemental@@UAEXXZ (Elemental::updateMovement)
  void updateMovement() override;
  int32_t calcCV(int maximum) override;                                   // +0x268
  // +0x270 MCX.EXE 2.99.7.2601 @ 0x0065e580 ?getBodyState@Elemental@@UAEJXZ (Elemental::getBodyState)
  int32_t getBodyState() override { return 0; }
  // +0x300 MCX.EXE 2.99.7.2601 @ 0x0065e590 ?calcAttackChance@Elemental@@UAEMPAVGameObject@@JMJMPAJPAVvector_3d@@@Z
  float calcAttackChance(GameObject* target, int32_t aimLocation, float range, int32_t weapon, float modifiers,
                         int32_t* rangeClass, vector_3d* targetPoint) override;
  // +0x328 MCX.EXE 2.99.7.2601 @ 0x0065e730 ?fireWeapon@Elemental@@UAEJPAVGameObject@@MJJJPAVvector_3d@@@Z
  int32_t fireWeapon(GameObject* target, float range, int32_t weapon, int32_t attackType, int32_t aimLocation,
                     vector_3d* targetPoint) override;
  // +0x308 MCX.EXE 2.99.7.2601 @ 0x0065e5f0 ?hitInventoryItem@Elemental@@UAEJJH@Z (Elemental::hitInventoryItem)
  int32_t hitInventoryItem(int32_t, int) override { return 0; }
  // +0x33c MCX.EXE 2.99.7.2601 @ 0x0065bc10 ?canJump@Elemental@@UAEHXZ (Elemental::canJump)
  int32_t canJump() override { return jumpRange > 0.0f ? 1 : 0; }
  float getJumpRange(int32_t* numOffsets, int32_t* jumpCost) override;  // +0x340
  int32_t isJumping(vector_3d* goal) override;                            // +0x344
  // +0x36c MCX.EXE 2.99.7.2601 @ 0x0065cb70 ?updateJump@Elemental@@UAEHXZ (Elemental::updateJump)
  virtual int32_t updateJump();
  // +0x370 MCX.EXE 2.99.7.2601 @ 0x0065ccf0 ?pivotTo@Elemental@@UAEHXZ (Elemental::pivotTo)
  virtual int32_t pivotTo();
  // +0x374 MCX.EXE 2.99.7.2601 @ 0x0065d190 ?updateMoveStateGoal@Elemental@@UAEXXZ (Elemental::updateMoveStateGoal)
  virtual void updateMoveStateGoal();
  // +0x378 MCX.EXE 2.99.7.2601 @ 0x0065d1d0 ?updateMovePath@Elemental@@UAEHAAD0AAMAAJ222@Z (Elemental::updateMovePath)
  virtual int32_t updateMovePath(int8_t& steer, int8_t& throttle, float& turn, int32_t& jump, int32_t& newMode,
                                 int32_t& low, int32_t& high);
  // +0x37c MCX.EXE 2.99.7.2601 @ 0x0065d640 ?setNextMovePath@Elemental@@UAEXAADAAJ@Z (Elemental::setNextMovePath)
  virtual void setNextMovePath(int8_t& throttle, int32_t& jump);
  // +0x380 MCX.EXE 2.99.7.2601 @ 0x0065d6a0 ?setControlSettings@Elemental@@UAEXAAD0AAMAAJ22@Z (Elemental::setControlSettings)
  virtual void setControlSettings(int8_t& steer, int8_t& throttle, float& turn, int32_t& jump, int32_t& low,
                                  int32_t& high);
  // +0x384, the vtable's last: MCX.EXE 2.99.7.2601 @ 0x0065bbe0 ?getThrottle@Elemental@@UAEJXZ (Elemental::getThrottle)
  virtual int32_t getThrottle();
};

// Shared with the ground vehicles (docs/vehicles.md, "Firing").
void listWeaponFx(GameObject* fx);
GameObject* makeWeaponFx(const MasterComponent& master);
void addBulletShot(GameObject* fx, const _WeaponShotInfo& shot);
void connectWeaponFx(GameObject* fx, GameObject* owner, GameObject* target, int32_t bodyPart, const _WeaponShotInfo& shot,
                     uint32_t ownerHotSpot = 0);
void connectMissedFx(GameObject* fx, GameObject* owner, vector_3d point, _WeaponShotInfo* shot, uint32_t ownerHotSpot = 0);
int32_t bodyPartOf(GameObject* target, int32_t hitLocation);
class Mover;
class MechWarrior;
class WeaponFireChunk;
void checkFireChunk(BigGameObject* self, WeaponFireChunk& chunk, const char* message);
void recordFireChunk(Mover* self, WeaponFireChunk& chunk, GameObject* target, const char* message);
GameObject* makeFireFx(const MasterComponent& master);
void markShotSeen(GameObject* self, vector_3d& facing, bool radius);
void buildFireTarget(WeaponFireChunk& chunk, GameObject* target, vector_3d* point, int32_t weaponIndex, float facing,
                     int32_t numMissiles, int32_t numMissilesHit, int32_t numAntiMissiles, int32_t hitLocation);
vector_3d missPoint(GameObject* target, vector_3d* point, bool missiles);
void finishFire(Mover* self, MechWarrior* targetPilot);

// MCX.EXE 2.99.7.2601 @ 0x0065a8b0 ?loadElementalGameSystem@@YAJPAVFitIniFile@@@Z (loadElementalGameSystem)
int32_t loadElementalGameSystem(FitIniFile* gameSystemFile);

extern float elmDamageOnImpact;              // 0x007dd0c8 gamesys.fit's Elemental:Collision DamageOnImpact
// (ElementalTargetNoJumpDistance, 0x0078f100, gamesys.fit's Elemental:Combat NoJumpRange: Object/mover.h.)
// The weapons' effects, the object type each weapon's FX number (its master part's +0x7c) loads (weaponfx.obj's).
extern const uint32_t weaponFXTable[32];     // 0x00793dd0
