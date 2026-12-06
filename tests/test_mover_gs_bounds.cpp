// loadMoverGameSystem (docs/mover-settings.md): a gamesys.fit of the test's through the port alone, plain and under the
// address sanitizer (a global written past its size, a table copied past its end, fails the run); and the reports of
// the keys that are not there.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/contact.h"
#include "Object/gameobj.h"
#include "Object/mover.h"
#include "Object/warrior.h"
#include "ai/move.h"
#include "check.h"
#include "main.h"

namespace {

std::string reports;  // the Asserts' and Fatals' texts (each answered "ignore")

#define GLOBALS(X) \
  X(LongRangeMovementEnabled) \
  X(SimpleMovePathRange) \
  X(DelayedOrderTime) \
  X(MoveTimeOut) \
  X(MoveYieldTime) \
  X(GroupMoveTrailLen) \
  X(GroupOrderGoalOffset) \
  X(MoveMarginOfError) \
  X(OverlayWeightIndex) \
  X(OverlayWeightTable) \
  X(NumRangeRatings) \
  X(RangeRatingIncrement) \
  X(MinRangeIncrement) \
  X(MinRangeModIncrement) \
  X(MaxWeaponRangeMod) \
  X(BlockCaptureRange) \
  X(RefitTime) \
  X(RefitRange) \
  X(RefitAmount) \
  X(RefitCostArray) \
  X(WeaponFireModifiers) \
  X(RankVersusChassisCombatModifier) \
  X(FireArc) \
  X(AimedFireAbort) \
  X(AimedFireHitTable) \
  X(DisableAttackModifier) \
  X(DisableGunneryModifier) \
  X(SalvageAttackModifier) \
  X(MaxStationaryTime) \
  X(hitLevel) \
  X(PilotingCheckFactor) \
  X(ClusterSizeSRM) \
  X(ClusterSizeLRM) \
  X(AntiMissileSystemStats) \
  X(DefaultAttackRadius) \
  X(WarriorRankScale) \
  X(ProfessionalismOffsetTable) \
  X(DecorumOffsetTable) \
  X(AmmoConservationModifiers) \
  X(PilotCheckHalfRate) \
  X(PilotCheckModifierTable) \
  X(DamageRateFrequency) \
  X(AttitudeEffect) \
  X(MovementUpdateFrequency) \
  X(CombatUpdateFrequency) \
  X(CommandUpdateFrequency) \
  X(ContactUpdateFrequency) \
  X(PilotCheckUpdateFrequency) \
  X(FireOddsTable) \
  X(IncreaseCap) \
  X(MaxPilotSkill) \
  X(MinPilotSkill) \
  X(PilotJumpMod) \
  X(SensorAutomaticSuccess) \
  X(SensorSkillMoveRange) \
  X(SensorSkillMoveFactor) \
  X(SensorModifier) \
  X(SensorBaseChance) \
  X(SensorSkillFactor) \
  X(SensorBlockingObjectModifier) \
  X(SensorShutDownMechModifier) \
  X(SensorRangeModifier) \
  X(SensorSizeModifier) \
  X(SensorBlockingTerrain) \
  X(SkillTry) \
  X(SkillSuccess) \
  X(WeaponHit) \
  X(KillSkill) \
  X(SensorSkill)

// Every global the function sets, copied before and put back after, so no other test sees the file's values.
struct Saved {
  std::vector<std::vector<uint8_t>> copies;
  AssertHooks hooks = assertHooks;
  Saved() {
#define X(name) copies.emplace_back(reinterpret_cast<const uint8_t*>(&name), reinterpret_cast<const uint8_t*>(&name) + sizeof name);
    GLOBALS(X)
#undef X
    reports.clear();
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
      assertState.errorReturn = ERROR_RETURN_IGNORE;
    };
  }
  ~Saved() {
    size_t k = 0;
#define X(name) std::memcpy(&name, copies[k].data(), sizeof name), k++;
    GLOBALS(X)
#undef X
    assertHooks = hooks;
  }
};

