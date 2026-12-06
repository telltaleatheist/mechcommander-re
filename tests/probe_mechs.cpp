// The mechs' probe (tests/differential/test_mechs.py): a BattleMech's fields past Mover's in the original's layout,
// its body locations and critical spaces, its functions by number and write's file.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Object/mech.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "Object/team.h"

#define PROBE extern "C" __attribute__((visibility("default")))

extern "C" int32_t probe_gv_kind(GameObject* o);

namespace {
uint32_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
template <class T>
void put(uint8_t* img, int off, T v) {
  std::memcpy(img + off, &v, sizeof v);
}
template <class T>
T at(const uint8_t* img, int off) {
  T v;
  std::memcpy(&v, img + off, sizeof v);
  return v;
}
// hitInventoryItem's calls (battleMechHooks'): the mech, the item, the amount.
std::vector<uint64_t> bmLog;
}  // namespace

// 15 for a BattleMech, else the vehicles' probe's kinds.
PROBE int32_t probe_bm_kind(GameObject* o) {
  return dynamic_cast<BattleMech*>(o) != nullptr ? 15 : probe_gv_kind(o);
}

// The fields from +0x8a0 (0xb8 bytes): the status window 1 when set; the name at +0x938 its block's address in
// systemHeap.
PROBE void probe_bm_tail(BattleMech* m, uint8_t* out) {
  std::memset(out, 0, 0xb8);
  out[0x00] = m->mechClass;
  put(out, 0x04, m->chassisBR);
  put(out, 0x08, m->legStatus), put(out, 0x09, m->torsoStatus);
  out[0x0a] = m->armActuator[0], out[0x0b] = m->armActuator[1];
  out[0x0c] = m->legActuator[0], out[0x0d] = m->legActuator[1];
  out[0x0e] = m->gyro, out[0x0f] = m->numJumpJets;
  put(out, 0x10, m->field8b0), put(out, 0x14, m->field8b4), put(out, 0x18, m->field8b8);
  put(out, 0x1c, m->field8bc), put(out, 0x20, m->field8c0), put(out, 0x24, m->field8c4);
  put(out, 0x28, m->field8c8), put(out, 0x2c, m->field8cc), put(out, 0x30, m->field8d0);
  put(out, 0x34, m->field8d4), put(out, 0x38, m->field8d8), put(out, 0x3c, m->field8dc);
  put(out, 0x40, m->torsoRotation), put(out, 0x44, m->rightArmRotation), put(out, 0x48, m->leftArmRotation);
  put(out, 0x4c, m->field8ec), put(out, 0x50, m->field8f0);
  put(out, 0x54, uint32_t(m->statusWindow != nullptr));
  put(out, 0x58, m->field8f8);
  std::memcpy(out + 0x5c, m->field8fc, sizeof m->field8fc);
  put(out, 0x8c, m->field92c), put(out, 0x90, m->field930), put(out, 0x94, m->maxTargetDamage);
  put(out, 0x98, m->ifaceString != nullptr ? systemHeap->addressOf(m->ifaceString) : 0u);
  put(out, 0x9c, m->pilotId), put(out, 0xa0, m->captureable), put(out, 0xa4, m->notMineYet);
  put(out, 0xa8, m->field948), put(out, 0xac, m->descIndex), put(out, 0xb0, m->nameIndex);
  put(out, 0xb4, m->nameVariant);
}
// The same set (the name and the status window kept: the test never sets them).
PROBE void probe_bm_set_tail(BattleMech* m, const uint8_t* in) {
  m->mechClass = in[0x00];
  m->chassisBR = at<int32_t>(in, 0x04);
  m->legStatus = at<int8_t>(in, 0x08), m->torsoStatus = at<int8_t>(in, 0x09);
  m->armActuator[0] = in[0x0a], m->armActuator[1] = in[0x0b];
  m->legActuator[0] = in[0x0c], m->legActuator[1] = in[0x0d];
  m->gyro = in[0x0e], m->numJumpJets = in[0x0f];
  m->field8b0 = at<float>(in, 0x10), m->field8b4 = at<int32_t>(in, 0x14), m->field8b8 = at<int32_t>(in, 0x18);
  m->field8bc = at<int32_t>(in, 0x1c), m->field8c0 = at<int32_t>(in, 0x20), m->field8c4 = at<float>(in, 0x24);
  m->field8c8 = at<int32_t>(in, 0x28), m->field8cc = at<int32_t>(in, 0x2c), m->field8d0 = at<int32_t>(in, 0x30);
  m->field8d4 = at<int32_t>(in, 0x34), m->field8d8 = at<int32_t>(in, 0x38), m->field8dc = at<int32_t>(in, 0x3c);
  m->torsoRotation = at<float>(in, 0x40), m->rightArmRotation = at<float>(in, 0x44);
  m->leftArmRotation = at<float>(in, 0x48);
  m->field8ec = at<int32_t>(in, 0x4c), m->field8f0 = at<int32_t>(in, 0x50);
  m->field8f8 = at<int32_t>(in, 0x58);
  std::memcpy(m->field8fc, in + 0x5c, sizeof m->field8fc);
  m->field92c = at<int32_t>(in, 0x8c), m->field930 = at<int32_t>(in, 0x90), m->maxTargetDamage = at<float>(in, 0x94);
  m->pilotId = at<int32_t>(in, 0x9c), m->captureable = at<int32_t>(in, 0xa0), m->notMineYet = at<int32_t>(in, 0xa4);
  m->field948 = at<int32_t>(in, 0xa8), m->descIndex = at<int32_t>(in, 0xac), m->nameIndex = at<int32_t>(in, 0xb0);
  m->nameVariant = at<int32_t>(in, 0xb4);
}

