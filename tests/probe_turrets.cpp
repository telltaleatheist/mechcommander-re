// The probe's turrets (MC1-184): read and set in the original's layout, their functions called, the type's fields
// set, the hooks they reach (isWeaponReady, fireWeapon, the weapon fire chunks) logged. For
// tests/differential/test_turrets.py (on test_terrobj.py's world: probe_terrobj.cpp).
#include <cstdint>
#include <cstring>
#include <vector>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Lib/Heap.h"
#include "Object/objevnt.h"
#include "Object/turret.h"
#include "Object/wchunk.h"
#include "gui/events.h"
#include "sprite/gvactor.h"
#include "sprite/puactor.h"

#define PROBE extern "C" __attribute__((visibility("default")))

extern "C" void probe_go_get(GameObject* o, uint8_t* img, uint64_t* ptrs);
extern "C" void probe_go_set(GameObject* o, const uint8_t* img, const uint64_t* ptrs);
extern "C" int32_t probe_gt_kind(GameObject* o);

namespace {

template <class T>
T at(const uint8_t* img, int off) {
  T v;
  std::memcpy(&v, img + off, sizeof v);
  return v;
}
template <class T>
void put(uint8_t* img, int off, T v) {
  std::memcpy(img + off, &v, sizeof v);
}
float fl(uint64_t w) {
  float f;
  const uint32_t u = uint32_t(w);
  std::memcpy(&f, &u, 4);
  return f;
}
uint32_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
uint64_t ptr(const void* p) { return reinterpret_cast<uint64_t>(p); }
uint32_t appearanceBlock(const void* p) {
  return p != nullptr ? heapObjectAddress(AppearanceTypeList::appearanceHeap, p) : 0;
}
uint32_t systemBlock(const void* p) { return p != nullptr ? systemHeap->addressOf(p) : 0; }

std::vector<uint64_t> tuLog;
int32_t tuReady = 0;
void log(std::initializer_list<uint64_t> words) {
  tuLog.push_back(words.size());
  tuLog.insert(tuLog.end(), words);
}

}  // namespace

// The object's kind: 15 a turret; else probe_gt_kind's.
PROBE int32_t probe_tu_kind(GameObject* o) {
  if (dynamic_cast<Turret*>(o) != nullptr) return 15;
  return probe_gt_kind(o);
}

// The turret in the original's layout (0x168 bytes). The pointers apart: BigGameObject's 7, then [7] its fire, [8] its
// target, [9] its smoke. Heap blocks' addresses go in the image (the appearance's, the name's in systemHeap).
PROBE void probe_tu_get(GameObject* o, uint8_t* img, uint64_t* ptrs) {
  std::memset(img, 0, 0x168);
  std::memset(ptrs, 0, 12 * sizeof(uint64_t));
  probe_go_get(o, img, ptrs);
  auto* t = dynamic_cast<Turret*>(o);
  if (t == nullptr) return;
  put(img, 0x84, t->justCreated);
  put(img, 0x88, appearanceBlock(t->appearance));
  put(img, 0x8c, t->pixelOffsetX), put(img, 0x90, t->pixelOffsetY);
  put(img, 0x94, t->vertexNumber), put(img, 0x98, t->blockNumber);
  put(img, 0x9c, t->field9c), put(img, 0xa0, t->fieldA0), put(img, 0xa4, t->fieldA4), put(img, 0xa8, t->fieldA8);
  put(img, 0xac, t->fieldAc), put(img, 0xb0, t->fieldB0);
  put(img, 0xb4, t->tileCol), put(img, 0xb8, t->tileRow);
  put(img, 0xbc, t->tileX), put(img, 0xc0, t->tileY), put(img, 0xc4, t->tileElevation);
  put(img, 0xc8, t->onFire);
  ptrs[7] = ptr(t->fire);
  put(img, 0xd0, t->fieldD0), put(img, 0xd4, t->destroyed), put(img, 0xd8, t->facing), put(img, 0xdc, t->fieldDc);
  put(img, 0xe0, t->awake), put(img, 0xe4, t->fieldE4), put(img, 0xe8, t->groundAppearance);
  put(img, 0xec, t->fieldEc), put(img, 0xf0, t->fieldF0);
  put(img, 0xf4, systemBlock(t->name));
  put(img, 0xf8, t->sawIS), put(img, 0xfc, t->sawClan), put(img, 0x100, t->field100);
  ptrs[8] = ptr(t->target);
  put(img, 0x108, t->field108), put(img, 0x10c, t->smokeTime), put(img, 0x110, t->field110);
  ptrs[9] = ptr(t->smoke);
  put(img, 0x118, t->field118), put(img, 0x11c, t->rosterIndex), put(img, 0x120, t->field120);
  put(img, 0x124, t->numFireChunks), put(img, 0x128, t->field128);
  for (int k = 0; k < 15; k++) put(img, 0x12c + 4 * k, t->field12c[k]);
}

