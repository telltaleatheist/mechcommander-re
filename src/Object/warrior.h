#pragma once
// object\warrior: a unit's pilot (the original's G:\mcx\Object\Warrior.cpp, MechWarrior, 0x1e5c bytes in systemHeap).
// Part 1 (MC1-96): the pilot made, set in its unit, and its movement: its move goal, its way path and long-range
// route, and the paths it asks for. The orders, alarms, brain, combat and radio are parts 2 and 3 (WarriorHooks
// until then). docs/pilots.md.
#include <cstddef>
#include <cstdint>

#include "ai/move.h"

class FitIniFile;
class GameObject;
class Mover;
class MoverGroup;
class Radio;
class SortList;
class Team;
class MechWarrior;

// A tactical order (TacticalOrder, 0x138 bytes): what a pilot was told to do, by whom, and where. Only what the
// movement reads is ported here (docs/pilots.md, "TacticalOrder"); the rest is part 2's.
class TacticalOrder {
 public:
  static constexpr int32_t MAX_WAYPOINTS = 15;

  uint32_t id = 0;                      // +0x000
  float time = 0;                       // +0x004 when it was given (scenarioTime)
  float delayedTime = 0;                // +0x008
  float lastTime = 0;                   // +0x00c
  int32_t unitOrder = 0;                // +0x010
  int32_t origin = 0;                   // +0x014 who gave it (2 the default)
  int32_t code = 0;                     // +0x018 2 or 3 a move, 6 or 7 a way path, 0x10 an attack, 0x13...
  int32_t field1c = 0;                  // +0x01c
  int32_t field20 = 0;                  // +0x020
  vector_3d wayPoints[MAX_WAYPOINTS]{};  // +0x024
  uint8_t fieldd8 = 0;                  // +0x0d8 (calcMovePath's re-route: the pilot told to run)
  uint8_t fieldd9[0xf]{};               // +0x0d9
  int32_t fielde8 = 0;                  // +0x0e8
  int32_t fieldec = 0;                  // +0x0ec
  int32_t fieldf0 = 0;                  // +0x0f0
  int32_t fieldf4 = 0;                  // +0x0f4
  int32_t fieldf8 = 0;                  // +0x0f8
  int32_t attackMethod = 0;             // +0x0fc 2: ram the target
  int32_t attackRange = 0;              // +0x100 (Mover::calcMoveGoal reads the current order's)
  int32_t field104 = 0;                 // +0x104
  int32_t field108 = 0;                 // +0x108
  int32_t field10c = 0;                 // +0x10c
  int32_t field110 = 0;                 // +0x110
  int32_t field114 = 0;                 // +0x114
  int32_t field118 = 0;                 // +0x118
  GameObject* target = nullptr;         // +0x11c
  int32_t field120 = 0;                 // +0x120
  int32_t field124 = 0;                 // +0x124 (rethinkPath: the selection index it asks the path with)
  uint8_t field128 = 0;                 // +0x128
  uint8_t field129 = 0;                 // +0x129
  uint8_t field12a[2]{};                // +0x12a
  int32_t field12c = 0;                 // +0x12c
  int32_t field130 = 0;                 // +0x130
  int32_t field134 = 0;                 // +0x134

  // MCX.EXE 2.99.7.2601 @ 0x006c54e0 ?init@TacticalOrder@@QAEXXZ (TacticalOrder::init)
  void init();
  // MCX.EXE 2.99.7.2601 @ 0x006c5510 ?init@TacticalOrder@@QAEXW4OrderOriginType@@W4TacticalOrderCode@@H@Z
  // (TacticalOrder::init)
  void init(int32_t newOrigin, int32_t newCode, int32_t newUnitOrder);
  // MCX.EXE 2.99.7.2601 @ 0x006c7a30 ?destroy@TacticalOrder@@QAEXXZ (TacticalOrder::destroy)
  void destroy() {}
  // MCX.EXE 2.99.7.2601 @ 0x006c5650 ?getWayPoint@TacticalOrder@@QAE?AVvector_3d@@J@Z (TacticalOrder::getWayPoint)
  vector_3d getWayPoint(int32_t index) const;
  // MCX.EXE 2.99.7.2601 @ 0x006c5690 ?setWayPoint@TacticalOrder@@QAEXJVvector_3d@@@Z (TacticalOrder::setWayPoint)
  void setWayPoint(int32_t index, vector_3d point);
  // MCX.EXE 2.99.7.2601 @ 0x006c5780 ?isMoveOrder@TacticalOrder@@QAEHXZ (TacticalOrder::isMoveOrder)
  int32_t isMoveOrder() const { return code == 2 || code == 3; }
  // MCX.EXE 2.99.7.2601 @ 0x006c57a0 ?isWayPathOrder@TacticalOrder@@QAEHXZ (TacticalOrder::isWayPathOrder)
  int32_t isWayPathOrder() const { return code == 6 || code == 7; }
  // MCX.EXE 2.99.7.2601 @ 0x00602ea0 ??0TacticalOrder@@QAE@AAV0@@Z (TacticalOrder::TacticalOrder, the copy): all
  // 0x138 bytes, as the default copy.
};

