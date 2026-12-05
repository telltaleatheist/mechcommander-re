// The probe's movers (MC1-87): Mover made, its fields set and read in the original's layout, its own virtual
// functions called by their vtable slots (the base's through probe_go_call), and the world it reaches stood in
// for and logged. For tests/differential/test_mover.py.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "Appear/appear.h"
#include "Lib/Heap.h"
#include "Object/contact.h"
#include "Object/control.h"
#include "Object/dyn.h"
#include "Object/gameobj.h"
#include "Object/group.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/Sortlist.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "abl/ablgame.h"
#include "ai/move.h"
#include "crt/rand.h"
#include "gui/events.h"
#include "main.h"

#define PROBE extern "C" __attribute__((visibility("default")))

extern "C" void probe_go_set(GameObject* o, const uint8_t* img, const uint64_t* ptrs);
extern "C" void probe_go_get(GameObject* o, uint8_t* img, uint64_t* ptrs);
extern "C" int32_t probe_go_call(GameObject* o, int32_t slot, const uint64_t* a, uint64_t* out);
extern "C" void probe_go_log_entry(const uint64_t* words, int32_t n);

namespace {

enum Kind { BYTES = 0, FLOATS = 1, POINTER = 2 };
// A field: its offset in the original, its size there, its kind, where it is in the port's.
struct Field {
  int32_t off;
  int32_t size;
  int32_t kind;
  void* (*at)(Mover*);
};
#define FLD(off, kind, member) \
  Field{off, int32_t(kind == POINTER ? 4 : sizeof(Mover::member)), kind, [](Mover* m) -> void* { return &m->member; }}
#define SUB(off, member) \
  Field{off, int32_t(sizeof(std::declval<Mover&>().member)), BYTES, [](Mover* m) -> void* { return &m->member; }}

static_assert(sizeof(MoveChunk) == 0x58, "the move chunk is copied whole");

const Field FIELDS[] = {
    FLD(0x84, BYTES, field84), FLD(0x88, FLOATS, positionNormal), FLD(0x94, FLOATS, velocity),
    FLD(0xa0, FLOATS, frame), FLD(0xc4, POINTER, ifaceName), FLD(0xc8, BYTES, name),
    FLD(0xec, FLOATS, damageRateTally), FLD(0xf0, FLOATS, damageRateCheckTime), FLD(0xf4, FLOATS, field_f4),
    FLD(0xf8, POINTER, body), FLD(0xfc, BYTES, numBodyLocations), FLD(0x100, BYTES, field100),
    FLD(0x104, BYTES, field104), FLD(0x10c, POINTER, armor), FLD(0x110, BYTES, numArmorLocations),
    FLD(0x114, POINTER, inventory), FLD(0x118, BYTES, numOther), FLD(0x119, BYTES, numWeapons),
    FLD(0x11a, BYTES, numAmmos), FLD(0x11c, POINTER, ammoTypeTotals), FLD(0x120, BYTES, numAmmoTypes),
    FLD(0x124, POINTER, pilot), FLD(0x128, POINTER, sensor), FLD(0x12c, POINTER, jammer), FLD(0x130, POINTER, ecm),
    FLD(0x134, BYTES, field134), FLD(0x138, BYTES, ecmItem), FLD(0x139, BYTES, field139),
    FLD(0x13a, BYTES, jammerItem), FLD(0x13b, BYTES, field13b), FLD(0x13c, FLOATS, minRange),
    FLD(0x140, BYTES, longRangeWeapon),
    FLD(0x141, BYTES, field141),
    FLD(0x14c, FLOATS, optimalRange), FLD(0x150, BYTES, field150), FLD(0x170, FLOATS, field170),
    FLD(0x174, BYTES, field174), FLD(0x178, FLOATS, maxMoveSpeed), FLD(0x17c, BYTES, shutDownThisFrame),
    FLD(0x180, BYTES, startUpThisFrame), FLD(0x184, BYTES, disableThisFrame), FLD(0x188, POINTER, group),
    FLD(0x18c, BYTES, field18c), FLD(0x190, BYTES, field190), FLD(0x194, BYTES, commanderId),
    FLD(0x198, BYTES, pilotCheckModifier), FLD(0x19c, BYTES, field19c), FLD(0x1a0, BYTES, field1a0),
    FLD(0x1a4, BYTES, field1a4), FLD(0x1a8, BYTES, field1a8), FLD(0x1ac, BYTES, field1ac),
    FLD(0x1b0, FLOATS, field1b0), FLD(0x1b4, BYTES, field1b4), FLD(0x1b8, BYTES, field1b8),
    FLD(0x1bc, BYTES, field1bc), FLD(0x1c0, BYTES, field1c0), FLD(0x1c4, POINTER, appearance),
    FLD(0x1c8, POINTER, control), FLD(0x1cc, POINTER, dynamics), FLD(0x1d0, BYTES, field1d0),
    FLD(0x1d4, POINTER, netPlayerName), FLD(0x1d8, BYTES, localMoverId), FLD(0x1dc, BYTES, netRosterIndex),
    SUB(0x1e4, statusChunk.field04), SUB(0x1e8, statusChunk.field08), SUB(0x1ec, statusChunk.field0c),
    SUB(0x1f0, statusChunk.field10), SUB(0x1f4, statusChunk.field14), SUB(0x1f8, statusChunk.field18),
    SUB(0x1fa, statusChunk.field1a), SUB(0x1fc, statusChunk.field1c), SUB(0x200, statusChunk.field20),
    SUB(0x204, statusChunk.field24), SUB(0x208, statusChunk.field28), SUB(0x20c, statusChunk.data),
    FLD(0x210, BYTES, moveChunk), FLD(0x268, BYTES, numWeaponFireChunks), FLD(0x270, BYTES, weaponFireChunks),
    FLD(0x670, BYTES, numCriticalHitChunks), FLD(0x678, BYTES, criticalHitChunks),
    FLD(0x778, BYTES, numRadioChunks), FLD(0x780, BYTES, radioChunks), FLD(0x790, BYTES, field790),
    FLD(0x794, FLOATS, field794), FLD(0x798, BYTES, field798), FLD(0x79c, BYTES, checkMapEdge),
    FLD(0x7a0, BYTES, field7a0), FLD(0x7a4, BYTES, field7a4), FLD(0x7a8, BYTES, field7a8),
    FLD(0x7ac, BYTES, field7ac), FLD(0x7b0, FLOATS, lastValidPosition), FLD(0x7bc, BYTES, field7bc),
    FLD(0x7c0, FLOATS, lastHustleTime), FLD(0x7c4, BYTES, field7c4), FLD(0x7cc, BYTES, field7cc),
    FLD(0x7d0, BYTES, crashAvoidSelf), FLD(0x7d4, BYTES, crashAvoidPath),
    FLD(0x7d8, BYTES, crashBlockSelf),
    FLD(0x7dc, BYTES, crashBlockPath), FLD(0x7e0, FLOATS, crashYieldTime),
    FLD(0x7e4, BYTES, pathLockLength),
    FLD(0x7e8, BYTES, pathLockList), FLD(0x888, BYTES, overlayWeightClass), FLD(0x88c, FLOATS, timeToClearSelection),
    FLD(0x890, BYTES, field890), FLD(0x898, BYTES, salvageRoll), FLD(0x89c, BYTES, field89c),
};
#undef FLD
#undef SUB
constexpr int32_t NUM_FIELDS = int32_t(sizeof FIELDS / sizeof FIELDS[0]);
constexpr int32_t BASE_POINTERS = 7;

float fl(uint64_t w) {
  float f;
  const uint32_t u = uint32_t(w);
  std::memcpy(&f, &u, 4);
  return f;
}
uint64_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
uint64_t w(const void* p) { return reinterpret_cast<uint64_t>(p); }
void log(std::initializer_list<uint64_t> words) {
  std::vector<uint64_t> v(words);
  probe_go_log_entry(v.data(), int32_t(v.size()));
}

// An appearance that says when it's let go (the original's: its deleting destructor, vtable +8, logged).
class TestAppearance : public Appearance {
 public:
  static void* operator new(size_t size) { return ::operator new(size); }
  static void operator delete(void* p) { ::operator delete(p); }
  ~TestAppearance() override { log({39, w(this)}); }
};

// A type that says when it's told of a destruction (the original's ObjectType::handleDestruction, stubbed, logs).
class TestType : public ObjectType {
 public:
  int32_t handleDestruction(GameObject* collidee, GameObject* collider) override {
    log({36, w(this), w(collidee), w(collider)});
    return 1;
  }
};

}  // namespace

