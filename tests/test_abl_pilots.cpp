// The pilots' built-ins (docs/abl.md, "The pilots' built-ins") where the original reads or writes through null or
// past a pilot's block (FIX (A), docs/fixes.md): no object, pilot, contact or scenario selected; memory cells past
// the pilot's 0x1e5c bytes; a pilot with no vehicle; a weapon past MasterComponentList. Also the strikes' built-ins
// on commanders not made and setsensorrange on artillery with no sensor. The differential test can't run these (the
// original faults); here each script runs through, and under the address sanitizer nothing outside our own memory
// is touched.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "Lib/Heap.h"
#include "Object/artlry.h"
#include "Object/cmponent.h"
#include "Object/comndr.h"
#include "Object/gameobj.h"
#include "abl/ablgame.h"
#include "abl/ablgen.h"
#include "check.h"
#include "main.h"

namespace {
struct ScriptStop {};
std::string stopText;
bool reachedEnd;

// Fatal (through AssertTest's dialog) unwinds to the test, as in the probe.
void assertStops() {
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
  assertHooks.showDialog = [](const char* report, uint32_t) {
    stopText = report;
    throw ScriptStop{};
  };
}

// The script compiled and run as the game runs a mission's module, the selection set after ABL's init (which
// clears it); how it stopped ("" when it ran through). The script's last line is getalarmtriggers, whose hook
// marks the end reached.
std::string run(const std::string& body, const std::function<void()>& select) {
  namespace fs = std::filesystem;
  const fs::path folder = fs::path(MCG_TEST_TMP) / "abl-pilots";
  fs::create_directories(folder);
  const fs::path saved = fs::current_path();
  fs::current_path(folder);
  if (FILE* f = std::fopen("game.abl", "w")) {
    std::fprintf(f,
                 "module Game : integer;\nvar\n    integer x;\n    integer t1;\n    real r;\n    integer[8] a;\n"
                 "    real[4] p;\ncode\n%s    x = getalarmtriggers(a);\nendmodule.\n",
                 body.c_str());
    std::fclose(f);
  }
  UserHeap system;
  UserHeap* savedSystem = systemHeap;
  EXPECT(system.init(0x100000, nullptr) == 0);
  systemHeap = &system;
  stopText.clear();
  reachedEnd = false;
  ablGameHooks.alarmTriggers = [](MechWarrior*, int32_t, AblAddr) -> int32_t {
    reachedEnd = true;
    return 0;
  };
  try {
    ABLi_init(1023999, 511999, 307199, 20479, 51199, 200, 1000, nullptr, 0, 0, 0);
    char name[] = "game.abl";
    int32_t errors = 0, lines = 0, files = 0;
    int32_t handle = ABLi_preProcess(name, &errors, &lines, &files, 0);
    EXPECT(handle >= 0 && errors == 0);
    AblAddr address = ABLModule::operator_new(sizeof(ABLModule));
    ABLModule* m = ABLModule::at(address);
    m->id = -1;
    m->name[0] = 0;
    m->handle = -1;
    m->staticData = 0;
    m->initCalled = 0;
    m->watchManager = m->breakPointManager = 0;
    m->trace = m->step = m->traceEntry = m->traceExit = 0;
    EXPECT(m->init(handle) == 0);
    m->setName("Game");
    select();
    m->execute(0);
  } catch (const ScriptStop&) {
    assertState.inAssert = false;
  }
  NumOpenFiles = 0;
  ABLi_close();
  fs::current_path(saved);
  systemHeap = savedSystem;
  ablGameHooks = AblGameHooks{};
  CurObject = CurWarrior = CurContact = CurGroup = nullptr;
  IsUnitOrder = 0;
  if (!stopText.empty()) std::printf("  the script stopped: %s\n", stopText.c_str());
  return stopText;
}

// A pilot's block, exactly its size (so the sanitizer sees a byte past it), its fields reached by offset.
std::vector<uint8_t>* pilotBlock;
void* pilotAt(MechWarrior*, int32_t offset) { return pilotBlock->data() + offset; }
int32_t word(int32_t offset) {
  int32_t v;
  std::memcpy(&v, pilotBlock->data() + offset, 4);
  return v;
}

// A mech (class 2) with that pilot.
class TestMover : public GameObject {
 public:
  MechWarrior* pilot = nullptr;
  TestMover() { objectClass = 2, partId = 0x200; }
  MechWarrior* getPilot() override { return pilot; }
};
}  // namespace

