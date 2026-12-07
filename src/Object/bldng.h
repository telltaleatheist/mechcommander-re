#pragma once
// object\bldng: a building and its type (the original's L:\mcx\Object\bldng.cpp). docs/buildings.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class Camera;
class SensorSystem;
class Team;
class VFXBuildingAppearance;

class FitIniFile;
class FullPathFileName;
class Mover;
MechWarrior* nextMarinePilot(int32_t& i, int32_t count, MechWarrior** list);
Mover* makeMarine(MechWarrior* pilot, FullPathFileName& name, FitIniFile& file);
void finishMarine(Mover* marine, GameObject* building, MechWarrior* pilot);
void createMarines(GameObject* building);
// The pilot's MechWarrior::triggerAlarm. FIX (A): none with no pilot (docs/fixes.md).
void triggerPilotAlarm(MechWarrior* pilot, int32_t alarm, uint32_t partId);
int32_t terrainRemoveSalvage(GameObject* object, int32_t refresh);  // 0x00745be0

struct BuildingHooks {
  // Building::createBuildingMarines (0x00653210) and TreeBuilding::createBuildingMarines (0x006969c0).
  void (*createBuildingMarines)(GameObject* building) = createMarines;
  // MechWarrior::triggerAlarm (0x006a72c0): the attacker's pilot told what it did (alarm 0xc, the building's part
  void (*triggerAlarm)(MechWarrior* pilot, int32_t alarm, uint32_t partId) = triggerPilotAlarm;
  int32_t (*removeSalvage)(GameObject* object, int32_t arg) = terrainRemoveSalvage;  // stands for TacticalMap::RemoveSalvage 0x00745be0
};
extern BuildingHooks buildingHooks;

// ---- Building: 0x100 bytes, class 0x10, vtable 0x0077cb58. Placed on a terrain vertex by its block's object list;
class Building : public BigGameObject {
 public:
  int32_t justCreated = 1;                      // +0x84 its first update (where it stands) still to run
  VFXBuildingAppearance* appearance = nullptr;  // +0x88
  int32_t pixelOffsetX = 0;                     // +0x8c drawn this far from its vertex
  int32_t pixelOffsetY = 0;                     // +0x90
  int32_t vertexNumber = 0;                     // +0x94 its vertex in its block
  int32_t blockNumber = 0;                      // +0x98
  int32_t field9c = 0;                          // +0x9c (not read)
  int32_t fieldA0 = 500000;                     // +0xa0 (not read)
  int32_t fieldA4 = 0;                          // +0xa4 (unset by createInstance, not read)
  int32_t fieldA8 = 0;                          // +0xa8
  int32_t fieldAc = 0;                          // +0xac
  int32_t fieldB0 = 0;                          // +0xb0
  int32_t tileCol = 0;                          // +0xb4 its vertex on the whole map (update)
  int32_t tileRow = 0;                          // +0xb8
  float tileX = 0;                              // +0xbc the vertex's world position (update; not read)
  float tileY = 0;                              // +0xc0
  float tileElevation = 0;                      // +0xc4 the map cell's elevation (update; not read)
  int32_t onFire = 0;                           // +0xc8 1 once set burning
  GameObject* fire = nullptr;                   // +0xcc its fire, or none
  float burnTime = 0;                           // +0xd0 seconds since its fire last damaged it
  uint8_t tile = 0;                             // +0xd4 its appearance's tile frame (the block record's high bits)
  int32_t sound = -1;                           // +0xd8 its type's NormalEffectId playing, or -1
  SensorSystem* sensor = nullptr;               // +0xdc
  int32_t captureable = 0;                      // +0xe0 a script's setcaptureable
  int32_t fieldE4 = 0;                          // +0xe4 (not read)
  int8_t commanderId = -1;                      // +0xe8
  char* name = nullptr;                         // +0xec its BuildingName's text, in systemHeap
  MechWarrior* prisoners[4] = {};               // +0xf0 a script's addprisoner