// The file's text: each block's lines, the numbers all different so a value that lands in the wrong global shows.
std::string gamesys(const std::string& drop = "", const std::string& dropBlock = "") {
  std::string cells;
  for (int32_t i = 0; i < 3375; i++)
    cells += std::to_string(i % 11 - 5) + (i + 1 < 3375 ? (i % 9 == 8 ? ",\r\n" : ",") : "");
  std::string weapon;
  for (int32_t i = 0; i < 30; i++) weapon += std::to_string(100 + i) + ".0" + (i + 1 < 30 ? "," : "");
  struct Block {
    const char* name;
    std::vector<std::pair<const char*, std::string>> lines;
  };
  const std::vector<Block> blocks = {
      {"Pathfinding",
       {{"LongRangeMovementEnabled", "l[3] LongRangeMovementEnabled = 1, 0, 1"},
        {"SimplePathTileRange", "l SimplePathTileRange = 11"},
        {"DelayedOrderTime", "f DelayedOrderTime = 0.5"},
        {"MoveTimeOut", "f MoveTimeOut = 61.0"},
        {"MoveYieldTime", "f MoveYieldTime = 2.5"},
        {"GroupMoveTrailLength", "l[2] GroupMoveTrailLength = 2, 5"},
        {"GroupOrderGoalOffset", "f GroupOrderGoalOffset = 128.0"},
        {"MoveMarginOfError", "f[2] MoveMarginOfError = 3.5, 4.5"},
        {"OverlayCellCosts", "l[3375] OverlayCellCosts = " + cells}}},
      {"OptimumRange",
       {{"NumRangeRatings", "l NumRangeRatings = 9"},
        {"RangeRatingIncrement", "f RangeRatingIncrement = 25.0"},
        {"MinRangeIncrement", "f MinRangeIncrement = 6.0"},
        {"MinRangeModIncrement", "f MinRangeModIncrement = 11.0"},
        {"MaxWeaponRangeMod", "f MaxWeaponRangeMod = 46.0"}}},
      {"Mover:General",
       {{"BlockCaptureRange", "f BlockCaptureRange = 101.0"},
        {"RefitTime", "f RefitTime = 1.5"},
        {"RefitRange", "f RefitRange = 31.0"},
        {"RefitAmount", "f RefitAmount = 5.5"},
        {"RefitVehicleArmorCost", "f RefitVehicleArmorCost = 1.25"},
        {"RefitVehicleInternalCost", "f RefitVehicleInternalCost = 5.25"},
        {"RefitVehiclePointsToAmmo", "f RefitVehiclePointsToAmmo = 1.75"},
        {"RefitBayArmorCost", "f RefitBayArmorCost = 2.25"},
        {"RefitBayInternalCost", "f RefitBayInternalCost = 1.5"},
        {"RefitBayAmmoCost", "f RefitBayAmmoCost = 0.75"}}},
      {"Mover:FireWeapon",
       {{"WeaponFireModifiers", "f[30] WeaponFireModifiers = " + weapon},
        {"FireArc", "f[3] FireArc = 26.0, 27.0, 46.0"},
        {"AimedFireAbort", "l AimedFireAbort = 61"},
        {"AimedFireHitTable", "l[3] AimedFireHitTable = 1, 2, 3"},
        {"DisableAttackModifier", "f DisableAttackModifier = 11.0"},
        {"DisableGunneryModifier", "f DisableGunneryModifier = 6.0"},
        {"SalvageAttackModifier", "f SalvageAttackModifier = 31.0"},
        {"MaxStationaryTime", "f MaxStationaryTime = 6.0"}}},
      {"Mover:Damage",
       {{"HitLevel", "l[2] HitLevel = 11, 21"}, {"PilotingCheckFactor", "f PilotingCheckFactor = 0.25"}}},
      {"Components",
       {{"ClusterSizeSRM", "l ClusterSizeSRM = 1"},
        {"ClusterSizeLRM", "l ClusterSizeLRM = 3"},
        {"InnerSphereAntiMissile", "l[2] InnerSphereAntiMissile = 4, 5"},
        {"ClanAntiMissile", "l[2] ClanAntiMissile = 6, 7"}}},
      {"Warrior",
       {{"DefaultAttackRadius", "f DefaultAttackRadius = 276.0"},
        {"WarriorRankScale", "f[4] WarriorRankScale = 61.0, 76.0, 86.0, 998.0"},
        {"ProfessionalismTable", "c[10] ProfessionalismTable = 11, 12, 21, 6, 31, 1, 41, -4, 99, -9"},
        {"DecorumTable", "c[10] DecorumTable = 12, 13, 22, 7, 32, 2, 42, -3, 98, -8"},
        {"AmmoTable", "c[4] AmmoTable = 51, -4, 21, -9"},
        {"PilotCheckHalfRate", "f PilotCheckHalfRate = 5.5"},
        {"PilotCheckModifiers", "l[2] PilotCheckModifiers = 26, 27"},
        {"DamageRateFrequency", "f DamageRateFrequency = 10.5"},
        {"AttitudeEffect",
         "c[36] AttitudeEffect = 1,2,3,4,5,6, 7,8,9,10,11,12, 13,14,15,16,17,18, 19,20,21,22,23,24, 25,26,27,28,29,30, "
         "31,32,33,34,35,36"},
        {"MovementUpdateFrequency", "f MovementUpdateFrequency = 1.5"},
        {"CombatUpdateFrequency", "f CombatUpdateFrequency = 0.5"},
        {"CommandUpdateFrequency", "f CommandUpdateFrequency = 6.5"},
        {"ContactUpdateFrequency", "f ContactUpdateFrequency = 2.5"},
        {"PilotCheckUpdateFrequency", "f PilotCheckUpdateFrequency = 1.5"},
        {"FireOddsTable", "f[5] FireOddsTable = 21.0, 36.0, 51.0, 66.0, 81.0"},
        {"SkillIncreaseCap", "l SkillIncreaseCap = 4"},
        {"SkillMax", "f SkillMax = 81.0"},
        {"SkillMin", "f SkillMin = 31.0"},
        {"JumpSkillMod", "l JumpSkillMod = 41"}}},
      {"Sensors",
       {{"AutomaticSuccess", "c AutomaticSuccess = 1"},
        {"SensorSkillMoveRange", "c[4] SensorSkillMoveRange = 46, 60, 70, 81"},
        {"SensorSkillMoveFactor", "f[8] SensorSkillMoveFactor = 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8"},
        {"SensorModifiers", "f[8] SensorModifiers = 41, 42, 43, 44, 45, 46, 47, 48"},
        {"BaseSensorRollTarget", "f BaseSensorRollTarget = 51.0"},
        {"SensorSkillFactor", "f SensorSkillFactor = 11.0"},
        {"BlockingObjectModifier", "f BlockingObjectModifier = -6.0"},
        {"ShutdownMech", "f ShutdownMech = -51.0"},
        {"SensorRangeModifier", "f[8] SensorRangeModifier = 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 8.5"},
        {"SizeModifier", "f[6] SizeModifier = 10, 11, 12, 13, 14, 16"},
        {"SensorMasterIDs", "l[9] SensorMasterIDs = 1, 2, 3, 4, 5, 6, 7, 8, 9"},
        {"BlockingTerrainModifiers", "f[2] BlockingTerrainModifiers = -26.0, -6.0"}}},
      {"Skills",
       {{"Skill Attempt", "f[4] Skill Attempt = 61, 62, 1, 2"},
        {"Skill Success", "f[4] Skill Success = 181, 182, 3, 4"},
        {"WeaponHit", "f WeaponHit = 3.5"},
        {"KillSkillValues", "f[6] KillSkillValues = 46, 61, 71, 81, 21, 7"},
        {"Sensor Contact Skill", "f Sensor Contact Skill = 21.0"}}}};
  std::string text = "FITini\r\n";
  for (const Block& b : blocks) {
    if (dropBlock == b.name) continue;
    text += std::string("[") + b.name + "]\r\n";
    for (const auto& line : b.lines)
      if (drop != line.first) text += line.second + "\r\n";
  }
  return text + "FITend\r\n";
}

