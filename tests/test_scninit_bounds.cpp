// Scenario::init's sections A and B (docs/scenario.md, "Loading a mission") through the port alone, plain and under
// the address sanitizer: the files and keys that are not there, and applyDifficultyWeapon's edges.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include "Lib/Inifile.h"
#include "Lib/aError.h"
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
#include "check.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "main.h"
#include "mission/scenario.h"

namespace {

std::string reports;  // the Asserts' and Fatals' texts (each answered "ignore")
int32_t reportCount = 0;

#define GLOBALS(X)                                                                                                \
  X(TacOrderQueuePos) X(NumCameraDrones) X(createdPartRoster) X(currentCreatorPart) X(MaxVisualRadius)          \
  X(WeaponRange) X(DefaultAttackRange) X(visualRangeTable) X(forceAlways) X(drawRevealedTacMap) X(footPrints)   \
  X(tonnageDivisor) X(resourcesPerTonDivided) X(globalPlayerSkills) X(globalEnemySkills) X(globalPlayerWeapons) \
  X(globalEnemyWeapons) X(globalSalvageModifier) X(WarpFactor) X(MechClassWeights) X(DefaultMechJumpCost)       \
  X(DefaultMechCrashAvoidSelf) X(DefaultMechCrashAvoidPath) X(DefaultMechCrashBlockSelf)                        \
  X(DefaultMechCrashBlockPath) X(DefaultMechCrashYieldTime) X(MechPilotCheckConditions)                        \
  X(MechPilotCheckTerrainEffect) X(AttackerMoveModifier) X(MechHitLocationTable) X(TargetMoveModifierTable)    \
  X(CriticalHitTable) X(MechTransferHitTable) X(MechSalvageChance) X(mechCollisionThreshold)                    \
  X(objectCollisionThreshold) X(tonnageCollisionThreshold) X(treeDeflection) X(mechPivotAngle)                  \
  X(mechPivotThrottle) X(GroundVehicleAttackerMoveModifier) X(GroundVehicleCriticalHitTable)                   \
  X(gvCollisionThreshold) X(gvObjectCollisionThreshold) X(gvTonnageCollisionThreshold) X(gvTreeDeflection)     \
  X(DefaultGroundVehicleCrashAvoidSelf) X(DefaultGroundVehicleCrashAvoidPath)                                  \
  X(DefaultGroundVehicleCrashBlockSelf) X(DefaultGroundVehicleCrashBlockPath)                                  \
  X(DefaultGroundVehicleCrashYieldTime) X(gvSweepTime) X(gvWalkSpeed) X(gvHillSpeedFactor)                      \
  X(ElementalTargetNoJumpDistance) X(elmDamageOnImpact) X(MineDamage) X(MineSplashDamage) X(MineSplashRange)    \
  X(MineExplosion) X(MineLayThrottle) X(MineSweepThrottle) X(MineWaitTime) X(totalSmokeSpheres)                \
  X(totalSmokeShapeSize) X(maxFiresBurning) X(maxFireBurnTime) X(GameDifficulty) X(shapesPath) X(objectPath)   \
  X(missionPath) X(connectShape) X(waypointMarkers) X(MasterComponentList) X(soundSystem) X(application)        \
  X(useSound)

// Every global the sections set, copied before and put back after; the stand-ins' state for UpdateDisplay and the
// static noise; the reports kept.
struct Saved {
  std::vector<std::vector<uint8_t>> copies;
  AssertHooks hooks = assertHooks;
  int32_t turn = events.turn, critSec = shell.inMouseCritSec;
  SoundSystem sound;
  MasterComponent parts[1];
  Saved() {
#define X(name) \
  copies.emplace_back(reinterpret_cast<const uint8_t*>(&name), reinterpret_cast<const uint8_t*>(&name) + sizeof name);
    GLOBALS(X)
#undef X
    reports.clear();
    reportCount = 0;
    assertHooks.stopMovies = [] {};
    assertHooks.symbolFromAddress = [](uint32_t) { return ""; };
    assertHooks.locationFromAddress = [](uint32_t) { return ""; };
    assertHooks.captureAddress = []() -> uint32_t { return 0; };
    assertHooks.initStackWalk = [] {};
    assertHooks.walkStack = []() -> uint32_t { return 0; };
    assertHooks.processorDetails = [](FixedLengthString&) {};
    assertHooks.machineDetails = [](FixedLengthString&) {};
    assertHooks.gameDetails = [](FixedLengthString&) {};
    assertHooks.hideCursor = [] {};
    assertHooks.showDialog = [](const char*, uint32_t) {
      reports += std::string(assertState.exceptionText ? assertState.exceptionText : "") + "\n";
      reportCount++;
      assertState.errorReturn = ERROR_RETURN_IGNORE;
    };
    static aSystem* const app = new aSystem;  // (kept: an aSystem made outside a window system can't be destroyed)
    soundSystem = &sound, application = app, useSound = 0, shell.inMouseCritSec = 1;
    connectShape = nullptr, waypointMarkers = nullptr;
    MasterComponentList = parts;  // (compbas.csv is the game's: not read here)
  }
  ~Saved() {
    std::free(connectShape);
    ::operator delete(waypointMarkers);
    size_t k = 0;
#define X(name) std::memcpy(&name, copies[k].data(), sizeof name), k++;
    GLOBALS(X)
#undef X
    assertHooks = hooks;
    events.turn = turn, shell.inMouseCritSec = critSec;
  }
};

std::string folder(const char* name) {
  const std::string dir = std::string(MCG_TEST_TMP) + "/scninit_bounds/" + name + "/";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  return dir;
}

void write(const std::string& name, const std::string& text) { std::ofstream(name, std::ios::binary) << text; }

// A gamesys.fit of every block B reads, the numbers all different (without the line or block named).
std::string gamesys(const std::string& drop = "", const std::string& dropBlock = "") {
  // (a list over lines of nine: FitIniFile reads lines of up to 254 bytes)
  auto list = [](int32_t n, int32_t (*value)(int32_t)) {
    std::string text;
    for (int32_t i = 0; i < n; i++) text += std::to_string(value(i)) + (i + 1 < n ? (i % 9 == 8 ? ",\r\n" : ",") : "");
    return text;
  };
  const std::string table = list(256, [](int32_t i) { return i * 3; });
  const std::string terrain = list(64, [](int32_t i) { return i + 1; });
  const std::string hits = list(132, [](int32_t i) { return i % 8; });
  struct Block {
    const char* name;
    std::vector<std::pair<const char*, std::string>> lines;
  };
  const std::vector<Block> blocks = {
      {"General",
       {{"MaxVisualRange", "f MaxVisualRange = 500.0"},
        {"FireVisualRange", "f FireVisualRange = 250.0"},
        {"MaxWeaponRange", "f MaxWeaponRange = 400.0"},
        {"WeaponRange", "f[3] WeaponRange = 90.0, 180.0, 270.0"},
        {"DefaultAttackRange", "f DefaultAttackRange = 80.0"},
        {"BaseSensorRange", "f BaseSensorRange = 333.0"},
        {"VisualRangeTable", "l[256] VisualRangeTable = " + table},
        {"AlwaysRevealed", "uc AlwaysRevealed = 1"},
        {"GodMode", "uc GodMode = 2"},
        {"RevealTacMap", "uc RevealTacMap = 255"},
        {"BonusTonnageDivisor", "l BonusTonnageDivisor = 7"},
        {"BonusPointsPerTon", "l BonusPointsPerTon = 9"}}},
      {"DifficultySettings",
       {{"PlayerSkills", "l[2] PlayerSkills = 110, 90"},
        {"EnemySkills", "l[2] EnemySkills = 80, 120"},
        {"PlayerWeapons", "l[2] PlayerWeapons = 125, 75"},
        {"EnemyWeapons", "l[2] EnemyWeapons = 50, 150"},
        {"SalvageChance", "l[2] SalvageChance = 40, 20"}}},
      {"Multiplayer", {{"WarpFactor", "f WarpFactor = 1.75"}}},
      {"Mech:Class",
       {{"MaxLightMech", "f MaxLightMech = 35.0"}, {"MaxHeavyMech", "f MaxHeavyMech = 75.0"}}},
      {"Mech:Movement",
       {{"JumpCost", "l JumpCost = 4321"},
        {"PilotCheckConditions", "l[2] PilotCheckConditions = 31, 32"},
        {"PilotCheckTerrainEffect", "l[64] PilotCheckTerrainEffect = " + terrain}}},
      {"Mech:FireWeapon",
       {{"AttackerMoveModifier", "l[9] AttackerMoveModifier = 1, 2, 3, 4, 5, 6, 7, 8, 9"},
        {"HitLocationTable", "c[132] HitLocationTable = " + hits},
        {"TargetMoveModifierTable", "l[10] TargetMoveModifierTable = 10, 11, 12, 13, 14, 15, 16, 17, 18, 19"}}},
      {"Mech:Damage",
       {{"CriticalHitTable", "c[4] CriticalHitTable = 50, 60, 70, 80"},
        {"MechTransferHitTable", "c[8] MechTransferHitTable = 7, 6, 5, 4, 3, 2, 1, 0"},
        {"MechSalvageChance", "l MechSalvageChance = 33"}}},
      {"Mech:Collision",
       {{"collisionThreshold", "f collisionThreshold = 1.5"},
        {"objectThreshold", "f objectThreshold = 2.5"},
        {"tonnageThreshold", "f tonnageThreshold = 3.5"},
        {"treeDeflection", "f treeDeflection = 4.5"},
        {"pivotAngle", "f pivotAngle = 5.5"},
        {"pivotThrottle", "f pivotThrottle = 6.5"}}},
      {"GroundVehicle:FireWeapon", {{"AttackerMoveModifier", "l[4] AttackerMoveModifier = 21, 22, 23, 24"}}},
      {"GroundVehicle:Damage", {{"CriticalHitTable", "l[11] CriticalHitTable = 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11"}}},
      {"GroundVehicle:Collision",
       {{"gvcollisionThreshold", "f collisionThreshold = 7.5"},
        {"gvobjectThreshold", "f objectThreshold = 8.5"},
        {"gvtonnageThreshold", "f tonnageThreshold = 9.5"},
        {"gvtreeDeflection", "f treeDeflection = 10.5"}}},
      {"GroundVehicle:Movement",
       {{"CrashYieldTime", "f CrashYieldTime = 2.25"},
        {"SweeperSlowTime", "f SweeperSlowTime = 4.25"},
        {"WalkSpeed", "f WalkSpeed = 11.0"},
        {"HillSpeedFactor", "f HillSpeedFactor = 0.75"}}},
      {"Mine",
       {{"BaseDamage", "f BaseDamage = 12.0"},
        {"SplashDamage", "f SplashDamage = 6.0"},
        {"SplashRange", "f SplashRange = 40.0"},
        {"Explosion", "l Explosion = 77"},
        {"MineWaitTime", "f MineWaitTime = 3.0"}}},
      {"Smoke", {{"MaxSmokeSpheres", "l MaxSmokeSpheres = 64"}, {"TotalSmokeShapeSize", "l TotalSmokeShapeSize = 99"}}},
      {"Fire", {{"MaxFiresBurning", "l MaxFiresBurning = 12"}, {"MaxFireBurnTime", "f MaxFireBurnTime = 20.0"}}},
  };
  std::string text = "FITini\r\n";
  for (const Block& b : blocks) {
    if (dropBlock == b.name) continue;
    text += std::string("[") + b.name + "]\r\n";
    for (const auto& line : b.lines)
      if (drop != line.first) text += line.second + "\r\n";
  }
  return text + "FITend\r\n";
}

// Sections A and B on a Scenario, the files from dir (the paths empty, dir the current folder: the paths hold 80
// bytes), then the open file's end.
void run(const std::string& dir) {
  const std::filesystem::path before = std::filesystem::current_path();
  std::filesystem::current_path(dir);
  shapesPath[0] = missionPath[0] = objectPath[0] = '\0';
  auto* scenario = new Scenario;
  ScenarioInitState state;
  scenario->initPrelude();
  scenario->initGameSystem(state);
  state.gameSys->close();
  delete state.gameSys;
  ABLi_close();
  delete scenario->scenarioObjectList->head;
  delete scenario->scenarioObjectList;
  delete scenario;
  std::filesystem::current_path(before);
}

}  // namespace

