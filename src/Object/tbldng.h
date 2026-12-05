#pragma once
// object\tbldng: a building drawn as a tree (a VFXAppearance with shadows: towers, bays, small buildings) and its
// type (the original's L:\mcx\Object\tbldng.cpp). docs/buildings.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class Camera;
class SensorSystem;
class Team;
class VFXAppearance;

// ---- TreeBuilding: 0x138 bytes, class 0x1b, vtable 0x0077f89c. A building drawn as a tree is (its appearance's
// states 0 standing, 1 or 4 falling, 2 or 5 fallen, and its type's shadows); one that can refit is a repair bay.
class TreeBuilding : public BigGameObject {
 public:
  int32_t justCreated = 1;              // +0x84 its first update (where it stands) still to run
  VFXAppearance* appearance = nullptr;  // +0x88
  int32_t pixelOffsetX = 0;             // +0x8c drawn this far from its vertex
  int32_t pixelOffsetY = 0;             // +0x90
  int32_t vertexNumber = 0;             // +0x94 its vertex in its block
  int32_t blockNumber = 0;              // +0x98
  int32_t field9c = 0;                  // +0x9c (not read)
  int32_t fieldA0 = 500000;             // +0xa0 (not read)
  int32_t fieldA4 = 0;                  // +0xa4 (unset by createInstance, not read)
  int32_t fieldA8 = 0;                  // +0xa8
  int32_t fieldAc = 0;                  // +0xac
  int32_t fieldB0 = 0;                  // +0xb0
  int32_t tileCol = 0;                  // +0xb4 its vertex on the whole map (update)
  int32_t tileRow = 0;                  // +0xb8
  float tileX = 0;                      // +0xbc the vertex's world position (update; not read)
  float tileY = 0;                      // +0xc0
  float tileElevation = 0;              // +0xc4 the map cell's elevation (update; not read)
  int32_t onFire = 0;                   // +0xc8 1 once set burning
  GameObject* fire = nullptr;           // +0xcc its fire, or none
  float burnTime = 0;                   // +0xd0 seconds since its fire last damaged it
  Team* ownTeam = nullptr;              // +0xd4 init's TeamTable[TeamID] (its own; the BigGameObject's stays none)
  int32_t falling = 0;                  // +0xd8 destroyed, its fall still playing
  int32_t fallen = 0;                   // +0xdc its fall played (render)
  int32_t hit = 0;                      // +0xe0 1 once shot (or born destroyed): its fall is then state 4, not 1
  frame_of_ref frame{UnitX, UnitY, UnitZ};  // +0xe4 (getFrame, setFrame)
  int32_t sound = -1;                   // +0x108 its type's NormalEffectId playing, or -1
  SensorSystem* sensor = nullptr;       // +0x10c
  int32_t captureable = 0;              // +0x110 a script's setcaptureable
  int8_t commanderId = -1;              // +0x114
  char* name = nullptr;                 // +0x118 its BuildingName's text, in systemHeap
  MechWarrior* prisoners[4] = {};       // +0x11c a script's addprisoner
  int32_t canRefit = 0;                 // +0x12c its type's CanRefit: a repair bay
  int32_t mechBay = 0;                  // +0x130 its type's MechBay: one for mechs (else vehicles)
  GameObject* refitting = nullptr;      // +0x134 the unit in the bay (the scripts' and the movers')

