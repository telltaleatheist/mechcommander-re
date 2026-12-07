// The teams, sensors, potential contacts and commanders (docs/teams.md): where the original reads or writes through
// address 0, past its memory or loops for ever, the port's guards (FIX (A), docs/fixes.md). Each runs a case the
// original would take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/Sortlist.h"
#include "Object/artlry.h"
#include "Object/cmponent.h"
#include "Object/comndr.h"
#include "Object/contact.h"
#include "Object/gameobj.h"
#include "Object/group.h"
#include "Object/team.h"
#include "Terrain/terrain.h"
#include "check.h"
#include "gui/events.h"
#include "main.h"

namespace {

std::string asserts;  // the Asserts' and Fatals' texts (each answered "ignore")

// A unit: BigGameObject (its object our own memory, so the sanitizer sees past it) with a pilot to answer.
class Unit : public BigGameObject {
 public:
  MechWarrior* pilot = nullptr;
  MechWarrior* getPilot() override { return pilot; }
};

// A world with the heaps and nothing else the teams reach until a test sets it: no managers, teams, hooks,
// component table, map or home team.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  PotentialContactManager* savedContacts = potentialContactManager;
  SensorSystemManager* savedSensors = sensorSystemManager;
  Team* savedTable[3] = {TeamTable[0], TeamTable[1], TeamTable[2]};
  Team *savedClan = clanTeam, *savedIS = innerSphereTeam, *savedAllied = alliedTeam, *savedHome = homeTeam;
  TeamHooks savedTeamHooks = teamHooks;
  ContactHooks savedContactHooks = contactHooks;
  MoverGroupHooks savedGroupHooks = groupHooks;
  MasterComponent* savedComponents = MasterComponentList;
  int32_t savedNumComponents = NumMasterComponents;
  int32_t savedNumSensors = SensorSystem::numSensors;
  SortList* savedSortList = SensorSystem::sortList;
  SortList* savedContactSort = ContactSortList;
  ScenarioMap* savedMap = GameMap;
  int32_t savedTurn = events.turn;
  float savedTime = events.scenarioTime;
  AssertHooks savedAsserts = assertHooks;
  std::string dir;
  std::vector<Unit*> units;
  std::vector<SensorSystem*> sensors;

