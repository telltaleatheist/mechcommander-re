// Scenario::init's probe (tests/differential/test_scninit.py, MC1-186): the sections run on a Scenario, with
// UpdateDisplay and the static noise stood in for by state (an aSystem with no movie and the mouse section taken;
// useSound 0), and every global they write in the original's layout.
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Object/artlry.h"
#include "Object/cmponent.h"
#include "Object/elemntl.h"
#include "Object/fire.h"
#include "Object/gameobj.h"
#include "Object/gvehicl.h"
#include "Object/mech.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/smokmgr.h"
#include "Object/warrior.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "abl/ablgame.h"
#include "abl/ablgen.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "mission/scenario.h"

#define PROBE extern "C" __attribute__((visibility("default")))

namespace {
struct Global {
  uint32_t address;
  void* where;
  uint32_t size;
};
#define G(name, addr) {addr, &name, sizeof name}
const Global globals[] = {
    G(TacOrderQueuePos, 0x007f04f4), G(NumCameraDrones, 0x007dd018), G(events.turn, 0x007f09c0),
    G(createdPartRoster, 0x00808ca8), G(currentCreatorPart, 0x00809438), G(MaxVisualRadius, 0x008093fc),
    G(WeaponRange, 0x00791888), G(DefaultAttackRange, 0x00791894), G(visualRangeTable, 0x008087c0),
    G(forceAlways, 0x00809f6c), G(drawRevealedTacMap, 0x00809424), G(footPrints, 0x007a1c44),
    G(tonnageDivisor, 0x007a1c48), G(resourcesPerTonDivided, 0x007a1c4c), G(globalPlayerSkills, 0x00808fd0),
    G(globalEnemySkills, 0x00808c9c), G(globalPlayerWeapons, 0x00808c90), G(globalEnemyWeapons, 0x00808fc8),
    G(globalSalvageModifier, 0x008093e4), G(WarpFactor, 0x007a9e30), G(MechClassWeights, 0x00790d80),
    G(DefaultMechJumpCost, 0x00790e54), G(DefaultMechCrashAvoidSelf, 0x00790e40),
    G(DefaultMechCrashAvoidPath, 0x00790e44), G(DefaultMechCrashBlockSelf, 0x00790e48),
    G(DefaultMechCrashBlockPath, 0x00790e4c), G(DefaultMechCrashYieldTime, 0x00790e50),
    G(MechPilotCheckConditions, 0x00790e2c), G(MechPilotCheckTerrainEffect, 0x007de54c),
    G(AttackerMoveModifier, 0x00790d30), G(MechHitLocationTable, 0x00790d94), G(TargetMoveModifierTable, 0x00790d58),
    G(CriticalHitTable, 0x00790d54), G(MechTransferHitTable, 0x00790e18), G(MechSalvageChance, 0x00790e3c),
    G(mechCollisionThreshold, 0x007de64c), G(objectCollisionThreshold, 0x007de650),
    G(tonnageCollisionThreshold, 0x007de654), G(treeDeflection, 0x007de658), G(mechPivotAngle, 0x007de65c),
    G(mechPivotThrottle, 0x007de660), G(GroundVehicleAttackerMoveModifier, 0x0078fd50),
    G(GroundVehicleCriticalHitTable, 0x0078fd60), G(gvCollisionThreshold, 0x007de508),
    G(gvObjectCollisionThreshold, 0x007de50c), G(gvTonnageCollisionThreshold, 0x007de510),
    G(gvTreeDeflection, 0x007de514), G(DefaultGroundVehicleCrashAvoidSelf, 0x007903ec),
    G(DefaultGroundVehicleCrashAvoidPath, 0x007903f0), G(DefaultGroundVehicleCrashBlockSelf, 0x007903f4),
    G(DefaultGroundVehicleCrashBlockPath, 0x007903f8), G(DefaultGroundVehicleCrashYieldTime, 0x007903fc),
    G(gvSweepTime, 0x007de518), G(gvWalkSpeed, 0x007de51c), G(gvHillSpeedFactor, 0x007de520),
    G(ElementalTargetNoJumpDistance, 0x0078f100), G(elmDamageOnImpact, 0x007dd0c8), G(MineDamage, 0x00808fd8),
    G(MineSplashDamage, 0x00808c8c), G(MineSplashRange, 0x00808bc0), G(MineExplosion, 0x00808c98),
    G(MineLayThrottle, 0x00808ca4), G(MineSweepThrottle, 0x00808fdc), G(MineWaitTime, 0x008093e0),
    G(totalSmokeSpheres, 0x00809428), G(totalSmokeShapeSize, 0x0080942c), G(maxFiresBurning, 0x007dd0d0),
    G(maxFireBurnTime, 0x0078f334), G(GameDifficulty, 0x007a5510),
};
#undef G
Scenario* siScenario = nullptr;
ScenarioInitState* siState = nullptr;
SoundSystem* siSound = nullptr;
aSystem* siApplication = nullptr;
}  // namespace