// ---- Movers

// A Mover in ordinary memory, constructed (no init), and let go without destroy.
PROBE Mover* probe_mo_new() { return ::new Mover; }
PROBE void probe_mo_free(Mover* m) {
  m->~Mover();  // destroy runs again: the test leaves nothing for it (numMovers put back after)
  ::operator delete(static_cast<void*>(m));
}
PROBE void probe_mo_drop(Mover* m) { ::operator delete(static_cast<void*>(m)); }
// One in objectCache (a block of the original's 0x8a0 bytes, as the test's original mover's), and its block let go
// without destroy.
PROBE Mover* probe_mo_new_cached() {
  void* p = heapObjectNew(objectCache, sizeof(Mover), 0x8a0);
  return p != nullptr ? ::new (p) Mover : nullptr;
}
PROBE void probe_mo_drop_cached(Mover* m) { heapObjectDelete(objectCache, m); }

// The fields the probe copies: their offsets, sizes and kinds (0 bytes, 1 floats, 2 a pointer). The count.
PROBE int32_t probe_mo_layout(int32_t* offs, int32_t* sizes, int32_t* kinds) {
  for (int32_t i = 0; i < NUM_FIELDS; ++i)
    offs[i] = FIELDS[i].off, sizes[i] = FIELDS[i].size, kinds[i] = FIELDS[i].kind;
  return NUM_FIELDS;
}

