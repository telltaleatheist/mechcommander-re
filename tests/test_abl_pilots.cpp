// The pilots' built-ins (docs/abl.md, "The pilots' built-ins") where the original reads or writes through null or
// past a pilot's block (FIX (A), docs/fixes.md): no object, pilot, contact or scenario selected; memory cells past
// the pilot's 0x1e5c bytes; a pilot with no vehicle; a weapon past MasterComponentList. Also the strikes' built-ins
// on commanders not made and setsensorrange on artillery with no sensor. Also (MC1-89) the team and sensor built-ins
// with no team made, a selected mover with no team, no object with a part id, a roster longer than moverList and a
// team's counts and contacts written at an address that isn't ABL's memory. The differential test can't run these
// (the original faults); here each script runs through, and under the address sanitizer nothing outside our own
// memory is touched.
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
#include "Object/contact.h"
#include "Object/gameobj.h"
#include "Object/gvehicl.h"
#include "Object/tbldng.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/warrior.h"
#include "Object/team.h"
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
// clears it); how it stopped ("" when it ran through). The script's last line is endtimer, whose hook marks the end
// reached.
AblAddr runModule = 0;  // (the module run() made, for select)
std::string run(const std::string& body, const std::function<void()>& select) {
  namespace fs = std::filesystem;
  const fs::path folder = fs::path(MCG_TEST_TMP) / "abl-pilots";
  fs::create_directories(folder);
  const fs::path saved = fs::current_path();
  fs::current_path(folder);
  if (FILE* f = std::fopen("game.abl", "w")) {
    std::fprintf(f,
                 "module Game : integer;\nvar\n    integer x;\n    integer t1;\n    real r;\n    integer[8] a;\n"
                 "    integer[12] sc;\n    integer[300] big;\n    boolean flag;\n    real[4] p;\ncode\n%s    endtimer(7);\nendmodule.\n",
                 body.c_str());
    std::fclose(f);
  }
  UserHeap system;
  UserHeap* savedSystem = systemHeap;
  EXPECT(system.init(0x100000, nullptr) == 0);
  systemHeap = &system;
  stopText.clear();
  reachedEnd = false;
  ablGameHooks.removeTimer = [](int16_t) { reachedEnd = true; };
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
    runModule = address;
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
  MechWarrior* w = ::new MechWarrior;  // its vehicle null
  static TestMover mover;
  mover.pilot = w;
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
    ablGameHooks.classField = [](GameObject*, int32_t offset) -> void* {
      return offset == 0x141 ? static_cast<void*>(&weapon) : offset == 0x114 ? &inventoryAt : nullptr;
    };
    ablGameHooks.calcOptimalRange = [](GameObject*, GameObject*) -> int32_t {
      calls += 100;
      return 0;
    };
  });
  MasterComponentList = savedList;
  NumMasterComponents = savedCount;
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
  EXPECT(w->targetObject == &mover && calls == 0);  // the target set; no vehicle to work its range out again
  ::delete w;
}

// MC1-106: getalarmtriggers, gettacorder and getlasttacorder on a real pilot, where the original reads an alarm
// that isn't one of its 0x11 and writes the order's numbers wherever the script's variables lead (FIX (A)).
TEST(abl_pilots_alarms_and_orders_off_the_ends) {
  assertStops();
  MechWarrior* w = ::new MechWarrior;
  w->alarms[3].triggerCount = 2;
  w->alarms[3].triggers[0] = 77, w->alarms[3].triggers[1] = 88;
  static int32_t alarm;
  for (int32_t a : {-1, 17, 0x7fffffff, 3}) {
    alarm = a;
    // (the numbers land in the 300-word array: no script can point a variable past ABL's memory)
    std::string stop = run(
        "    x = getalarmtriggers(a);\n    x = gettacorder(-1, r, big);\n    x = getlasttacorder(-1, r, big);\n",
        [w] {
          CurWarrior = w;
          CurAlarm = alarm;
        });
    EXPECT(stop.empty());
    EXPECT(reachedEnd);
  }
  ::delete w;
}

// MC1-138: the order built-ins with no pilot selected (FIX (A), docs/fixes.md: the original calls the pilot's order
// through 0 and writes through it).
TEST(abl_pilots_orders_with_no_pilot) {
  assertStops();
  std::string stop = run(
      "    x = orderwait(2.5, true);\n    x = ordermoveto(p, true);\n    x = ordermovetoobject(528, true);\n"
      "    x = ordermovetocontact(true);\n    x = orderpowerup;\n    x = orderpowerdown;\n"
      "    x = orderattackobject(528, 1, 2, 3, true);\n    x = orderattackcontact(7, 8, 9, true);\n"
      "    x = orderwithdraw;\n",
      [] { CurWarrior = nullptr; });
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
}