  World() {
    asserts.clear();
    dir = std::string(MCG_TEST_TMP) + "/teams_bounds";
    std::filesystem::create_directories(dir);
    setWriteFolder(dir);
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
      asserts += std::string(assertState.exceptionText ? assertState.exceptionText : "") + "\n";
      assertState.errorReturn = ERROR_RETURN_IGNORE;
    };
    EXPECT(cache.init(0x40000, "teams objects") == 0);
    EXPECT(sys.init(0x40000, "teams system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    potentialContactManager = nullptr, sensorSystemManager = nullptr;
    TeamTable[0] = TeamTable[1] = TeamTable[2] = nullptr;
    clanTeam = innerSphereTeam = alliedTeam = homeTeam = nullptr;
    teamHooks = TeamHooks{}, contactHooks = ContactHooks{}, groupHooks = MoverGroupHooks{};
    // (the units here are stand-ins: no inventory, group or pilot to read)
    teamHooks.moverFromPartId = [](int32_t) -> GameObject* { return nullptr; };
    teamHooks.lastTarget = [](MechWarrior*) -> GameObject* { return nullptr; };
    teamHooks.scenarioPartCount = [](void*) -> uint32_t { return 0; };
    teamHooks.scenarioPartObject = [](void*, uint32_t) -> GameObject* { return nullptr; };
    teamHooks.scenarioPartTeam = [](void*, uint32_t) -> int8_t { return 0; };
    contactHooks.sensorSlot = [](GameObject*) -> uint8_t { return 0xff; };
    contactHooks.ecmSlot = [](GameObject*) -> uint8_t { return 0xff; };
    contactHooks.slotBroken = [](GameObject*, uint8_t) -> int32_t { return 0; };
    contactHooks.slotMasterId = [](GameObject*, uint8_t) -> uint8_t { return 0; };
    groupHooks.moverGroup = [](GameObject*) -> MoverGroup* { return nullptr; };
    groupHooks.setLocalMoverId = [](GameObject*, int32_t) {};
    MasterComponentList = nullptr, NumMasterComponents = 0;
    SensorSystem::numSensors = 0, SensorSystem::sortList = nullptr, ContactSortList = nullptr;
    GameMap = nullptr;
    events.turn = 10, events.scenarioTime = 100.0f;
  }
  ~World() {
    for (Unit* u : units) delete u;
    for (SensorSystem* s : sensors) {
      s->destroy();
      delete s;
    }
    if (ContactSortList != nullptr) {
      ContactSortList->destroy();
      delete ContactSortList;
    }
    objectCache = savedCache, systemHeap = savedSystem;
    potentialContactManager = savedContacts, sensorSystemManager = savedSensors;
    for (int32_t i = 0; i < 3; i++) TeamTable[i] = savedTable[i];
    clanTeam = savedClan, innerSphereTeam = savedIS, alliedTeam = savedAllied, homeTeam = savedHome;
    teamHooks = savedTeamHooks, contactHooks = savedContactHooks, groupHooks = savedGroupHooks;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    SensorSystem::numSensors = savedNumSensors, SensorSystem::sortList = savedSortList;
    ContactSortList = savedContactSort;
    GameMap = savedMap;
    events.turn = savedTurn, events.scenarioTime = savedTime;
    assertHooks = savedAsserts;
    cache.destroy();
    sys.destroy();
    setWriteFolder("");
  }
  // A unit of a class (2 a mech, 9 a plain object) at a spot, awake and there (deleted with the world).
  Unit* unit(int32_t objectClass, int32_t partId, float x = 0, float y = 0) {
    auto* u = new (0x200u) Unit;
    u->init();
    u->objectClass = objectClass;
    u->partId = partId;
    u->position = {x, y, 0.0f};
    u->flags = 7;
    units.push_back(u);
    return u;
  }
  // A sensor, init() run (destroyed with the world).
  SensorSystem* sensor() {
    auto* s = new SensorSystem;
    s->init();
    sensors.push_back(s);
    return s;
  }
  // The potential contact manager, init from a FIT file with that count (deleted by the test).
  PotentialContactManager* contacts(int32_t count) {
    const std::string name = dir + "/contacts.fit";
    std::ofstream(name, std::ios::binary) << "FITini\r\n[PotentialContactManager]\r\nl MaxPotentialContacts="
                                          << count << "\r\nFITend\r\n";
    auto* f = new FitIniFile;
    EXPECT(f->open(name.c_str(), READ) == 0);
    auto* m = new PotentialContactManager;
    m->init(f);
    f->close();
    f->FitIniFile::~FitIniFile();
    File::operator delete(f);
    return m;
  }
};

// A heap with no room left.
struct FullHeap {
  UserHeap heap;
  FullHeap() {
    EXPECT(heap.init(0x1000, "teams full") == 0);
    while (heap.malloc(0x20) != nullptr) {
    }
  }
  ~FullHeap() { heap.destroy(); }
};

uint32_t wordBefore(const void* p) {
  uint32_t w;
  std::memcpy(&w, static_cast<const uint8_t*>(p) - 4, 4);
  return w;
}

}  // namespace

// removeSensor with a sensor not in the table (-1, as one removed twice, or -3): the original writes before the
// table (-1 is the heap block's header) and still moves the last sensor, whose place becomes -1 (kept); a count out
// of step with the table, its last slot empty: the original writes at address 0x10.
TEST(teams_remove_sensor_not_in_its_table) {
  World world;
  auto* team = new Team;
  team->init(0, 4);
  SensorSystem* s[3];
  for (SensorSystem*& x : s) team->addSensor(x = world.sensor());
  EXPECT(team->numSensors == 3 && s[2]->teamIndex == 2);
  const uint32_t header = wordBefore(team->sensorBlocks);
  SensorSystem* stray = world.sensor();
  team->removeSensor(stray);
  EXPECT(team->numSensors == 2 && wordBefore(team->sensorBlocks) == header);
  EXPECT(s[2]->teamIndex == -1 && team->sensors[2] == nullptr && team->sensorBlocks[2] == 0);
  EXPECT(team->sensors[0] == s[0] && team->sensors[1] == s[1]);
  stray->teamIndex = -3;
  team->removeSensor(stray);
  EXPECT(team->numSensors == 1 && s[1]->teamIndex == -3 && team->sensors[1] == nullptr);
  EXPECT(wordBefore(team->sensorBlocks) == header);
  team->numSensors = 2;  // (out of step: its slot 1 empty)
  team->removeSensor(s[0]);
  EXPECT(team->numSensors == 1 && team->sensors[0] == nullptr && s[0]->teamIndex == -1);
  team->destroy();
  delete team;
}

