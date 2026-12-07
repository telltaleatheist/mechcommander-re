// object\group: a group of movers (the original's L:\mcx\Object\group.cpp; only its memory so far). docs/teams.md.
#include "Object/group.h"
#include "Object/gameobj.h"
#include "Object/mover.h"
#include "Object/warrior.h"

#include "Lib/Heap.h"

MoverGroupHooks groupHooks;

MoverGroup* moverOwnGroup(GameObject* mover) { return static_cast<Mover*>(mover)->group; }  // +0x188
void setMoverLocalId(GameObject* mover, int32_t id) { static_cast<Mover*>(mover)->localMoverId = id; }  // +0x1d8

void* MoverGroup::operator new(size_t size) noexcept {
  return systemHeap != nullptr ? heapObjectNew(systemHeap, size, 0x44) : nullptr;  // FIX (A): no heap, none
}

void MoverGroup::operator delete(void* p) noexcept {
  if (p != nullptr) heapObjectDelete(systemHeap, p);
}

// MCX.EXE 2.99.7.2601 @ 0x00668b60 ?triggerAlarm@MoverGroup@@QAEXJK@Z (MoverGroup::triggerAlarm)
// FIX (A): docs/fixes.md (MoverGroup::triggerAlarm).
void MoverGroup::triggerAlarm(int32_t alarm, uint32_t cause) {
  for (int32_t i = 0; i < numMovers && i < MAX_MOVERGROUP_COUNT; i++) {
    if (movers[i] == nullptr) continue;
    if (MechWarrior* pilot = movers[i]->getPilot()) pilot->triggerAlarm(alarm, cause);
  }
}