int32_t load(const std::string& text) {
  const std::string dir = std::string(MCG_TEST_TMP) + "/mover_gs_bounds";
  std::filesystem::create_directories(dir);
  const std::string name = dir + "/gamesys.fit";
  std::ofstream(name, std::ios::binary) << text;
  auto* f = new FitIniFile;
  EXPECT(f->open(name.c_str(), READ) == 0);
  const int32_t result = loadMoverGameSystem(f, 0.0f);
  f->close();
  f->FitIniFile::~FitIniFile();
  File::operator delete(f);
  return result;
}

}  // namespace

// Every key present: each global holds its own value, the tables filled to their ends and no further.
TEST(mover_game_system_full_file) {
  Saved saved;
  EXPECT(load(gamesys()) == 0);
  EXPECT(reports.empty());
  EXPECT(LongRangeMovementEnabled[0] == 1 && LongRangeMovementEnabled[1] == 0 && LongRangeMovementEnabled[2] == 1);
  EXPECT(SimpleMovePathRange == 11 && GroupMoveTrailLen[0] == 2 && GroupMoveTrailLen[1] == 5);
  EXPECT(MoveMarginOfError[1] == 4.5f && OverlayWeightIndex[74] == 74 * 9);
  EXPECT(OverlayWeightTable[0] == -5 && OverlayWeightTable[3374] == 3374 % 11 - 5);
  EXPECT(RefitCostArray[0][0] == 1.25f && RefitCostArray[1][0] == 5.25f && RefitCostArray[2][0] == 1.75f);
  EXPECT(RefitCostArray[0][1] == 2.25f && RefitCostArray[1][1] == 1.5f && RefitCostArray[2][1] == 0.75f);
  EXPECT(WeaponFireModifiers[29] == 129.0f && RankVersusChassisCombatModifier[0][1] == 107.0f);
  EXPECT(RankVersusChassisCombatModifier[3][4] == 122.0f && RankVersusChassisCombatModifier[3][0] == 0.0f);
  EXPECT(DisableAttackModifier == 11.0f && DisableGunneryModifier == 6.0f && SalvageAttackModifier == 31.0f);
  EXPECT(FireArc[0] == 13.0f && FireArc[1] == 13.5f && FireArc[2] == 23.0f);
  EXPECT(ClusterSizeSRM == 2 && ClusterSizeLRM == 5);
  EXPECT(AntiMissileSystemStats[0][1] == 5 && AntiMissileSystemStats[1][0] == 6);
  EXPECT(ProfessionalismOffsetTable[4][1] == -9 && DecorumOffsetTable[4][0] == 98 && DecorumOffsetTable[4][1] == -8);
  EXPECT(AmmoConservationModifiers[1][1] == -9 && AttitudeEffect[5][5] == 36);
  EXPECT(SensorAutomaticSuccess == 1 && SensorSkillMoveRange[3] == 81);
  EXPECT(SensorRangeModifier[3][1] == 8.5f && SensorSizeModifier[2][1] == 16.0f);
  EXPECT(SkillSuccess[1] == 182.0f && KillSkill[5] == 7.0f && SensorSkill == 21.0f);
}