// Every file and key there: each global holds its own value, the tables filled to their ends and no further.
TEST(scninit_full_files) {
  Saved saved;
  const std::string dir = folder("full");
  write(dir + "connect.shp", std::string(37, 'c'));
  write(dir + "waypoints.shp", std::string(41, 'w'));
  write(dir + "gamesys.fit", gamesys());
  GameDifficulty = 2;
  run(dir);
  EXPECT(reports == "FADA0000 -  could not load Mover System in GameSys \nFADA0000 -  could not load Elemental System in "
                    "GameSys \n");  // (their blocks are diff_mover_gs's and the elementals' tests')
  EXPECT(connectShape != nullptr && connectShape[36] == 'c');
  EXPECT(waypointMarkers != nullptr && waypointMarkers[40] == 'w');
  EXPECT(MaxVisualRadius == float(500.0 * 1.4142) && WeaponRange[2] == 270.0f && DefaultAttackRange == 80.0f);
  EXPECT(visualRangeTable[0] == 0 && visualRangeTable[255] == 765);
  EXPECT(drawRevealedTacMap == 255 && forceAlways == 0 && footPrints == 1);
  EXPECT(tonnageDivisor == 7 && resourcesPerTonDivided == 9);
  EXPECT(globalPlayerWeapons[0] == 125 && globalEnemyWeapons[1] == 150 && globalSalvageModifier[1] == 20);
  EXPECT(MechSalvageChance == 20);  // GameDifficulty 2: SalvageChance's second
  EXPECT(MechClassWeights[1] == 35.0f && MechClassWeights[2] == 75.0f && MechClassWeights[3] == 75.0f);
  EXPECT(DefaultMechJumpCost == 4321 && MechPilotCheckTerrainEffect[63] == 64);
  EXPECT(AttackerMoveModifier[8] == 9 && MechHitLocationTable[11][10] == 131 % 8);
  EXPECT(TargetMoveModifierTable[4][1] == 19 && CriticalHitTable[3] == 80 && MechTransferHitTable[7] == 0);
  EXPECT(mechPivotThrottle == 6.5f && GroundVehicleAttackerMoveModifier[3] == 24);
  EXPECT(GroundVehicleCriticalHitTable[10] == 11 && gvTreeDeflection == 10.5f);
  EXPECT(DefaultGroundVehicleCrashYieldTime == 2.25f && gvHillSpeedFactor == 0.75f);
  EXPECT(MineExplosion == 77 && MineLayThrottle == 0x32 && MineSweepThrottle == 0x32 && MineWaitTime == 3.0f);
  EXPECT(totalSmokeShapeSize == 99 && maxFiresBurning == 12 && maxFireBurnTime == 20.0f);
  EXPECT(WarpFactor == 1.75f);
}