// MC1-138: the order built-ins for a pilot with no unit (FIX (A): the original's status and orders read through it).
TEST(abl_pilots_orders_with_no_vehicle) {
  assertStops();
  MechWarrior* w = ::new MechWarrior;
  std::string stop = run(
      "    x = orderwait(2.5, true);\n    x = ordermoveto(p, true);\n    x = ordermovetoobject(528, true);\n"
      "    x = orderpowerup;\n    x = orderpowerdown;\n    x = orderattackobject(528, 1, 2, 3, true);\n",
      [w] { CurWarrior = w; });
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
  // (orderwithdraw reports it itself, as the original's Assert does)
  stop = run("    x = orderwithdraw;\n", [w] { CurWarrior = w; });
  EXPECT(stop.find("orderWithdraw:Warrior has no Vehicle") != std::string::npos);
  ::delete w;
}

namespace {
class NoPilotVehicle : public GroundVehicle {
 public:
  MechWarrior* getPilot() override { return nullptr; }
};
class NoPilotElemental : public GameObject {
 public:
  NoPilotElemental() { objectClass = 4, partId = 0x201; }
  MechWarrior* getPilot() override { return nullptr; }
};
class RepairBay : public TreeBuilding {
 public:
  float getRefitPoints() override { return 5.0f; }
};
}  // namespace

