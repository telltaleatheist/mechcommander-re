#pragma once
// network\multplyr: the original's L:\mcx\network\multplyr.cpp. docs/pilots.md.
#include <cstdint>

class GameObject;
class WeaponHitChunk;
struct _WeaponShotInfo;

constexpr int32_t MAX_WEAPON_HIT_CHUNKS = 0x400;

class MultiPlayer {
 public:
  int32_t numWeaponHitChunks = 0;                 // +0x438
  uint32_t weaponHitChunks[MAX_WEAPON_HIT_CHUNKS] = {};  // +0x43c

  // MCX.EXE 2.99.7.2601 @ 0x00605f50 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVWeaponHitChunk@@@Z
  // (MultiPlayer::addWeaponHitChunk)
  int32_t addWeaponHitChunk(WeaponHitChunk* chunk);
  // MCX.EXE 2.99.7.2601 @ 0x00606040 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVGameObject@@PAU_WeaponShotInfo@@H@Z
  // (MultiPlayer::addWeaponHitChunk)
  int32_t addWeaponHitChunk(GameObject* target, _WeaponShotInfo* shot, int32_t refit);
};
