#pragma once
// mission\Scenario: the original's L:\mcx\mission\Scenario.cpp, the global scenario at 0x00809404. docs/scenario.md.
#include <cstdint>


class MechWarrior;
class GameObject;
class aObject;

// An objective (0x70 bytes); its status holds 0xffffd8f1 while the slot is free (0x738046).
struct ScenarioObjective {
  char name[0x50];     // +0x00 (setupBonus's text)
  uint32_t type;       // +0x50
  float timer;         // +0x54 seconds, 0 for none
  uint32_t status;     // +0x58
  float x, y, z;       // +0x5c, +0x60, +0x64
  int32_t resource;    // +0x68 resource points
  int32_t field6c;     // +0x6c
};
static_assert(sizeof(ScenarioObjective) == 0x70, "ScenarioObjective");

// An area (0x10 bytes): its flag (+0xc) 0 for a circle, 1 for a box.
struct ScenarioArea {
  float x, y, z;       // +0x00, +0x04, +0x08
  uint8_t shape;       // +0x0c
  uint8_t pad[3];
};
static_assert(sizeof(ScenarioArea) == 0x10, "ScenarioArea");

constexpr uint32_t SCENARIO_FREE_OBJECTIVE = 0xffffd8f1;
constexpr int32_t SCENARIO_BAD_INDEX = int32_t(0xfaaf000c);
constexpr int32_t SCENARIO_MAX_OBJECTIVES = 9;

// What Scenario reads of the world that isn't ported: the network game (MPlayer, 0x007a9e2c) and the clock.
struct ScenarioHooks {
  // +0x218, +0x214
  MechWarrior** (*warriors)(int32_t* count) = nullptr;
  uint32_t (*timeGetTime)() = nullptr;            // __imp__timeGetTime (0x0077a304)
  int32_t (*mpHeld)() = nullptr;                  // MPlayer's +0x3d0
  uint32_t (*mpResult)() = nullptr;               // MPlayer's +0x3d4
  void (*processReceiveList)() = nullptr;         // MultiPlayer::processReceiveList (0x006065e0)
  void (*updateClients)() = nullptr;              // MultiPlayer::updateClients (0x00608510)
  void (*sendEndScenario)(uint32_t code, int32_t result) = nullptr;  // MultiPlayer::sendEndScenario (0x00607150)
};
extern ScenarioHooks scenarioHooks;

extern float minFrameLength;          // 0x007a1c28
extern uint32_t MissionStartTime;     // 0x008093f0
extern float runningTime;             // 0x008093f4
extern int32_t collisionSwitch;       // 0x007a1c34
extern int32_t maxDeployTonnage;      // 0x008080ac
extern int32_t curDeployTonnage;      // 0x008080a8
extern int32_t tonnageDivisor;        // 0x007a1c48
extern int32_t resourcesPerTonDivided;  // 0x007a1c4c
extern void* thisInstance;            // 0x007aaedc

// The fields the functions below and the interface read, each with the original's offset.
class Scenario {
 public:
  uint32_t module = 0;                 // +0x1b4 the mission's ABL module
  uint32_t moduleParams = 0;           // +0x1b8 its parameters
  uint32_t multiplayHandler = 0;       // +0x1bc the function that answers a network message
  int32_t numWarriors = 0;             // +0x214
  MechWarrior** warriors = nullptr;    // +0x218 (read from index 1)
  int32_t numAreas = 0;                // +0x230
  ScenarioArea* areas = nullptr;       // +0x234
  int32_t numObjectives = 0;           // +0x240
  ScenarioObjective* objectives = nullptr;  // +0x248
  uint8_t musicTune = 0;               // +0x25c
  uint8_t* sensorShapes[5] = {};       // +0x260
  uint8_t alwaysRevealed = 0;          // +0x288
  uint8_t godMode = 0;                 // +0x289
  int32_t timeLimit = 0;               // +0x290 seconds
  int32_t timeWarningA = 0;            // +0x294
  int32_t timeWarningB = 0;            // +0x298
  int32_t noise = 0;                   // +0x29c
  int32_t noiseOdds = 0;               // +0x2a0
  int32_t turnsA = 0;                  // +0x2a4
  int32_t turnsB = 0;                  // +0x2a8

