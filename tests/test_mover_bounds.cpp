// Mover's core (docs/movers.md): where the original reads or writes through address 0 or past its memory, the port's
// guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the original would
// take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <new>

#include "Lib/Heap.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/team.h"
#include "check.h"
#include "gui/events.h"

namespace {

// The heaps, and none of the teams, managers or component table until a test sets them.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  SensorSystemManager* savedSensors = sensorSystemManager;
  PotentialContactManager* savedContacts = potentialContactManager;
  Team* savedTable[3] = {TeamTable[0], TeamTable[1], TeamTable[2]};
  Team* savedHome = homeTeam;
  MasterComponent* savedComponents = MasterComponentList;
  int32_t savedNumComponents = NumMasterComponents;
  int32_t savedNumMovers = Mover::numMovers;
  SortList* savedSortList = Mover::sortList;

  World() {
    EXPECT(cache.init(0x40000, "mover objects") == 0);
    EXPECT(sys.init(0x40000, "mover system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    sensorSystemManager = nullptr, potentialContactManager = nullptr;
    TeamTable[0] = TeamTable[1] = TeamTable[2] = nullptr;
    homeTeam = nullptr;
    MasterComponentList = nullptr, NumMasterComponents = 0;
    Mover::numMovers = 1, Mover::sortList = nullptr;  // (destroy lets the last mover's sort list go: none here)
  }
  ~World() {
    objectCache = savedCache, systemHeap = savedSystem;
    sensorSystemManager = savedSensors, potentialContactManager = savedContacts;
    for (int32_t i = 0; i < 3; i++) TeamTable[i] = savedTable[i];
    homeTeam = savedHome;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    Mover::numMovers = savedNumMovers, Mover::sortList = savedSortList;
    cache.destroy();
    sys.destroy();
  }
};

// A mover in our own memory (the sanitizer sees past it and after it), constructed, no init.
Mover* newMover() { return ::new Mover; }
// Let go: its destructor runs destroy.
void deleteMover(Mover* m) {
  Mover::numMovers = 1;
  m->~Mover();
  ::operator delete(static_cast<void*>(m));
}

}  // namespace

// A mover that changed sides leaves its ECM and jammer on its old team's lists (setTeam adds new ones and never takes
// the old ones off); destroyed, the original's lists go on naming its freed block, and the team's ECM check reads it.
// The port's destroy takes every tracker naming it off all three teams' lists.
TEST(mover_destroy_takes_its_old_sides_trackers) {
  World world;
  MasterComponentList = new MasterComponent[0x30]();
  NumMasterComponents = 0x30;
  MasterComponentList[0x26].sensor.range = 1000.0f;
  MasterComponentList[0x26].sensor.effect = 0.5f;
  Team* teams[2];
  for (int32_t i = 0; i < 2; i++) {
    teams[i] = new Team;
    teams[i]->init(i, 4);
    TeamTable[i] = teams[i];
  }
  Mover* m = newMover();
  auto* items = new MoverInventoryItem[2];
  items[0].masterId = items[1].masterId = 0x26;
  m->inventory = items;
  m->ecmItem = 0, m->jammerItem = 1;
  m->flags = 7;
  m->setTeam(teams[0]);
  m->setTeam(teams[1]);
  EXPECT(teams[0]->ecmList != nullptr && teams[0]->ecmList->object == m);
  EXPECT(teams[0]->jammerList != nullptr && teams[0]->jammerList->object == m);
  EXPECT(teams[0]->getECMEffect(m->position) == 0.5f);  // (it still jams for its old side while it lives)
  EXPECT(m->ecm == teams[1]->ecmList && m->jammer == teams[1]->jammerList);
  m->inventory = nullptr;  // (destroy frees it to objectCache: ours is ordinary memory)
  delete[] items;
  deleteMover(m);
  for (Team* t : teams) EXPECT(t->ecmList == nullptr && t->jammerList == nullptr);
  EXPECT(teams[0]->getECMEffect({0.0f, 0.0f, 0.0f}) == 1.0f);
  for (Team* t : teams) {
    t->destroy();
    delete t;
  }
  delete[] MasterComponentList;
  MasterComponentList = nullptr;
}

// setPartId outside the roster (ids 0x200 to 0xfff): the original writes 0x007df6c0 + 4 * id, another table's
// memory; getMoverFromPartId of ids 1 to 0x1ff reads the bytes before the roster. The port leaves both alone.
TEST(mover_part_ids_outside_the_roster) {
  World world;
  Mover* m = newMover();
  BaseObject* first = MoverRoster[0];
  BaseObject* last = MoverRoster[0xdff];
  for (int32_t id : {-1, 0, 5, 0x1ff, 0x1000, 0x7fffffff}) {
    m->setPartId(id);
    EXPECT(m->partId == id && MoverRoster[0] == first && MoverRoster[0xdff] == last);
    EXPECT(getMoverFromPartId(id) == nullptr);
  }
  m->setPartId(0xfff);
  EXPECT(MoverRoster[0xdff] == m && getMoverFromPartId(0xfff) == m);
  MoverRoster[0xdff] = last;
  deleteMover(m);
}

// The ammo table's getters with an index outside it: the original reads past its block. The port's give 0.
TEST(mover_ammo_type_past_its_table) {
  World world;
  Mover* m = newMover();
  auto* totals = new int32_t[6]{1, 2, 3, 4, 5, 6};
  m->ammoTypeTotals = totals;
  m->numAmmoTypes = 2;
  EXPECT(m->getAmmoType(1) == 4 && m->getAmmoTypeTotal(1) == 5 && m->getAmmoTypeStart(1) == 6);
  for (int32_t i : {-1, 2, 100}) {
    EXPECT(m->getAmmoType(i) == 0 && m->getAmmoTypeTotal(i) == 0 && m->getAmmoTypeStart(i) == 0);
  }
  m->ammoTypeTotals = nullptr;
  EXPECT(m->getAmmoType(0) == 0);
  delete[] totals;
  deleteMover(m);
}

// What the original reaches through address 0: no team (setTeam, lineOfSight, destroy with an ECM or jammer), no
// pilot (setPilot, isWithdrawing), no home team (disable), no interface name (getVitalInfo), no type (setPosition
// off the map), no sensor manager (destroy with a sensor). The port's skip it.
TEST(mover_with_none_of_its_parts) {
  World world;
  Mover* m = newMover();
  EXPECT(m->setTeam(nullptr) == 0 && m->team == nullptr);
  EXPECT(m->lineOfSight(vector_3d{1.0f, 2.0f, 0.0f}) == 0 && m->lineOfSight(m) == 0);
  m->setPilot(nullptr);
  EXPECT(m->pilot == nullptr && m->isWithdrawing() == 0);
  m->disable(1);
  EXPECT(m->status == 1 && m->disableThisFrame == 1);
  EXPECT(m->getVitalInfo(nullptr) > 0);
  m->checkMapEdge = 1;
  m->objectType = nullptr;
  vector_3d far{1.0e6f, 0.0f, 0.0f};
  m->setPosition(far);
  SensorSystem sensor;
  sensor.init();
  _SystemTracker ecm, jammer;
  m->sensor = &sensor, m->ecm = &ecm, m->jammer = &jammer;
  deleteMover(m);
  sensor.destroy();
}
