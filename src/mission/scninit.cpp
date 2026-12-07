// Scenario::init (0x0072ff50..0x007367ae), the original's L:\mcx\mission\Scenario.cpp, in sections (docs/scenario.md,
// "Loading a mission").
#include <cstdlib>
#include <cstring>
#include <new>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/artlry.h"
#include "Object/cmponent.h"
#include "Object/elemntl.h"
#include "Object/fire.h"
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
#include "crt/x87.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "main.h"
#include "mission/scenario.h"
#include "network/multplyr.h"

char missionPath[80] = "data\\missions\\";

// MCX.EXE 2.99.7.2601 @ 0x0072ff50 ?init@Scenario@@QAEJPAD0@Z (Scenario::init)
int32_t Scenario::init(char* /*missionName*/, char* /*arg2*/) {
  ScenarioInitState state;
  initPrelude();
  initGameSystem(state);
  return 0;
}

// Scenario::init 0x0072ff50..0x0073031d.
void Scenario::initPrelude() {
  TacOrderQueuePos = 0;
  NumCameraDrones = 0;
  {
    FullPathFileName name;
    name.init(shapesPath, "connect", ".shp");
    File file;
    if (file.open(name, READ, 0x32) == 0) {
      connectShape = static_cast<uint8_t*>(std::malloc(file.fileSize()));
      if (connectShape != nullptr) file.read(connectShape, int32_t(file.fileSize()));
      file.close();
    }
  }
  {
    FullPathFileName name;
    name.init(shapesPath, "waypoints", ".shp");
    File file;
    if (file.open(name, READ, 0x32) == 0) {
      // FIX (A): docs/fixes.md (Scenario::initPrelude).
      ::operator delete(waypointMarkers);
      waypointMarkers = static_cast<uint8_t*>(::operator new(file.fileSize(), std::nothrow));
      if (waypointMarkers != nullptr) file.read(waypointMarkers, int32_t(file.fileSize()));
      file.close();
    }
  }
  ABLi_init(AblSymbolTableHeapSize, AblStackHeapSize, AblCodeHeapSize, AblRunTimeStackSize,
            AblMaxCodeBlockSize, AblMaxRegisteredModules, AblMaxStaticVariables,
            ABLDebuggerPrintCallback, 0, 0, 0);
  events.turn = 0;
  field238 = 0;
  ObjectQueue* queue = new (std::nothrow) ObjectQueue;
  if (queue != nullptr) {
    queue->tail = nullptr;
    queue->head = nullptr;
    ObjectQueueNode* list = queue->head;
    while (list != nullptr && !(*list == DEFAULT_LIST_ID)) list = list->next;
    if (list == nullptr) {
      list = new (std::nothrow) ObjectQueueNode(DEFAULT_LIST_ID);
      if (list != nullptr) queue->addList(list);
    }
    queue->tail = list;
    queue->head = queue->tail;
  }
  scenarioObjectList = queue;
  std::memset(createdPartRoster, 0, sizeof createdPartRoster);
  currentCreatorPart = 0;
  UpdateDisplay(0, 1, 100, 1, 0);
  soundSystem->playStaticNoise();
}

