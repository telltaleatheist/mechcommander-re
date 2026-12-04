// The game's built-ins (MC1-54) for tests/differential/test_abl_game.py: the real built-ins put back over the
// stand-ins tests/probe_abl.cpp sets, stand-in objects whose virtual functions log each call and answer what the
// test set, and ablGameHooks logging each call into the world the same way the original's stubs do (docs/abl.md,
// "The game's built-ins").
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <vector>

#include "Object/artlry.h"
#include "Object/bridge.h"
#include "Object/gameobj.h"
#include "Object/objque.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "abl/ablgame.h"
#include "abl/ablgen.h"

#define PROBE extern "C" __attribute__((visibility("default")))

namespace {
// The real built-ins, as linked, before any setup puts stand-ins over them.
struct RealRoutines {
  AblGameRoutine table[0xc9];
  RealRoutines() { std::memcpy(table, ablGameRoutines, sizeof table); }
} realRoutines;

// The log: (code, then up to nine values). An object's virtual call: its vtable slot, its part id, its arguments.
// The world's calls: the codes below (the test's own).
using Entry = std::array<int64_t, 10>;
std::vector<Entry> glog;
void L(std::initializer_list<int64_t> values) {
  Entry e{};
  size_t i = 0;
  for (int64_t v : values) e[i++] = v;
  glog.push_back(e);
}
int64_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
float fromBits(int32_t b) {
  float f;
  std::memcpy(&f, &b, 4);
  return f;
}
enum : int64_t {
  GROUP_MOVERS = 0x1000, GROUP_STATUS, SET_STRIKES, TEAM_ROSTER, TEAM_SCAN, TEAM_STATUS, TEAM_TARGETING,
  CREATE_OBJECT = 0x1008, SET_OBJ_TIMER, CHECK_OBJ_TIMER, SET_OBJ_STATUS, CHECK_OBJ_STATUS, SET_OBJ_TYPE,
  CHECK_OBJ_TYPE, SET_OBJ_POS, ACTIVATE_MECH, CALL_STRIKE, MUSIC, STOP_MUSIC, SFX, VIDEO, BETTY, ADD_TIMER,
  REMOVE_TIMER, ELEVATION, MARK_SEEN,
};

// The teams: 0 the Clans', 1 the allies', 2 the Inner Sphere's (a test's own, kept apart from the game's).
TeamStandIn teams[3];
int32_t teamEnemies[3];
std::vector<GameObject*> teamRosters[3];
int64_t teamIndex(Team* t) {
  for (int i = 0; i < 3; i++)
    if (reinterpret_cast<Team*>(&teams[i]) == t) return i;
  return -1;
}
// The commanders' groups (commander * 32 + group) and their movers.
std::map<int32_t, std::vector<GameObject*>> groups;
// The pilots' statuses (their +0x34), by index; a pilot's pointer is its slot here.
int32_t pilots[16];
// The commanders' strikes left (small, large, sensor, camera drone), as their +0x8c to +0x98.
int32_t strikes[3][4];
struct World {
  int32_t numCommanders = 0, fireRangeWord = 0, network = 0;
  float elevation = 0;
} world;

class GObj : public GameObject {
 public:
  using GameObject::lineOfSight;
  int32_t awake = 0, exists = 0, disabled = 0, destroyed = 0, withdrawing = 0, commander = 0, side = 0;
  int32_t control = 0, groupId = 0, team = -1, pilot = -1, moverGroup = -1;
  ObjectType* type = nullptr;
  float x = 0, y = 0, z = 0, distance = 0;
  std::set<int32_t> sees;
  static void operator delete(void* p) { ::operator delete(p); }
  ~GObj() override;
  ObjectType* getObjectType() override {
    L({0x10, partId});
    return type;
  }
  int32_t underPlayerControl() override {
    L({0x2c, partId});
    return control;
  }
  int32_t getGroupId() override {
    L({0x30, partId});
    return groupId;
  }
  void setAwake(int32_t a) override {
    L({0x38, partId, a});
    awake = a;
  }
  Team* getTeam() override {
    L({0x68, partId});
    return team < 0 ? nullptr : reinterpret_cast<Team*>(&teams[team]);
  }
  vector_3d getPosition() override {
    L({0x6c, partId});
    vector_3d p;
    p.x = x, p.y = y, p.z = z;
    return p;
  }
  // A stand-in: the position moved by the distance in x and the angle in y; z the flags' low byte.
  vector_3d relativePosition(float angle, float dist, uint32_t flags) override {
    L({0x70, partId, bits(angle), bits(dist), flags});
    vector_3d p;
    p.x = float(double(x) + double(dist)), p.y = float(double(y) + double(angle)), p.z = float(flags & 0xff);
    return p;
  }
  void setPotentialContact(int32_t level) override { L({0x80, partId, level}); }
  int32_t isDisabled() override {
    L({0xb8, partId});
    return disabled;
  }
  int32_t isDestroyed() override {
    L({0xbc, partId});
    return destroyed;
  }
  void setAlignment(int32_t a) override {
    L({0xc8, partId, a});
    side = a;
  }
  int32_t getCommanderId() override {
    L({0xd0, partId});
    return commander;
  }
  float distanceFrom(const vector_3d& goal) override {
    L({0xd8, partId, bits(goal.x), bits(goal.y), bits(goal.z)});
    return distance;
  }
  int32_t lineOfSight(GameObject* target) override {
    int32_t part = target ? target->partId : 0;
    L({0xdc, partId, part});
    return sees.count(part) ? 1 : 0;
  }
  int32_t isWithdrawing() override {
    L({0x104, partId});
    return withdrawing;
  }
  MechWarrior* getPilot() override {
    L({0x110, partId});
    return pilot < 0 ? nullptr : reinterpret_cast<MechWarrior*>(&pilots[pilot]);
  }
  int32_t getAwake() override {
    L({0x128, partId});
    return awake;
  }
  int32_t getExists() override {
    L({0x12c, partId});
    return exists;
  }
  int32_t getExistsAndAwake() override {
    L({0x130, partId});
    return exists && awake ? 1 : 0;
  }
  int32_t getAlignment() override {
    L({0x174, partId});
    return side;
  }
};

std::map<const void*, int32_t> partOfPointer;  // every object made, deleted ones too
std::set<const void*> deleted;
GObj::~GObj() {
  L({0x0c, partId});
  deleted.insert(this);
}

int32_t putMovers(const std::vector<GameObject*>& movers, GameObject** list) {
  for (size_t i = 0; i < movers.size(); i++) list[i] = movers[i];
  return int32_t(movers.size());
}
int32_t* findCreated(int32_t part) {
  for (auto& r : createdPartRoster)
    if (r.part == part) return &r.created;
  return nullptr;
}

void setHooks() {
  AblGameHooks& h = ablGameHooks;
  h = AblGameHooks{};
  h.networkGame = [] { return world.network; };
  h.groupMovers = [](int32_t c, int32_t g, GameObject** list) {
    L({GROUP_MOVERS, c, g});
    return putMovers(groups[c * 32 + g], list);
  };
  h.groupStatusCount = [](int32_t c, int32_t g, AblAddr counts) { L({GROUP_STATUS, c, g, counts}); };
  h.numCommanders = [] { return world.numCommanders; };
  h.setStrikes = [](int32_t c, int32_t kind, int32_t count) {
    L({SET_STRIKES, c, kind, count});
    strikes[c][kind] = count;
  };
  h.teamRoster = [](Team* t, GameObject** list) {
    L({TEAM_ROSTER, teamIndex(t)});
    return putMovers(teamRosters[teamIndex(t)], list);
  };
  h.teamEnemyCount = [](Team* t) { return teamEnemies[teamIndex(t)]; };
  h.teamScanBattlefield = [](Team* t) { L({TEAM_SCAN, teamIndex(t)}); };
  h.teamStatusCount = [](Team* t, AblAddr counts) { L({TEAM_STATUS, teamIndex(t), counts}); };
  h.teamIsTargeting = [](Team* t, uint32_t target, uint32_t attacker) {
    L({TEAM_TARGETING, teamIndex(t), target, attacker});
    return int32_t((target + attacker) & 1);
  };
  h.moverGroupMovers = [](GameObject* mover, GameObject** list) {
    int32_t g = static_cast<GObj*>(mover)->moverGroup;
    if (g < 0) return -1;
    L({GROUP_MOVERS, g / 32, g % 32});
    return putMovers(groups[g], list);
  };
  h.pilotStatus = [](MechWarrior* p) { return *reinterpret_cast<int32_t*>(p); };
  h.fireRangeWord = [] { return world.fireRangeWord; };
  h.createScenarioObject = [](int32_t part) {
    L({CREATE_OBJECT, part});
    if (int32_t* created = findCreated(part)) *created = 1;
  };
  h.setObjectiveTimer = [](int32_t o, float ms) {
    L({SET_OBJ_TIMER, o, bits(ms)});
    return o * 3 + 1;
  };
  h.checkObjectiveTimer = [](int32_t o) {
    L({CHECK_OBJ_TIMER, o});
    return float(o) * 1.5f + 0.25f;
  };
  h.setObjectiveStatus = [](int32_t o, uint32_t s) {
    L({SET_OBJ_STATUS, o, s});
    return int32_t(uint32_t(o) + s);
  };
  h.checkObjectiveStatus = [](int32_t o) {
    L({CHECK_OBJ_STATUS, o});
    return uint32_t(o + 7);
  };
  h.setObjectiveType = [](int32_t o, uint32_t t) {
    L({SET_OBJ_TYPE, o, t});
    return int32_t(uint32_t(o) - t);
  };
  h.checkObjectiveType = [](int32_t o) {
    L({CHECK_OBJ_TYPE, o});
    return uint32_t(o * 2);
  };
  h.setObjectivePos = [](int32_t o, float x, float y, float z) { L({SET_OBJ_POS, o, bits(x), bits(y), bits(z)}); };
  h.activateMech = [](int32_t part) { L({ACTIVATE_MECH, part}); };
  h.callStrike = [](int32_t type, vector_3d* p, GameObject* target, int32_t a4, int32_t a5, float a6) {
    L({CALL_STRIKE, type, p ? 1 : 0, p ? bits(p->x) : 0, p ? bits(p->y) : 0, p ? bits(p->z) : 0,
       target ? target->partId : 0, a4, a5, bits(a6)});
  };
  h.playABLDigitalMusic = [](int32_t t) { L({MUSIC, t}); };
  h.stopABLMusic = [] { L({STOP_MUSIC}); };
  h.playABLSFX = [](int32_t e) { L({SFX, e}); };
  h.playABLVideo = [](int32_t v) { L({VIDEO, v}); };
  h.playBettySample = [](uint32_t s) {
    L({BETTY, s});
    return int32_t(s + 100);
  };
  h.addTimer = [](int16_t id, int32_t ms) {
    L({ADD_TIMER, id, ms});
    return 0;
  };
  h.removeTimer = [](int16_t id) { L({REMOVE_TIMER, id}); };
  h.terrainElevation = [](vector_3d& p) {
    L({ELEVATION, bits(p.x), bits(p.y), bits(p.z)});
    return world.elevation;
  };
  h.markRadiusSeen = [](vector_3d& p, vector_3d& f, float arc, float range, uint8_t who) {
    L({MARK_SEEN, bits(p.x), bits(p.y), bits(p.z), bits(f.x), bits(f.y), bits(f.z), bits(arc), bits(range), who});
  };
  artilleryHooks.strikesLeft = [](int32_t c, int32_t kind) { return &strikes[c][kind]; };
}

std::vector<GObj*> objects;
ObjectQueueNode* makeList(const char* name, GObj** list, int32_t n) {
  auto* node = ::new ObjectQueueNode(name);
  node->head = n ? list[0] : nullptr;
  node->tail = n ? list[n - 1] : nullptr;
  for (int32_t i = 0; i < n; i++) list[i]->queueNext = i + 1 < n ? list[i + 1] : nullptr;
  return node;
}
}  // namespace

