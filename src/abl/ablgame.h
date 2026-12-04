#pragma once
// The game built-ins' side of the world (abl\Ablxstd's execHb functions that reach the game's objects, MC1-54 and
// the stories after it): the classes they call that later stories port, as hooks, and the globals they read that
// those classes own, here until then. docs/abl.md, "The game's built-ins".
#include <cstdint>

#include "Lib/cvmath.h"
#include "abl/ablgen.h"

class GameObject;
class MechWarrior;
class Team;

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