// A way path: the points a pilot was told to go through, in order (the original's MoveWayPath, read by
// setMoveWayPath: a count, then the points from +8).
struct MoveWayPath {
  int32_t numPoints = 0;                                   // +0x00
  int32_t field04 = 0;                                     // +0x04
  vector_3d points[TacticalOrder::MAX_WAYPOINTS]{};        // +0x08
};

// A pilot's movement (_MoveOrders, 0x1044 bytes at the pilot's +0xd90; the comments give the pilot's offsets).
struct _MoveOrders {
  float time = 0;                          // +0xd90
  uint8_t origin = 0;                      // +0xd94
  uint8_t pad_d95[3]{};
  int32_t speedType = 0;                   // +0xd98
  float speedVelocity = 0;                 // +0xd9c
  int8_t speedState = 0;                   // +0xda0
  int8_t speedThrottle = 0;                // +0xda1
  uint8_t pad_da2[2]{};
  int32_t goalType = 0;                    // +0xda4 -1 none, 0 a place, else the goal object's part id
  GameObject* goalObject = nullptr;        // +0xda8
  vector_3d goalObjectPosition{};          // +0xdac
  vector_3d goalLocation{};                // +0xdb8
  float fielddc4 = 0;                      // +0xdc4 (calcMovePath: when the path is next looked at)
  int32_t fielddc8 = 0;                    // +0xdc8
  vector_3d wayPath[TacticalOrder::MAX_WAYPOINTS]{};  // +0xdcc
  int8_t numWayPts = 0;                    // +0xe80
  int8_t curWayPt = 0;                     // +0xe81
  int8_t curWayDir = 0;                    // +0xe82
  int8_t pathType = 0;                     // +0xe83 0 none, 1 a short path, 2 a long-range route
  vector_3d originalGlobalGoal[2]{};       // +0xe84 [1] (+0xe90) the long route's last goal
  vector_3d globalGoalLocation{};          // +0xe9c the way point the path ends at
  GlobalPathStep globalPath[MAX_GLOBAL_PATH_STEPS]{};  // +0xea8
  int8_t numGlobalSteps = 0;               // +0x1da8
  int8_t curGlobalStep = 0;                // +0x1da9
  uint8_t pad_1daa[2]{};
  MovePath* path[2] = {};                  // +0x1dac the path followed, and the next one
  float timeOfLastStep = 0;                // +0x1db4
  int32_t moveState = 0;                   // +0x1db8
  int32_t moveStateGoal = 0;               // +0x1dbc
  int32_t field1dc0 = 0;                   // +0x1dc0
  float yieldTime = 0;                     // +0x1dc4 > -1: yielding (its path held) until then
  int32_t yieldState = 0;                  // +0x1dc8
  float waitForPointTime = 0;              // +0x1dcc
  int32_t run = 0;                         // +0x1dd0

  // MCX.EXE 2.99.7.2601 @ 0x006a2160 ?init@_MoveOrders@@QAEXXZ (_MoveOrders::init)
  void init();
};