// The real built-ins back in ablGameRoutines (after probe_abl_run_setup), and the logging hooks.
PROBE void probe_ag_real() {
  for (int32_t k = 0; k < 0xc9; k++)
    if (realRoutines.table[k]) ablGameRoutines[k] = realRoutines.table[k];
  setHooks();
}
PROBE int32_t probe_ag_is_real(int32_t key) { return realRoutines.table[key] != nullptr ? 1 : 0; }

// A fresh world: no objects, lists, roster, groups or teams; the world's numbers. ints: numCommanders,
// fireRangeWord, network, sound (soundSystem set or not), allies (alliedTeam set or not), the home team (0 to 2),
// currentCreatorPart, the three teams' numbers and enemies; the elevation's bits; strikes: 12; created: 200 (part,
// created).
PROBE void probe_ag_world(const int32_t* ints, int32_t elevation, const int32_t* strikesIn, const int32_t* created) {
  glog.clear();
  objects.clear();
  partOfPointer.clear();
  deleted.clear();
  groups.clear();
  for (auto& r : teamRosters) r.clear();
  std::memset(MoverRoster, 0, sizeof MoverRoster);
  std::memset(moverList, 0, sizeof moverList);
  objectList = nullptr, clanMechList = innerSphereMechList = nullptr;
  world.numCommanders = ints[0], world.fireRangeWord = ints[1], world.network = ints[2];
  world.elevation = fromBits(elevation);
  soundSystem = ints[3] ? reinterpret_cast<SoundSystem*>(&world) : nullptr;  // (never reached: the hooks stand in)
  clanTeam = &teams[0];
  alliedTeam = ints[4] ? &teams[1] : nullptr;
  innerSphereTeam = &teams[2];
  homeTeam = &teams[ints[5]];
  currentCreatorPart = ints[6];
  for (int i = 0; i < 3; i++) teams[i].number = ints[7 + i], teamEnemies[i] = ints[10 + i];
  std::memcpy(strikes, strikesIn, sizeof strikes);
  for (int i = 0; i < kCreatedPartRosterSize; i++)
    createdPartRoster[i].part = created[2 * i], createdPartRoster[i].created = created[2 * i + 1];
  CurObject = nullptr;
}
PROBE void probe_ag_pilots(const int32_t* statuses) { std::memcpy(pilots, statuses, sizeof pilots); }

