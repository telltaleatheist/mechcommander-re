// The game's built-ins (MC1-54, MC1-66) for tests/differential/test_abl_game.py: the real built-ins put back over the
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
#include "Object/bldng.h"
#include "Object/bridge.h"
#include "Object/gate.h"
#include "Object/tbldng.h"
#include "Object/terrobj.h"
#include "Object/train.h"
#include "Object/turret.h"
#include "Object/gameobj.h"
#include "Object/objque.h"
#include "Object/wchunk.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "abl/ablgame.h"
#include "abl/ablgen.h"
#include "main.h"
#include "sprite/actor.h"
#include "sprite/bactor.h"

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
  // MC1-66's.
  NEEDS_REFIT = 0x101b, ORDER_CAPTURE, ORDER_FIXED, ADD_SALVAGE, REMOVE_SALVAGE, SET_RANGE, SET_TYPE_ID,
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
// The pilots (0x40 bytes each, as the original's: +0x18 the id, +0x2c the wounds, +0x34 the status), by index; a
// pilot's pointer is its block here.
int32_t pilots[16][16];
int64_t pilotIndex(const void* p) {
  if (p == reinterpret_cast<void*>(intptr_t(-1))) return -1;
  for (int i = 0; i < 16; i++)
    if (p == pilots[i]) return 100 + i;
  return p ? -2 : 0;
}
// The mission's pilots (addprisoner's), counted from 1.
MechWarrior* warriors[17];
// The commanders' strikes left (small, large, sensor, camera drone), as their +0x8c to +0x98.
int32_t strikes[3][4];
struct World {
  int32_t numCommanders = 0, fireRangeWord = 0, network = 0, scenario = 0, warriorCount = 0;
  float elevation = 0;
} world;

// What a test object answers and holds.
struct Data {
  int32_t awake = 0, exists = 0, disabled = 0, destroyed = 0, withdrawing = 0, commander = 0, side = 0;
  int32_t control = 0, groupId = 0, team = -1, pilot = -1, moverGroup = -1;
  ObjectType* type = nullptr;
  float x = 0, y = 0, z = 0, distance = 0;
  std::set<int32_t> sees;
  // MC1-66's: getCurCV, isBuilding, isCaptured, isCaptureable, getDamage, getRefitPoints, needsRefit; the salvage.
  int32_t cv = 0, building = 0, captured = 0, captureable = 0, needRefit = 0;
  float damage = 0, refit = 0;
  SalvageItem* salvage = nullptr;
  // The fields of the classes still to come (classField), each by its offset, room for four pointers.
  std::map<int32_t, std::array<uint64_t, 4>> fields;
};
std::map<const GameObject*, Data*> dataOf;
Data& D(const GameObject* o) { return *dataOf.at(o); }

