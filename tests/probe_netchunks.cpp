// The network game's MultiPlayer for the differential tests (tests/differential/netchunks.py): MPlayer (events.MPlayer)
// a block of this file's, so a hit sent through the real MultiPlayer::addWeaponHitChunk lands in its chunk list,
// which the test reads against the original's.
#include <cstdint>

#include "gui/events.h"
#include "network/multplyr.h"

#define PROBE extern "C" __attribute__((visibility("default")))

namespace {
MultiPlayer ncPlayer;
}

// The one MultiPlayer the tests' port side uses (its roster and server flag too).
MultiPlayer& testMultiPlayer() { return ncPlayer; }

// MPlayer set (on) or none; the chunk list emptied.
PROBE void probe_nc_player(int32_t on) {
  ncPlayer.numWeaponHitChunks = 0;
  events.MPlayer = on != 0 ? static_cast<void*>(&ncPlayer) : nullptr;
}
// This machine the server (MPlayer's +0x2e8) or not.
PROBE void probe_nc_server(int32_t on) { ncPlayer.isServer = on; }
// The chunks sent since the last call: how many, and the first `cap` words; the list emptied.
PROBE int32_t probe_nc_words(uint32_t* out, int32_t cap) {
  const int32_t n = ncPlayer.numWeaponHitChunks;
  for (int32_t i = 0; i < n && i < cap; ++i) out[i] = ncPlayer.weaponHitChunks[i];
  ncPlayer.numWeaponHitChunks = 0;
  return n;
}