// The mover's image in the original's layout (0x8a0 bytes, the base's first 0x84 through probe_go_set); its
// pointers apart: the base's 7, then the mover's in the layout's order.
PROBE void probe_mo_set(Mover* m, const uint8_t* img, const uint64_t* ptrs) {
  probe_go_set(m, img, ptrs);
  int32_t k = BASE_POINTERS;
  for (const Field& f : FIELDS) {
    void* to = f.at(m);
    if (f.kind == POINTER)
      std::memcpy(to, &ptrs[k++], sizeof(void*));
    else
      std::memcpy(to, img + f.off, size_t(f.size));
  }
}
PROBE void probe_mo_get(Mover* m, uint8_t* img, uint64_t* ptrs) {
  std::memset(img, 0, 0x8a0);
  probe_go_get(m, img, ptrs);
  int32_t k = BASE_POINTERS;
  for (const Field& f : FIELDS) {
    const void* from = f.at(m);
    if (f.kind == POINTER) {
      ptrs[k] = 0;
      std::memcpy(&ptrs[k++], from, sizeof(void*));
    } else {
      std::memcpy(img + f.off, from, size_t(f.size));
    }
  }
}

// Mover's own virtual functions by their slot (from 0x1d0), the rest through probe_go_call (Mover's overrides
// dispatch). Arguments and answers as probe_go_call's; 'o' answers (getStatusChunk, getMoveChunk) the offset in
// the mover; getIfaceName its text's first 8 bytes.
PROBE int32_t probe_mo_call(Mover* m, int32_t slot, const uint64_t* a, uint64_t* out) {
  auto I = [&](int k) { return int32_t(uint32_t(a[k])); };
  auto F = [&](int k) { return fl(a[k]); };
  auto V = [&](int k) { return vector_3d{fl(a[k]), fl(a[k + 1]), fl(a[k + 2])}; };
  auto P = [&](int k) { return reinterpret_cast<void*>(a[k]); };
  auto i32 = [&](int32_t v) { out[0] = uint32_t(v); };
  auto f32 = [&](float v) { out[0] = bits(v); };
  switch (slot) {
    case 0x74:  // setPosition and setVelocity write into their argument: the vector given back in out[0..2]
    case 0xa8: {
      vector_3d v = V(0);
      if (slot == 0x74)
        m->setPosition(v);
      else
        m->setVelocity(v);
      out[0] = bits(v.x), out[1] = bits(v.y), out[2] = bits(v.z);
      return 1;
    }
    case 0x1d0: return m->setPartId(I(0), I(1), I(2)), 1;
    case 0x1d4: return i32(m->getSpeedState()), 1;
    case 0x1d8: return f32(m->getTerrainAngle()), 1;
    case 0x1dc: return f32(m->getVelocityTilt()), 1;
    case 0x1e0: return i32(m->lineOfFire(V(0))), 1;
    case 0x1e4: {
      int32_t terrain = I(1), objects = I(2);
      m->lineOfSensor(static_cast<GameObject*>(P(0)), terrain, objects);
      out[0] = uint32_t(terrain), out[1] = uint32_t(objects);
      return 1;
    }
    case 0x1f0: return m->forcePilotingCheck(), 1;
    case 0x1f4: return i32(m->canFireWeapons()), 1;
    case 0x1fc: return i32(m->checkShortRangeCollision()), 1;
    case 0x200: return m->setOverlayWeightClass(I(0)), 1;
    case 0x204: return i32(m->getOverlayWeightClass()), 1;
    case 0x208: {
      float x = F(0), y = F(1);
      m->getStopInfo(x, y);
      out[0] = bits(x), out[1] = bits(y);
      return 1;
    }
    case 0x20c: return i32(m->getPathLocked(I(0), I(1), I(2), I(3), I(4))), 1;
    case 0x210: return m->setPathLock(I(0), I(1), I(2), I(3), I(4), I(5)), 1;
    case 0x214: return i32(m->getAdjacentCellPathLocked(I(0), I(1), I(2), I(3), I(4))), 1;
    case 0x218: return m->updatePathLock(I(0)), 1;
    case 0x21c:  // the mover found given back in out[1]
    case 0x224: {
      int32_t who = I(1);
      i32(slot == 0x21c ? m->getPathRangeLock(I(0), &who) : m->getPathRangeBlocked(I(0), &who));
      out[1] = uint32_t(who);
      return 1;
    }
    case 0x220: return i32(m->setPathRangeLock(I(0), I(1))), 1;
    case 0x228: return i32(m->crashAvoidanceSystem()), 1;
    case 0x22c: return m->updateHustleTime(), 1;
    case 0x230: return m->mineCheck(), 1;
    case 0x234: return m->updateMovement(), 1;
    case 0x238: return i32(m->bounceToAdjCell()), 1;
    case 0x23c: return i32(m->setGroup(static_cast<MoverGroup*>(P(0)))), 1;
    case 0x240: return m->setPilot(static_cast<MechWarrior*>(P(0))), 1;
    case 0x250: return out[0] = m->getStatusChunk() == &m->statusChunk ? 0x1e0 : 0, 1;  // the original's offsets
    case 0x254: return i32(m->buildStatusChunk()), 1;
    case 0x258: return i32(m->handleStatusChunk(I(0), uint32_t(a[1]))), 1;
    case 0x25c: return out[0] = m->getMoveChunk() == &m->moveChunk ? 0x210 : 0, 1;
    case 0x260: return i32(m->buildMoveChunk()), 1;
    case 0x264: return i32(m->handleMoveChunk(uint32_t(a[0]))), 1;
    case 0x268: return i32(m->calcCV(I(0))), 1;
    case 0x270: return i32(m->getBodyState()), 1;
    case 0x274: return f32(m->getTotalEffectiveness()), 1;
    // The move goals and paths: the vector or goal cell they write given back from out[1] (each starts as given).
    case 0x278: {  // start, goal, result
      vector_3d r = V(6);
      i32(m->calcOffsetMoveGoal(V(0), V(3), r));
      out[1] = bits(r.x), out[2] = bits(r.y), out[3] = bits(r.z);
      return 1;
    }
    case 0x27c: {  // target, goal, four ints, result, params
      vector_3d r = V(8);
      i32(m->calcMoveGoal(static_cast<GameObject*>(P(0)), V(1), I(4), I(5), I(6), I(7), r, uint32_t(a[11])));
      out[1] = bits(r.x), out[2] = bits(r.y), out[3] = bits(r.z);
      return 1;
    }
    case 0x284: {  // path, type, start, goal, goal cell (2), params
      int32_t cell[2] = {I(8), I(9)};
      i32(m->calcMovePath(static_cast<MovePath*>(P(0)), I(1), V(2), V(5), cell, uint32_t(a[10])));
      out[1] = uint32_t(cell[0]), out[2] = uint32_t(cell[1]);
      return 1;
    }
    case 0x288: {  // path, start, goal, goal cell (2), params, escape goal
      int32_t cell[2] = {I(7), I(8)};
      vector_3d r = V(10);
      i32(m->calcEscapePath(static_cast<MovePath*>(P(0)), V(1), V(4), cell, uint32_t(a[9]), r));
      out[1] = bits(r.x), out[2] = bits(r.y), out[3] = bits(r.z), out[4] = uint32_t(cell[0]),
      out[5] = uint32_t(cell[1]);
      return 1;
    }
    case 0x2c0: return f32(m->getFireRange(I(0))), 1;
    case 0x2e4: return i32(m->getNumAmmoTypes()), 1;
    case 0x2e8: return i32(m->getAmmoType(I(0))), 1;
    case 0x2ec: return i32(m->getAmmoTypeTotal(I(0))), 1;
    case 0x2f0: return i32(m->getAmmoTypeStart(I(0))), 1;
    case 0x304: return f32(m->calcAttackModifier(static_cast<GameObject*>(P(0)), I(1), I(2))), 1;
    case 0x308: return i32(m->hitInventoryItem(I(0), I(1))), 1;
    case 0x30c: return m->disable(I(0)), 1;
    case 0x310: return m->shutDown(), 1;
    case 0x314: return m->startUp(), 1;
    case 0x318: return m->destroyBodyLocation(I(0)), 1;
    case 0x31c: return m->calcCriticalHit(I(0)), 1;
    case 0x320: return i32(m->injureBodyLocation(I(0), F(1))), 1;
    case 0x328:
      return i32(m->fireWeapon(static_cast<GameObject*>(P(0)), F(1), I(2), I(3), I(4),
                               static_cast<vector_3d*>(P(5)))),
             1;
    case 0x32c:
      return i32(m->handleWeaponFire(I(0), static_cast<GameObject*>(P(1)), static_cast<vector_3d*>(P(2)), I(3),
                                     F(4), I(5), I(6), I(7), I(8))),
             1;
    case 0x330: return f32(m->relFacingDelta(V(0), V(3))), 1;
    case 0x334: return i32(m->canPowerUp()), 1;
    case 0x338: return i32(m->canMove()), 1;
    case 0x33c: return i32(m->canJump()), 1;
    case 0x340: {
      int32_t offsets = I(0), cost = I(1);
      f32(m->getJumpRange(&offsets, &cost));
      out[1] = uint32_t(offsets), out[2] = uint32_t(cost);
      return 1;
    }
    case 0x344: return i32(m->isJumping(static_cast<vector_3d*>(P(0)))), 1;
    case 0x348: return f32(m->getFireArc()), 1;
    case 0x34c: return f32(m->calcMaxSpeed()), 1;
    case 0x350: return f32(m->calcSlowSpeed()), 1;
    case 0x354: return f32(m->calcModerateSpeed()), 1;
    case 0x358: {
      int32_t state = I(2), percent = I(3);
      i32(m->calcSpriteSpeed(F(0), uint32_t(a[1]), state, percent));
      out[1] = uint32_t(state), out[2] = uint32_t(percent);
      return 1;
    }
    case 0x35c: return f32(m->getGestureStopDistance()), 1;
    case 0x360: return i32(m->handleEjection()), 1;
    case 0x364: return f32(m->calcExpectedTargetDamage()), 1;
    case 0x368: {
      const char* s = m->getIfaceName();
      out[0] = 0;
      std::memcpy(&out[0], s, std::strlen(s) + 1 > 8 ? 8 : std::strlen(s) + 1);
      return 1;
    }
    default: return slot < 0x1d0 ? probe_go_call(m, slot, a, out) : 0;
  }
}