// Body location i in the original's 20 bytes: the first two words, the critical spaces' presence (+8), the
// structure left (+0xc), the hot spot (+0x10), the most (+0x11) and the state (+0x12).
PROBE void probe_bm_body(BattleMech* m, int32_t i, uint8_t* out) {
  std::memset(out, 0, 0x14);
  const MoverBodyLocation& b = m->body[i];
  std::memcpy(out, b.field00, 8);
  put(out, 0x08, b.data != nullptr ? 1u : 0u);
  put(out, 0x0c, b.curStructure);
  out[0x10] = b.field10, out[0x11] = b.maxStructure, out[0x12] = b.state;
}
// Location i's critical spaces' block's address in objectCache (0 none).
PROBE uint32_t probe_bm_spaces(BattleMech* m, int32_t i) {
  return m->body[i].data != nullptr ? objectCache->addressOf(m->body[i].data) : 0u;
}
// Location i's critical spaces' bytes (NumLocationCriticalSpaces[i] records of 8); 0 back when it has none.
PROBE int32_t probe_bm_crit(BattleMech* m, int32_t i, uint8_t* out) {
  if (m->body[i].data == nullptr) return 0;
  std::memcpy(out, m->body[i].data, size_t(NumLocationCriticalSpaces[i]) * 8);
  return 1;
}
// The same bytes set (the heap's padding the test settles).
PROBE void probe_bm_set_crit(BattleMech* m, int32_t i, const uint8_t* in) {
  if (m->body[i].data != nullptr) std::memcpy(m->body[i].data, in, size_t(NumLocationCriticalSpaces[i]) * 8);
}
// The armor's 0x58 bytes (0 back when it has none), and the same set.
PROBE int32_t probe_bm_armor_bytes(BattleMech* m, uint8_t* out) {
  if (m->armor == nullptr) return 0;
  std::memcpy(out, m->armor, 0x58);
  return 1;
}
PROBE void probe_bm_set_armor_bytes(BattleMech* m, const uint8_t* in) {
  if (m->armor != nullptr) std::memcpy(m->armor, in, 0x58);
}
// The same set, and the first two words (the profile's CASE, the space used).
PROBE void probe_bm_set_body(BattleMech* m, int32_t i, const uint8_t* in) {
  MoverBodyLocation& b = m->body[i];
  std::memcpy(b.field00, in, 8);
  b.curStructure = at<float>(in, 0x0c);
  b.field10 = in[0x10], b.maxStructure = in[0x11], b.state = in[0x12];
}

