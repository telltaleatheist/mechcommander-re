#pragma once
// network\multplyr: a network game's MultiPlayer (the original's L:\mcx\network\multplyr.cpp), the part that queues the
// hit messages a unit's refit sends (MC1-108). The rest of it is the network story's. docs/pilots.md.
#include <cstdint>

class GameObject;
class WeaponHitChunk;
struct _WeaponShotInfo;

constexpr int32_t MAX_WEAPON_HIT_CHUNKS = 0x400;

class MultiPlayer {
 public:
  int32_t numWeaponHitChunks = 0;                 // +0x438
  uint32_t weaponHitChunks[MAX_WEAPON_HIT_CHUNKS] = {};  // +0x43c each one's packed word

  // MCX.EXE 2.99.7.2601 @ 0x00605f50 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVWeaponHitChunk@@@Z
  // (MultiPlayer::addWeaponHitChunk) Packs the chunk and queues its word, after checking it unpacks to the same
  // chunk; answers how many are queued.
  int32_t addWeaponHitChunk(WeaponHitChunk* chunk);
  // MCX.EXE 2.99.7.2601 @ 0x00606040 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVGameObject@@PAU_WeaponShotInfo@@H@Z
  // (MultiPlayer::addWeaponHitChunk) The hit on the target from the shot, built into a chunk and queued.
  int32_t addWeaponHitChunk(GameObject* target, _WeaponShotInfo* shot, int32_t refit);
};