// addSensor to a full team: the Fatal, and the original writes past the table; a team made with no heap (or too
// many sensors for one) has no table and takes none.
TEST(teams_add_sensor_past_its_table) {
  World world;
  auto* team = new Team;
  team->init(0, 2);
  SensorSystem* a = world.sensor();
  SensorSystem* b = world.sensor();
  SensorSystem* c = world.sensor();
  team->addSensor(a);
  team->addSensor(b);
  team->addSensor(c);
  EXPECT(asserts.find("Too Many Sensors") != std::string::npos);
  EXPECT(team->numSensors == 2 && c->teamIndex == -1);
  team->destroy();
  team->init();
  systemHeap = nullptr;
  team->init(1, 4);
  EXPECT(team->sensors == nullptr && team->sensorsBlock == 0);
  team->addSensor(c);
  EXPECT(team->numSensors == 0 && c->teamIndex == -1);
  systemHeap = &world.sys;
  team->init();
  team->init(1, 0x40000000);
  EXPECT(team->sensors == nullptr);
  team->addSensor(c);
  EXPECT(team->numSensors == 0);
  team->destroy();
  delete team;
}

// statusCount with a roster id no mover has (the Assert; the original then calls through address 0) and a mover
// whose status is past the table (the Fatal; the original counts it past the counts).
TEST(teams_status_count_with_no_mover) {
  World world;
  static Unit* found;
  found = world.unit(2, 7);
  found->status = 9;
  teamHooks.moverFromPartId = [](int32_t id) -> GameObject* { return id == 7 ? found : nullptr; };
  auto* team = new Team;
  team->rosterSize = 3;
  team->roster = static_cast<int32_t*>(systemHeap->malloc(12));
  team->roster[0] = 5, team->roster[1] = 7, team->roster[2] = 9;
  auto* counts = new int32_t[9]();
  team->statusCount(counts);
  EXPECT(asserts.find("NULL roster object") != std::string::npos);
  EXPECT(asserts.find("Status out of bounds") != std::string::npos);
  for (int32_t i = 0; i < 9; i++) EXPECT(counts[i] == 0);
  delete[] counts;
  team->destroy();
  delete team;
}

// addLOSContact: at 500 (the sensor list's count checked, not its own) its entry goes over its count, as the
// original's (kept); far past, the original writes past the team; a team id outside 0 to 2 writes past the
// contact's places.
TEST(teams_los_list_past_its_bytes) {
  World world;
  auto* team = new Team;
  team->id = 2;
  auto* c = new _PotentialContact;
  c->init();
  c->index = 7;
  team->lists.numLOSContacts = MAX_TEAM_CONTACTS;
  team->addLOSContact(c);
  EXPECT(team->lists.numLOSContacts == 8 && c->teamIndex[2] == 7);
  const auto* base = reinterpret_cast<uint8_t*>(&team->lists);
  const int32_t past = int32_t((reinterpret_cast<uint8_t*>(team) + sizeof(Team) - base) / 2);
  team->lists.numLOSContacts = past;
  team->addLOSContact(c);
  EXPECT(team->lists.numLOSContacts == past + 1 && c->teamIndex[2] == uint16_t(past));
  team->lists.numSensorContacts = 0;
  team->id = 7;
  _PotentialContact before = *c;
  team->lists.numLOSContacts = 0;
  team->addLOSContact(c);
  team->addSensorContact(c);
  team->removeLOSContact(c);
  team->removeSensorContact(c);
  EXPECT(std::memcmp(&before, c, sizeof before) == 0);
  EXPECT(team->lists.numLOSContacts == 1 && team->lists.numSensorContacts == 1);
  team->removeLOSContact(past);  // (no manager: no contact)
  EXPECT(team->lists.numLOSContacts == 0);
  delete c;
  delete team;
}