// The non-virtual ones: getPoint, setLastValidPosition, getMoverFromPartId.
PROBE GameObject* probe_mo_get_point(Mover* m) { return m->getPoint(); }
PROBE void probe_mo_set_last_valid(Mover* m, float x, float y, float z) { m->setLastValidPosition({x, y, z}); }
PROBE Mover* probe_mo_from_part_id(int32_t id) { return getMoverFromPartId(id); }
PROBE Mover* probe_mo_roster(int32_t i) { return static_cast<Mover*>(MoverRoster[i]); }
PROBE void probe_mo_roster_clear() { std::memset(MoverRoster, 0, sizeof MoverRoster); }

// ---- The parts a mover holds

// A buffer standing in for a pilot (bytes the hooks read and write).
PROBE uint8_t* probe_mo_buffer(int32_t size) { return static_cast<uint8_t*>(std::calloc(size_t(size), 1)); }
PROBE void probe_mo_buffer_free(uint8_t* p) { std::free(p); }
// A group's id and point (a commander's group, tests/probe_teams.cpp's).
PROBE void probe_mo_group_set(MoverGroup* g, int32_t id, GameObject* point) {
  g->id = id;
  g->point = point;
}
// Its movers (the original's group at +0xc: the test writes both sides).
PROBE void probe_mo_group_movers(MoverGroup* g, int32_t n, GameObject** movers) {
  g->numMovers = n;
  for (int32_t i = 0; i < n && i < MAX_MOVERGROUP_COUNT; i++) g->movers[i] = movers[i];
}

