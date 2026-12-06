#pragma once
// The one MultiPlayer the tests' port side uses as MPlayer (events.MPlayer, 0x007a9e2c): its server flag (+0x2e8) and
// roster, and the chunk list the hits sent go into.
#include <cstdint>

#include "gui/events.h"
#include "network/multplyr.h"

inline MultiPlayer& testMultiPlayer() {
  static MultiPlayer player;
  return player;
}

// A network game (MPlayer set) or none, and whether this machine is its server.
inline void setTestNetwork(int32_t on, int32_t server) {
  testMultiPlayer().isServer = server;
  events.MPlayer = on != 0 ? static_cast<void*>(&testMultiPlayer()) : nullptr;
}