// An object: ints (class, part id, status, awake, exists, disabled, destroyed, withdrawing, commander, side,
// control, groupId, team, pilot, moverGroup, its type's number or -1 for none); the bits of x, y, z and distance.
PROBE GObj* probe_ag_object(const int32_t* ints, const int32_t* floats) {
  auto* o = ::new GObj;
  o->objectClass = ints[0], o->partId = ints[1], o->status = ints[2];
  o->awake = ints[3], o->exists = ints[4], o->disabled = ints[5], o->destroyed = ints[6];
  o->withdrawing = ints[7], o->commander = ints[8], o->side = ints[9], o->control = ints[10];
  o->groupId = ints[11], o->team = ints[12], o->pilot = ints[13], o->moverGroup = ints[14];
  if (ints[15] >= 0) {
    auto* t = ::new MiscTerrainObjectType;
    t->objTypeNum = ints[15];
    o->type = t;
  }
  o->x = fromBits(floats[0]), o->y = fromBits(floats[1]), o->z = fromBits(floats[2]);
  o->distance = fromBits(floats[3]);
  objects.push_back(o);
  partOfPointer[static_cast<GameObject*>(o)] = o->partId;
  partOfPointer[static_cast<BaseObject*>(o)] = o->partId;
  return o;
}
PROBE void probe_ag_sees(GObj* o, int32_t part) { o->sees.insert(part); }
// A list of movers for a commander's group (commander * 32 + group) or a team (-1 - team).
PROBE void probe_ag_movers(int32_t which, GObj** movers, int32_t n) {
  std::vector<GameObject*> v(movers, movers + n);
  if (which >= 0)
    groups[which] = v;
  else
    teamRosters[-1 - which] = v;
}
// objectList: the other objects' list first, then the Inner Sphere's mechs and the Clans'; MoverRoster.
PROBE void probe_ag_lists(GObj** misc, int32_t nMisc, GObj** is, int32_t nIs, GObj** clan, int32_t nClan) {
  ObjectQueueNode* first = makeList("Misc", misc, nMisc);
  innerSphereMechList = makeList("ISMechs", is, nIs);
  clanMechList = makeList("ClMechs", clan, nClan);
  first->next = innerSphereMechList;
  innerSphereMechList->next = clanMechList;
  objectList = ::new ObjectQueue;
  objectList->head = first, objectList->tail = clanMechList;
  for (GObj* o : objects)
    if (o->partId >= 0x200 && o->partId < 0x1000) MoverRoster[o->partId - 0x200] = o;
}
PROBE void probe_ag_current(GObj* o) { CurObject = static_cast<BaseObject*>(o); }