  TreeBuilding() { objectClass = 0x1b; }
  // MCX.EXE 2.99.7.2601 @ 0x006952d0 ??_ETreeBuilding@@UAEPAXI@Z (TreeBuilding's vector deleting destructor)
  ~TreeBuilding() override { TreeBuilding::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x00695090 ?init@TreeBuilding@@UAEXXZ (TreeBuilding::init)
  void init() override {
    for (MechWarrior*& cell : prisoners) cell = nullptr;
  }
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006951f0 ?kill@TreeBuilding@@UAEJXZ (TreeBuilding::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x006951e0 ?getAppearance@TreeBuilding@@UAEPAVAppearance@@XZ (TreeBuilding::getAppearance)
  void* getAppearance() override { return appearance; }
  int32_t handleEvent(ObjectEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00695220 ?getBlockAndVertexNumber@TreeBuilding@@UAEXAAJ0@Z (TreeBuilding::getBlockAndVertexNumber)
  void getBlockAndVertexNumber(int32_t& block, int32_t& vertex) override {
    block = blockNumber;
    vertex = vertexNumber;
  }
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) override;
  // MCX.EXE 2.99.7.2601 @ 0x006969c0 ?createBuildingMarines@TreeBuilding@@QAEXXZ
  // (TreeBuilding::createBuildingMarines)
  void createBuildingMarines();
  // MCX.EXE 2.99.7.2601 @ 0x006950b0 ?killFireObject@TreeBuilding@@UAEXXZ (TreeBuilding::killFireObject)
  void killFireObject() override { fire = nullptr; }
  void setTerrainPosition(const vector_2d& offset, const vector_2d& place) override;
  // MCX.EXE 2.99.7.2601 @ 0x00695120 ?getFrame@TreeBuilding@@UAE?AVframe_of_ref@@XZ (TreeBuilding::getFrame)
  frame_of_ref getFrame() override { return frame; }
  // MCX.EXE 2.99.7.2601 @ 0x00695180 ?setFrame@TreeBuilding@@UAEXAAVframe_of_ref@@@Z (TreeBuilding::setFrame)
  void setFrame(const frame_of_ref& newFrame) override { frame = newFrame; }
  void setAlignment(int32_t newAlignment) override;
  // MCX.EXE 2.99.7.2601 @ 0x00695cb0 ?setCommanderId@TreeBuilding@@UAEXJ@Z (TreeBuilding::setCommanderId)
  void setCommanderId(int32_t id) override { commanderId = int8_t(id); }
  // MCX.EXE 2.99.7.2601 @ 0x006950c0 ?getCommanderId@TreeBuilding@@UAEJXZ (TreeBuilding::getCommanderId)
  int32_t getCommanderId() override { return commanderId; }
  int32_t isCaptureable() override;
  // MCX.EXE 2.99.7.2601 @ 0x00695200 ?isPrison@TreeBuilding@@UAEHXZ (TreeBuilding::isPrison)
  int32_t isPrison() override {
    for (MechWarrior* cell : prisoners)
      if (cell != nullptr) return 1;
    return 0;
  }
  int32_t isRevealed() override;
  float getRefitPoints() override;
  int32_t burnRefitPoints(float points) override;
  virtual void setSensorData(Team* team, float range, int32_t setTeam);  // +0x1d0

  int32_t isVisible(Camera* camera);
  void lightOnFire(float time);
};

class TreeBuildingType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00690550 ?init@TreeBuildingType@@QAEXXZ (TreeBuildingType::init)
  // The constructor's values: the members' initial values below.
  uint32_t dmgLevel = 0;               // +0x30
  uint32_t blownEffectId = -1;         // +0x34 the object made when it burns or is destroyed (-1: a hit instead)
  uint32_t normalEffectId = -1;        // +0x38 the sound it makes while seen
  uint32_t damageEffectId = -1;        // +0x3c the sound of its fall (handleWeaponHit, after the mission's 5th frame)
  uint8_t* normalShadow = nullptr;     // +0x40 NormalShadow's shape file, in objectTypeCache
  uint8_t* destroyedShadow = nullptr;  // +0x44 DestroyedShadow's
  float sensorRange = -1.0f;           // +0x48
  int32_t teamId = -1;                 // +0x4c TeamID, read only with a SensorRange
  float tonnage = 0;                   // +0x50 20 when not given
  float explosionDamage = 0;           // +0x54
  float explosionRadius = 0;           // +0x58
  float timeToBurnDamage = 0;          // +0x5c 5 when not given
  float burnDamagePerTime = 0;         // +0x60 1 when not given
  float damageLvlForBurn = 0;          // +0x64 its DmgLevel when not given
  int32_t buildingName = 0;            // +0x68 a text id, 163 when not given
  int32_t battleRating = 0;            // +0x6c 20 when not given
  int32_t numMarines = 0;              // +0x70
  int32_t canRefit = 0;                // +0x74
  int32_t mechBay = 0;                 // +0x78 read only when it can refit

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x006905b0 ??_ETreeBuildingType@@UAEPAXI@Z (TreeBuildingType::`vector deleting destructor')
  ~TreeBuildingType() override { TreeBuildingType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00695700 ?handleCollision@TreeBuildingType@@UAEHPAVGameObject@@0@Z (TreeBuildingType::handleCollision)
  // Nothing: a tree building is hit only by shots.
  int32_t handleCollision(GameObject*, GameObject*) override { return 1; }
  // MCX.EXE 2.99.7.2601 @ 0x00695710 ?handleDestruction@TreeBuildingType@@UAEHPAVGameObject@@0@Z (TreeBuildingType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};