// Warrior.cpp's parts 2 and 3 (the orders, the alarms, the brain, the radio), MC1-72's GlobalMap and the vehicles'
// long-way slot, until they are ported: hooks. Unset, each does nothing and answers 0 (docs/pilots.md lists them).
struct WarriorHooks {
  // MechWarrior's enableTacOrderQueue (0x006a25a0), clearAlarm (0x006a7440), calcRank (0x006ab190) and
  // _AttackOrders::init (0x006a2250, on the pilot's +0x1dd4).
  void (*enableTacOrderQueue)(MechWarrior* pilot) = nullptr;
  void (*clearAlarm)(MechWarrior* pilot, int32_t alarm) = nullptr;
  void (*calcRank)(MechWarrior* pilot) = nullptr;
  void (*initAttackOrders)(MechWarrior* pilot) = nullptr;
  // orderPowerUp(0, 2) (0x006a9610), clearCurTacOrder(set, mode) (0x006a66e0), handleAlarm(alarm, cause)
  // (0x006a7310), triggerAlarm(alarm, cause) (0x006a72c0) and getLastTarget (0x006a3180).
  void (*orderPowerUp)(MechWarrior* pilot) = nullptr;
  void (*clearCurTacOrder)(MechWarrior* pilot, int32_t set, int32_t mode) = nullptr;
  void (*handleAlarm)(MechWarrior* pilot, int32_t alarm, int32_t cause) = nullptr;
  void (*triggerAlarm)(MechWarrior* pilot, int32_t alarm, int32_t cause) = nullptr;
  GameObject* (*getLastTarget)(MechWarrior* pilot) = nullptr;
  // peekQueuedTacOrder(order) (0x006a27f0): 0 when there is one (copied into order).
  int32_t (*peekQueuedTacOrder)(MechWarrior* pilot, TacticalOrder* order) = nullptr;
  // setAlarmTacOrder(order, priority) (0x006a7160), radioMessage(message, propagate) (0x006a2280).
  void (*setAlarmTacOrder)(MechWarrior* pilot, const TacticalOrder* order, int32_t priority) = nullptr;
  void (*radioMessage)(MechWarrior* pilot, int32_t message, int32_t propagate) = nullptr;

  // Swapped by MC1-72 (docs/pilots.md, "Swapped by MC1-72"):
  // GlobalMap::calcPath(startArea, goalArea, path) (0x006bfef0) on GlobalMoveMap: the route's steps, 0 none, -1 not
  // found.
  int32_t (*globalCalcPath)(int32_t startArea, int32_t goalArea, GlobalPathStep* path) = nullptr;
  // GlobalMap::getDoorWorldPos(row, col, cell) (0x006bf830; the pilot passes -1, -1): a door cell's world point.
  vector_3d (*globalDoorWorldPos)(int32_t row, int32_t col, int32_t* cell) = nullptr;
  // An area's closed flag (GlobalMapArea +0x19) and type (+0x08), a door's open flag (GlobalMapDoor +0x07).
  int32_t (*areaClosed)(int32_t area) = nullptr;
  int32_t (*areaType)(int32_t area) = nullptr;
  int32_t (*doorOpen)(int32_t door) = nullptr;
  // The vehicle's long-way path (Mover's vtable +0x280: the mech's and vehicle's own, after MC1-72): the steps
  // found from start through area by door toward wayPoint, or 0 or less.
  int32_t (*calcGlobalStepPath)(Mover* vehicle, MovePath* path, vector_3d start, int32_t area, int32_t door,
                                vector_3d wayPoint, vector_3d* goal, int32_t* goalCell, uint32_t params) = nullptr;
};
extern WarriorHooks warriorHooks;

// The movement errors calcMovePath answers (and puts in LastMoveCalcErr): docs/pilots.md, "calcMovePath".
constexpr int32_t NUM_ALARMS = 0x11;

