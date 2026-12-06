#pragma once
// terrain\terrmap: the tactical map (the original's L:\mcx\Terrain\terrmap.cpp), the part that keeps the salvage the
// player's units have captured (MC1-108). The map itself, its window and its drawing are the interface's story.
// docs/pilots.md.
#include <cstdint>

class GameObject;

constexpr int32_t MAX_SALVAGE = 100;

// What the salvage list reaches in the tactical map's window (an aScrollTextObject, +0x73c): hooks until the
// interface is ported. Unset, each does nothing.
struct TacticalMapHooks {
  // TacticalMap::AddSalvageString (0x00745830, protected): the captured object's name and its salvage written in the
  // window's text.
  void (*addSalvageString)(class TacticalMap* map, GameObject* object) = nullptr;
  // The window's vtable +0x40: it draws again.
  void (*refreshWindow)(class TacticalMap* map) = nullptr;
};
extern TacticalMapHooks tacticalMapHooks;

extern int32_t realSalvageCount;  // 0x0080a3f0 how many pieces of salvage the map listed last

class TacticalMap {
 public:
  int32_t numSalvage = 0;                   // +0x5a8
  GameObject* salvage[MAX_SALVAGE] = {};    // +0x5ac the captured objects listed

  // MCX.EXE 2.99.7.2601 @ 0x00745b00 ?AddSalvage@TacticalMap@@QAEHPAVGameObject@@@Z (TacticalMap::AddSalvage)
  // Lists a mech, a vehicle or a building's salvage: -1 listed (or listed already), 0 not (a full list, or an
  // object that leaves none).
  int32_t AddSalvage(GameObject* object);
};