// The heaps' blocks: a host pointer for a 32-bit address, the mover's arrays (heapObjectNew, the original's size).
PROBE void* probe_mo_heap_at(UserHeap* h, uint32_t address) { return address ? h->at(address) : nullptr; }
PROBE uint32_t probe_mo_heap_address(UserHeap* h, const void* p) { return p ? h->addressOf(p) : 0; }
PROBE void* probe_mo_body_new(int32_t n) {
  void* p = heapObjectNew(objectCache, sizeof(MoverBodyLocation) * size_t(n), uint32_t(0x14 * n));
  if (p != nullptr) new (p) MoverBodyLocation[size_t(n)];
  return p;
}
PROBE void* probe_mo_inventory_new(int32_t n) {
  void* p = heapObjectNew(objectCache, sizeof(MoverInventoryItem) * size_t(n), uint32_t(0x1c * n));
  if (p != nullptr) new (p) MoverInventoryItem[size_t(n)];
  return p;
}
// The same arrays in ordinary memory (the random calls' movers, never destroyed).
PROBE MoverInventoryItem* probe_mo_items(int32_t n) { return new MoverInventoryItem[size_t(n > 0 ? n : 1)]; }
PROBE int32_t probe_mo_item_size() { return int32_t(sizeof(MoverInventoryItem)); }
PROBE uint32_t probe_mo_block(const void* p) { return heapObjectAddress(objectCache, p); }
PROBE void probe_mo_body_data(MoverBodyLocation* body, int32_t i, void* data) { body[i].data = data; }
PROBE void probe_mo_inventory_item(MoverInventoryItem* inv, int32_t i, int32_t masterId, void* data) {
  inv[i].masterId = uint8_t(masterId);
  inv[i].data = data;
}
PROBE Control* probe_mo_control_new() { return new (0xc) Control; }
PROBE Dynamics* probe_mo_dynamics_new() { return new (0xc) Dynamics; }
PROBE Appearance* probe_mo_appearance_new() { return new TestAppearance; }
PROBE ObjectType* probe_mo_type_new(int32_t destroyed, int32_t explosion, float extent, int32_t alignment) {
  auto* t = ::new TestType;
  t->destroyedObject = destroyed, t->explosionObject = explosion, t->extentRadius = extent, t->alignment = alignment;
  return t;
}