TEST(abl_pilots_nothing_selected) {
  assertStops();
  // In a unit's orders, gettarget asks the group's point pilot (none) for its target (none).
  std::string stop = run(
      "    x = getcontacts(a, 1, 1);\n    x = selectcontact(0, -1);\n    x = iscontact(-1, 1, true);\n"
      "    x = getcontactstatus(t1);\n    x = getweaponsready(a, 1);\n    x = getweaponslocked(a, 1);\n"
      "    x = getweaponsinrange(a, 1);\n    x = getweaponshots(1);\n    x = getintegermemory(5);\n"
      "    setintegermemory(5, 1);\n    r = getrealmemory(5);\n    setrealmemory(5, 1.5);\n"
      "    r = setattackradius(5.0);\n    x = selectwarrior(1);\n    setradio(1, true);\n    x = playspeech(1, 2);\n"
      "    x = gettarget(1);\n",
      [] { IsUnitOrder = 1; });
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
}

TEST(abl_pilots_memory_inside_the_pilot) {
  assertStops();
  std::vector<uint8_t> block(kMechWarriorSize, 0);
  pilotBlock = &block;
  // The cells start at +0x2c0: cell 1766 is the block's last word, cell -1 the attack radius (+0x2bc); 1767,
  // -1000 and the far ones fall outside the block (the original writes there all the same).
  std::string stop = run(
      "    setintegermemory(1766, 5);\n    setintegermemory(1767, 6);\n    setintegermemory(-1000, 7);\n"
      "    setintegermemory(2000000000, 8);\n    setrealmemory(-2000000000, 9.0);\n    x = getintegermemory(1767);\n"
      "    setintegermemory(-1, x);\n    r = getrealmemory(-1000);\n    setintegermemory(0, 3);\n",
      [&block] {
        CurWarrior = block.data();
        ablGameHooks.pilotField = pilotAt;
      });
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
  EXPECT(word(0x1e58) == 5);
  EXPECT(word(0x2c0) == 3);
  EXPECT(word(0x2bc) == 0);  // cell -1 given what the guarded read left: 0
  int32_t set = 0;
  for (int32_t at = 0; at < kMechWarriorSize; at += 4) set += word(at) != 0;
  EXPECT(set == 2);
  pilotBlock = nullptr;
}

TEST(abl_pilots_a_pilot_with_no_vehicle_and_a_weapon_past_the_list) {
  assertStops();
  std::vector<uint8_t> block(kMechWarriorSize, 0);  // its vehicle (+0x64) null
  pilotBlock = &block;
  static TestMover mover;
  mover.pilot = reinterpret_cast<MechWarrior*>(&block);
  // The mover's current weapon (+0x141) is its first; that one's master id, 200, past the list's 2.
  static InventoryStandIn inventory[1];
  static uint8_t weapon;
  static InventoryStandIn* inventoryAt;
  inventory[0].masterID = 200;
  weapon = 0;
  inventoryAt = inventory;
  static std::vector<MasterComponent> masters(2);
  MasterComponent* savedList = MasterComponentList;
  int32_t savedCount = NumMasterComponents;
  static int calls;
  calls = 0;
  std::string stop = run("    settarget(-1, -1);\n    getweaponranges(-1, p);\n    r = p[0];\n", [] {
    CurObject = static_cast<BaseObject*>(&mover);
    MasterComponentList = masters.data();
    NumMasterComponents = 2;
    ablGameHooks.pilotField = pilotAt;
    ablGameHooks.classField = [](GameObject*, int32_t offset) -> void* {
      return offset == 0x141 ? static_cast<void*>(&weapon) : offset == 0x114 ? &inventoryAt : nullptr;
    };
    ablGameHooks.setCurrentTarget = [](MechWarrior*, GameObject*) { calls++; };
    ablGameHooks.calcOptimalRange = [](GameObject*, GameObject*) -> int32_t {
      calls += 100;
      return 0;
    };
  });
  MasterComponentList = savedList;
  NumMasterComponents = savedCount;
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
  EXPECT(calls == 1);  // the target set; no vehicle to work its range out again
  pilotBlock = nullptr;
}

// MC1-85: the strikes' built-ins on commanders not made, and setsensorrange on an artillery piece with no sensor
// (each a FIX (A): the original reads and writes through the empty slot, or calls setRange on 0).
TEST(abl_strikes_and_sensor_range_with_none) {
  assertStops();
  Commander* savedTable[MAX_COMMANDERS];
  std::memcpy(savedTable, CommanderTable, sizeof savedTable);
  const int32_t savedCount = NumCommanders;
  static Artillery art;
  art.objectClass = 7;
  art.sensor = nullptr;
  std::string stop = run(
      "    x = getstrikes(0, 1);\n    setstrikes(1, 0, 4);\n    addstrikes(2, 3, 5);\n    x = getstrikes(5, 2);\n"
      "    setsensorrange(-1, 250.0);\n",
      [] {
        std::memset(CommanderTable, 0, sizeof CommanderTable);
        NumCommanders = MAX_COMMANDERS;
        CurObject = static_cast<BaseObject*>(&art);
      });
  std::memcpy(CommanderTable, savedTable, sizeof savedTable);
  NumCommanders = savedCount;
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
  EXPECT(art.sensorRange == 250.0f);  // (the range kept, as the original keeps it)
}
