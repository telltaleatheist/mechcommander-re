// object\comndr: the commanders (the original's L:\mcx\Object\comndr.cpp). docs/teams.md.
#include "Object/comndr.h"

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Terrain/terrain.h"

CommanderHooks commanderHooks;

int32_t NumCommanders = 0;                       // 0x007dd08c
Commander* CommanderTable[MAX_COMMANDERS] = {};  // 0x007dd090
Commander* HomeCommander = nullptr;              // 0x007dd0a8

namespace {
// The tactical map shows the home commander's strikes: told when they change.
void strikesChanged(Commander* commander) {
  if (Terrain::terrainTacticalMap != nullptr && commander == HomeCommander && commanderHooks.refreshTacticalMap)
    commanderHooks.refreshTacticalMap();
}
}  // namespace

void* Commander::operator new(size_t size) noexcept {
  return systemHeap != nullptr ? heapObjectNew(systemHeap, size, 0x9c) : nullptr;  // FIX (A): no heap, none
}

void Commander::operator delete(void* p) noexcept {
  if (p != nullptr) heapObjectDelete(systemHeap, p);
}

// MCX.EXE 2.99.7.2601 @ 0x00658340 ?init@Commander@@UAEXXZ (Commander::init)
void Commander::init() {
  id = -1;
  team = nullptr;
  for (int32_t i = 0; i < MAX_GROUPS; i++) {
    MoverGroup* group = new MoverGroup;
    if (group != nullptr) group->init();
    groups[i] = group;
    if (group != nullptr) group->setId(i);  // FIX (A): a full heap (the original calls through address 0)
  }
  numSmallStrikes = 0;
  numLargeStrikes = 0;
  numSensorStrikes = 0;
  numCameraDrones = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00658430 ?destroy@Commander@@UAEXXZ (Commander::destroy)
void Commander::destroy() {
  for (MoverGroup*& group : groups) {
    if (group != nullptr) {
      group->destroy();
      delete group;
    }
    group = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00658470 ?setGroup@Commander@@QAEJJJPAPAVMover@@J@Z (Commander::setGroup)
int32_t Commander::setGroup(int32_t groupId, int32_t numMovers, GameObject** movers, int32_t pointIndex) {
  const bool idOk = groupId >= 0 && groupId <= 0x1f;
  Assert(idOk, 0, " Commander::bad id in setGroup ");
  MoverGroup* group = idOk ? groups[groupId] : nullptr;  // FIX (A): past the 32 the original reads on
  Assert(group != nullptr, 0, " Commander::setGroup has null group ");
  if (group == nullptr) return 0;  // FIX (A): the original calls through address 0
  group->disband();
  for (int32_t i = 0; i < numMovers; i++) {
    GameObject* mover = movers[i];
    if (MoverGroup* old = groupHooks.moverGroup ? groupHooks.moverGroup(mover) : nullptr) old->remove(mover);
    group->add(mover);
  }
  if (pointIndex < numMovers && pointIndex > -1) group->setPoint(movers[pointIndex]);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00658520 ?setLocalMoverId@Commander@@QAEXJ@Z (Commander::setLocalMoverId)
void Commander::setLocalMoverId(int32_t localId) {
  for (MoverGroup* group : groups) {
    if (group == nullptr) continue;  // FIX (A): after destroy (the original reads through address 0)
    // FIX (A): a count past the 12 places reads on past the group.
    const int32_t n = group->numMovers < MAX_MOVERGROUP_COUNT ? group->numMovers : MAX_MOVERGROUP_COUNT;
    for (int32_t i = 0; i < n; i++)
      if (groupHooks.setLocalMoverId) groupHooks.setLocalMoverId(group->movers[i], localId);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00658560 ?addToGUI@Commander@@QAEXH@Z (Commander::addToGUI)
void Commander::addToGUI(int32_t arg) {
  // Only the first four groups (the interface's group buttons).
  for (int32_t i = 0; i < 4; i++)
    if (groups[i] != nullptr) groups[i]->addToGUI(arg);  // FIX (A) as setLocalMoverId
}

// MCX.EXE 2.99.7.2601 @ 0x00658590 ?setNumSmallStrikes@Commander@@QAEXJ@Z (Commander::setNumSmallStrikes)
void Commander::setNumSmallStrikes(int32_t n) {
  numSmallStrikes = n;
  strikesChanged(this);
}

// MCX.EXE 2.99.7.2601 @ 0x006585c0 ?setNumLargeStrikes@Commander@@QAEXJ@Z (Commander::setNumLargeStrikes)
void Commander::setNumLargeStrikes(int32_t n) {
  numLargeStrikes = n;
  strikesChanged(this);
}

// MCX.EXE 2.99.7.2601 @ 0x006585f0 ?setNumSensorStrikes@Commander@@QAEXJ@Z (Commander::setNumSensorStrikes)
void Commander::setNumSensorStrikes(int32_t n) {
  numSensorStrikes = n;
  strikesChanged(this);
}

// MCX.EXE 2.99.7.2601 @ 0x00658620 ?setNumCameraDrones@Commander@@QAEXJ@Z (Commander::setNumCameraDrones)
void Commander::setNumCameraDrones(int32_t n) {
  numCameraDrones = n;
  strikesChanged(this);
}