// ---- The world

// The heaps the mover's parts come from (objectCache, objectTypeCache), the game's switches and tables.
PROBE void probe_mo_heaps(UserHeap* objects, UserHeap* types) {
  objectCache = objects;
  ObjectTypeManager::objectTypeCache = types;
}
PROBE void probe_mo_world(int32_t mplayer, int32_t cantBlowSalvage, float scenarioTime, int32_t salvageChance,
                          uint32_t seed, const float* fireArcs, float contactFrequency) {
  static uint8_t player[4];
  events.MPlayer = mplayer ? player : nullptr;
  events.CantBlowSalvage = cantBlowSalvage;
  events.scenarioTime = scenarioTime;
  MechSalvageChance = salvageChance;
  crt_srand(seed);
  std::memcpy(FireArc, fireArcs, sizeof FireArc);
  ContactUpdateFrequency = contactFrequency;
}
// The map's size the movers read without a map (setPosition's square and diamond).
PROBE void probe_mo_terrain(int32_t verticesBlockSide, int32_t blocksMapSide, float metersPerVertex, float side) {
  Terrain::verticesBlockSide = verticesBlockSide;
  Terrain::blocksMapSide = blocksMapSide;
  Terrain::metersPerVertex = metersPerVertex;
  Terrain::metersMapSide = side;
}
PROBE uint32_t probe_mo_seed() { return crt::randSeed(); }
// numMovers, sortList (0 or 1), its list's block, its size; friendlyDestroyed, enemyDestroyed.
PROBE void probe_mo_counts(int32_t* out) {
  out[0] = Mover::numMovers;
  out[1] = Mover::sortList != nullptr;
  out[2] = Mover::sortList && Mover::sortList->list ? int32_t(objectCache->addressOf(Mover::sortList->list)) : 0;
  out[3] = Mover::sortList ? Mover::sortList->maxSize : 0;
  out[4] = friendlyDestroyed;
  out[5] = enemyDestroyed;
}
PROBE void probe_mo_set_counts(int32_t movers, int32_t friendly, int32_t enemy) {
  Mover::numMovers = movers;
  friendlyDestroyed = friendly;
  enemyDestroyed = enemy;
}
PROBE int32_t probe_mo_strings(const char* exe) { return loadStringResources(exe) ? 1 : 0; }

