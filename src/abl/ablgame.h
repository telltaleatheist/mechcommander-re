#pragma once
// The game built-ins' side of the world (abl\Ablxstd's execHb functions that reach the game's objects, MC1-54 and
// the stories after it): the classes they call that later stories port, as hooks, and the globals they read that
// those classes own, here until then. docs/abl.md, "The game's built-ins".
#include <cstdint>

#include "Lib/cvmath.h"
#include "abl/ablgen.h"

class GameObject;
class MechWarrior;
class MoverGroup;
class Team;
struct AttackerRecStandIn;
struct SensorStandIn;

// The calls the built-ins make into the game. Those into classes still to come (the commanders, their groups, the
// teams, the movers' groups, the pilots, the scenario, the interface) are hooks until their stories; unset, each
// answers as a world without it (none, 0). Those into classes already ported (the sound system, the timers, the
// terrain) are the real calls when unset; a hook set takes their place (the tests record them).
struct AblGameHooks {
  // MPlayer (0x007a9e2c) is set: a network game, at either end.
  int (*networkGame)() = nullptr;

  // ---- The commanders (Commander, comndr.cpp; MoverGroup, group.cpp).
  // CommanderTable[commander]'s group (getGroup, its vtable +0x18), its movers put in list (MoverGroup::getMovers,
  // the group's vtable +0x30): how many. Commander 0 is the Inner Sphere's, 1 the Clans', 2 the allies'.
  int32_t (*groupMovers)(int32_t commander, int32_t group, GameObject** list) = nullptr;
  // MoverGroup::statusCount (0x00667980) on that group: an array of counts at an ABL address, one more for each
  // mover's status.
  void (*groupStatusCount)(int32_t commander, int32_t group, AblAddr counts) = nullptr;
  // NumCommanders (0x007dd08c).
  int32_t (*numCommanders)() = nullptr;
  // setNumSmallStrikes, setNumLargeStrikes, setNumSensorStrikes, setNumCameraDrones (0x00658590, 0x006585c0,
  // 0x006585f0, 0x00658620) on CommanderTable[commander], by kind (0 to 3). The counts are read through
  // artilleryHooks.strikesLeft (Object/artlry.h).
  void (*setStrikes)(int32_t commander, int32_t kind, int32_t count) = nullptr;

  // ---- The teams (Team, team.cpp).
  // getRoster (its vtable +0xc): its movers put in list, how many.
  int32_t (*teamRoster)(Team* team, GameObject** list) = nullptr;
  // Its +0x410: the enemies it has in contact.
  int32_t (*teamEnemyCount)(Team* team) = nullptr;
  // scanBattlefield (its vtable +0x2c).
  void (*teamScanBattlefield)(Team* team) = nullptr;
  // statusCount (0x00698180): as the group's.
  void (*teamStatusCount)(Team* team, AblAddr counts) = nullptr;
  // isTargeting (0x00697b60).
  int32_t (*teamIsTargeting)(Team* team, uint32_t targetId, uint32_t attackerId) = nullptr;

  // ---- The movers and their pilots (Mover, MechWarrior).
  // A mover's group (its +0x188), its movers put in list (getMovers): how many, or -1 for a mover with no group.
  int32_t (*moverGroupMovers)(GameObject* mover, GameObject** list) = nullptr;
  // A pilot's status (its +0x34; 2 is gone).
  int32_t (*pilotStatus)(MechWarrior* pilot) = nullptr;
  // MC1-66: a field of an object whose class is still to come (Mover, BattleMech, GroundVehicle, Building,
  // TreeBuilding, Turret, Gate, TrainCar, MiscTerrainObject), by its offset in the original's object: its address,
  // the field as the built-ins read it (a pointer field holds a pointer of the port's; an array its first item).
  // Unset: a cleared field of the port's own (a world with no such classes has no such objects). MC1-67's: a
  // mover's inventory (+0x114), sensor (+0x128) and current weapon (+0x141, 0xff none); a vehicle's elementals
  // (+0x8e8).
  void* (*classField)(GameObject* object, int32_t offset) = nullptr;
  // A pilot's field (MechWarrior), the same way: +0x18 its id, +0x2c its wounds (a float); MC1-67's: +0x64 its
  // vehicle, +0x124 its last orders' time, +0x2bc its attack radius, +0x2c0 on its memory cells, +0xda4 and +0xdc8
  // its move goal, +0x1e4c its radio.
  void* (*pilotField)(MechWarrior* pilot, int32_t offset) = nullptr;
  // Mover::needsRefit (0x0068c310, the movers' vtable +0x2f8).
  int32_t (*needsRefit)(GameObject* mover, int32_t arg) = nullptr;
  // MechWarrior::orderCapture (0x006aab20) and orderGetFixed (0x006aa630): an order given (origin 1).
  int32_t (*orderCapture)(MechWarrior* pilot, int32_t origin, GameObject* target, int32_t arg) = nullptr;
  int32_t (*orderGetFixed)(MechWarrior* pilot, int32_t origin, GameObject* repairBay, int32_t arg) = nullptr;