// A sensor's contact guards: a team slot outside 0 to 2 or an id past the contact's 65 places (the original writes
// past them), a place past its list, and clearSensorContacts with no manager (the original loops for ever).
TEST(teams_sensor_contact_guards) {
  World world;
  SensorSystem* s = world.sensor();
  auto* c = new _PotentialContact;
  c->init();
  c->index = 3;
  const _PotentialContact before = *c;
  s->teamSlot = -1;
  s->addSensorContact(c);
  s->teamSlot = 0;
  s->id = 70;
  s->addSensorContact(c);
  EXPECT(s->numContacts == 0 && std::memcmp(&before, c, sizeof before) == 0);
  s->id = 2;
  s->addSensorContact(c);
  EXPECT(s->numContacts == 1 && c->sensorIndex[2] == 0 && c->contactCount[0] == 1);
  s->removeSensorContact(250);
  s->clearSensorContacts();  // (no manager: the remove does nothing)
  EXPECT(s->numContacts == 1);
  delete c;
}

// getSkilledRange with the mover's range band past 2: the original reads the sensor's other fields as a range.
TEST(teams_skilled_range_band_past_2) {
  World world;
  contactHooks.sensorRangeIndex = [](GameObject*) { return 5; };
  SensorSystem* s = world.sensor();
  s->owner = world.unit(2, 1);
  s->setRange(300.0f);
  EXPECT(s->getSkilledRange() == 300.0f && s->targetTurn == -1);
}

// onSensors with the mover's ECM a component past the table: the original reads past it (here, no ECM).
TEST(teams_ecm_component_past_the_table) {
  World world;
  MasterComponentList = new MasterComponent[2]();
  NumMasterComponents = 2;
  contactHooks.sensorSlot = [](GameObject*) -> uint8_t { return 0; };
  contactHooks.ecmSlot = [](GameObject*) -> uint8_t { return 1; };
  contactHooks.slotMasterId = [](GameObject*, uint8_t) -> uint8_t { return 40; };
  SensorSystem* s = world.sensor();
  s->owner = world.unit(2, 1);
  s->teamIndex = 0;
  s->setRange(100.0f);
  EXPECT(s->onSensors(world.unit(2, 2, 50.0f)) == 1);
  EXPECT(s->onSensors(world.unit(2, 3, 1000.0f)) == 0);  // (300 m: world units are 0.3 m)
  delete[] MasterComponentList;
  MasterComponentList = nullptr;
}