// Fields set from the original's layout (the pointers and the heap blocks kept).
PROBE void probe_tu_set(GameObject* o, const uint8_t* img) {
  uint64_t ptrs[7];
  uint8_t base[0x84];
  probe_go_get(o, base, ptrs);
  std::memcpy(base, img, 0x84);
  probe_go_set(o, base, ptrs);
  auto* t = dynamic_cast<Turret*>(o);
  if (t == nullptr) return;
  t->justCreated = at<int32_t>(img, 0x84);
  t->pixelOffsetX = at<int32_t>(img, 0x8c), t->pixelOffsetY = at<int32_t>(img, 0x90);
  t->vertexNumber = at<int32_t>(img, 0x94), t->blockNumber = at<int32_t>(img, 0x98);
  t->field9c = at<int32_t>(img, 0x9c), t->fieldA0 = at<int32_t>(img, 0xa0), t->fieldA4 = at<int32_t>(img, 0xa4);
  t->fieldA8 = at<int32_t>(img, 0xa8), t->fieldAc = at<int32_t>(img, 0xac), t->fieldB0 = at<int32_t>(img, 0xb0);
  t->tileCol = at<int32_t>(img, 0xb4), t->tileRow = at<int32_t>(img, 0xb8);
  t->tileX = at<float>(img, 0xbc), t->tileY = at<float>(img, 0xc0), t->tileElevation = at<float>(img, 0xc4);
  t->onFire = at<int32_t>(img, 0xc8);
  t->fieldD0 = at<int32_t>(img, 0xd0), t->destroyed = at<int32_t>(img, 0xd4), t->facing = at<float>(img, 0xd8);
  t->fieldDc = at<int32_t>(img, 0xdc), t->awake = at<int32_t>(img, 0xe0), t->fieldE4 = at<int32_t>(img, 0xe4);
  t->groundAppearance = at<int32_t>(img, 0xe8), t->fieldEc = at<int32_t>(img, 0xec);
  t->fieldF0 = at<int32_t>(img, 0xf0);
  t->sawIS = at<int32_t>(img, 0xf8), t->sawClan = at<int32_t>(img, 0xfc), t->field100 = at<int32_t>(img, 0x100);
  t->field108 = at<int32_t>(img, 0x108), t->smokeTime = at<float>(img, 0x10c), t->field110 = at<int32_t>(img, 0x110);
  t->field118 = at<int32_t>(img, 0x118), t->rosterIndex = at<int32_t>(img, 0x11c);
  t->field120 = at<int32_t>(img, 0x120), t->numFireChunks = at<int32_t>(img, 0x124);
  t->field128 = at<int32_t>(img, 0x128);
  for (int k = 0; k < 15; k++) t->field12c[k] = at<int32_t>(img, 0x12c + 4 * k);
}

// Its target (+0x104), an object of the test's or none.
PROBE void probe_tu_set_target(GameObject* o, GameObject* unit) {
  if (auto* t = dynamic_cast<Turret*>(o)) t->target = unit;
}

// The functions, by number (test_turrets.py's FUNCTIONS): 0 update, 1 render, 2 isVisible(eye), 3 kill,
// 5 handleEvent, 6 getBlockAndVertexNumber, 7 handleWeaponHit, 8 killFireObject, 9 setTerrainPosition,
// 10 lightOnFire, 11 getAppearance, 14 isRevealed, 15 enemyRevealed, 19 setAlignment, 26 init(), 29 isBuilding,
// 30 getPositionFromHS. Arguments: words (pointers as the port's); the answer in out. Returns 0 when it isn't a
// turret or the number isn't known.
PROBE int32_t probe_tu_call(GameObject* o, int32_t fn, const uint64_t* a, uint64_t* out) {
  for (int k = 0; k < 9; k++) out[k] = 0;
  auto* t = dynamic_cast<Turret*>(o);
  if (t == nullptr) return 0;
  auto G = [&](int k) { return reinterpret_cast<GameObject*>(a[k]); };
  switch (fn) {
    case 0: out[0] = uint32_t(t->update()); return 1;
    case 1: t->render(); return 1;
    case 2: out[0] = uint32_t(t->isVisible(eye)); return 1;
    case 3: out[0] = uint32_t(t->kill()); return 1;
    case 5: {
      ObjectEvent event;
      event.type = int32_t(a[0]), event.value = int32_t(a[1]);
      out[0] = uint32_t(t->handleEvent(&event));
      return 1;
    }
    case 6: {
      int32_t block = int32_t(a[0]), vertex = int32_t(a[1]);
      t->getBlockAndVertexNumber(block, vertex);
      out[0] = uint32_t(block), out[1] = uint32_t(vertex);
      return 1;
    }
    case 7: {
      _WeaponShotInfo shot;
      shot.attacker = G(0), shot.masterId = int32_t(a[1]), shot.damage = fl(a[2]);
      shot.hitLocation = int32_t(a[3]), shot.entryAngle = fl(a[4]);
      out[0] = uint32_t(t->handleWeaponHit(a[5] != 0 ? &shot : nullptr, int32_t(a[6])));
      return 1;
    }
    case 8: t->killFireObject(); return 1;
    case 9: t->setTerrainPosition(vector_2d{fl(a[0]), fl(a[1])}, vector_2d{fl(a[2]), fl(a[3])}); return 1;
    case 10: t->lightOnFire(fl(a[0])); return 1;
    case 11: out[0] = appearanceBlock(t->getAppearance()); return 1;
    case 14: out[0] = uint32_t(t->isRevealed()); return 1;
    case 15: out[0] = uint32_t(t->enemyRevealed()); return 1;
    case 19: t->setAlignment(int32_t(a[0])); return 1;
    case 26: t->init(); return 1;
    case 29: out[0] = uint32_t(t->isBuilding()); return 1;
    case 30: {
      const vector_3d v = t->getPositionFromHS(uint32_t(a[0]));
      out[0] = bits(v.x), out[1] = bits(v.y), out[2] = bits(v.z);
      return 1;
    }
    default: return 0;
  }
}

