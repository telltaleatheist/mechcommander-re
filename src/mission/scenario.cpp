// mission\Scenario (scenario.h).
#include "mission/scenario.h"

#include <cmath>
#include <cstdio>

#include "Camera/camlist.h"
#include "Engine/crater.h"
#include "Lib/aError.h"
#include "Object/collsn.h"
#include "Object/contact.h"
#include "Object/gameobj.h"
#include "Object/objque.h"
#include "Object/team.h"
#include "Object/train.h"
#include "Object/warrior.h"
#include "Object/wchunk.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "abl/ablgen.h"
#include "ai/move.h"
#include "crt/ftol.h"
#include "crt/x87cmp.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/events.h"
#include "main.h"
#include "sprite/mactor.h"
#include "sprite/sprtmgr.h"

ScenarioHooks scenarioHooks;

float minFrameLength = 0.25f;
uint32_t MissionStartTime = 0;
float runningTime = 0.0f;
int32_t collisionSwitch = 1;
int32_t maxDeployTonnage = 0;
int32_t curDeployTonnage = 0;
int32_t tonnageDivisor = 5;
int32_t resourcesPerTonDivided = 200;
void* thisInstance = nullptr;

namespace {
constexpr int32_t TIMER_BASE = 0x49f1;

bool inRange(const Scenario* s, int32_t objective) { return objective >= 0 && objective < s->numObjectives; }
uint32_t gameClock() { return scenarioHooks.timeGetTime ? scenarioHooks.timeGetTime() : 0; }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0072fa10 ?update@Scenario@@QAEJXZ (Scenario::update)
int32_t Scenario::update() {
  if (x87BelowOrEqual(shell.frameLength, 0.0)) shell.frameLength = 0.05f;  // 0x72fa2e
  if (!x87BelowOrEqual(shell.frameLength, minFrameLength)) shell.frameLength = minFrameLength;  // 0x72fa50
  if (dynamicFrameTiming == 0) dynamicFrameTiming = 1;
  events.scenarioTime = float(double(events.scenarioTime) + double(shell.frameLength));  // 0x72fa84
  if (MissionStartTime != 0) {
    const uint32_t elapsed = gameClock() - MissionStartTime;
    runningTime = float(double(elapsed) * 0.001);  // 0x72faa5
  } else if (events.MPlayer != nullptr && !x87BelowOrEqual(events.scenarioTime, 10.0)) {  // 0x72fabb
    Fatal(MissionStartTime, " runningTime is not working...why? ", nullptr);
  }
  events.actualTime = events.MPlayer != nullptr ? runningTime : events.scenarioTime;  // 0x72fadf, 0x72faf3
  const int32_t limit = events.scenario->timeLimit;  // 0x72fafe
  if (limit > 0) {
    if (timeWarningA == 0 && x87Below(double(limit) - double(events.actualTime), 120.0)) {  // 0x72fb1c
      // FIX (A): no sound system, no sample (the original calls it through 0). docs/fixes.md.
      if (soundSystem) soundSystem->playBettySample(8);
      timeWarningA = 1;
    }
    if (timeWarningB == 0 && x87Below(double(events.scenario->timeLimit) - double(events.actualTime), 30.0)) {  // 0x72fb5a
      if (soundSystem) soundSystem->playBettySample(7);
      timeWarningB = 1;
    }
  }
  const int32_t turnNow = events.turn + 1;
  const int32_t turnsEnd = int32_t(uint32_t(turnsA) + uint32_t(turnsB));
  nextStep = 0;
  prevStep = 0;
  events.turn = turnNow;
  if (turnNow < turnsEnd) {  // 0x72fba7
    noise = 1;
    noiseOdds = (turnsEnd - turnNow) * 10;  // 0x72fbb6
    return 0;
  }
  noise = 0;
  noiseOdds = 0;
  if (startMusic != 0) {
    if (soundSystem) {
      soundSystem->stopStaticNoise();
      if (soundSystem) soundSystem->playDigitalMusic(events.scenario->musicTune, false);  // 0x72fbed re-reads, 0x72fc06
    }
    application->showCursor(1);
    startMusic = 0;
    MissionStartTime = gameClock();  // 0x72fc20
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0072fc30 ?render@Scenario@@QAEJPAVaObject@@@Z (Scenario::render)
int32_t Scenario::render(aObject* window) {
  // FIX (A): no camera list, nothing (the original calls through 0). docs/fixes.md.
  if (events.turn > 1 && cameraList) cameraList->renderView(window);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x007368b0 ?run@Scenario@@QAEJXZ (Scenario::run)
int32_t Scenario::run() {
  const bool network = events.MPlayer != nullptr;
  if (network && (scenarioHooks.mpHeld ? scenarioHooks.mpHeld() : 0) == 0) {  // 0x7368c0
    if (scenarioHooks.processReceiveList) scenarioHooks.processReceiveList();
    return 0;
  }
  if (events.gamePaused != 0) {  // 0x7368d2
    if (cameraList) cameraList->update();
    return int32_t(events.scenarioResult);
  }
  // FIX (A): a world global that isn't there is passed over (the original calls through 0). docs/fixes.md.
  update();
  if (cameraList) cameraList->update();
  if (land) land->update();  // vtable +0x18
  if (craterManager) craterManager->update();
  if (PathManager) PathManager->update();
  if (trainManager) trainManager->UpdateTrains();
  if (objectList) objectList->update();
  if (clanTeam) clanTeam->updateSensors();  // vtable +0x20
  if (alliedTeam) alliedTeam->updateSensors();
  if (innerSphereTeam) innerSphereTeam->updateSensors();
  if (potentialContactManager) potentialContactManager->updateStatus();
  if (collisionSwitch != 0 && collisionSystem) collisionSystem->checkObjects();
  if (events.turn <= 1) startObjectiveTimers();  // 0x73696e
  ABLModule* mission = ABLModule::at(module);
  if (network) {
    CurMultiplayCode = 0;
    CurMultiplayParam = 0;
    mission->execute(moduleParams);  // 0x6224d0
    CurMultiplayCode = 0;
    CurMultiplayParam = 0;
    const bool server = weaponChunkHooks.isServer && weaponChunkHooks.isServer() != 0;  // 0x7369ba
    if (server) {
      const int32_t result = mission->returnVal;
      events.scenarioResult = uint32_t(result);
      if (result != 0 && scenarioHooks.sendEndScenario) scenarioHooks.sendEndScenario(0, result);
    } else {
      events.scenarioResult = scenarioHooks.mpResult ? scenarioHooks.mpResult() : 0;
    }
    if (server && scenarioHooks.updateClients) scenarioHooks.updateClients();
    if (scenarioHooks.processReceiveList) scenarioHooks.processReceiveList();
  } else {
    mission->execute(moduleParams);
    events.scenarioResult = uint32_t(mission->returnVal);
  }
  return int32_t(events.scenarioResult);
}

// MCX.EXE 2.99.7.2601 @ 0x00737c60 ?objectInArea@Scenario@@QAEHPAVGameObject@@J@Z (Scenario::objectInArea)
int32_t Scenario::objectInArea(GameObject* object, int32_t area) {
  // FIX (A): no areas, a negative index or no object: not in it (the original reads before the array or through 0).
  if (areas == nullptr || area >= numAreas || area < 0 || object == nullptr) return 0;
  const ScenarioArea& a = areas[area];
  // FIX (A): 0x737cd9 and 0x737cfe read [ebp - 0x10], a stack slot nothing sets; here 0.
  const double r = 0.0;
  const vector_3d p = object->getPosition();  // vtable +0x6c
  if (a.shape == 0) {
    const double s0 = double(a.x) - double(p.x);
    const double s1 = double(a.y) - double(p.y);
    const double s2 = double(a.z) - double(p.z);
    const double distance = std::sqrt(s2 * s2 + s1 * s1 + s0 * s0);
    return x87Below(distance, r) ? 1 : 0;  // 0x737cd9
  }
  if (a.shape != 1) return 0;
  if (!x87Below(r + double(a.x), double(p.x))) return 0;      // 0x737d0c
  if (x87BelowOrEqual(double(p.y) + double(a.x), double(p.x))) return 0;  // 0x737d1b
  if (!x87Below(double(p.x) + double(a.y), double(p.y))) return 0;  // 0x737d2c
  if (x87BelowOrEqual(double(p.z) + double(a.y), double(p.y))) return 0;  // 0x737d3c
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00737d60 ?startObjectiveTimers@Scenario@@QAEXXZ (Scenario::startObjectiveTimers)
void Scenario::startObjectiveTimers() {
  for (int32_t i = 0; i < numObjectives; ++i) {
    const float timer = objectives[i].timer;  // +0x54
    if (!x87BelowOrEqual(timer, 0.0)) setObjectiveTimer(i, float(double(timer) * 1000.0));
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00737dc0 ?setObjectiveTimer@Scenario@@QAEJJM@Z (Scenario::setObjectiveTimer)
int32_t Scenario::setObjectiveTimer(int32_t objective, float milliseconds) {
  if (!inRange(this, objective)) return SCENARIO_BAD_INDEX;
  const int16_t id = int16_t(objective + TIMER_BASE);
  application->RemoveTimer(application, id);
  application->AddTimer(application, id, crt_ftol(double(milliseconds)), 0x1405, 0, 1);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00737e20 ?checkObjectiveTimer@Scenario@@QAEMJ@Z (Scenario::checkObjectiveTimer)
float Scenario::checkObjectiveTimer(int32_t objective) {
  if (!inRange(this, objective)) return 0.0f;
  aTimer* timer = application->timerManager->GetTimer(application, int16_t(objective + TIMER_BASE));
  uint32_t left = 0;
  if (timer) {
    const uint32_t due = timer->last + timer->interval;  // +0x04, +0x00
    left = uint32_t(crt_ftol(double(due) - double(events.scenarioTime) * 1000.0));
  }
  return float(double(left) * 0.001);
}

// MCX.EXE 2.99.7.2601 @ 0x00737eb0 ?setObjectiveStatus@Scenario@@QAEJJK@Z (Scenario::setObjectiveStatus)
int32_t Scenario::setObjectiveStatus(int32_t objective, uint32_t status) {
  if (!inRange(this, objective)) return SCENARIO_BAD_INDEX;
  objectives[objective].status = status;  // +0x58
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00737ef0 ?checkObjectiveStatus@Scenario@@QAEKJ@Z (Scenario::checkObjectiveStatus)
uint32_t Scenario::checkObjectiveStatus(int32_t objective) {
  if (!inRange(this, objective)) return 0x270f;
  return objectives[objective].status;
}

// MCX.EXE 2.99.7.2601 @ 0x00737f30 ?setObjectiveType@Scenario@@QAEJJK@Z (Scenario::setObjectiveType)
int32_t Scenario::setObjectiveType(int32_t objective, uint32_t type) {
  if (!inRange(this, objective)) return SCENARIO_BAD_INDEX;
  objectives[objective].type = type;  // +0x50
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00737f70 ?checkObjectiveType@Scenario@@QAEKJ@Z (Scenario::checkObjectiveType)
uint32_t Scenario::checkObjectiveType(int32_t objective) {
  if (!inRange(this, objective)) return 0x270f;
  return objectives[objective].type;
}

// MCX.EXE 2.99.7.2601 @ 0x00737fb0 ?setObjectivePos@Scenario@@QAEXJMMM@Z (Scenario::setObjectivePos)
void Scenario::setObjectivePos(int32_t objective, float x, float y, float z) {
  if (!inRange(this, objective)) return;
  ScenarioObjective& o = objectives[objective];
  o.x = x;  // +0x5c
  o.y = y;
  o.z = z;
}

// MCX.EXE 2.99.7.2601 @ 0x00737ff0 ?getResourcePoints@Scenario@@QAEJXZ (Scenario::getResourcePoints)
int32_t Scenario::getResourcePoints() {
  if (events.scenarioResult <= 3) return 0;  // 0x737ffb
  uint32_t points = 0;
  for (int32_t i = 0; i < SCENARIO_MAX_OBJECTIVES; ++i) {  // 0x738013
    const ScenarioObjective& o = objectives[i];
    if (o.status == 1 || events.mission->over != 0) points += uint32_t(o.resource);  // +0x58, +0x68, mission +0x44
  }
  return int32_t(points);
}

// MCX.EXE 2.99.7.2601 @ 0x00738030 ?setupBonus@Scenario@@QAEXXZ (Scenario::setupBonus)
void Scenario::setupBonus() {
  int32_t slot = 0;
  if (objectives[0].status != SCENARIO_FREE_OBJECTIVE) {  // 0x738046
    while (slot < SCENARIO_MAX_OBJECTIVES) {
      const uint32_t status = objectives[slot + 1].status;
      ++slot;
      if (status == SCENARIO_FREE_OBJECTIVE) break;
    }
  }
  Assert(slot < SCENARIO_MAX_OBJECTIVES, uint32_t(slot), " Too Many objectives in use ", nullptr);
  ScenarioObjective& bonus = objectives[slot];
  const int32_t tons = int32_t(uint32_t(maxDeployTonnage) - uint32_t(curDeployTonnage));
  const int32_t whole = tons / tonnageDivisor;  // 0x73809d
  bonus.status = 1;
  bonus.type = 3;
  bonus.resource = int32_t(uint32_t(whole) * uint32_t(resourcesPerTonDivided));  // 0x7380bd
  char format[0x100];
  format[0] = 0;
  cLoadString(thisInstance, 0x376, format, 0xfe);
  // FIX (A): the text is cut to the room left in the objectives' array (the original's sprintf runs on past it).
  const size_t room = size_t(SCENARIO_MAX_OBJECTIVES - slot) * sizeof(ScenarioObjective);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
  std::snprintf(bonus.name, room, format, int32_t(uint32_t(maxDeployTonnage) - uint32_t(curDeployTonnage)));
#pragma GCC diagnostic pop
}

// MCX.EXE 2.99.7.2601 @ 0x00738100 ?handleMultiplayMessage@Scenario@@QAEXJJ@Z (Scenario::handleMultiplayMessage)
void Scenario::handleMultiplayMessage(int32_t code, int32_t param) {
  if (multiplayHandler == 0) return;
  CurMultiplayCode = code;
  CurMultiplayParam = param;
  ABLModule::at(module)->execute(0, multiplayHandler, 0);  // 0x73812a
  CurMultiplayCode = 0;
  CurMultiplayParam = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00738150 ?checkAnyoneInCombat@Scenario@@QAEXXZ (Scenario::checkAnyoneInCombat)
void Scenario::checkAnyoneInCombat() {
  // FIX (A): no warriors array, none to look at (the original reads through it). Read from index 1 up to the count.
  for (int32_t i = 1; warriors != nullptr && i <= numWarriors; ++i) {  // 0x738177
    MechWarrior* pilot = warriors[i];
    if (pilot == nullptr || pilot->field34 != 0) continue;
    GameObject* target = pilot->getLastTarget();
    if (target == nullptr) continue;
    if (target->getAlignment() == int32_t(pilot->alignment)) continue;  // 0x738195
    if (target->getAlignment() == 0) continue;
    if (target->isDisabled() == 0) {  // vtable +0xb8
      inCombat = 1;
      return;
    }
  }
  inCombat = 0;
}
