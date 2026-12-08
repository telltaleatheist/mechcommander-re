#pragma once
// object\team: a side of the battle (the original's L:\mcx\Object\Team.cpp): its movers (the roster), the contacts
// it sees by sight and on sensors, its sensors, its jammers and ECM. docs/teams.md.
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"
#include "Terrain/terrain.h"

class GameObject;
class MechWarrior;
class SensorSystem;
class SortList;
struct _PotentialContact;

// hooks until then. FIX (A): the original reads their fields and calls their own functions directly. Unset, each
// The pilot's last target (0x006a3180), the mover of a part id (0x00684880) and a Scenario's part records (+0x220 count,
// +0x224 table of 0x58 bytes from 1), the hooks' defaults.
GameObject* pilotLastTarget(MechWarrior* pilot);
GameObject* partIdMover(int32_t partId);
GameObject* moverChallenger(GameObject* mover);
uint32_t scenarioParts(void* scenario);
GameObject* scenarioPartObjectOf(void* scenario, uint32_t part);
int8_t scenarioPartTeamOf(void* scenario, uint32_t part);

struct TeamHooks {
  // getMoverFromPartId (0x00684880): the mover with a part id, nullptr for none.
  GameObject* (*moverFromPartId)(int32_t partId) = ::partIdMover;
  GameObject* (*challenger)(GameObject* mover) = ::moverChallenger;  // Mover::getChallenger 0x00688060
  // MechWarrior::getLastTarget, and the pilot's state (+0x34: 2 ejected).
  GameObject* (*lastTarget)(MechWarrior* pilot) = ::pilotLastTarget;  // stands for MechWarrior::getLastTarget 0x006a3180
  int32_t (*pilotState)(MechWarrior* pilot) = nullptr;  // reads MechWarrior +0x34
  // Mover vtable +0x30c: shut down for a reason (disableTargets' 0x42).
  void (*disable)(GameObject* mover, int32_t reason) = nullptr;  // stands for Mover vtable +0x30c
  // A Scenario's parts (its +0x220 count, its +0x224 table of 0x58-byte records from 1): each one's object (+0)
  // and team (+0x31).
  uint32_t (*scenarioPartCount)(void* scenario) = ::scenarioParts;  // reads Scenario +0x220
  GameObject* (*scenarioPartObject)(void* scenario, uint32_t part) = ::scenarioPartObjectOf;  // reads Scenario +0x224, the record's +0
  int8_t (*scenarioPartTeam)(void* scenario, uint32_t part) = ::scenarioPartTeamOf;  // reads Scenario +0x224, the record's +0x31
};
extern TeamHooks teamHooks;

// 0x14 bytes.
struct _SystemTracker {
  GameObject* object = nullptr;    // +0x00 what carries it (0: let go)
  int32_t component = 0;           // +0x04 its master component
  float effect = 0;                // +0x08 a jammer's range (+0x54), an ECM's effect (+0x58)
  _SystemTracker* prev = nullptr;  // +0x0c
  _SystemTracker* next = nullptr;  // +0x10

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p) noexcept;
};

constexpr int32_t MAX_TEAM_CONTACTS = 500;

// A team's sight and sensor lists (+0x28 to +0x804), as the original lays them out: the bytes addLOSContact can
struct TeamContactLists {
  int16_t losContacts[MAX_TEAM_CONTACTS];     // +0x028 the contacts it sees, by index
  int32_t numLOSContacts;                     // +0x410
  int16_t sensorContacts[MAX_TEAM_CONTACTS];  // +0x414 the contacts its sensors find, by index
  int32_t numSensorContacts;                  // +0x7fc
  int32_t numEnemyContacts;                   // +0x800
};
static_assert(offsetof(TeamContactLists, numLOSContacts) == 0x410 - 0x28, "the sight count at +0x410");
static_assert(offsetof(TeamContactLists, sensorContacts) == 0x414 - 0x28, "the sensor list at +0x414");
static_assert(offsetof(TeamContactLists, numSensorContacts) == 0x7fc - 0x28, "the sensor count at +0x7fc");
static_assert(sizeof(TeamContactLists) == 0x804 - 0x28, "the lists end at +0x804");