  // ---- MC1-67: the pilots' built-ins. The arrays they fill are the scripts' (ABL addresses).
  // MechWarrior (Warrior.cpp): getLastTarget (0x006a3180), setCurrentTarget (0x006a32e0), setMoveGoal
  // (0x006a3410, the goal's position may be changed), getMovePath (0x006a3700, nullptr for none), getAttackerInfo
  // (0x006a30c0, nullptr for none), getAttackers (0x006a3100), getAlarmTriggers (0x006a7410), radioMessage
  // (0x006a2280).
  GameObject* (*lastTarget)(MechWarrior* pilot) = nullptr;
  void (*setCurrentTarget)(MechWarrior* pilot, GameObject* target) = nullptr;
  int32_t (*setMoveGoal)(MechWarrior* pilot, uint32_t how, vector_3d* goal, GameObject* object) = nullptr;
  void* (*movePath)(MechWarrior* pilot) = nullptr;
  AttackerRecStandIn* (*attackerInfo)(MechWarrior* pilot, uint32_t attackerId) = nullptr;
  int32_t (*attackers)(MechWarrior* pilot, AblAddr list, float seconds) = nullptr;
  int32_t (*alarmTriggers)(MechWarrior* pilot, int32_t alarm, AblAddr list) = nullptr;
  void (*radioMessage)(MechWarrior* pilot, int32_t message, int32_t arg) = nullptr;
  // TacticalOrder::getParamData (0x006c5830) on the pilot's order at that offset: +0x94c its current one, +0x814
  // its last.
  int32_t (*tacOrderParams)(MechWarrior* pilot, int32_t offset, AblAddr reals, AblAddr ints) = nullptr;
  // The pilots' orders, their arguments as the original's (the first two: the origin, and 1): orderWait
  // (0x006a8630), orderMoveToPoint (0x006a8830), orderMoveToObject (0x006a8ab0), orderPowerUp (0x006a9610),
  // orderPowerDown (0x006a97f0), orderAttackObject (0x006a9a10), orderWithdraw (0x006aa100), orderRefit
  // (0x006aa4a0), orderLoadIntoCarrier (0x006aa800), orderDeployElementals (0x006aa9a0).
  int32_t (*orderWait)(MechWarrior* pilot, int32_t a, int32_t b, int32_t seconds, int32_t flag) = nullptr;
  int32_t (*orderMoveToPoint)(MechWarrior* pilot, int32_t a, int32_t b, int32_t c, vector_3d goal, int32_t d,
                              uint32_t flag) = nullptr;
  int32_t (*orderMoveToObject)(MechWarrior* pilot, int32_t a, int32_t b, int32_t c, GameObject* object, int32_t d,
                               uint32_t flag) = nullptr;
  int32_t (*orderPowerUp)(MechWarrior* pilot, int32_t a, int32_t origin) = nullptr;
  int32_t (*orderPowerDown)(MechWarrior* pilot, int32_t a, int32_t origin) = nullptr;
  int32_t (*orderAttackObject)(MechWarrior* pilot, int32_t a, int32_t b, GameObject* target, int32_t c, int32_t d,
                               int32_t e, int32_t f, uint32_t flag) = nullptr;
  int32_t (*orderWithdraw)(MechWarrior* pilot, int32_t a, int32_t b, vector_3d goal) = nullptr;
  int32_t (*orderRefit)(MechWarrior* pilot, int32_t origin, GameObject* bay, uint32_t how) = nullptr;
  int32_t (*orderLoadIntoCarrier)(MechWarrior* pilot, int32_t origin, GameObject* carrier, uint32_t arg) = nullptr;
  int32_t (*orderDeployElementals)(MechWarrior* pilot, int32_t origin, uint32_t arg) = nullptr;
  // MoverGroup (group.cpp, CurGroup's): getPointPilot (0x00667960), orderMoveToPoint (0x006686f0),
  // orderMoveToObject (0x00668770), orderPowerDown (0x006688f0), orderPowerUp (0x00668960), orderAttackObject
  // (0x006689d0), orderWithdraw (0x00668a70).
  MechWarrior* (*pointPilot)(MoverGroup* group) = nullptr;
  int32_t (*groupMoveToPoint)(MoverGroup* group, int32_t a, int32_t b, vector_3d goal, uint32_t flag) = nullptr;
  int32_t (*groupMoveToObject)(MoverGroup* group, int32_t a, int32_t b, GameObject* object, uint32_t c) = nullptr;
  int32_t (*groupPowerDown)(MoverGroup* group, int32_t origin) = nullptr;
  int32_t (*groupPowerUp)(MoverGroup* group, int32_t origin) = nullptr;
  int32_t (*groupAttackObject)(MoverGroup* group, int32_t a, GameObject* target, int32_t b, int32_t c, int32_t d,
                               int32_t e, uint32_t flag) = nullptr;
  int32_t (*groupWithdraw)(MoverGroup* group, int32_t a, vector_3d goal) = nullptr;
  // Mover: getVisualRange (0x00688040), setChallenger (0x00688050), getChallenger (0x00688060); its vtable's
  // getWeaponsReady (+0x298), getWeaponsLocked (+0x29c), getWeaponsInRange (+0x2a0), getWeaponShots (+0x2a4),
  // calcOptimalRange (+0x2b8), getFireRange (+0x2c0), sortWeapons (+0x2fc, scratch its 50 words).
  float (*visualRange)(GameObject* mover) = nullptr;
  void (*setChallenger)(GameObject* mover, GameObject* challenger) = nullptr;
  GameObject* (*challenger)(GameObject* mover) = nullptr;
  int32_t (*weaponsReady)(GameObject* mover, AblAddr list, int32_t count) = nullptr;
  int32_t (*weaponsLocked)(GameObject* mover, AblAddr list, int32_t count) = nullptr;
  int32_t (*weaponsInRange)(GameObject* mover, AblAddr list, int32_t count, float distance) = nullptr;
  int32_t (*weaponShots)(GameObject* mover, int32_t weapon) = nullptr;
  int32_t (*calcOptimalRange)(GameObject* mover, GameObject* target) = nullptr;
  float (*fireRange)(GameObject* mover, int32_t which) = nullptr;
  int32_t (*sortWeapons)(GameObject* mover, AblAddr list, int32_t* scratch, int32_t a, int32_t b,
                         int32_t c) = nullptr;
  // Team: getContacts (its vtable +0x24), getContactType (+0x28), isContact (0x00697670).
  int32_t (*teamContacts)(Team* team, GameObject* looker, AblAddr list, int32_t a, int32_t b) = nullptr;
  int32_t (*teamContactType)(Team* team, GameObject* object) = nullptr;
  int32_t (*teamIsContact)(Team* team, GameObject* object, int32_t arg) = nullptr;
  // SensorSystem::enabled (0x00658fa0), on a mover's sensor (its +0x128).
  int32_t (*sensorEnabled)(SensorStandIn* sensor) = nullptr;