  // MCX.EXE 2.99.7.2601 @ 0x0072fa10 ?update@Scenario@@QAEJXZ (Scenario::update)
  int32_t update();
  // MCX.EXE 2.99.7.2601 @ 0x0072fc30 ?render@Scenario@@QAEJPAVaObject@@@Z (Scenario::render)
  int32_t render(aObject* window);
  // MCX.EXE 2.99.7.2601 @ 0x007368b0 ?run@Scenario@@QAEJXZ (Scenario::run)
  int32_t run();
  // MCX.EXE 2.99.7.2601 @ 0x00737c60 ?objectInArea@Scenario@@QAEHPAVGameObject@@J@Z (Scenario::objectInArea)
  int32_t objectInArea(GameObject* object, int32_t area);
  // MCX.EXE 2.99.7.2601 @ 0x00737d60 ?startObjectiveTimers@Scenario@@QAEXXZ (Scenario::startObjectiveTimers)
  void startObjectiveTimers();
  // MCX.EXE 2.99.7.2601 @ 0x00737dc0 ?setObjectiveTimer@Scenario@@QAEJJM@Z (Scenario::setObjectiveTimer)
  int32_t setObjectiveTimer(int32_t objective, float milliseconds);
  // MCX.EXE 2.99.7.2601 @ 0x00737e20 ?checkObjectiveTimer@Scenario@@QAEMJ@Z (Scenario::checkObjectiveTimer)
  float checkObjectiveTimer(int32_t objective);
  // MCX.EXE 2.99.7.2601 @ 0x00737eb0 ?setObjectiveStatus@Scenario@@QAEJJK@Z (Scenario::setObjectiveStatus)
  int32_t setObjectiveStatus(int32_t objective, uint32_t status);
  // MCX.EXE 2.99.7.2601 @ 0x00737ef0 ?checkObjectiveStatus@Scenario@@QAEKJ@Z (Scenario::checkObjectiveStatus)
  uint32_t checkObjectiveStatus(int32_t objective);
  // MCX.EXE 2.99.7.2601 @ 0x00737f30 ?setObjectiveType@Scenario@@QAEJJK@Z (Scenario::setObjectiveType)
  int32_t setObjectiveType(int32_t objective, uint32_t type);
  // MCX.EXE 2.99.7.2601 @ 0x00737f70 ?checkObjectiveType@Scenario@@QAEKJ@Z (Scenario::checkObjectiveType)
  uint32_t checkObjectiveType(int32_t objective);
  // MCX.EXE 2.99.7.2601 @ 0x00737fb0 ?setObjectivePos@Scenario@@QAEXJMMM@Z (Scenario::setObjectivePos)
  void setObjectivePos(int32_t objective, float x, float y, float z);
  // MCX.EXE 2.99.7.2601 @ 0x00737ff0 ?getResourcePoints@Scenario@@QAEJXZ (Scenario::getResourcePoints)
  int32_t getResourcePoints();
  // MCX.EXE 2.99.7.2601 @ 0x00738030 ?setupBonus@Scenario@@QAEXXZ (Scenario::setupBonus)
  void setupBonus();
  // MCX.EXE 2.99.7.2601 @ 0x00738100 ?handleMultiplayMessage@Scenario@@QAEXJJ@Z (Scenario::handleMultiplayMessage)
  void handleMultiplayMessage(int32_t code, int32_t param);
  // MCX.EXE 2.99.7.2601 @ 0x00738150 ?checkAnyoneInCombat@Scenario@@QAEXXZ (Scenario::checkAnyoneInCombat)
  void checkAnyoneInCombat();
};