// A side (0x818 bytes in the original). Its virtual functions are the original's, in its vtable's order.
class Team {
 public:
  int32_t id = 0;                      // +0x004 0 the Inner Sphere's, 1 the Clans', 2 the allies'
  int32_t alignment = 0;               // +0x008 1 the Inner Sphere's, -1 the Clans'
  int32_t rosterSize = 0;              // +0x00c
  int32_t* roster = nullptr;           // +0x010 its movers' part ids (systemHeap)
  int32_t field14 = 0;                 // +0x014
  int32_t field18 = 0;                 // +0x018
  int32_t field1c = 1;                 // +0x01c
  int32_t contactsPerFrame = 3;        // +0x020 sensors updated each frame
  int32_t nextSensor = 0;              // +0x024 the next sensor updateSensors updates
  TeamContactLists lists{};            // +0x028
  uint32_t sensorsBlock = 0;           // +0x804 its sensors' table (systemHeap): each one's block
  int32_t maxSensors = 0;              // +0x808
  int32_t numSensors = 0;              // +0x80c
  _SystemTracker* ecmList = nullptr;   // +0x810
  _SystemTracker* jammerList = nullptr;  // +0x814
  SensorSystem** sensors = nullptr;
  uint32_t* sensorBlocks = nullptr;

  Team() { init(); }
  virtual ~Team();

  // MCX.EXE 2.99.7.2601 @ 0x007367d0 ?init@Team@@UAEJPAVFitIniFile@@@Z (Team::init)
  virtual int32_t init(class FitIniFile*) { return 0; }
  virtual int32_t init(int32_t newId, int32_t newMaxSensors);  // +0x04
  virtual void init();                                          // +0x08
  virtual int32_t getRoster(GameObject** list);                 // +0x0c
  virtual void incNumEnemyContacts();                           // +0x10
  virtual void decNumEnemyContacts();                           // +0x14
  virtual void addSensor(SensorSystem* sensor);                 // +0x18
  virtual void removeSensor(SensorSystem* sensor);              // +0x1c
  virtual void updateSensors();                                 // +0x20
  virtual int32_t getContacts(GameObject* looker, int32_t* list, int32_t flags, int32_t sortType);  // +0x24
  virtual int32_t getContactType(GameObject* object);           // +0x28
  virtual void scanBattlefield();                               // +0x2c
  virtual void destroy();                                       // +0x30

  void buildRoster(void* scenario);
  int32_t getLOSContacts(GameObject** list);
  int32_t getSensorContacts(GameObject** list);
  int32_t isContact(GameObject* object, int32_t flags);
  void addLOSContact(_PotentialContact* contact);
  void removeLOSContact(int32_t listIndex);
  void removeLOSContact(_PotentialContact* contact);
  void addSensorContact(_PotentialContact* contact);
  void removeSensorContact(int32_t listIndex);
  void removeSensorContact(_PotentialContact* contact);
  void disableTargets();
  void destroyTargets();
  int32_t isTargeting(uint32_t targetPartId, uint32_t attackerPartId);
  _SystemTracker* addJammer(GameObject* object, int32_t masterId);
  void removeJammer(_SystemTracker* tracker);
  float getJammerEffect();
  _SystemTracker* addECM(GameObject* object, int32_t masterId);
  void removeECM(_SystemTracker* tracker);
  float getECMEffect(vector_3d position);
  vector_3d calcEscapeVector(GameObject* mover, float range);
  void statusCount(int32_t* counts);
  int32_t lineOfSight(vector_3d position);

  // the lists' bytes (FIX (A): past them, nothing; the original goes on into the team's other fields and beyond).
  bool listEntry(const int16_t* list, int32_t index, int16_t& value) const;
  void setListEntry(int16_t* list, int32_t index, int16_t value);
};

// The teams by id (0x007e4948), set up by the scenario.
extern Team* TeamTable[3];
extern Team* clanTeam;         // 0x007e4938
extern Team* alliedTeam;       // 0x007e493c
extern Team* innerSphereTeam;  // 0x007e4940
extern Team* homeTeam;         // 0x007e4944 the player's (its alignment -1: the home side sees through the Clans' maps)
extern SortList* ContactSortList;  // 0x007e4954 getContacts' sort list

// MCX.EXE 2.99.7.2601 @ 0x006983e0 ?disableHomeTeamTargets@@YAXXZ (disableHomeTeamTargets)
void disableHomeTeamTargets();
// MCX.EXE 2.99.7.2601 @ 0x006983f0 ?killHomeTeamTargets@@YAXXZ (killHomeTeamTargets)
void killHomeTeamTargets();