  // ---- The scenario (Scenario, scenario.cpp).
  // Its +0x280: the fourth word getfireranges hands out (its bits).
  int32_t (*fireRangeWord)() = nullptr;
  // createScenarioObject (0x007379d0): a part the mission held back put into the world.
  void (*createScenarioObject)(int32_t part) = nullptr;
  // The objectives: setObjectiveTimer (0x00737dc0, milliseconds), checkObjectiveTimer, setObjectiveStatus,
  // checkObjectiveStatus, setObjectiveType, checkObjectiveType, setObjectivePos (to 0x00737fb0).
  int32_t (*setObjectiveTimer)(int32_t objective, float milliseconds) = nullptr;
  float (*checkObjectiveTimer)(int32_t objective) = nullptr;
  int32_t (*setObjectiveStatus)(int32_t objective, uint32_t status) = nullptr;
  uint32_t (*checkObjectiveStatus)(int32_t objective) = nullptr;
  int32_t (*setObjectiveType)(int32_t objective, uint32_t type) = nullptr;
  uint32_t (*checkObjectiveType)(int32_t objective) = nullptr;
  void (*setObjectivePos)(int32_t objective, float x, float y, float z) = nullptr;
  // The mission's pilots (its +0x218, counted from 1, and +0x214 their count): nullptr with no scenario.
  MechWarrior** (*scenarioWarriors)(int32_t* count) = nullptr;

  // ---- The tactical map (TacticalMap, Terrain::terrainTacticalMap): AddSalvage (0x00745b00) and RemoveSalvage
  // (0x00745be0), an object's salvage marked on the map or taken off.
  int32_t (*addSalvage)(GameObject* object) = nullptr;
  int32_t (*removeSalvage)(GameObject* object, int32_t arg) = nullptr;