// A unit's pilot (MechWarrior, 0x1e5c bytes; made beside its block in systemHeap).
class MechWarrior {
 public:
  char* name = nullptr;                    // +0x000 (systemHeap)
  char* callsign = nullptr;                // +0x004
  char* photo = nullptr;                   // +0x008 its picture's file
  char* videoName = nullptr;               // +0x00c
  char* audioName = nullptr;               // +0x010
  char* brainName = nullptr;               // +0x014
  int32_t field18 = 0;                     // +0x018
  int32_t paintScheme = 0;                 // +0x01c
  int8_t rank = 0;                         // +0x020
  int8_t skills[4] = {};                   // +0x021 piloting, jumping, sensors, gunnery
  int8_t professionalism = 0;              // +0x025
  int8_t professionalismModifier = 0;      // +0x026
  int8_t decorum = 0;                      // +0x027
  int8_t decorumModifier = 0;              // +0x028
  int8_t aggressiveness = 0;               // +0x029
  int8_t courage = 0;                      // +0x02a
  int8_t baseCourage = 0;                  // +0x02b
  float wounds = 0;                        // +0x02c
  int32_t field30 = 0;                     // +0x030
  int32_t field34 = 0;                     // +0x034
  int32_t escapesThruEjection = 0;         // +0x038
  int32_t field3c = 0;                     // +0x03c
  float field40 = 0;                       // +0x040
  int32_t field44 = 0;                     // +0x044
  int32_t field48 = 0;                     // +0x048
  float field4c = 0;                       // +0x04c
  int32_t field50 = 0;                     // +0x050
  int32_t field54 = 0;                     // +0x054
  int32_t field58 = 0;                     // +0x058
  int32_t notMineYet = 0;                  // +0x05c
  Team* team = nullptr;                    // +0x060
  Mover* vehicle = nullptr;                // +0x064
  int8_t alignment = 0;                    // +0x068 its team's
  uint8_t field69[3]{};                    // +0x069
  uint8_t field6c[0x7c]{};                 // +0x06c
  uint8_t fielde8[0xc]{};                  // +0x0e8
  float skillRank[4] = {};                 // +0x0f4
  float skillPoints[4] = {};               // +0x104
  int8_t originalSkills[4] = {};           // +0x114
  int8_t latestSkills[4] = {};             // +0x118
  int32_t descIndex = 0;                   // +0x11c
  int32_t nameIndex = 0;                   // +0x120
  float field124 = 0;                      // +0x124
  uint8_t field128[0x190]{};               // +0x128
  int32_t field2b8 = 0;                    // +0x2b8
  float attackRadius = 0;                  // +0x2bc
  uint8_t field2c0[0xc8]{};                // +0x2c0
  uint32_t brain = 0;                      // +0x388 its ABLModule (an ABL address)
  uint8_t field38c[0x44]{};                // +0x38c
  float field3d0 = 0;                      // +0x3d0
  float field3d4 = 0;                      // +0x3d4
  float field3d8 = 0;                      // +0x3d8
  uint8_t field3dc[0x80]{};                // +0x3dc
  int32_t field45c = 0;                    // +0x45c
  int32_t field460 = 0;                    // +0x460
  int32_t field464 = 0;                    // +0x464
  int32_t field468 = 0;                    // +0x468
  TacticalOrder tacOrder[3];               // +0x46c
  TacticalOrder lastTacOrder;              // +0x814
  TacticalOrder curTacOrder;               // +0x94c
  uint8_t fielda84[0x2ec]{};               // +0xa84
  int32_t fieldd70 = 0;                    // +0xd70
  int32_t fieldd74 = 0;                    // +0xd74
  int32_t fieldd78 = 0;                    // +0xd78
  int32_t fieldd7c = 0;                    // +0xd7c
  uint8_t fieldd80[4]{};                   // +0xd80
  int32_t fieldd84 = 0;                    // +0xd84
  int32_t fieldd88 = 0;                    // +0xd88
  int32_t fieldd8c = 0;                    // +0xd8c
  _MoveOrders moveOrders;                  // +0xd90
  uint8_t attackOrders[0x28]{};            // +0x1dd4 (_AttackOrders: part 2's)
  int32_t field1dfc = 0;                   // +0x1dfc
  int32_t field1e00 = 0;                   // +0x1e00
  float field1e04 = 0;                     // +0x1e04
  float field1e08 = 0;                     // +0x1e08
  int32_t field1e0c = 0;                   // +0x1e0c
  int32_t field1e10 = 0;                   // +0x1e10
  float field1e14 = 0;                     // +0x1e14 (Mover::calcMoveGoal: the range it keeps)
  float field1e18 = 0;                     // +0x1e18
  int32_t field1e1c = 0;                   // +0x1e1c
  int32_t field1e20 = 0;                   // +0x1e20
  int32_t field1e24 = 0;                   // +0x1e24
  int32_t field1e28 = 0;                   // +0x1e28
  float field1e2c = 0;                     // +0x1e2c
  int32_t field1e30 = 0;                   // +0x1e30
  int32_t field1e34 = 0;                   // +0x1e34
  int32_t field1e38 = 0;                   // +0x1e38
  uint8_t field1e3c[4]{};                  // +0x1e3c ([0] cleared when its unit changes sides)
  _PathQueueRec* pathRequest = nullptr;    // +0x1e40 its waiting path request (MovePathManager's)
  int32_t debugFlag = 0;                   // +0x1e44
  int32_t field1e48 = 0;                   // +0x1e48
  Radio* radio = nullptr;                  // +0x1e4c
  uint8_t oldPilot = 0;                    // +0x1e50
  uint8_t field1e51[3]{};                  // +0x1e51
  int32_t field1e54 = 0;                   // +0x1e54
  int32_t field1e58 = 0;                   // +0x1e58