// No shapes and no gamesys.fit: the shapes left as they were, every read Asserted and the run goes on to the end.
TEST(scninit_missing_files) {
  Saved saved;
  const std::string dir = folder("missing");
  run(dir);
  EXPECT(connectShape == nullptr && waypointMarkers == nullptr);
  EXPECT(reports.find(" Could not open GameSys.Fit file ") != std::string::npos);
  EXPECT(reports.find(" COuld not find max fire burn time in gameSys ") != std::string::npos);
  EXPECT(reportCount == 34);
}

// Each block and each key in turn not there: what is Asserted, and nothing written past a table.
TEST(scninit_missing_keys) {
  Saved saved;
  const std::string dir = folder("keys");
  const char* blocks[] = {"General", "DifficultySettings", "Multiplayer", "Mech:Class", "Mech:Movement",
                          "Mech:FireWeapon", "Mech:Damage", "Mech:Collision", "GroundVehicle:FireWeapon",
                          "GroundVehicle:Damage", "GroundVehicle:Collision", "GroundVehicle:Movement", "Mine", "Smoke",
                          "Fire"};
  for (const char* block : blocks) {
    write(dir + "gamesys.fit", gamesys("", block));
    reports.clear();
    run(dir);
    EXPECT(!reports.empty());
  }
  write(dir + "gamesys.fit", gamesys("DefaultAttackRange"));
  reports.clear();
  run(dir);
  EXPECT(reports.find("DefaultAttackRange") == std::string::npos && DefaultAttackRange == 75.0f);
  write(dir + "gamesys.fit", gamesys("HitLocationTable"));
  reports.clear();
  run(dir);
  EXPECT(reports.find(" could not load Mech System in GameSys ") != std::string::npos);
  write(dir + "gamesys.fit", gamesys("WalkSpeed"));
  reports.clear();
  run(dir);
  EXPECT(reports.find(" could not load Ground Vehicle System in GameSys ") != std::string::npos);
}