// A test object: GObjT<GameObject>, or GObjT<Artillery> for an artillery piece (setsensorrange reads its own).
template <class B>
class GObjT : public B {
 public:
  using B::lineOfSight;
  using B::partId;
  Data d;
  GObjT() { dataOf[this] = &d; }
  static void operator delete(void* p) { ::operator delete(p); }
  ~GObjT() override;
  ObjectType* getObjectType() override {
    L({0x10, partId});
    return d.type;
  }
  int32_t underPlayerControl() override {
    L({0x2c, partId});
    return d.control;
  }
  int32_t getGroupId() override {
    L({0x30, partId});
    return d.groupId;
  }
  void setAwake(int32_t a) override {
    L({0x38, partId, a});
    d.awake = a;
  }
  Team* getTeam() override {
    L({0x68, partId});
    return d.team < 0 ? nullptr : reinterpret_cast<Team*>(&teams[d.team]);
  }
  vector_3d getPosition() override {
    L({0x6c, partId});
    vector_3d p;
    p.x = d.x, p.y = d.y, p.z = d.z;
    return p;
  }
  // A stand-in: the position moved by the distance in x and the angle in y; z the flags' low byte.
  vector_3d relativePosition(float angle, float dist, uint32_t flags) override {
    L({0x70, partId, bits(angle), bits(dist), flags});
    vector_3d p;
    p.x = float(double(d.x) + double(dist)), p.y = float(double(d.y) + double(angle)), p.z = float(flags & 0xff);
    return p;
  }
  void setPotentialContact(int32_t level) override { L({0x80, partId, level}); }
  int32_t isDisabled() override {
    L({0xb8, partId});
    return d.disabled;
  }
  int32_t isDestroyed() override {
    L({0xbc, partId});
    return d.destroyed;
  }
  void setAlignment(int32_t a) override {
    L({0xc8, partId, a});
    d.side = a;
  }
  int32_t getCommanderId() override {
    L({0xd0, partId});
    return d.commander;
  }
  float distanceFrom(const vector_3d& goal) override {
    L({0xd8, partId, bits(goal.x), bits(goal.y), bits(goal.z)});
    return d.distance;
  }
  int32_t lineOfSight(GameObject* target) override {
    int32_t part = target ? target->partId : 0;
    L({0xdc, partId, part});
    return d.sees.count(part) ? 1 : 0;
  }
  int32_t isWithdrawing() override {
    L({0x104, partId});
    return d.withdrawing;
  }
  MechWarrior* getPilot() override {
    L({0x110, partId});
    return d.pilot < 0 ? nullptr : reinterpret_cast<MechWarrior*>(pilots[d.pilot]);
  }
  int32_t getAwake() override {
    L({0x128, partId});
    return d.awake;
  }
  int32_t getExists() override {
    L({0x12c, partId});
    return d.exists;
  }
  int32_t getExistsAndAwake() override {
    L({0x130, partId});
    return d.exists && d.awake ? 1 : 0;
  }
  int32_t getAlignment() override {
    L({0x174, partId});
    return d.side;
  }
  // MC1-66's.
  int32_t handleWeaponHit(_WeaponShotInfo* shot, int32_t chunk) override;
  float getDamage() override {
    L({0xc0, partId});
    return d.damage;
  }
  int32_t isBuilding() override {
    L({0x114, partId});
    return d.building;
  }
  int32_t isCaptureable() override {
    L({0x120, partId});
    return d.captureable;
  }
  void setCaptured() override { L({0x13c, partId}); }
  void clearCaptured() override { L({0x140, partId}); }
  int32_t isCaptured() override {
    L({0x144, partId});
    return d.captured;
  }
  void setTonnage(float tons) override { L({0x148, partId, bits(tons)}); }
  void setExplDmg(float v) override { L({0x178, partId, bits(v)}); }
  void setExplRad(float v) override { L({0x17c, partId, bits(v)}); }
  void setSalvage(SalvageItem* item) override {
    L({0x184, partId, item ? item->field00 : -1, item ? item->field01 : -1, item && item->next ? 1 : 0});
    d.salvage = item;
  }
  SalvageItem* getSalvage() override {
    L({0x188, partId});
    return d.salvage;
  }
  int32_t getCurCV() override {
    L({0x1a0, partId});
    return d.cv;
  }
  void setCurCV(int32_t cv) override { L({0x1a8, partId, cv}); }
  float getRefitPoints() override {
    L({0x1b0, partId});
    return d.refit;
  }
};

std::map<const void*, int32_t> partOfPointer;  // every object made, deleted ones too
std::set<const void*> deleted;
template <class B>
GObjT<B>::~GObjT() {
  L({0x0c, partId});
  deleted.insert(static_cast<GameObject*>(this));
}
int64_t partOf(const void* p) {
  if (p == nullptr) return 0;
  auto at = partOfPointer.find(p);
  return at == partOfPointer.end() ? -1 : at->second;
}
template <class B>
int32_t GObjT<B>::handleWeaponHit(_WeaponShotInfo* shot, int32_t chunk) {
  L({0x5c, partId, partOf(shot->attacker), shot->masterId, bits(shot->damage), shot->hitLocation,
     bits(shot->entryAngle), chunk});
  return 0;
}
using GObj = GObjT<GameObject>;
using GArt = GObjT<Artillery>;