  static int32_t numWarriors;   // 0x007f04e4
  static SortList* sortList;    // 0x007f04ec

  // MCX.EXE 2.99.7.2601 @ 0x006a17d0 ??2MechWarrior@@SAPAXI@Z (MechWarrior::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006a17f0 ??3MechWarrior@@SAXPAX@Z (MechWarrior::operator delete)
  static void operator delete(void* p) noexcept;

  void lobotomy();
  void init();
  int32_t init(FitIniFile* file);
  void destroy();

  MoverGroup* getGroup();
  Mover* getPoint();
  int32_t onHomeTeam();
  int32_t underHomeCommand();
  void setTeam(Team* newTeam);
  void setVehicle(GameObject* newVehicle);
  int32_t getVehicleStatus();
  // MCX.EXE 2.99.7.2601 @ 0x006a36d0 ?getVehicle@MechWarrior@@QAEPAVMover@@XZ (MechWarrior::getVehicle)
  Mover* getVehicle() { return vehicle; }
  int32_t isJumping(vector_3d* jumpGoal);

  void clearMoveOrders();
  int32_t setMoveGoal(int32_t type, vector_3d* location, GameObject* object);
  void pausePath();
  void resumePath();
  void rethinkPath(uint32_t strategy);
  float getMoveDistanceLeft();
  MovePath* getMovePath();
  void setMoveWayPath(MoveWayPath* wayPath, int32_t patrol);
  void addMoveWayPoint(vector_3d wayPoint, int32_t patrol);
  void setMoveGlobalPath(GlobalPathStep* globalPath, int32_t numSteps);
  void requestMovePath(int32_t selectionIndex, uint32_t moveParams, int32_t initPos);
  int32_t calcMovePath(int32_t selectionIndex, uint32_t moveParams, int32_t initPos);
  int32_t getNextWayPoint(vector_3d& wayPoint, int32_t unused);
  vector_3d calcWithdrawGoal(float withdrawRange);
  int32_t movingOverBlownBridge();
  void setMoveSpeedType(int32_t type);
  void setMoveSpeedVelocity(float velocity);

  // triggerAlarm (0x006a72c0, part 2's): through warriorHooks until then.
  void triggerAlarm(int32_t alarm, int32_t cause);
};

// Every pilot in the mission (MechWarriorManager, 8 bytes).
class MechWarriorManager {
 public:
  int32_t numWarriors = 0;              // +0x0
  uint32_t* warriorBlocks = nullptr;    // +0x4 its list (systemHeap, the original's 4-byte entries): each pilot's block
  MechWarrior** warriorList = nullptr;  // the port's: the pilots themselves

  ~MechWarriorManager() { delete[] warriorList; }
  void init(int32_t count);
  void destroy();
  void set(int32_t index, MechWarrior* warrior);
  // MCX.EXE 2.99.7.2601 @ 0x006ab680 ?get@MechWarriorManager@@QAEPAVMechWarrior@@J@Z (MechWarriorManager::get)
  // FIX (A): an index outside the list answers none (the original read past it).
  MechWarrior* get(int32_t index) { return index >= 0 && index < numWarriors ? warriorList[index] : nullptr; }
};

// From a crossable start, that point with the ground's height. Otherwise it walks half-cell steps (from from toward
// to, or from to back toward from when reverse) through uncrossable cells and returns one step past the first
// crossable one, stopping once the walk covers the from-to distance; from when the two are the same point.
// docs/pilots.md, "vectorOffset".
vector_3d vectorOffset(vector_3d from, vector_3d to, int32_t reverse);

extern int32_t LastMoveCalcErr;                // 0x007f04f0
extern float MoveMarginOfError;                // 0x00790e38 (10.0)
extern float MovementUpdateFrequency;          // 0x007932bc (5.0)
extern int32_t GroupMoveTrailLenMultiplier;    // 0x007932fc (0)
extern int32_t GroupMoveTrailLenDivisor;       // 0x00793300 (1)
extern float DefaultAttackRadius;              // 0x0079330c (275.0)
extern int32_t InitWayPath;                    // 0x00793310 (1)
extern const char* const SkillsTable[4];       // 0x00793248

// A unit's pilot's path (getMovePath). FIX (A): no pilot, no path (the original calls through null).
inline MovePath* movePathOf(MechWarrior* pilot) { return pilot != nullptr ? pilot->getMovePath() : nullptr; }