  // ---- The interface (InterfaceObject, theInterface 0x007ab1dc).
  // ActivateMech (0x006d05a0): a mover woken or put to sleep, by part id.
  void (*activateMech)(int32_t partId) = nullptr;
  // CallStrike (0x006d2990): a strike at a position or an object.
  void (*callStrike)(int32_t strikeType, vector_3d* position, GameObject* target, int32_t arg4, int32_t arg5,
                     float arg6) = nullptr;

  // ---- Ported (unset: the real calls).
  // soundSystem's playABLDigitalMusic, stopABLMusic, playABLSFX, playABLVideo and playBettySample.
  void (*playABLDigitalMusic)(int32_t tune) = nullptr;
  void (*stopABLMusic)() = nullptr;
  void (*playABLSFX)(int32_t effect) = nullptr;
  void (*playABLVideo)(int32_t video) = nullptr;
  int32_t (*playBettySample)(uint32_t sample) = nullptr;
  // application's AddTimer(application, id, milliseconds, 0x1406, 0, 0) and RemoveTimer(application, id).
  int32_t (*addTimer)(int16_t id, int32_t milliseconds) = nullptr;
  void (*removeTimer)(int16_t id) = nullptr;
  // land's getTerrainElevation and markRadiusSeen.
  float (*terrainElevation)(vector_3d& position) = nullptr;
  void (*markRadiusSeen)(vector_3d& position, vector_3d& facing, float arc, float range, uint8_t who) = nullptr;
};
extern AblGameHooks ablGameHooks;

// The movers a group or team hands out (Mover.obj's moverList, 0x007d82b8: 256 of them).
constexpr int32_t kMoverListSize = 256;
extern GameObject* moverList[kMoverListSize];
// WeaponRange (0x00791888, Mover.obj's): the short, medium and long ranges, here until the movers.
extern float WeaponRange[3];
// The allies' team (Team.obj's alliedTeam, 0x007e493c; none in most missions), beside homeTeam, innerSphereTeam
// and clanTeam.
struct TeamStandIn;
extern TeamStandIn* alliedTeam;
// The parts the mission holds back until a script makes them (Scenario.obj's createdPartRoster, 0x00808ca8, and
// currentCreatorPart, 0x00809438, its count): here until the scenario.
struct CreatedPartRoster {
  int32_t part = 0;     // +0x00
  int32_t created = 0;  // +0x04 not 0 once made
};
constexpr int32_t kCreatedPartRosterSize = 100;
extern CreatedPartRoster createdPartRoster[kCreatedPartRosterSize];
extern int32_t currentCreatorPart;

// What the built-ins read of the movers' and trains' memory (MC1-66), through classField until their classes.
// A Mover's armor (its +0x10c, +0x110 how many as a signed byte): 8 bytes a location.
struct ArmorLocationStandIn {
  float curArmor = 0;     // +0x00
  uint8_t maxArmor = 0;   // +0x04
  uint8_t field05[3] = {};
};
// A Mover's body (its +0xf8, +0xfc how many as a signed byte): 0x14 bytes a location.
struct BodyLocationStandIn {
  uint8_t field00[0xc] = {};
  float curInternalStructure = 0;  // +0x0c
  uint8_t field10 = 0;
  uint8_t maxInternalStructure = 0;  // +0x11
  uint8_t damageState = 0;           // +0x12 2: destroyed
  uint8_t field13 = 0;
};
// MC1-67's: a pilot's record of an attacker (getAttackerInfo's, 8 bytes in its +0x128 list).
struct AttackerRecStandIn {
  uint32_t attackerId = 0;  // +0x00
  float lastTime = 0;       // +0x04 when it last attacked (scenarioTime)
};
// A mover's weapons and equipment (its +0x114, 0x1c bytes each): the part's MasterComponentList index first.
struct InventoryStandIn {
  uint8_t masterID = 0;  // +0x00
  uint8_t field01[0x1b] = {};
};
// The alarm the pilot's brain runs for (Warrior.obj's CurAlarm, 0x007d86b8), here until the pilots.
extern int32_t CurAlarm;
// A pilot's size (MechWarrior::operator new's, in the mission's load), its memory cells' offset (+0x2c0).
constexpr int32_t kMechWarriorSize = 0x1e5c;
// A TrainCar's train (its +0xd0).
struct TrainStandIn {
  uint8_t field00[0x14] = {};
  float maxSpeed = 0;  // +0x14
  float speed = 0;     // +0x18
};

// The built-ins the dispatcher has no key for (docs/abl.md, "The game's built-ins"),
// never called; preserved. By the original's address.
struct AblPreservedRoutine {
  uint32_t address;
  AblGameRoutine routine;
};
constexpr int32_t kAblPreservedRoutines = 3;
extern const AblPreservedRoutine ablPreservedGameRoutines[kAblPreservedRoutines];