// The sensors (setsensorrange's), by the test's number.
std::map<const SensorStandIn*, int32_t> sensorIds;
// A tree building's appearance: setTypeId logged.
class TestAppearance : public VFXAppearance {
 public:
  int32_t id = 0;
  void setTypeId(int32_t state, uint8_t subState) override { L({SET_TYPE_ID, id, state, subState}); }
};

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
  // damageobject's shots (_WeaponShotInfo::init): the network as the world's; the difficulty as test_wchunk.py's.
  weaponChunkHooks.isMultiplayer = [] { return world.network; };
  weaponChunkHooks.isServer = [] { return ablGameState.isServer ? ablGameState.isServer() : 0; };
  weaponChunkHooks.applyDifficultyWeapon = [](float damage, int32_t isPlayer) {
    return damage * (isPlayer ? 0.75f : 1.5f);
  };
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
    int32_t g = D(mover).moverGroup;
    if (g < 0) return -1;
    L({GROUP_MOVERS, g / 32, g % 32});
    return putMovers(groups[g], list);
  };
  h.pilotStatus = [](MechWarrior* p) { return reinterpret_cast<int32_t*>(p)[0x34 / 4]; };
  h.classField = [](GameObject* o, int32_t offset) -> void* { return D(o).fields[offset].data(); };
  h.pilotField = [](MechWarrior* p, int32_t offset) -> void* { return reinterpret_cast<int32_t*>(p) + offset / 4; };
  h.needsRefit = [](GameObject* o, int32_t arg) {
    L({NEEDS_REFIT, o->partId, arg});
    return D(o).needRefit;
  };
  h.orderCapture = [](MechWarrior* p, int32_t origin, GameObject* target, int32_t arg) {
    L({ORDER_CAPTURE, pilotIndex(p), origin, partOf(target), arg});
    return 0;
  };
  h.orderGetFixed = [](MechWarrior* p, int32_t origin, GameObject* bay, int32_t arg) {
    L({ORDER_FIXED, pilotIndex(p), origin, partOf(bay), arg});
    return arg == 7 ? 1 : 0;
  };
  h.scenarioWarriors = [](int32_t* count) -> MechWarrior** {
    if (!world.scenario) return nullptr;
    *count = world.warriorCount;
    return warriors;
  };
  h.addSalvage = [](GameObject* o) {
    L({ADD_SALVAGE, o->partId});
    return o->partId & 3;
  };
  h.removeSalvage = [](GameObject* o, int32_t arg) {
    L({REMOVE_SALVAGE, o->partId, arg});
    return (o->partId & 3) + 4;
  };
  artilleryHooks.setSensorRange = [](SensorStandIn* sensor, float range) {
    L({SET_RANGE, sensor ? sensorIds.at(sensor) : 0, bits(range)});
  };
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

