#pragma once
// network\multplyr: the original's L:\mcx\network\multplyr.cpp.
#include <cstdint>

class GameObject;
class WeaponHitChunk;
struct _WeaponShotInfo;

constexpr int32_t MAX_WEAPON_HIT_CHUNKS = 0x400;

class MultiPlayer {
 public:
  GameObject* roster[24] = {};                    // +0x64 the movers by roster index (0x609101, 0x6059cc)
  int32_t isServer = 0;                           // +0x2e8 this machine is the server
  int32_t numWeaponHitChunks = 0;                 // +0x438
  uint32_t weaponHitChunks[MAX_WEAPON_HIT_CHUNKS] = {};  // +0x43c

  // MCX.EXE 2.99.7.2601 @ 0x00605f50 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVWeaponHitChunk@@@Z
  int32_t addWeaponHitChunk(WeaponHitChunk* chunk);
  // MCX.EXE 2.99.7.2601 @ 0x00606040 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVGameObject@@PAU_WeaponShotInfo@@H@Z
  int32_t addWeaponHitChunk(GameObject* target, _WeaponShotInfo* shot, int32_t refit);
};

// MPlayer (0x007a9e2c) and what the units read of it: a network game when it is set, the server when its +0x2e8 is.
// FIX (A): a roster index past the 24 entries answers none (the original reads the commanders' table from +0xc4).
bool inNetworkGame();
bool isNetworkServer();
GameObject* networkRosterMover(int32_t index);

// The call each handleWeaponHit (and the mine's hit) makes through MPlayer (0x007a9e2c) to 0x00606040.
// FIX (A): no MPlayer, nothing is sent (the original calls through address 0).
void sendWeaponHitChunk(GameObject* target, _WeaponShotInfo* shot, int32_t refit);
