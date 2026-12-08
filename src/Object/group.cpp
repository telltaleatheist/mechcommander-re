// object\group: a group of movers (the original's L:\mcx\Object\group.cpp; only its memory so far). docs/teams.md.
#include "Object/group.h"
#include "Object/gameobj.h"
#include "Object/mover.h"
#include "Object/warrior.h"

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Lib/cvmath.h"
#include "crt/x87cmp.h"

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

namespace {
Mover* asMover(GameObject* mover) { return static_cast<Mover*>(mover); }

// The orders' walk: each mover's pilot (the Assert's message for a null mover), the last answer.
// FIX (A): a null mover or one with no pilot is passed over (the original calls through address 0 for the first).
template <class Order>
int32_t eachPilot(MoverGroup* group, const char* message, Order order) {
  int32_t result = 0;
  for (int32_t i = 0; i < group->numMovers && i < MAX_MOVERGROUP_COUNT; i++) {
    GameObject* mover = group->movers[i];
    Assert(mover != nullptr, 0, message);
    if (mover == nullptr) continue;
    if (MechWarrior* pilot = mover->getPilot()) result = order(pilot);
  }
  return result;
}
}

// MCX.EXE 2.99.7.2601 @ 0x00667720 ?add@MoverGroup@@UAEHPAVMover@@@Z (MoverGroup::add)
int32_t moverGroupAdd(MoverGroup* group, GameObject* mover) {
  if (group->numMovers == MAX_MOVERGROUP_COUNT) {
    Fatal(0, " MoverGroup.add: Group too big ", nullptr);  // 0x667736
    return 0;
  }
  group->movers[group->numMovers++] = mover;  // 0x667748
  asMover(mover)->setGroup(group);            // +0x23c
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00667770 ?remove@MoverGroup@@UAEHPAVMover@@@Z (MoverGroup::remove)
// The point leaving takes the group with it; else the last mover takes the leaver's place.
int32_t moverGroupRemove(MoverGroup* group, GameObject* mover) {
  if (mover == group->point) {  // 0x66777b
    moverGroupDisband(group);
    return 1;
  }
  for (int32_t i = 0; i < group->numMovers && i < MAX_MOVERGROUP_COUNT; i++) {  // 0x66779f
    if (group->movers[i] != mover) continue;
    asMover(mover)->setGroup(nullptr);  // 0x6677b8
    group->movers[i] = group->movers[group->numMovers - 1];
    group->movers[group->numMovers - 1] = nullptr;
    group->numMovers--;
    return 1;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006677f0 ?isMember@MoverGroup@@UAEHPAVMover@@@Z (MoverGroup::isMember)
int32_t MoverGroup::isMember(GameObject* mover) {
  for (int32_t i = 0; i < numMovers && i < MAX_MOVERGROUP_COUNT; i++)
    if (movers[i] == mover) return 1;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00667820 ?disband@MoverGroup@@UAEJXZ (MoverGroup::disband)
// FIX (A): a null mover is passed over.
void moverGroupDisband(MoverGroup* group) {
  for (int32_t i = 0; i < group->numMovers && i < MAX_MOVERGROUP_COUNT; i++)
    if (group->movers[i] != nullptr) asMover(group->movers[i])->setGroup(nullptr);  // 0x667835
  if (group->point != nullptr && groupHooks.interfaceSetPoint)
    groupHooks.interfaceSetPoint(group->point->partId, 0);  // 0x667855
  group->point = nullptr;
  group->numMovers = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00667870 ?setPoint@MoverGroup@@UAEJPAVMover@@@Z (MoverGroup::setPoint)
void moverGroupSetPoint(MoverGroup* group, GameObject* mover) {
  if (group->isMember(mover) == 0) return;  // 0x66787d
  if (group->point != nullptr && groupHooks.interfaceSetPoint)
    groupHooks.interfaceSetPoint(group->point->partId, 0);  // 0x667897
  group->point = mover;
  if (groupHooks.interfaceSetPoint) groupHooks.interfaceSetPoint(mover->partId, 1);  // 0x6678ab
}

// MCX.EXE 2.99.7.2601 @ 0x006678c0 ?selectPoint@MoverGroup@@QAEPAVMover@@H@Z (MoverGroup::selectPoint)
// The first mover (but the point, when skipPoint) whose pilot's wounds are under 6 becomes the point.
GameObject* MoverGroup::selectPoint(int32_t skipPoint) {
  for (int32_t i = 0; i < numMovers && i < MAX_MOVERGROUP_COUNT; i++) {
    GameObject* mover = movers[i];
    if (skipPoint != 0 && mover == point) continue;  // 0x6678db
    if (mover == nullptr) continue;
    MechWarrior* pilot = mover->getPilot();  // +0x110
    if (pilot == nullptr) continue;
    if (x87Below(double(pilot->wounds), 6.0)) {  // 0x6678f2
      setPoint(mover);
      return mover;
    }
  }
  setPoint(nullptr);  // 0x66792c
  return nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00667960 ?getPointPilot@MoverGroup@@QAEPAVMechWarrior@@XZ (MoverGroup::getPointPilot)
MechWarrior* MoverGroup::getPointPilot() { return point != nullptr ? point->getPilot() : nullptr; }

// MCX.EXE 2.99.7.2601 @ 0x00667980 ?statusCount@MoverGroup@@QAEXPAJ@Z (MoverGroup::statusCount)
// FIX (A): a null mover is passed over; a status past the table's nine counts nothing (the original counts past it).
void MoverGroup::statusCount(int32_t* counts) {
  for (int32_t i = 0; i < numMovers && i < MAX_MOVERGROUP_COUNT; i++) {
    GameObject* mover = movers[i];
    if (mover == nullptr) continue;
    MechWarrior* pilot = mover->getPilot();
    if (mover->getExists() == 0) {
      counts[8]++;  // 0x6679bb
    } else if (mover->getAwake() == 0) {
      counts[7]++;  // 0x6679ce
    } else if (pilot != nullptr && pilot->field34 == 2) {
      counts[6]++;  // 0x6679dd
    } else {
      const uint8_t status = uint8_t(mover->status);
      if (status <= 8) counts[status]++;  // 0x6679e4
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00667a10 ?addToGUI@MoverGroup@@QAEXH@Z (MoverGroup::addToGUI)
// FIX (A): a null mover is passed over.
void moverGroupAddToGUI(MoverGroup* group, int32_t arg) {
  for (int32_t i = 0; i < group->numMovers && i < MAX_MOVERGROUP_COUNT; i++) {
    GameObject* mover = group->movers[i];
    if (mover == nullptr) continue;
    const int32_t awake = mover->getAwake();  // +0x128
    if (groupHooks.interfaceAddMech) groupHooks.interfaceAddMech(mover->partId, group->id, awake, arg);  // 0x667a44
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006686f0 ?orderMoveToPoint@MoverGroup@@QAEJHJVvector_3d@@K@Z (MoverGroup::orderMoveToPoint)
int32_t MoverGroup::orderMoveToPoint(int32_t now, int32_t origin, vector_3d goal, uint32_t flags) {
  return eachPilot(this, " MoverGroup.orderMoveToPoint: NULL mover ",
                   [&](MechWarrior* pilot) { return pilot->orderMoveToPoint(1, now, origin, goal, -1, flags); });
}

// MCX.EXE 2.99.7.2601 @ 0x00668770 ?orderMoveToObject@MoverGroup@@QAEJHJPAVGameObject@@K@Z (MoverGroup::orderMoveToObject)
int32_t MoverGroup::orderMoveToObject(int32_t now, int32_t origin, GameObject* object, uint32_t flags) {
  return eachPilot(this, " MoverGroup.orderMoveToObject: NULL mover ",
                   [&](MechWarrior* pilot) { return pilot->orderMoveToObject(1, now, origin, object, -1, flags); });
}

// MCX.EXE 2.99.7.2601 @ 0x006687f0 ?orderTraversePath@MoverGroup@@QAEJJPAU_WayPath@@K@Z (MoverGroup::orderTraversePath)
int32_t MoverGroup::orderTraversePath(int32_t origin, _WayPath* way, uint32_t flags) {
  return eachPilot(this, " MoverGroup.orderTraversePath: NULL mover ",
                   [&](MechWarrior* pilot) { return pilot->orderTraversePath(1, 1, origin, way, flags); });
}

// MCX.EXE 2.99.7.2601 @ 0x00668870 ?orderPatrolPath@MoverGroup@@QAEJJPAU_WayPath@@@Z (MoverGroup::orderPatrolPath)
int32_t MoverGroup::orderPatrolPath(int32_t origin, _WayPath* way) {
  return eachPilot(this, " MoverGroup.orderPatrolPath: NULL mover ",
                   [&](MechWarrior* pilot) { return pilot->orderPatrolPath(1, 1, origin, way); });
}

// MCX.EXE 2.99.7.2601 @ 0x006688f0 ?orderPowerDown@MoverGroup@@QAEJJ@Z (MoverGroup::orderPowerDown)
int32_t MoverGroup::orderPowerDown(int32_t origin) {
  return eachPilot(this, " MoverGroup.orderPowerDown: NULL mover ",
                   [&](MechWarrior* pilot) { return pilot->orderPowerDown(1, origin); });
}

// MCX.EXE 2.99.7.2601 @ 0x00668960 ?orderPowerUp@MoverGroup@@QAEJJ@Z (MoverGroup::orderPowerUp)
int32_t MoverGroup::orderPowerUp(int32_t origin) {
  return eachPilot(this, " MoverGroup.orderPowerUp: NULL mover ",
                   [&](MechWarrior* pilot) { return pilot->orderPowerUp(1, origin); });
}

// MCX.EXE 2.99.7.2601 @ 0x006689d0 ?orderAttackObject@MoverGroup@@QAEJJPAVGameObject@@JJJJK@Z (MoverGroup::orderAttackObject)
int32_t MoverGroup::orderAttackObject(int32_t origin, GameObject* target, int32_t type, int32_t method, int32_t range,
                                      int32_t word, uint32_t flags) {
  return eachPilot(this, " MoverGroup.orderAttackObject: NULL mover ", [&](MechWarrior* pilot) {
    return pilot->orderAttackObject(1, origin, target, type, method, range, word, flags);
  });
}

// MCX.EXE 2.99.7.2601 @ 0x00668a70 ?orderWithdraw@MoverGroup@@QAEJJVvector_3d@@@Z (MoverGroup::orderWithdraw)
int32_t MoverGroup::orderWithdraw(int32_t origin, vector_3d goal) {
  return eachPilot(this, " MoverGroup.orderWithdraw: NULL mover ",
                   [&](MechWarrior* pilot) { return pilot->orderWithdraw(1, origin, goal); });
}

// MCX.EXE 2.99.7.2601 @ 0x00668af0 ?orderEject@MoverGroup@@QAEJJ@Z (MoverGroup::orderEject)
// The message is orderWithdraw's (0x78fc74).
int32_t MoverGroup::orderEject(int32_t origin) {
  return eachPilot(this, " MoverGroup.orderWithdraw: NULL mover ",
                   [&](MechWarrior* pilot) { return pilot->orderEject(1, 1, origin); });
}