std::vector<GameObject*> objects;
ObjectQueueNode* makeList(const char* name, GameObject** list, int32_t n) {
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
  dataOf.clear();
  sensorIds.clear();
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
PROBE void probe_ag_pilots(const int32_t* statuses) {
  std::memset(pilots, 0, sizeof pilots);
  for (int i = 0; i < 16; i++) pilots[i][0x34 / 4] = statuses[i];
}
// A pilot's word at an offset (+0x18 its id, +0x2c its wounds' bits).
PROBE void probe_ag_pilot_field(int32_t pilot, int32_t offset, int32_t value) { pilots[pilot][offset / 4] = value; }
PROBE int32_t probe_ag_pilot_word(int32_t pilot, int32_t offset) { return pilots[pilot][offset / 4]; }
// The scenario (none, or its pilots: indexes into the pilots, -1 for an empty slot), and the tactical map (set or
// not).
PROBE void probe_ag_scenario(int32_t has, const int32_t* list, int32_t n, int32_t tacticalMap) {
  world.scenario = has, world.warriorCount = n;
  std::memset(warriors, 0, sizeof warriors);
  for (int32_t i = 0; i < n && i < 16; i++)
    warriors[i + 1] = list[i] < 0 ? nullptr : reinterpret_cast<MechWarrior*>(pilots[list[i]]);
  Terrain::terrainTacticalMap = tacticalMap ? reinterpret_cast<TacticalMap*>(&world) : nullptr;
}

// An object: ints (class, part id, status, awake, exists, disabled, destroyed, withdrawing, commander, side,
// control, groupId, team, pilot, moverGroup, its type's number or -1 for none; MC1-66's: cv, building, captured,
// captureable, damage's bits, refit points' bits, needsRefit's answer, 1 for an artillery piece; its type's words
// from +0x30 to +0x44); the bits of x, y, z and distance.
PROBE GameObject* probe_ag_object(const int32_t* ints, const int32_t* floats) {
  GameObject* o = ints[23] ? static_cast<GameObject*>(::new GArt) : static_cast<GameObject*>(::new GObj);
  Data& d = D(o);
  o->objectClass = ints[0], o->partId = ints[1], o->status = ints[2];
  d.awake = ints[3], d.exists = ints[4], d.disabled = ints[5], d.destroyed = ints[6];
  d.withdrawing = ints[7], d.commander = ints[8], d.side = ints[9], d.control = ints[10];
  d.groupId = ints[11], d.team = ints[12], d.pilot = ints[13], d.moverGroup = ints[14];
  if (ints[15] >= 0) {
    // Its class's type, its words from the original's +0x30 to +0x44 (ints[24] to ints[29]) where it has them.
    const uint32_t w30 = uint32_t(ints[24]);
    ObjectType* t = nullptr;
    switch (ints[0]) {
    case 0x10:
      t = ::new BuildingType, static_cast<BuildingType*>(t)->dmgLevel = w30;
      break;
    case 0x16:
      t = ::new TerrainObjectType, static_cast<TerrainObjectType*>(t)->dmgLevel = w30;
      break;
    case 0x1b:
      t = ::new TreeBuildingType, static_cast<TreeBuildingType*>(t)->dmgLevel = w30;
      break;
    case 0x1d:
      t = ::new TrainCarType, static_cast<TrainCarType*>(t)->damage = ints[29];
      break;
    case 0x1e:
      t = ::new TurretType, static_cast<TurretType*>(t)->dmgLevel = w30;
      break;
    case 0x1f:
      t = ::new GateType, static_cast<GateType*>(t)->dmgLevel = w30;
      break;
    default: {
      auto* m = ::new MiscTerrainObjectType;
      m->wallDmgLevel = w30, m->mediumWallDmgLevel = uint32_t(ints[25]);
      m->lightWallDmgLevel = uint32_t(ints[26]), m->bridgeDmgLevel = uint32_t(ints[27]);
      m->forestDmgLevel = uint32_t(ints[28]);
      t = m;
    }
    }
    t->objTypeNum = ints[15];
    d.type = t;
  }
  d.cv = ints[16], d.building = ints[17], d.captured = ints[18], d.captureable = ints[19];
  d.damage = fromBits(ints[20]), d.refit = fromBits(ints[21]), d.needRefit = ints[22];
  d.x = fromBits(floats[0]), d.y = fromBits(floats[1]), d.z = fromBits(floats[2]);
  d.distance = fromBits(floats[3]);
  objects.push_back(o);
  partOfPointer[o] = o->partId;
  partOfPointer[static_cast<BaseObject*>(o)] = o->partId;
  return o;
}
PROBE void probe_ag_sees(GameObject* o, int32_t part) { D(o).sees.insert(part); }

// A field of an object (MC1-66), by its offset in the original's: kind 0 a word; 1 a pilot (vals[0] its index, -1
// the word -1, -2 none); 3 armor ((current's bits, most) each); 4 body locations ((current's bits, most, state)
// each); 5 a train (top speed's bits, speed's bits); 6 a building's appearance (its type's states, +0x94, +0x40);
// 7 a tree building's appearance (its number); 8 a sensor (its number; an artillery piece's own at +0xb4); 9 an
// object (ptr); 10 something there (a pointer to nothing the built-ins read); 11 the salvage ((a, b) each). (12, a
// name, only watched.)
PROBE void probe_ag_field(GameObject* o, int32_t offset, int32_t kind, const int32_t* vals, int32_t n,
                          GameObject* ptr) {
  Data& d = D(o);
  auto& slot = d.fields[offset];
  slot.fill(0);
  void* at = slot.data();
  auto putPointer = [&](void* p) { std::memcpy(at, &p, sizeof p); };
  switch (kind) {
  case 0:
    std::memcpy(at, vals, 4);
    if (o->objectClass == 7 && dynamic_cast<GArt*>(o) && offset == 0xac)
      static_cast<Artillery*>(static_cast<GArt*>(o))->sensorRange = fromBits(vals[0]);
    break;
  case 1:
    for (int32_t i = 0; i < n; i++) {
      void* p = vals[i] == -1 ? reinterpret_cast<void*>(intptr_t(-1)) : vals[i] < 0 ? nullptr : pilots[vals[i]];
      std::memcpy(static_cast<char*>(at) + i * sizeof p, &p, sizeof p);
    }
    break;
  case 3: {
    auto* a = new ArmorLocationStandIn[size_t(n / 2) + 1]();
    for (int32_t i = 0; i < n / 2; i++) a[i].curArmor = fromBits(vals[2 * i]), a[i].maxArmor = uint8_t(vals[2 * i + 1]);
    putPointer(a);
    break;
  }
  case 4: {
    auto* b = new BodyLocationStandIn[size_t(n / 3) + 1]();
    for (int32_t i = 0; i < n / 3; i++) {
      b[i].curInternalStructure = fromBits(vals[3 * i]);
      b[i].maxInternalStructure = uint8_t(vals[3 * i + 1]), b[i].damageState = uint8_t(vals[3 * i + 2]);
    }
    putPointer(b);
    break;
  }
  case 5: {
    auto* t = new TrainStandIn;
    t->maxSpeed = fromBits(vals[0]), t->speed = fromBits(vals[1]);
    putPointer(t);
    break;
  }
  case 6: {
    auto* type = ::new VFXBuildingAppearanceType;  // (the global new: its own is a heap a test has none of)
    type->numAnimStates = uint32_t(vals[0]);
    auto* app = ::new VFXBuildingAppearance;
    app->buildingType = type;
    app->field94 = vals[1], app->currentFrame = vals[2];
    putPointer(app);
    break;
  }
  case 7: {
    auto* app = ::new TestAppearance;
    app->id = vals[0];
    putPointer(static_cast<VFXAppearance*>(app));
    break;
  }
  case 8: {
    SensorStandIn* sensor = nullptr;
    if (vals[0]) {
      sensor = new SensorStandIn;
      sensorIds[sensor] = vals[0];
    }
    if (GArt* art = dynamic_cast<GArt*>(o))
      static_cast<Artillery*>(art)->sensor = sensor;
    else
      putPointer(sensor);
    break;
  }
  case 9:
    putPointer(ptr);
    break;
  case 10:
    putPointer(&world);
    break;
  case 11: {
    SalvageItem* head = nullptr;
    for (int32_t i = n / 2 - 1; i >= 0; i--) {
      auto* item = new SalvageItem;
      item->field00 = uint8_t(vals[2 * i]), item->field01 = uint8_t(vals[2 * i + 1]), item->next = head;
      head = item;
    }
    d.salvage = head;
    break;
  }
  default:
    break;
  }
}
// After a run, what a field holds now (the kinds above, 12 a name's bytes or -1 for none; n the count for 1, 3 and
// 4): into out, how many words.
PROBE int32_t probe_ag_watch(GameObject* o, int32_t offset, int32_t kind, int32_t n, int32_t* out) {
  Data& d = D(o);
  void* at = d.fields[offset].data();
  void* p = nullptr;
  std::memcpy(&p, at, sizeof p);
  int32_t k = 0;
  switch (kind) {
  case 0:
    if (GArt* art = dynamic_cast<GArt*>(o); art && offset == 0xac)
      out[k++] = int32_t(bits(static_cast<Artillery*>(art)->sensorRange));
    else
      std::memcpy(&out[k++], at, 4);
    break;
  case 1:
    for (int32_t i = 0; i < n; i++) {
      void* q = nullptr;
      std::memcpy(&q, static_cast<char*>(at) + i * sizeof q, sizeof q);
      out[k++] = int32_t(pilotIndex(q));
    }
    break;
  case 3:
    for (int32_t i = 0; i < n; i++) out[k++] = int32_t(bits(static_cast<ArmorLocationStandIn*>(p)[i].curArmor));
    break;
  case 4:
    for (int32_t i = 0; i < n; i++)
      out[k++] = int32_t(bits(static_cast<BodyLocationStandIn*>(p)[i].curInternalStructure));
    break;
  case 5:
    out[k++] = int32_t(bits(static_cast<TrainStandIn*>(p)->speed));
    break;
  case 6:
    out[k++] = static_cast<VFXBuildingAppearance*>(p)->field94;
    out[k++] = static_cast<VFXBuildingAppearance*>(p)->currentFrame;
    break;
  case 11:
    for (SalvageItem* item = d.salvage; item && k < 64; item = item->next)
      out[k++] = item->field00, out[k++] = item->field01;
    break;
  case 12:
    if (p == nullptr) {
      out[k++] = -1;
    } else {
      for (const char* c = static_cast<const char*>(p); *c && k < 300; c++) out[k++] = uint8_t(*c);
    }
    break;
  default:
    break;
  }
  return k;
}
// The exe's strings for cLoadString (setbuildingname's).
PROBE int32_t probe_ag_strings(const char* exe) { return loadStringResources(exe) ? 1 : 0; }
// A key run by another routine (the preserved ones' tests): address one of ablPreservedGameRoutines', or 0 for
// the routine at key from.
PROBE int32_t probe_ag_redirect(int32_t key, uint32_t address, int32_t from) {
  if (address == 0) {
    ablGameRoutines[key] = realRoutines.table[from];
    return 1;
  }
  for (const AblPreservedRoutine& r : ablPreservedGameRoutines)
    if (r.address == address) {
      ablGameRoutines[key] = r.routine;
      return 1;
    }
  return 0;
}

// A list of movers for a commander's group (commander * 32 + group) or a team (-1 - team).
PROBE void probe_ag_movers(int32_t which, GameObject** movers, int32_t n) {
  std::vector<GameObject*> v(movers, movers + n);
  if (which >= 0)
    groups[which] = v;
  else
    teamRosters[-1 - which] = v;
}
// objectList: the other objects' list first, then the Inner Sphere's mechs and the Clans'; MoverRoster.
PROBE void probe_ag_lists(GameObject** misc, int32_t nMisc, GameObject** is, int32_t nIs, GameObject** clan,
                          int32_t nClan) {
  ObjectQueueNode* first = makeList("Misc", misc, nMisc);
  innerSphereMechList = makeList("ISMechs", is, nIs);
  clanMechList = makeList("ClMechs", clan, nClan);
  first->next = innerSphereMechList;
  innerSphereMechList->next = clanMechList;
  objectList = ::new ObjectQueue;
  objectList->head = first, objectList->tail = clanMechList;
  for (GameObject* o : objects)
    if (o->partId >= 0x200 && o->partId < 0x1000) MoverRoster[o->partId - 0x200] = o;
}
PROBE void probe_ag_current(GameObject* o) { CurObject = static_cast<BaseObject*>(o); }

// After a run: the selected object's part id (0 for none), moverList's part ids (-1 past the movers set),
// strikes (12), createdPartRoster (200), the objects' awake and side (2 each, in the order made; -9 once
// deleted).
PROBE void probe_ag_state(int32_t* out) {
  int32_t k = 0;
  out[k++] = int32_t(partOf(CurObject));
  for (GameObject* g : moverList) out[k++] = int32_t(partOf(g));
  std::memcpy(out + k, strikes, sizeof strikes);
  k += 12;
  for (auto& r : createdPartRoster) out[k++] = r.part, out[k++] = r.created;
  for (GameObject* o : objects) {
    const bool gone = deleted.count(o) != 0;
    out[k++] = gone ? -9 : D(o).awake, out[k++] = gone ? -9 : D(o).side;
  }
}
PROBE int32_t probe_ag_log(int64_t* out, int32_t max) {
  const int32_t n = int32_t(glog.size());
  for (int32_t i = 0; i < n && i < max; i++) std::memcpy(out + 10 * i, glog[size_t(i)].data(), sizeof(Entry));
  glog.clear();
  return n;
}