// applyDifficultyWeapon: the difficulty's percentage, cut to quarters, kept from 0 to 255; NaN becomes 0.
TEST(scninit_apply_difficulty_weapon) {
  Saved saved;
  globalPlayerWeapons[0] = 75, globalPlayerWeapons[1] = 150;
  globalEnemyWeapons[0] = 50, globalEnemyWeapons[1] = 200;
  GameDifficulty = 1;
  EXPECT(applyDifficultyWeapon(10.0f, 1) == 10.0f && applyDifficultyWeapon(10.3f, 0) == 10.25f);
  EXPECT(applyDifficultyWeapon(-0.1f, 1) == 0.0f && applyDifficultyWeapon(-3.0f, 1) == 0.0f);
  EXPECT(applyDifficultyWeapon(300.0f, 0) == 255.0f && applyDifficultyWeapon(255.0f, 0) == 255.0f);
  EXPECT(applyDifficultyWeapon(std::numeric_limits<float>::quiet_NaN(), 1) == 0.0f);
  EXPECT(applyDifficultyWeapon(std::numeric_limits<float>::infinity(), 1) == 0.0f);
  GameDifficulty = 0;
  EXPECT(applyDifficultyWeapon(10.0f, 1) == 7.5f && applyDifficultyWeapon(10.0f, 0) == 5.0f);
  GameDifficulty = 2;
  EXPECT(applyDifficultyWeapon(10.1f, 1) == 15.0f && applyDifficultyWeapon(200.0f, 0) == 255.0f);
}