// The managers, trackers, commanders and groups with no heap (none made); a jammer or ECM with none (the Fatal; the
// original fills in a tracker at address 0); the managers' tables with no room (the Fatals; the original writes
// them at address 0, or hands out address 0 as a sensor or a contact).
TEST(teams_managers_without_their_heaps) {
  World world;
  objectCache = nullptr;
  EXPECT(new PotentialContactManager == nullptr && new SensorSystemManager == nullptr);
  EXPECT(new SensorSystem == nullptr);
  objectCache = &world.cache;
  systemHeap = nullptr;
  EXPECT(new _SystemTracker == nullptr && new Commander == nullptr && new MoverGroup == nullptr);
  auto* team = new Team;
  Unit* u = world.unit(2, 1);
  EXPECT(team->addJammer(u, 0) == nullptr && team->addECM(u, 0) == nullptr);
  EXPECT(team->jammerList == nullptr && team->ecmList == nullptr);
  EXPECT(asserts.find("Cannot allocate SystemTracker") != std::string::npos);
  systemHeap = &world.sys;
  delete team;

  // The sensors' table with room for a few sensors: the rest none, and none handed out past them.
  auto* manager = new SensorSystemManager;
  UserHeap small;
  EXPECT(small.init(0x1000, "teams small") == 0);
  objectCache = &small;
  manager->init(nullptr);
  std::vector<SensorSystem*> made;
  for (SensorSystem* s : manager->table)
    if (s != nullptr) made.push_back(s);
  EXPECT(!made.empty() && made.size() < size_t(MAX_SENSORS));
  for (size_t i = 0; i < made.size(); i++) EXPECT(manager->newSensor() == made[i]);
  EXPECT(manager->newSensor() == nullptr);
  manager->freeSensor(made[0]);  // onto the empty list
  EXPECT(manager->freeList == made[0] && made[0]->next == nullptr);
  for (SensorSystem* s : made) {
    s->destroy();
    delete s;
  }
  objectCache = &world.cache;
  small.destroy();
  delete manager;
  manager = new SensorSystemManager;
  {
    FullHeap full;
    objectCache = &full.heap;
    manager->init(nullptr);
    EXPECT(asserts.find("No RAM For Sensor System Manager") != std::string::npos);
    EXPECT(manager->blocks == nullptr && manager->numFree == 0);
    EXPECT(manager->newSensor() == nullptr && asserts.find("No More Free Sensors") != std::string::npos);
    objectCache = &world.cache;
  }
  delete manager;

  // The contacts: too few, and no room for the array.
  PotentialContactManager* contacts = world.contacts(1);
  EXPECT(asserts.find("Way too few contacts") != std::string::npos && contacts->contacts == nullptr);
  delete contacts;
  asserts.clear();
  {
    // A manager whose array doesn't fit: init's Fatal, and no contact handed out.
    UserHeap small2;
    EXPECT(small2.init(0x1000, "teams small") == 0);
    objectCache = &small2;
    PotentialContactManager* m = world.contacts(200);
    EXPECT(asserts.find("No RAM For Potential Contact Manager") != std::string::npos && m->contacts == nullptr);
    EXPECT(m->add(0, u, 0) == nullptr && asserts.find("No More Free Potential Contacts") != std::string::npos);
    delete m;
    objectCache = &world.cache;
    small2.destroy();
  }
}

// The potential contacts' sides and teams outside 0 to 2 (the original's would be the manager's next fields, or the
// stack past its table), a contact naming a sensor with no sensor manager (the original calls through address 0),
// and records by index or address outside the array.
TEST(teams_contact_sides_and_teams_outside_0_to_2) {
  World world;
  PotentialContactManager* m = world.contacts(8);
  EXPECT(m->contacts != nullptr && m->numFree == 8);
  _PotentialContact* const freeBefore = m->freeList;
  _PotentialContact* c = m->add(5, world.unit(2, 1), 0);
  EXPECT(c == freeBefore && c->next == 0 && m->lists[0] == nullptr && m->lists[1] == nullptr);
  EXPECT(m->lists[2] == nullptr && m->freeList == m->byIndex(1));
  int32_t counts[3] = {9, 9, 9};
  EXPECT(m->getContactCounts(counts, 7, 0) == 0 && counts[0] == 0 && counts[1] == 0 && counts[2] == 0);
  m->move(c, -2, 1);
  EXPECT(m->lists[0] == nullptr && m->lists[1] == nullptr && m->lists[2] == nullptr && c->side == -2);
  c->sensorIndex[4] = 0;
  m->remove(c);
  EXPECT(m->numFree == 8 && m->freeList == c);
  EXPECT(m->byIndex(-1) == nullptr && m->byIndex(8) == nullptr);
  EXPECT(m->at(m->addressOf(m->byIndex(2)) + 1) == nullptr && m->at(m->addressOf(m->byIndex(7)) + 0x60) == nullptr);
  m->destroy();
  delete m;
}