PROBE int32_t probe_si_count() { return int32_t(sizeof globals / sizeof globals[0]); }
PROBE void probe_si_table(uint32_t* addresses, uint32_t* sizes) {
  for (size_t i = 0; i < sizeof globals / sizeof globals[0]; i++) addresses[i] = globals[i].address, sizes[i] = globals[i].size;
}
// Every global's bytes, in the table's order (set: written from bytes instead).
PROBE uint32_t probe_si_globals(uint8_t* bytes, int32_t set) {
  uint32_t n = 0;
  for (const Global& g : globals) {
    if (set != 0) std::memcpy(g.where, bytes + n, g.size);
    else std::memcpy(bytes + n, g.where, g.size);
    n += g.size;
  }
  return n;
}

// The paths the sections read with; the stand-ins' state; a fresh Scenario.
PROBE void probe_si_setup(const char* shapes, const char* objects, const char* missions) {
  std::strcpy(shapesPath, shapes);
  std::strcpy(objectPath, objects);
  std::strcpy(missionPath, missions);
  if (siSound == nullptr) siSound = new SoundSystem;
  if (siApplication == nullptr) siApplication = new aSystem;
  delete siScenario;
  siScenario = new Scenario;
}

// connectShape, waypointMarkers, MasterComponentList: read (out) or set (set != 0, from out).
PROBE void probe_si_pointers(int32_t set, uint8_t** out) {
  if (set != 0) {
    connectShape = out[0], waypointMarkers = out[1];
    MasterComponentList = reinterpret_cast<MasterComponent*>(out[2]);
    return;
  }
  out[0] = connectShape, out[1] = waypointMarkers, out[2] = reinterpret_cast<uint8_t*>(MasterComponentList);
}

// Section A (section 0; ABL's heaps from address on) or B (1), as Scenario::init runs them.
PROBE void probe_si_run(uint32_t ablAddress, int32_t section) {
  SoundSystem* const sound = soundSystem;
  aSystem* const app = application;
  const int32_t useBefore = useSound, critBefore = shell.inMouseCritSec;
  soundSystem = siSound, application = siApplication, useSound = 0, shell.inMouseCritSec = 1;
  if (section == 0) {
    HeapManager::nextHeapAddress = ablAddress;
    siState = new ScenarioInitState;
    siScenario->initPrelude();
  } else {
    siScenario->initGameSystem(*siState);
  }
  soundSystem = sound, application = app, useSound = useBefore, shell.inMouseCritSec = critBefore;
}

// The open GameSys.fit closed and deleted, its name freed, then ABLi_close (what the original's later sections and its destroy do).
PROBE void probe_si_end() {
  if (siState != nullptr && siState->gameSys != nullptr) {
    siState->gameSys->close();
    delete siState->gameSys;
    siState->gameSys = nullptr;
  }
  delete siState;
  siState = nullptr;
  ABLi_close();
}

// The Scenario's words: +0x238, +0x278, +0x27c, +0x280, +0x284, +0x288 and +0x289 (bytes), whether +0x23c is set;
// then its queue: head == tail, the list's id (8 bytes), whether next, head and tail are set, blockNumber.
PROBE void probe_si_fields(uint32_t* out, uint8_t* id) {
  Scenario* const s = siScenario;
  out[0] = uint32_t(s->field238);
  std::memcpy(&out[1], &s->sightRange, 4);
  std::memcpy(&out[2], &s->field27c, 4);
  std::memcpy(&out[3], &s->maxWeaponRange, 4);
  std::memcpy(&out[4], &s->baseSensorRange, 4);
  out[5] = s->alwaysRevealed, out[6] = s->godMode;
  ObjectQueue* const q = s->scenarioObjectList;
  out[7] = q != nullptr;
  if (q == nullptr) return;
  out[8] = q->head == q->tail;
  ObjectQueueNode* const n = q->head;
  out[9] = n != nullptr;
  if (n == nullptr) return;
  std::memcpy(id, n->id, 8);
  out[10] = n->next != nullptr, out[11] = n->head != nullptr, out[12] = n->tail != nullptr;
  out[13] = uint32_t(n->blockNumber);
}

// GameDifficulty and the weapons' percentages (applyDifficultyWeapon's), for any test's shots.
PROBE void probe_difficulty(int32_t level, const int32_t* player, const int32_t* enemy) {
  GameDifficulty = level;
  globalPlayerWeapons[0] = player[0], globalPlayerWeapons[1] = player[1];
  globalEnemyWeapons[0] = enemy[0], globalEnemyWeapons[1] = enemy[1];
}
