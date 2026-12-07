// The original's L:\mcx\network\multplyr.cpp.
#include "network/multplyr.h"

#include "Lib/Inifile.h"
#include "Object/gvehicl.h"

#include "Lib/aError.h"
#include "Object/turret.h"
#include "Object/wchunk.h"
#include "gui/events.h"

// MCX.EXE 2.99.7.2601 @ 0x00605f50 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVWeaponHitChunk@@@Z (MultiPlayer::addWeaponHitChunk)
// FIX (A): docs/fixes.md (MultiPlayer::addWeaponHitChunk).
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

// MCX.EXE 2.99.7.2601 @ 0x00605aa0 ?addToTurretRoster@MultiPlayer@@QAEXPAVTurret@@@Z (MultiPlayer::addToTurretRoster)
void MultiPlayer::addToTurretRoster(Turret* turret) {
  if (numTurrets == 0x40) {
    Fatal(0, " Too many turrets for multiplay ");
    return;  // FIX (A): Fatal returned (a test's): the original wrote the 65th past the roster (0x605acf)
  }
  turretRoster[numTurrets] = turret;
  turret->rosterIndex = numTurrets;
  numTurrets++;
}

// MCX.EXE 2.99.7.2601 @ 0x00606040 ?addWeaponHitChunk@MultiPlayer@@QAEJPAVGameObject@@PAU_WeaponShotInfo@@H@Z (MultiPlayer::addWeaponHitChunk)
int32_t MultiPlayer::addWeaponHitChunk(GameObject* target, _WeaponShotInfo* shot, int32_t refit) {
  WeaponHitChunk chunk;
  chunk.hitLocation = int8_t(0xff);
  chunk.build(target, shot, refit);
  return addWeaponHitChunk(&chunk);
}

bool inNetworkGame() { return events.MPlayer != nullptr; }

bool isNetworkServer() { return events.MPlayer != nullptr && static_cast<MultiPlayer*>(events.MPlayer)->isServer != 0; }

GameObject* networkRosterMover(int32_t index) {
  if (events.MPlayer == nullptr || index < 0 || index >= 24) return nullptr;
  return static_cast<MultiPlayer*>(events.MPlayer)->roster[index];
}

namespace {
MultiPlayer* player() { return static_cast<MultiPlayer*>(events.MPlayer); }
}  // namespace
int32_t networkRosterCount() { return player() != nullptr ? player()->numMovers : 0; }
int32_t networkTeamTarget() { return player() != nullptr ? player()->teamTarget : 0; }
int32_t networkLocalPlayer() { return player() != nullptr ? player()->localPlayer : 0; }
int32_t networkMissionHeld() { return player() != nullptr ? player()->held : 0; }
uint32_t networkResult() { return player() != nullptr ? player()->result : 0; }
GameObject* networkCommanderMover(int32_t commander, int32_t index) {
  const int64_t at = int64_t(commander) * 12 + index;  // 0x6c5fd9, 0x6c6014: +0xc4 + 4 * (commander * 12 + index)
  if (player() == nullptr || at < 0 || at >= NUM_NET_COMMANDERS * 12) return nullptr;  // FIX (A): past the table
  return (&player()->commanders[0][0])[at];
}

void sendWeaponHitChunk(GameObject* target, _WeaponShotInfo* shot, int32_t refit) {
  if (events.MPlayer != nullptr) static_cast<MultiPlayer*>(events.MPlayer)->addWeaponHitChunk(target, shot, refit);
}

// MCX.EXE 2.99.7.2601 @ 0x00601230 ?loadMultiplayerGameSystem@@YAJPAVFitIniFile@@@Z (loadMultiplayerGameSystem)
int32_t loadMultiplayerGameSystem(FitIniFile* gameSystemFile) {
  const int32_t result = gameSystemFile->seekBlock("Multiplayer");
  if (result != 0) return result;
  return gameSystemFile->readIdFloat("WarpFactor", WarpFactor);
}
