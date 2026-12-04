#pragma once
// object\contact: what the sides can see of each other (the original's L:\mcx\Object\Contact.cpp): the potential
// contacts (an object any side might see), the sensors that find them, and the managers of both. docs/teams.md.
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"

class BigGameObject;
class FitIniFile;
class GameObject;
class SortList;
class Team;

// The parts of the movers and their pilots the sensors read, which later stories port: hooks until then. FIX (A):
// the original reads the mover's fields and calls its own virtual functions (past GameObject's) directly. Unset,
// each answers as a mover with no sensor, no ECM and an untrained pilot would.
struct ContactHooks {
  // Mover vtable +0x1d4: which of the sensor's three ranges it uses (0 to 2). Unset: 0.
  int32_t (*sensorRangeIndex)(GameObject* mover) = nullptr;
  // The mover's sensor (+0x137) and ECM (+0x139) components: their slot in its inventory (+0x114, 0x1c bytes
  // each; 0xff none), whether one is broken (the slot's +4) and its master component (the slot's first byte).
  // Unset: no sensor (0xff).
  uint8_t (*sensorSlot)(GameObject* mover) = nullptr;
  uint8_t (*ecmSlot)(GameObject* mover) = nullptr;
  int32_t (*slotBroken)(GameObject* mover, uint8_t slot) = nullptr;
  uint8_t (*slotMasterId)(GameObject* mover, uint8_t slot) = nullptr;
  // The pilot's (getPilot) sensor skill, its byte +0x23. Unset: 0.
  int8_t (*pilotSensorSkill)(class MechWarrior* pilot) = nullptr;
  // MechWarrior::radioMessage (the pilot's "contact" call, 0x14).
  void (*radioMessage)(class MechWarrior* pilot, int32_t message, int32_t arg) = nullptr;
};
extern ContactHooks contactHooks;

#pragma pack(push, 1)
// A potential contact (0x60 bytes, packed): an object the sides may see. The manager's array holds them, in
// objectCache, laid out as the original's: its owner, previous and next are 32-bit addresses (the owner's block in
// objectCache and the records' own), so the heap matches the original's byte for byte. docs/teams.md.
struct _PotentialContact {
  int16_t index = 0;               // +0x00 its place in the manager's array
  uint32_t owner = 0;              // +0x02 the object's block (BaseObject::blockOf); the manager holds the pointer
  int8_t side = 0;                 // +0x06 the manager's list it is on (init 2)
  int8_t level = 0;                // +0x07 what setPotentialContact was given (3: only on sensors, 2: never)
  uint8_t contactType[3] = {};     // +0x08 a team's view of it: 0 none, 1 seen, 2 on sensors
  uint8_t contactCount[3] = {};    // +0x0b how many of a team's sensors see it
  uint8_t tagged[3] = {};          // +0x0e a team's tag on it
  uint8_t sensorIndex[65] = {};    // +0x11 its place in each sensor's list, by the sensor's id (0xff none)
  uint16_t teamIndex[3] = {};      // +0x52 its place in a team's sight or sensor list (0xffff none)
  uint32_t prev = 0;               // +0x58 on its list (the record's address)
  uint32_t next = 0;               // +0x5c

  // MCX.EXE 2.99.7.2601 @ 0x00658650 ?init@_PotentialContact@@QAEXXZ (_PotentialContact::init)
  void init();
  // MCX.EXE 2.99.7.2601 @ 0x006586a0 ?updateStatus@_PotentialContact@@QAEXPAVTeam@@@Z (_PotentialContact::updateStatus)
  void updateStatus(Team* team);
};
#pragma pack(pop)
static_assert(sizeof(_PotentialContact) == 0x60, "a potential contact is the original's 0x60 bytes");
static_assert(offsetof(_PotentialContact, sensorIndex) == 0x11, "sensorIndex at +0x11");
static_assert(offsetof(_PotentialContact, teamIndex) == 0x52, "teamIndex at +0x52");
static_assert(offsetof(_PotentialContact, next) == 0x5c, "next at +0x5c");

constexpr int32_t MAX_SENSORS = 0x41;          // the sensor manager's 65 sensors (a contact's sensorIndex)
constexpr int32_t MAX_SENSOR_CONTACTS = 200;   // a sensor's list

// The potential contacts (0x1c bytes in objectCache; the port's object beside its block): three lists by side, and
// the free ones.
class PotentialContactManager {
 public:
  int32_t maxContacts = 0;                     // +0x00 MaxPotentialContacts
  int32_t numFree = 0;                         // +0x04
  _PotentialContact* lists[3] = {};            // +0x08 by side, newest first
  _PotentialContact* contacts = nullptr;       // +0x14 the array (objectCache)
  _PotentialContact* freeList = nullptr;       // +0x18
  // The port's: each record's owner (the record's +2 holds its block), and the array's address in objectCache.
  BigGameObject** owners = nullptr;
  uint32_t contactsAddress = 0;

  // MCX.EXE 2.99.7.2601 @ 0x00658780 ??2PotentialContactManager@@SAPAXI@Z (PotentialContactManager::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006587a0 ??3PotentialContactManager@@SAXPAX@Z (PotentialContactManager::operator delete)
  static void operator delete(void* p) noexcept;