// The pilots' answers the path functions ask for (their last target, whether on the home team, their path), by
// pilot: set by the test.
static std::vector<std::pair<MechWarrior*, GameObject*>> pilotTargets;
static std::vector<std::pair<MechWarrior*, int32_t>> pilotHome;
static std::vector<std::pair<MechWarrior*, MovePath*>> pilotPaths;
static std::string debugName, debugText;
// A pilot's entry, replaced when it has one already.
template <typename T>
static void setEntry(std::vector<std::pair<MechWarrior*, T>>& table, MechWarrior* p, T v) {
  for (auto& e : table)
    if (e.first == p) {
      e.second = v;
      return;
    }
  table.emplace_back(p, v);
}
PROBE void probe_mo_pilot_target(MechWarrior* p, GameObject* target) { setEntry(pilotTargets, p, target); }
PROBE void probe_mo_pilot_home(MechWarrior* p, int32_t home) { setEntry(pilotHome, p, home); }
PROBE void probe_mo_pilot_path(MechWarrior* p, MovePath* path) { setEntry(pilotPaths, p, path); }
PROBE void probe_mo_pilot_clear() { pilotTargets.clear(), pilotHome.clear(), pilotPaths.clear(); }
// After probe_mm_setup: the pilots' paths from the table (the movers' pilots are plain buffers).
PROBE void probe_mo_path_hooks() {
  moveHooks.pilotMovePath = [](MechWarrior* p) -> MovePath* {
    for (auto& e : pilotPaths)
      if (e.first == p) return e.second;
    return nullptr;
  };
  moveHooks.overlayWeightClass = [](GameObject* m) { return static_cast<Mover*>(m)->getOverlayWeightClass(); };
  moveHooks.moverName = [](GameObject* m) -> const char* { return static_cast<Mover*>(m)->ifaceName; };
  // (the movers here are no GroundVehicles or BattleMechs: probe_mm_setup's MvObj fields aren't theirs)
  moveHooks.vehicleSkipsMines = nullptr;
  moveHooks.vehicleSeeksMiddles = nullptr;
  moveHooks.mechJumpGoal = nullptr;
  moveHooks.writeDebugFile = [](const char* name, const char* text) {
    debugName = name;
    debugText = text;
  };
}
// The last debug file the pathfinder wrote (openlist.dbg): its name and text (room bytes each), then forgotten.
PROBE int32_t probe_mo_debug_take(char* name, char* text, int32_t room) {
  const int32_t made = debugName.empty() ? 0 : 1;
  std::snprintf(name, size_t(room), "%s", debugName.c_str());
  std::snprintf(text, size_t(room), "%s", debugText.c_str());
  debugName.clear(), debugText.clear();
  return made;
}
PROBE void probe_mo_path_find_map(MoveMap* map) { PathFindMap = map; }
PROBE void probe_mo_sector_dim(int32_t dim) {
  if (GlobalMoveMap) GlobalMoveMap->sectorDim = dim;
}
PROBE void probe_mo_goal_map(int32_t* out) { std::memcpy(out, goalMap, sizeof goalMap); }
PROBE void probe_mo_set_goal_map(const int32_t* in) { std::memcpy(goalMap, in, sizeof goalMap); }
PROBE void probe_mo_simple_range(int32_t range) { SimpleMovePathRange = range; }