// MC1-143: the refit, repair, load, unload and capture built-ins with a selected unit and no pilot (FIX (A),
// docs/fixes.md: the original calls the pilot's order through 0).
TEST(abl_pilots_the_five_orders_with_no_pilot) {
  assertStops();
  static NoPilotVehicle vehicle;
  vehicle.objectClass = 3, vehicle.partId = 0x200, vehicle.canCarry = 1;
  static NoPilotElemental elemental;
  static RepairBay bay;
  bay.partId = 0x1000, bay.canRefit = 1, bay.mechBay = 0;
  static GameObject mech;
  mech.objectClass = 2, mech.partId = 0x202;
  static ObjectQueueNode node("DEFAULT");
  static ObjectQueue queue;
  static bool built = false;
  if (!built) {
    built = true;
    node.addNode(&vehicle), node.addNode(&elemental), node.addNode(&bay), node.addNode(&mech);
    queue.addList(&node);
  }
  MoverRoster[0] = &vehicle, MoverRoster[1] = &elemental, MoverRoster[2] = &mech;
  auto select = [](GameObject* current) {
    return [current] {
      objectList = &queue;
      CurObject = static_cast<BaseObject*>(current);
      ablGameHooks.needsRefit = [](GameObject*, int32_t) { return 1; };
    };
  };
  std::string stop = run(
      "    ordercapture(514, 1);\n    orderrefit(514, 1);\n    orderdeployelementals(1);\n"
      "    x = getfixed(512, 4096, 1);\n    orderloadelementals(512);\n",
      select(&vehicle));
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
  stop = run("    orderloadelementals(512);\n", select(&elemental));
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
  MoverRoster[0] = MoverRoster[1] = MoverRoster[2] = nullptr;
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

// MC1-89: the team and sensor built-ins where the original reads or writes through a team, object or sensor that
// isn't there (FIX (A), docs/fixes.md).
namespace {
// A mover the teams can count: there, awake, on a status.
class TeamMover : public TestMover {
 public:
  Team* team = nullptr;
  int32_t getExists() override { return 1; }
  int32_t getAwake() override { return 1; }
  Team* getTeam() override { return team; }
};

// The globals the built-ins reach the sides through, kept and put back.
struct SavedSides {
  Team *is = innerSphereTeam, *clan = clanTeam, *allied = alliedTeam, *home = homeTeam;
  ObjectQueue* list = objectList;
  PotentialContactManager* contacts = potentialContactManager;
  TeamHooks hooks = teamHooks;
  ~SavedSides() {
    innerSphereTeam = is, clanTeam = clan, alliedTeam = allied, homeTeam = home;
    objectList = list;
    potentialContactManager = contacts;
    teamHooks = hooks;
    createdPartRoster[0] = CreatedPartRoster{};
    currentCreatorPart = 0;
  }
};
}  // namespace

// No team made (a mission without the allies' or any side): the roster, the enemy count, the status counts, the
// targeting question and the scans of a part made late answer nothing; the original reads through address 0.
TEST(abl_teams_none_made) {
  assertStops();
  SavedSides saved;
  std::string stop = run(
      "    x = getunitmates(500, a);\n    x = getunitmates(501, a);\n    x = getunitmates(502, a);\n"
      "    x = getenemycount(500);\n    x = getenemycount(501);\n    x = getenemycount(502);\n"
      "    flag = isteamtargeting(500, 1, 2);\n    objectstatuscount(501, sc);\n    x = objectcreate(7);\n",
      [] {
        innerSphereTeam = clanTeam = alliedTeam = nullptr;
        static ObjectQueue queue;
        objectList = &queue;
        createdPartRoster[0].part = 7, createdPartRoster[0].created = 0;
        currentCreatorPart = 1;
      });
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
}

// A selected mover with no team, and an id no object has: the contact built-ins find no contact (the original calls
// through the team, and through the object, without a test). First with no team, then with one.
TEST(abl_teams_no_team_and_no_object) {
  assertStops();
  SavedSides saved;
  static TeamMover mover;
  static Team team;
  team.init();
  mover.team = nullptr;
  const char* script =
      "    x = getcontacts(a, 1, 1);\n    x = selectcontact(0, -1);\n    x = iscontact(-1, 1, true);\n"
      "    x = iscontact(9999, 1, true);\n    x = selectcontact(0, 9999);\n";
  auto select = [] {
    static ObjectQueue queue;
    objectList = &queue;
    CurObject = static_cast<BaseObject*>(&mover);
  };
  std::string stop = run(script, select);
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
  mover.team = &team;
  stop = run(script, select);
  mover.team = nullptr;
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
}

// A roster of 300 movers: the 256 moverList holds are put there and no more.
TEST(abl_teams_roster_past_the_mover_list) {
  assertStops();
  SavedSides saved;
  constexpr int32_t kMovers = 300;
  static std::vector<TeamMover> movers(kMovers);
  static Team team;
  std::vector<int32_t> ids(kMovers);
  for (int32_t i = 0; i < kMovers; i++) {
    movers[size_t(i)].partId = 0x200 + i;
    MoverRoster[i] = &movers[size_t(i)];
    ids[size_t(i)] = 0x200 + i;
  }
  team.init();
  team.roster = ids.data();
  team.rosterSize = kMovers;
  std::memset(moverList, 0, sizeof moverList);
  std::string stop = run("    x = getunitmates(500, big);\n", [&] {
    innerSphereTeam = &team;
    teamHooks.moverFromPartId = [](int32_t id) -> GameObject* { return getMoverFromPartId(id); };
  });
  team.roster = nullptr;
  std::memset(MoverRoster, 0, 4 * kMovers);
  EXPECT(stop.empty());
  EXPECT(reachedEnd);
  EXPECT(moverList[kMoverListSize - 1] == &movers[kMoverListSize - 1]);  // (the 256th is the last put)
}

// A team's counts and contacts written at an address that isn't ABL's memory: nothing written, and the count of
// the contacts still answered.
TEST(abl_teams_bridges_outside_abl_memory) {
  assertStops();
  SavedSides saved;
  static TeamMover movers[3];
  static Team team;
  int32_t ids[3] = {0x200, 0x201, 0x202};
  for (int32_t i = 0; i < 3; i++) movers[i].partId = ids[i], MoverRoster[i] = &movers[i];
  team.init();
  team.roster = ids;
  team.rosterSize = 3;
  static std::vector<_PotentialContact> records(3);
  static std::vector<BigGameObject*> owners(3);
  static PotentialContactManager* manager = ::new PotentialContactManager;  // (never deleted: it frees its owners)
  for (int32_t i = 0; i < 3; i++) {
    records[size_t(i)].index = int16_t(i), records[size_t(i)].owner = 1;
    owners[size_t(i)] = reinterpret_cast<BigGameObject*>(&movers[i]);
    team.setListEntry(team.lists.losContacts, i, int16_t(i));
  }
  team.lists.numLOSContacts = 3;
  manager->maxContacts = 3, manager->contacts = records.data(), manager->owners = owners.data();
  int32_t answer = -1;
  std::string stop = run("    x = getalarmtriggers(a);\n", [&] {
    potentialContactManager = manager;
    teamHooks.moverFromPartId = [](int32_t id) -> GameObject* { return getMoverFromPartId(id); };
    ablTeamStatusCount(&team, 0xfffffff0u);
    answer = ablTeamContacts(&team, &movers[0], 0xfffffff0u, 0, 0);
  });
  std::memset(MoverRoster, 0, 4 * 3);
  team.roster = nullptr;
  EXPECT(stop.empty());
  EXPECT(answer == 3);
}

// MC1-152: runBrain on a pilot with a brain and no vehicle: the original read the vehicle's class through address 0
// (0x6a3009). The port's: the brain runs with no object and class 0; the selection is cleared after.
TEST(abl_pilots_run_brain_with_no_vehicle) {
  assertStops();
  static MechWarrior* w;
  w = ::new MechWarrior;  // its vehicle null
  static int32_t answer, classAt;
  static bool ended;
  answer = -1, classAt = -1, ended = false;
  std::string stop = run("    x = 1;\n", [] {
    ablGameHooks.removeTimer = [](int16_t) {  // (the brain's run, then run()'s own)
      if (ended) return;
      ended = true;
      classAt = CurObjectClass + (CurObject == nullptr && CurWarrior == w ? 0 : 100);
    };
    w->brain = runModule;
    answer = w->runBrain();
  });
  EXPECT(stop.empty());
  EXPECT(ended && classAt == 0);
  EXPECT(answer == 0);
  EXPECT(CurWarrior == nullptr && CurObject == nullptr && CurObjectClass == 0);
  ::delete w;
}