// Scenario::init 0x0073031d..0x00730bb3: GameSys.fit, left open in state for the later sections.
void Scenario::initGameSystem(ScenarioInitState& state) {
  state.gameSysName.init(missionPath, "gamesys", ".fit");
  FitIniFile* const f = new FitIniFile;
  state.gameSys = f;
  if (f == nullptr) Fatal(0xfaaf0001, " Game System File ");
  int32_t result = f->open(state.gameSysName, READ, 0x32);
  auto check = [&result](const char* message) { Assert(result == 0, uint32_t(result), message); };
  check(" Could not open GameSys.Fit file ");
  result = f->seekBlock("General");
  check(" Could not find General Block in GameSys ");
  result = f->readIdFloat("MaxVisualRange", sightRange);
  check(" Could not find MaxVisualRange in GameSys ");
  MaxVisualRadius = float(double(sightRange) * 1.4142);
  result = f->readIdFloat("FireVisualRange", field27c);
  check(" Could not find FireVisualRange in GameSys ");
  result = f->readIdFloat("MaxWeaponRange", maxWeaponRange);
  check(" Could not find MaxWeaponRange in GameSys ");
  result = f->readIdFloatArray("WeaponRange", WeaponRange, 3);
  check(" Could not find WeaponRange in GameSys ");
  result = f->readIdFloat("DefaultAttackRange", DefaultAttackRange);
  if (result != 0) DefaultAttackRange = 75.0f;
  result = f->readIdFloat("BaseSensorRange", baseSensorRange);
  check(" Could not find BaseSensorRange in GameSys ");
  result = f->readIdLongArray("VisualRangeTable", visualRangeTable, 0x100);
  check(" Could not find Visual Range Table ");
  UpdateDisplay(0, 1, 30, 1, 2);
  if (MasterComponentList == nullptr) {
    FullPathFileName name;
    name.init(objectPath, "compbas", ".csv");
    result = initMasterComponentListEXCEL(
        name, 0xff, x87Result(float(double(sightRange) / double(maxWeaponRange)), sightRange, maxWeaponRange),
        baseSensorRange);
    check(" Could not load compBas.csv ");
  }
  result = f->readIdUChar("AlwaysRevealed", alwaysRevealed);
  check(" Could not find AlwaysRevealed in GameSys ");
  result = f->readIdUChar("GodMode", godMode);
  if (result != 0) godMode = 0;
  result = f->readIdUChar("AlwaysDraw", forceAlways);
  if (result != 0) forceAlways = 0;
  uint8_t revealTacMap = 0;
  result = f->readIdUChar("RevealTacMap", revealTacMap);
  if (result != 0) revealTacMap = 0;
  drawRevealedTacMap = revealTacMap;
  result = f->readIdUChar("FootPrints", footPrints);
  if (result != 0) footPrints = 1;
  result = f->readIdLong("BonusTonnageDivisor", tonnageDivisor);
  check(" No Tonnage divisor in GameSys ");
  result = f->readIdLong("BonusPointsPerTon", resourcesPerTonDivided);
  check(" No Bonus points per Ton in GameSys ");
  InitDifficultySettings(f);
  result = loadMoverGameSystem(f, sightRange);
  check(" could not load Mover System in GameSys ");
  result = loadMultiplayerGameSystem(f);
  check(" could not load Multiplayer System in GameSys ");
  result = loadMechGameSystem(f);
  check(" could not load Mech System in GameSys ");
  if (GameDifficulty == 0) MechSalvageChance = globalSalvageModifier[0];
  else if (GameDifficulty == 2) MechSalvageChance = globalSalvageModifier[1];
  result = loadGroundVehicleGameSystem(f);
  check(" could not load Ground Vehicle System in GameSys ");
  result = loadElementalGameSystem(f);
  check(" could not load Elemental System in GameSys ");
  result = f->seekBlock("Mine");
  check(" Could not find Mine Block in GameSys ");
  result = f->readIdFloat("BaseDamage", MineDamage);
  check(" Could not find Damage variable in Mine Block in GameSys ");
  result = f->readIdFloat("SplashDamage", MineSplashDamage);
  check(" Could not find Splash Damage variable in Mine Block in GameSys ");
  result = f->readIdFloat("SplashRange", MineSplashRange);
  check(" Could not find Splash Range variable in Mine Block in GameSys ");
  result = f->readIdLong("Explosion", MineExplosion);
  check(" Could not find Explosion variable in Mine Block in GameSys ");
  result = f->readIdLong("MineLayThrottle", MineLayThrottle);
  if (result != 0) MineLayThrottle = 0x32;
  result = f->readIdLong("MineSweepThrottle", MineSweepThrottle);
  if (result != 0) MineSweepThrottle = 0x32;
  result = f->readIdFloat("MineWaitTime", MineWaitTime);
  check(" Could not find mine Wait time in Mine Block ");
  result = f->seekBlock("Smoke");
  check(" Could not find Smoke Block in GameSys ");
  result = f->readIdLong("MaxSmokeSpheres", totalSmokeSpheres);
  check(" Could not find total Smoke Count in GameSys ");
  result = f->readIdLong("TotalSmokeShapeSize", totalSmokeShapeSize);
  check(" Could not find total Smoke Shape Size in GameSys ");
  result = f->seekBlock("Fire");
  check(" Could not find Fire Block in GameSys ");
  result = f->readIdLong("MaxFiresBurning", maxFiresBurning);
  check(" COuld not find max fires burning in gameSys ");
  result = f->readIdFloat("MaxFireBurnTime", maxFireBurnTime);
  check(" COuld not find max fire burn time in gameSys ");
  UpdateDisplay(0, 1, 30, 1, 5);
}