  Building() { objectClass = 0x10; }
  // MCX.EXE 2.99.7.2601 @ 0x00651c70 ??_EBuilding@@UAEPAXI@Z (Building's vector deleting destructor)
  ~Building() override { Building::destroy(); }

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x00651b60 ?init@Building@@UAEXXZ (Building::init)
  void init() override {
    sensor = nullptr;
    for (MechWarrior*& cell : prisoners) cell = nullptr;
  }
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00651c10 ?kill@Building@@UAEJXZ (Building::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x00651c00 ?getAppearance@Building@@UAEPAVAppearance@@XZ (Building::getAppearance)
  void* getAppearance() override { return appearance; }
  int32_t handleEvent(ObjectEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00651c50 ?getBlockAndVertexNumber@Building@@UAEXAAJ0@Z (Building::getBlockAndVertexNumber)
  void getBlockAndVertexNumber(int32_t& block, int32_t& vertex) override {
    block = blockNumber;
    vertex = vertexNumber;
  }
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) override;
  // MCX.EXE 2.99.7.2601 @ 0x00653210 ?createBuildingMarines@Building@@QAEXXZ (Building::createBuildingMarines)
  void createBuildingMarines();
  // MCX.EXE 2.99.7.2601 @ 0x00651b80 ?killFireObject@Building@@UAEXXZ (Building::killFireObject)
  void killFireObject() override { fire = nullptr; }
  void setTerrainPosition(const vector_2d& offset, const vector_2d& place) override;
  void setDamage(float newDamage) override;
  void setAlignment(int32_t newAlignment) override;
  // MCX.EXE 2.99.7.2601 @ 0x00652600 ?setCommanderId@Building@@UAEXJ@Z (Building::setCommanderId)
  void setCommanderId(int32_t id) override { commanderId = int8_t(id); }
  // MCX.EXE 2.99.7.2601 @ 0x00651c20 ?getCommanderId@Building@@UAEJXZ (Building::getCommanderId)
  int32_t getCommanderId() override { return commanderId; }
  int32_t isCaptureable() override;
  // MCX.EXE 2.99.7.2601 @ 0x00651c30 ?isPrison@Building@@UAEHXZ (Building::isPrison)
  int32_t isPrison() override {
    for (MechWarrior* cell : prisoners)
      if (cell != nullptr) return 1;
    return 0;
  }
  int32_t isRevealed() override;

  int32_t isVisible(Camera* camera);
  void lightOnFire(float time);
  void setSensorData(Team* team, float range, int32_t setTeam);
};

class BuildingType : public ObjectType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006904c0 ?init@BuildingType@@QAEXXZ (BuildingType::init)
  uint32_t dmgLevel = 0;              // +0x30
  uint32_t blownEffectId = -1;        // +0x34 the object made when it burns or is destroyed (a fire, or any)
  uint32_t normalEffectId = -1;       // +0x38 the sound it makes while seen
  uint32_t damageEffectId = -1;       // +0x3c
  int32_t basePixelOffsetX = 0;       // +0x40 (unset by the constructor)
  int32_t basePixelOffsetY = 0;       // +0x44 (unset by the constructor)
  int32_t collisionOffsetX = 0;       // +0x48 (unset by the constructor)
  int32_t collisionOffsetY = 0;       // +0x4c (unset by the constructor)
  float sensorRange = -1.0f;          // +0x50
  int32_t teamId = -1;                // +0x54 TeamID
  float tonnage = 0;                  // +0x58 20 when not given
  float explosionDamage = 0;          // +0x5c
  float explosionRadius = 0;          // +0x60
  float timeToBurnDamage = 0;         // +0x64 5 when not given
  float burnDamagePerTime = 0;        // +0x68 1 when not given
  float damageLvlForBurn = 0;         // +0x6c its DmgLevel when not given
  int32_t buildingName = 0;           // +0x70 a text id, 163 when not given
  int32_t battleRating = 0;           // +0x74 20 when not given
  int32_t numMarines = 0;             // +0x78

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x00690510 ??_EBuildingType@@UAEPAXI@Z (BuildingType::`vector deleting destructor')
  ~BuildingType() override { BuildingType::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00651cc0 ?destroy@BuildingType@@UAEXXZ (BuildingType::destroy)
  void destroy() override {}
  GameObject* createInstance() override;
  int32_t handleCollision(GameObject* collidee, GameObject* collider) override;
  // MCX.EXE 2.99.7.2601 @ 0x00652010 ?handleDestruction@BuildingType@@UAEHPAVGameObject@@0@Z (BuildingType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};


void makeBuildingFire(BigGameObject* building, int32_t typeNum, GameObject*& fire, int32_t& onFire, int32_t destroyed);
void buildingSensorData(BigGameObject* building, SensorSystem*& sensor, Team* team, float range, int32_t setTeam);
char* buildingNameCopy(int32_t textId);
Team* buildingTeam(int32_t teamId);
int32_t vertexRow(int32_t block, int32_t vertex);
int32_t vertexCol(int32_t block, int32_t vertex);
void burnBuilding(BigGameObject* building, GameObject* fire, int32_t& onFire, float& burnTime, float timeToBurn,
                  float damagePerTime);
void drawBuildingBlip(BigGameObject* building, int32_t named);
void* buildingField(BaseObject* object, int32_t offset);