// A field of the turret's type set, by its offset in the original's TurretType: ObjectType's explosion (+0x14) and
// extent radius (+0x20), DmgLevel, BlownEffectId, ExplosionDamage and Radius, the fire and center offsets.
PROBE int32_t probe_tu_type_field(GameObject* o, int32_t off, uint32_t w) {
  auto* t = dynamic_cast<Turret*>(o);
  if (t == nullptr) return 0;
  auto* type = static_cast<TurretType*>(t->objectType);
  switch (off) {
    case 0x14: type->explosionObject = int32_t(w); return 1;
    case 0x30: type->dmgLevel = w; return 1;
    case 0x38: type->blownEffectId = w; return 1;
    case 0x50: type->explosionDamage = fl(w); return 1;
    case 0x54: type->explosionRadius = fl(w); return 1;
    case 0x70: type->fireOffsetX = int32_t(w); return 1;
    case 0x74: type->fireOffsetY = int32_t(w); return 1;
    case 0x78: type->centerOffsetX = int32_t(w); return 1;
    case 0x7c: type->centerOffsetY = int32_t(w); return 1;
    default: return 0;
  }
}

// The turret's appearance (the image's +0x88), and its haze table (+0x84 of a ground vehicle's, +0x64 of a pop-up's):
// -1 no appearance, 0 none, 1 one.
PROBE Appearance* probe_tu_appearance(GameObject* o) {
  auto* t = dynamic_cast<Turret*>(o);
  return t != nullptr ? t->appearance : nullptr;
}
PROBE int32_t probe_tu_haze(GameObject* o) {
  auto* t = dynamic_cast<Turret*>(o);
  if (t == nullptr || t->appearance == nullptr) return -1;
  if (t->groundAppearance != 0) return static_cast<GVAppearance*>(t->appearance)->hazeTable != nullptr ? 1 : 0;
  return static_cast<PUAppearance*>(t->appearance)->hazeTable != nullptr ? 1 : 0;
}

// The turret's name's text.
PROBE const char* probe_tu_name(GameObject* o) {
  auto* t = dynamic_cast<Turret*>(o);
  return t != nullptr ? t->name : nullptr;
}

// The hooks update reaches, logged as test_turrets.py's stand-ins log the original's calls: 50 isWeaponReady (the
// turret; answers what probe_tu_ready set), 51 fireWeapon (the turret, its target), 52 the virtual at +0x1d0 (the
// turret, its argument).
PROBE void probe_tu_hooks() {
  tuLog.clear();
  turretHooks = TurretHooks{};
  turretHooks.isWeaponReady = [](Turret* t) {
    log({50, ptr(t)});
    return tuReady;
  };
  turretHooks.fireWeapon = [](Turret* t, GameObject* target) { log({51, ptr(t), ptr(target)}); };
  turretHooks.updateWeaponFireChunks = [](Turret* t, int32_t arg) {
    log({52, ptr(t), uint32_t(arg)});
    return int32_t(0);
  };
}
PROBE void probe_tu_unhook() { turretHooks = TurretHooks{}; }
PROBE void probe_tu_ready(int32_t v) { tuReady = v; }
// The log since last read: each entry its length, then its words. Returns the words.
PROBE int32_t probe_tu_log(uint64_t* out, int32_t n) {
  const int32_t size = int32_t(tuLog.size());
  for (int32_t k = 0; k < size && k < n; k++) out[k] = tuLog[size_t(k)];
  tuLog.clear();
  return size;
}
