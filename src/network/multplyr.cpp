// The original's L:\mcx\network\multplyr.cpp (the weapon hit queue). docs/pilots.md.
#include "network/multplyr.h"

#include "Lib/aError.h"
#include "Object/wchunk.h"

// MCX.EXE 2.99.7.2601 @ 0x00605f50 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVWeaponHitChunk@@@Z (MultiPlayer::addWeaponHitChunk)
// FIX (A): a full queue (the original writes past it after the Fatal, into the object's next fields) queues nothing.
int32_t MultiPlayer::addWeaponHitChunk(WeaponHitChunk* chunk) {
  if (numWeaponHitChunks == MAX_WEAPON_HIT_CHUNKS) {
    Fatal(0, " MultiPlayer::addWeaponHitChunk--Too many weaponhit chunks ");
    return numWeaponHitChunks;
  }
  chunk->pack();
  WeaponHitChunk check;
  check.hitLocation = int8_t(0xff);
  check.data = chunk->data;
  check.unpack();
  if (chunk->equalTo(&check) == 0)
    Fatal(0, " MultiPlayer.addWeaponHitChunk: WeaponHit chunks don't match (save whchunk.dbg file) ");
  weaponHitChunks[numWeaponHitChunks] = chunk->data;
  ++numWeaponHitChunks;
  return numWeaponHitChunks;
}

// MCX.EXE 2.99.7.2601 @ 0x00606040 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVGameObject@@PAU_WeaponShotInfo@@H@Z (MultiPlayer::addWeaponHitChunk)
int32_t MultiPlayer::addWeaponHitChunk(GameObject* target, _WeaponShotInfo* shot, int32_t refit) {
  WeaponHitChunk chunk;
  chunk.hitLocation = int8_t(0xff);
  chunk.build(target, shot, refit);
  return addWeaponHitChunk(&chunk);
}