// A commander whose groups couldn't be made (a full heap: the original calls through address 0), a group id past
// the 32, and a group whose count is past its 12 places (the original reads on past the group).
TEST(teams_commander_groups_guards) {
  World world;
  auto* commander = new Commander;
  {
    FullHeap full;
    systemHeap = &full.heap;
    commander->init();
    systemHeap = &world.sys;
  }
  for (MoverGroup* g : commander->groups) EXPECT(g == nullptr);
  EXPECT(commander->setGroup(3, 0, nullptr, 0) == 0);
  EXPECT(asserts.find("setGroup has null group") != std::string::npos);
  EXPECT(commander->setGroup(40, 0, nullptr, 0) == 0 && asserts.find("bad id in setGroup") != std::string::npos);
  EXPECT(commander->getGroup(40) == nullptr && commander->getGroup(-1) == nullptr);
  commander->setLocalMoverId(2);
  commander->addToGUI(1);
  commander->destroy();
  commander->init();
  static int32_t calls;
  calls = 0;
  groupHooks.setLocalMoverId = [](GameObject*, int32_t) { calls++; };
  commander->groups[0]->numMovers = 20;
  commander->setLocalMoverId(2);
  EXPECT(calls == MAX_MOVERGROUP_COUNT);
  commander->destroy();
  delete commander;
}

// buildRoster with a part that has no object (the original reads its class through address 0), and with no room
// for the roster (the Fatal; the original writes the ids through address 0).
TEST(teams_roster_with_a_part_with_no_object) {
  World world;
  static std::vector<GameObject*> parts;
  parts = {nullptr, nullptr, world.unit(2, 11), world.unit(9, 12), world.unit(3, 13)};
  teamHooks.scenarioPartCount = [](void*) { return uint32_t(parts.size() - 1); };
  teamHooks.scenarioPartObject = [](void*, uint32_t part) { return parts[part]; };
  teamHooks.scenarioPartTeam = [](void*, uint32_t) -> int8_t { return 0; };
  auto* team = new Team;
  team->buildRoster(nullptr);
  EXPECT(team->rosterSize == 2 && team->roster[0] == 11 && team->roster[1] == 13);
  {
    FullHeap full;
    team->destroy();
    systemHeap = &full.heap;
    team->buildRoster(nullptr);
    EXPECT(asserts.find("No Memory for Team Roster") != std::string::npos);
    EXPECT(team->rosterSize == 0 && team->roster == nullptr);
    systemHeap = &world.sys;
  }
  team->destroy();
  delete team;
}

// calcEscapeVector with more than 100 movers: the original's distances and vectors run on past their arrays.
TEST(teams_escape_vector_past_100_movers) {
  World world;
  static std::vector<Unit*> movers;
  movers.clear();
  for (int32_t i = 0; i < 120; i++) movers.push_back(world.unit(2, i + 1, float(i % 11) * 30.0f, float(i) * 7.0f));
  teamHooks.moverFromPartId = [](int32_t id) -> GameObject* {
    return id >= 1 && id <= int32_t(movers.size()) ? movers[size_t(id - 1)] : nullptr;
  };
  auto* team = new Team;
  team->rosterSize = 120;
  team->roster = static_cast<int32_t*>(systemHeap->malloc(120 * 4));
  for (int32_t i = 0; i < 120; i++) team->roster[i] = i + 1;
  Unit* me = world.unit(2, 500, 100.0f, -50.0f);
  const vector_3d v = team->calcEscapeVector(me, 1.0e6f);
  EXPECT(std::fabs(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) - 1.0f) < 1e-4f);
  team->destroy();
  delete team;
  movers.clear();
}

// getContacts with more than 200 contacts: the original writes its sort values on past its 200 (into the teams'
// pointers) and reads its sorted list on past its 200; here those past 200 keep their place.
TEST(teams_contacts_past_200) {
  World world;
  PotentialContactManager* m = world.contacts(260);
  potentialContactManager = m;
  auto* team = new Team;
  team->id = 0;
  Unit* looker = world.unit(2, 1000);
  for (int32_t i = 0; i < 250; i++) {
    _PotentialContact* c = m->add(1, world.unit(2, i + 1, float(250 - i), 0.0f), 0);
    team->addLOSContact(c);
  }
  auto* list = new int32_t[250]();
  EXPECT(team->getContacts(looker, list, 0, 0) == 250 && list[0] == 1 && list[249] == 250);
  EXPECT(team->getContacts(looker, list, 0, 2) == 250);
  EXPECT(list[0] == 200 && list[199] == 1 && list[200] == 201 && list[249] == 250);
  delete[] list;
  delete team;
  potentialContactManager = nullptr;
  m->destroy();
  delete m;
}