  ~PotentialContactManager();
  int32_t init(FitIniFile* file);
  _PotentialContact* add(int32_t side, BigGameObject* object, int8_t level);
  int32_t getContactCounts(int32_t* counts, int32_t teamId, int32_t homeOnly);
  void remove(_PotentialContact* contact);
  void move(_PotentialContact* contact, int32_t side, int8_t level);
  void updateStatus();
  void destroy();

  // The port's: a record's owner, a record from its address and back (nullptr and 0 outside the array: FIX (A)).
  BigGameObject* ownerOf(const _PotentialContact* contact) const;
  _PotentialContact* at(uint32_t address) const;
  uint32_t addressOf(const _PotentialContact* contact) const;
  // The record at an index of the array (a team's or a sensor's list holds them), nullptr outside it.
  _PotentialContact* byIndex(int32_t index) const;
  int32_t indexOf(const _PotentialContact* contact) const;
};

// A sensor (0x1ec bytes in objectCache; the port's object beside its block): what one object sees beyond sight.
class SensorSystem {
 public:
  int32_t id = 0;                    // +0x000 its slot in the manager (a contact's sensorIndex)
  GameObject* owner = nullptr;       // +0x004
  Team* team = nullptr;              // +0x008
  int32_t teamSlot = -1;             // +0x00c 0 the Inner Sphere's, 1 the Clans', 2 the allies'
  int32_t teamIndex = -1;            // +0x010 its place in its team's sensors
  float range = -1.0f;               // +0x014
  float skillRanges[3] = {};         // +0x018 the range by the pilot's skill (mover's +0x1d4 picks one)
  float currentRange = 0;            // +0x024 the range it eases from
  int32_t targetTurn = -1;           // +0x028 the turn it reaches the new range (-1 none)
  float teamMultipliers[3] = {};     // +0x02c each team's jamming of it
  float multiplier = 1.0f;           // +0x038
  float nextScanTime = 0;            // +0x03c
  float lastScanTime = 0;            // +0x040
  float multiplierTime = 0;          // +0x044 the time the multipliers were worked out
  float scanFrequency = 0;           // +0x048 seconds between scans
  uint16_t contacts[MAX_SENSOR_CONTACTS] = {};  // +0x04c the contacts it sees, by index
  int32_t numContacts = 0;           // +0x1dc
  int32_t totalContacts = 0;         // +0x1e0 every new one found
  SensorSystem* prev = nullptr;      // +0x1e4 on the manager's free list
  SensorSystem* next = nullptr;      // +0x1e8

  static int32_t numSensors;         // 0x007dd0b8
  static SortList* sortList;         // 0x007dd0bc made with the first sensor, never used

  // MCX.EXE 2.99.7.2601 @ 0x00658c60 ??2SensorSystem@@SAPAXI@Z (SensorSystem::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00658c80 ??3SensorSystem@@SAXPAX@Z (SensorSystem::operator delete)
  static void operator delete(void* p) noexcept;

  void init();
  void destroy();
  void setRange(float newRange);
  float getSkilledRange();
  void setTeam(Team* newTeam);
  int32_t enabled();
  void disable();
  float calcTeamEffect(Team* jammer);
  void calcTeamMultipliers();
  void addSensorContact(_PotentialContact* contact);
  void removeSensorContact(int32_t listIndex);
  void removeSensorContact(_PotentialContact* contact);
  void clearSensorContacts();
  void updateContacts();
  void updateScan(int32_t forceScan);
  int32_t scanBattlefield(int32_t side);
  int32_t scanBattlefield();
  int32_t onSensors(GameObject* target);
};

// The sensors (0xc bytes in objectCache; the port's object beside its block): 65 made at the start, handed out and
// taken back.
class SensorSystemManager {
 public:
  int32_t numFree = 0;                         // +0x00
  uint32_t tableBlock = 0;                     // +0x04 the table (0x104 bytes, objectCache): each sensor's block
  SensorSystem* freeList = nullptr;            // +0x08
  SensorSystem* table[MAX_SENSORS] = {};       // the port's: the sensors themselves
  uint32_t* blocks = nullptr;                  // the table's memory

  // MCX.EXE 2.99.7.2601 @ 0x006597b0 ??2SensorSystemManager@@SAPAXI@Z (SensorSystemManager::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006597d0 ??3SensorSystemManager@@SAXPAX@Z (SensorSystemManager::operator delete)
  static void operator delete(void* p) noexcept;

  int32_t init(FitIniFile* file);
  SensorSystem* newSensor();
  void freeSensor(SensorSystem* sensor);
  void destroy();
  // The sensor with an id, nullptr past the table (FIX (A)).
  SensorSystem* sensor(int32_t id) const;
};

extern PotentialContactManager* potentialContactManager;  // 0x007dd0b0
extern SensorSystemManager* sensorSystemManager;          // 0x007dd0b4
extern int32_t SensorAutomaticSuccess;                    // 0x007dd0c0 (nothing sets it)
extern float ContactUpdateFrequency;                      // 0x007932c8 4 seconds between a sensor's scans
extern int8_t SensorSkillMoveRange[4];                    // 0x0078ee68 the pilot's skill bands
extern float SensorSkillMoveFactor[4][2];                 // 0x0078ee6c a band's two other ranges
