// The original's L:\mcx\Terrain\terrmap.cpp (the salvage list). docs/pilots.md.
#include "Terrain/terrmap.h"

#include "Object/gameobj.h"
#include "Sound/soundsys.h"
#include "gui/events.h"

TacticalMapHooks tacticalMapHooks;
int32_t realSalvageCount = 0;  // 0x0080a3f0

// MCX.EXE 2.99.7.2601 @ 0x00745b00 ?AddSalvage@TacticalMap@@QAEHPAVGameObject@@@Z (TacticalMap::AddSalvage)
// A full list is cut back to 99 and takes nothing. A destroyed mech (status 2) leaves none. Each building
// newly listed in a game with no network says so (Betty sample 2). FIX (A): no Betty sound system, no sample.
int32_t TacticalMap::AddSalvage(GameObject* object) {
  const int32_t n = numSalvage;
  if (n >= MAX_SALVAGE) {
    numSalvage = MAX_SALVAGE - 1;
    return 0;
  }
  const int32_t kind = object->objectClass;
  if (kind != 2 && kind != 3 && object->isBuilding() == 0) return 0;
  if (uint8_t(object->status) == 2 && kind == 2) return 0;
  for (int32_t i = 0; i < n; ++i)
    if (salvage[i] == object) return -1;
  if (events.MPlayer == nullptr && object->isBuilding() != 0 && soundSystem != nullptr) soundSystem->playBettySample(2);
  salvage[n] = object;
  ++numSalvage;
  realSalvageCount = numSalvage;
  if (tacticalMapHooks.addSalvageString) tacticalMapHooks.addSalvageString(this, object);
  if (tacticalMapHooks.refreshWindow) tacticalMapHooks.refreshWindow(this);
  return -1;
}
