#include "Terrain/terrmap.h"

#include <cstdlib>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Object/gameobj.h"
#include "Sound/soundsys.h"
#include "Vfx/vfx.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"

TacticalMapHooks tacticalMapHooks;
int32_t realSalvageCount = 0;  // 0x0080a3f0

// MCX.EXE 2.99.7.2601 @ 0x00745b00 ?AddSalvage@TacticalMap@@QAEHPAVGameObject@@@Z (TacticalMap::AddSalvage)
// FIX (A): docs/fixes.md (TacticalMap::AddSalvage).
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

// MCX.EXE 2.99.7.2601 @ 0x00745be0 ?RemoveSalvage@TacticalMap@@QAEHPAVGameObject@@H@Z (TacticalMap::RemoveSalvage)
// FIX (A): docs/fixes.md (TacticalMap::RemoveSalvage).
int32_t TacticalMap::RemoveSalvage(GameObject* object, int32_t refresh) {
  int32_t n = numSalvage;
  int32_t i = 0;
  while (i < n && i < MAX_SALVAGE && salvage[i] != object) ++i;
  if (i >= MAX_SALVAGE || salvage[i] != object) return 0;
  --n;
  numSalvage = n;
  realSalvageCount = n;
  for (; i < n; ++i) salvage[i] = salvage[i + 1];
  if (refresh != 0 && tacticalMapHooks.refreshSalvage) tacticalMapHooks.refreshSalvage(this);
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x007405f0 ?setRevealedBitmap@TacticalMap@@QAEXPAD@Z (TacticalMap::setRevealedBitmap)
void TacticalMap::setRevealedBitmap(const char* name) {
  File file;
  FullPathFileName path;
  path.init(terrainPath, name, ".gif");
  if (!fileExists(path)) return;
  file.open(path, READ, 0x32);
  const uint32_t size = file.fileSize();
  if (size == 0) return;
  auto* const gif = static_cast<uint8_t*>(std::malloc(size));
  if (gif == nullptr) return;
  file.read(gif, int32_t(size));
  file.close();
  VFX_GIF_resolution(gif, size);
  auto* const work = static_cast<uint8_t*>(std::malloc(0x502e));
  if (work != nullptr) VFX_GIF_draw(mapPort->frame(), gif, work, size);  // FIX (A): docs/fixes.md (TacticalMap::setRevealedBitmap).
  std::free(gif);
  std::free(work);
}