// A key or a block that isn't there: the answer is the failed read's, and what the Asserts and Fatal say.
TEST(mover_game_system_missing_keys) {
  Saved saved;
  EXPECT(load(gamesys("SimplePathTileRange")) != 0);
  EXPECT(load(gamesys("", "OptimumRange")) != 0);
  EXPECT(load(gamesys("MoveTimeOut", "")) == 0);
  EXPECT(MoveTimeOut == 30.0f);
  EXPECT(load(gamesys("RefitAmount")) == 0);
  EXPECT(reports.find("Couldn't find RefitAmount in Mover:General block in gamesys.fit") != std::string::npos);
  reports.clear();
  EXPECT(load(gamesys("SkillMax")) == 0);
  EXPECT(reports.find("Couldn't find SkillMax variable in Warrior block") != std::string::npos);
  EXPECT(reports.find("00000000 - ") == std::string::npos);
  reports.clear();
  EXPECT(reports.find("00000000 - ") == std::string::npos);
  reports.clear();
  EXPECT(load(gamesys("", "Skills")) != 0);
  EXPECT(reports.find("Couldn't find skill block in gamesys.fit") != std::string::npos);
}

// What is kept of a missing key, and what ends the read.
TEST(mover_game_system_defaults_and_stops) {
  Saved saved;
  GroupMoveTrailLen[0] = 9, GroupMoveTrailLen[1] = 9, MoveYieldTime = 9.0f, DefaultAttackRadius = 9.0f;
  EXPECT(load(gamesys("GroupMoveTrailLength")) == 0);
  EXPECT(GroupMoveTrailLen[0] == 0 && GroupMoveTrailLen[1] == 1);
  EXPECT(load(gamesys("MoveYieldTime")) == 0 && MoveYieldTime == 1.5f);
  EXPECT(load(gamesys("DefaultAttackRadius")) == 0 && DefaultAttackRadius == 275.0f);
  EXPECT(load(gamesys("MaxWeaponRangeMod")) != 0);
  EXPECT(load(gamesys("SensorMasterIDs")) != 0);
  EXPECT(load(gamesys("Sensor Contact Skill")) != 0);
  EXPECT(load(gamesys("", "Mover:General")) == 0);
  EXPECT(reports.find("Couldn't find Mover:General block in gamesys.fit") != std::string::npos);
}

// A flag is 1 only for a 1.
TEST(mover_game_system_flags) {
  Saved saved;
  std::string text = gamesys();
  auto swap = [&](const std::string& from, const std::string& to) {
    const size_t at = text.find(from);
    EXPECT(at != std::string::npos);
    text.replace(at, from.size(), to);
  };
  swap("l[3] LongRangeMovementEnabled = 1, 0, 1", "l[3] LongRangeMovementEnabled = 1, 2, 0");
  swap("c AutomaticSuccess = 1", "c AutomaticSuccess = 2");
  EXPECT(load(text) == 0);
  EXPECT(LongRangeMovementEnabled[0] == 1 && LongRangeMovementEnabled[1] == 0 && LongRangeMovementEnabled[2] == 0);
  EXPECT(SensorAutomaticSuccess == 0);
}