// The hooks: each logged with probe_gameobj's (kinds 29 on), pointers as the port's. The sensors' (after
// probe_tm_hooks, whose radio message stays) read the real mover: its speed state, its sensor (+0x137) and ECM
// (+0x139) slots, the slot's master id and broken word (+4), and the pilot's sensor skill (its byte +0x23).
PROBE void probe_mo_hooks() {
  moverWorldHooks = MoverWorldHooks{};
  MoverWorldHooks& h = moverWorldHooks;
  contactHooks.sensorRangeIndex = [](GameObject* o) { return static_cast<Mover*>(o)->getSpeedState(); };
  contactHooks.sensorSlot = [](GameObject* o) { return static_cast<Mover*>(o)->field134[3]; };
  contactHooks.ecmSlot = [](GameObject* o) { return static_cast<Mover*>(o)->field139; };
  contactHooks.slotBroken = [](GameObject* o, uint8_t s) {
    int32_t broken;
    std::memcpy(&broken, &static_cast<Mover*>(o)->inventory[s].field01[3], 4);
    return broken;
  };
  contactHooks.slotMasterId = [](GameObject* o, uint8_t s) { return static_cast<Mover*>(o)->inventory[s].masterId; };
  contactHooks.pilotSensorSkill = [](MechWarrior* p) { return int8_t(reinterpret_cast<uint8_t*>(p)[0x23]); };
  h.pilotOrderPowerUp = [](MechWarrior* p) { log({29, w(p)}); };
  h.pilotSetTeam = [](MechWarrior* p, Team* t) { log({30, w(p), w(t)}); };
  h.pilotClearCurTacOrder = [](MechWarrior* p) { log({31, w(p)}); };
  h.pilotSetVehicle = [](MechWarrior* p, GameObject* m) { log({32, w(p), w(m)}); };
  h.pilotHandleAlarm = [](MechWarrior* p, int32_t alarm, int32_t cause) {
    log({33, w(p), uint32_t(alarm), uint32_t(cause)});
  };
  h.pilotSetByte = [](MechWarrior* p, int32_t off, uint8_t v) { reinterpret_cast<uint8_t*>(p)[off] = v; };
  h.pilotField = [](MechWarrior* p, int32_t off) {
    int32_t v;
    std::memcpy(&v, reinterpret_cast<uint8_t*>(p) + off, 4);
    return v;
  };
  h.pilotFloat = [](MechWarrior* p, int32_t off) {
    float v;
    std::memcpy(&v, reinterpret_cast<uint8_t*>(p) + off, 4);
    return v;
  };
  h.pilotByte = [](MechWarrior* p, int32_t off) { return reinterpret_cast<uint8_t*>(p)[off]; };
  h.pilotPausePath = [](MechWarrior* p) { log({40, w(p)}); };
  h.pilotGetLastTarget = [](MechWarrior* p) -> GameObject* {
    for (auto& e : pilotTargets)
      if (e.first == p) return e.second;
    return nullptr;
  };
  h.pilotOnHomeTeam = [](MechWarrior* p) -> int32_t {
    for (auto& e : pilotHome)
      if (e.first == p) return e.second;
    return 0;
  };
  ablGameHooks.addSalvage = [](GameObject* o) -> int32_t {
    log({37, w(o)});
    return 1;
  };
  ablGameHooks.removeSalvage = [](GameObject* o, int32_t arg) -> int32_t {
    log({38, w(o), uint32_t(arg)});
    return 1;
  };
}
PROBE void probe_mo_unhook() {
  moverWorldHooks = MoverWorldHooks{};
  pilotTargets.clear(), pilotHome.clear(), pilotPaths.clear();
  ablGameHooks.addSalvage = nullptr;
  ablGameHooks.removeSalvage = nullptr;
}