// MC1-85: CallArtillery for a commander not made, or past CommanderTable's 6 (the original read the slot past the
// table, HomeCommander, and called through it), and for one whose strike no type manager makes; an artillery piece
// made and destroyed with no sensor manager (the original called newSensor and freeSensor through address 0).
TEST(teams_artillery_commanders_and_sensors_with_none) {
  World w;
  Commander* savedTable[MAX_COMMANDERS];
  std::memcpy(savedTable, CommanderTable, sizeof savedTable);
  const int32_t savedCount = NumCommanders;
  Commander* const savedHome = HomeCommander;
  ObjectTypeManager* const savedTypes = objectTypeManager;
  std::memset(CommanderTable, 0, sizeof CommanderTable);
  NumCommanders = MAX_COMMANDERS, HomeCommander = nullptr, objectTypeManager = nullptr;
  for (int32_t id : {0, 5, MAX_COMMANDERS, MAX_COMMANDERS + 1, -1})
    CallArtillery(id, 1, vector_3d{0, 0, 0}, 10, 0);
  // A commander with strikes, its strike made by no type manager: one taken, nothing called through.
  Commander c;
  c.numLargeStrikes = 2;
  CommanderTable[2] = &c;
  CallArtillery(2, 1, vector_3d{0, 0, 0}, 10, 0);
  EXPECT(c.numLargeStrikes == 1);
  std::memcpy(CommanderTable, savedTable, sizeof savedTable);
  NumCommanders = savedCount, HomeCommander = savedHome, objectTypeManager = savedTypes;

  // An artillery piece with a sensor range: no manager hands it a sensor; one given it is let go to none.
  // (The type never torn down: its destroy lets go of shapes through the sprite manager, none here.)
  alignas(ArtilleryType) static unsigned char typeBytes[sizeof(ArtilleryType)];
  auto* type = ::new (typeBytes) ArtilleryType;
  type->nominalSensorRange = 300.0f;
  Artillery art;
  art.objectType = type;
  art.justCreated = 1;
  art.alignment = 1;
  Team team;
  innerSphereTeam = &team;
  art.setJustCreated();
  EXPECT(art.sensor == nullptr);
  auto* sensor = ::new SensorSystem;  // (its own new takes objectCache's block: this one our own memory)
  art.sensor = sensor;
  art.destroy();
  EXPECT(art.sensor == nullptr);
  EXPECT(sensor->team == nullptr);
  ::delete sensor;
  innerSphereTeam = nullptr;
  art.objectType = nullptr;
}

// A unit with no pilot whose scan finds something: the original has its pilot radio the contact, reading through
// address 0. The port's says nothing; the contact is still taken.
TEST(teams_scan_by_a_unit_with_no_pilot) {
  World world;
  const int32_t savedSuccess = SensorAutomaticSuccess;
  SensorAutomaticSuccess = 1;
  contactHooks.sensorSlot = [](GameObject*) -> uint8_t { return 0; };
  PotentialContactManager* m = world.contacts(8);
  potentialContactManager = m;
  Team mine, theirs;
  Unit* owner = world.unit(2, 1);
  owner->alignment = 0, owner->team = &mine;
  Unit* other = world.unit(2, 2, 50.0f);
  other->team = &theirs;
  _PotentialContact* c = m->add(0, other, 0);
  EXPECT(c != nullptr && m->lists[0] == c);
  SensorSystem* s = world.sensor();
  s->owner = owner, s->team = &mine;
  s->teamIndex = 0, s->teamSlot = 0, s->id = 0;
  s->setRange(100.0f);
  events.scenarioTime = 120.0f;
  s->updateScan(1);
  EXPECT(s->numContacts == 1 && c->sensorIndex[0] == 0 && s->totalContacts == 1);
  EXPECT(s->lastScanTime == 120.0f);
  s->clearSensorContacts();
  potentialContactManager = nullptr;
  m->destroy();
  delete m;
  SensorAutomaticSuccess = savedSuccess;
}