// A plate of the armor (the 8-byte records at +0x10c).
PROBE void probe_bm_armor(BattleMech* m, int32_t k, float cur, int32_t maximum) {
  auto* plate = static_cast<MoverArmorLocation*>(m->armor) + k;
  plate->cur = cur;
  plate->max = uint8_t(maximum);
}

// hitInventoryItem through battleMechHooks, logged (70, the mech, the item, the amount); 0 back.
PROBE void probe_bm_hooks() {
  battleMechHooks.hitInventoryItem = [](BattleMech* m, int32_t item, int amount) {
    bmLog.insert(bmLog.end(), {70, reinterpret_cast<uint64_t>(m), uint64_t(uint32_t(item)), uint64_t(uint32_t(amount))});
    return 0;
  };
}
PROBE void probe_bm_unhook() { battleMechHooks = BattleMechHooks{}; }
// The log's words, up to n; then cleared. Its length back.
PROBE int32_t probe_bm_log(uint64_t* out, int32_t n) {
  const int32_t len = int32_t(bmLog.size());
  for (int32_t i = 0; i < len && i < n; ++i) out[i] = bmLog[size_t(i)];
  bmLog.clear();
  return len;
}

// write's bytes: the mech written to a new file at path.
PROBE int32_t probe_bm_write(BattleMech* m, const char* path) {
  File f;
  if (f.create(path) != 0) return -0x7778;
  const int32_t r = m->BattleMech::write(&f);
  f.close();
  return r;
}

// The mech's functions by number (test_mechs.py's FUNCTIONS); a's words in, out's words back.
PROBE int32_t probe_bm_call(BattleMech* m, int32_t fn, const uint64_t* a, uint64_t* out) {
  auto I = [&](int k) { return int32_t(uint32_t(a[k])); };
  auto P = [&](int k) { return reinterpret_cast<void*>(a[k]); };
  auto F = [&](int k) {
    float f;
    const uint32_t u = uint32_t(a[k]);
    std::memcpy(&f, &u, 4);
    return f;
  };
  switch (fn) {
    case 0: return m->BattleMech::init(), 0;
    case 1: return m->BattleMech::init(static_cast<ObjectType*>(P(0)));
    case 2: return m->BattleMech::init(static_cast<FitIniFile*>(P(0)));
    case 3: return m->BattleMech::setControl(uint32_t(a[0]), uint32_t(a[1]), 0);
    case 4: return m->BattleMech::calcCV(I(0));
    case 5: return m->BattleMech::destroy(), 0;
    case 6: return m->damageLoadedComponents(), 0;
    case 7: {
      const vector_3d p = m->BattleMech::getPositionFromHS(uint32_t(a[0]));
      out[0] = bits(p.x), out[1] = bits(p.y), out[2] = bits(p.z);
      return 0;
    }
    case 8: return m->BattleMech::getIfaceName() == m->ifaceString ? 1 : 0;
    case 9: return m->BattleMech::isCrippled();
    case 10: out[0] = bits(m->BattleMech::getWeaponHeat(I(0))); return 0;
    case 11: return m->BattleMech::canMove();
    case 12: return m->BattleMech::canJump();
    case 13: return m->BattleMech::canPowerUp();
    case 14: out[0] = bits(m->BattleMech::calcMaxTargetDamage()); return 0;
    case 15: return m->setTeam(static_cast<Team*>(P(0)));
    case 16: return m->BattleMech::init(static_cast<File*>(P(0)));
    case 18: out[0] = bits(float(m->frame.myAcos(F(0)))); return 0;
  }
  return -0x7777;
}