// After a run: the selected object's part id (0 for none), moverList's part ids (-1 past the movers set),
// strikes (12), createdPartRoster (200), the objects' awake and side (2 each, in the order made; -9 once
// deleted).
PROBE void probe_ag_state(int32_t* out) {
  auto partOf = [](const void* p) -> int32_t {
    if (p == nullptr) return 0;
    auto at = partOfPointer.find(p);
    return at == partOfPointer.end() ? -1 : at->second;
  };
  int32_t k = 0;
  out[k++] = partOf(CurObject);
  for (GameObject* g : moverList) out[k++] = partOf(g);
  std::memcpy(out + k, strikes, sizeof strikes);
  k += 12;
  for (auto& r : createdPartRoster) out[k++] = r.part, out[k++] = r.created;
  for (GObj* o : objects) {
    const bool gone = deleted.count(o) != 0;
    out[k++] = gone ? -9 : o->awake, out[k++] = gone ? -9 : o->side;
  }
}
PROBE int32_t probe_ag_log(int64_t* out, int32_t max) {
  const int32_t n = int32_t(glog.size());
  for (int32_t i = 0; i < n && i < max; i++) std::memcpy(out + 10 * i, glog[size_t(i)].data(), sizeof(Entry));
  glog.clear();
  return n;
}
