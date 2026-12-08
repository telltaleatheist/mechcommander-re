#pragma once
// object\group: a group of movers that act together (the original's L:\mcx\Object\group.cpp and group.h's inline
// functions). Only what the commanders need is ported here; the rest of group.cpp is a later story's (hooks).
// docs/teams.md.
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"

class GameObject;
class MechWarrior;
class MoverGroup;
class TacticalOrder;
struct _WayPath;

// A mover's own group (+0x188) and local mover id (+0x1d8), the hooks' defaults.
MoverGroup* moverOwnGroup(GameObject* mover);
void setMoverLocalId(GameObject* mover, int32_t id);

// MoverGroup's add (vtable +0x10), remove (+0x14), disband (+0x1c), setPoint (+0x20) and addToGUI (0x00667a10): the
// real ones, set apart for test_teams' movers (its stand-ins aren't Movers).
int32_t moverGroupAdd(MoverGroup* group, GameObject* mover);
int32_t moverGroupRemove(MoverGroup* group, GameObject* mover);
void moverGroupDisband(MoverGroup* group);
void moverGroupSetPoint(MoverGroup* group, GameObject* mover);
void moverGroupAddToGUI(MoverGroup* group, int32_t arg);

// MCX.EXE 2.99.7.2601 @ 0x00667a60 ?CalcJumpGoals@@YAJVvector_3d@@JPAV1@PAVGameObject@@@Z (CalcJumpGoals)
// Where count movers jump to, each in a free cell of the nine tiles about goal (the mechs but ignore, awake, take
// their cells): goals gets a point for each, or -99999 in all three for one that finds none in 81 steps. Answers how
// many found one.
int32_t CalcJumpGoals(vector_3d goal, int32_t count, vector_3d* goals, GameObject* ignore);

struct MoverGroupHooks {
  int32_t (*add)(MoverGroup* group, GameObject* mover) = ::moverGroupAdd;  // MoverGroup::add 0x00667720
  int32_t (*remove)(MoverGroup* group, GameObject* mover) = ::moverGroupRemove;  // MoverGroup::remove 0x00667770
  void (*disband)(MoverGroup* group) = ::moverGroupDisband;  // MoverGroup::disband 0x00667820
  void (*setPoint)(MoverGroup* group, GameObject* mover) = ::moverGroupSetPoint;  // MoverGroup::setPoint 0x00667870
  void (*addToGUI)(MoverGroup* group, int32_t arg) = ::moverGroupAddToGUI;  // MoverGroup::addToGUI 0x00667a10
  // InterfaceObject::setPoint (0x006d3180) on theInterface: a part marked as its group's point, or not.
  void (*interfaceSetPoint)(int32_t partId, int32_t on) = nullptr;  // stands for InterfaceObject::setPoint 0x006d3180
  // InterfaceObject::AddMech (0x006d0450): a part (its group's id, whether it is awake, the argument) in the lances.
  void (*interfaceAddMech)(int32_t partId, int32_t groupId, int32_t awake, int32_t arg) = nullptr;  // stands for InterfaceObject::AddMech 0x006d0450
  // A mover's group (its +0x188) and its local mover id (+0x1d8, setLocalMoverId writes it).
  MoverGroup* (*moverGroup)(GameObject* mover) = ::moverOwnGroup;  // reads Mover +0x188
  void (*setLocalMoverId)(GameObject* mover, int32_t id) = ::setMoverLocalId;  // reads Mover +0x1d8 (set)
};
extern MoverGroupHooks groupHooks;

constexpr int32_t MAX_MOVERGROUP_COUNT = 12;

// 0x44 bytes in systemHeap.
class MoverGroup {
 public:
  int32_t id = -1;                                   // +0x04
  int32_t numMovers = 0;                             // +0x08
  GameObject* movers[MAX_MOVERGROUP_COUNT] = {};     // +0x0c (the original's are left as the heap held them)
  GameObject* point = nullptr;                       // +0x3c the one the others follow
  int32_t disbandOnNoPoint = 0;                      // +0x40

  // MCX.EXE 2.99.7.2601 @ 0x006676d0 ??2MoverGroup@@SAPAXI@Z (MoverGroup::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006676f0 ??3MoverGroup@@SAXPAX@Z (MoverGroup::operator delete)
  static void operator delete(void* p) noexcept;

  // MCX.EXE 2.99.7.2601 @ 0x006583c0 ?init@MoverGroup@@UAEXXZ (MoverGroup::init)
  void init() {
    id = -1;
    numMovers = 0;
    point = nullptr;
    disbandOnNoPoint = 0;
  }
  // MCX.EXE 2.99.7.2601 @ 0x00667710 ?destroy@MoverGroup@@UAEXXZ (MoverGroup::destroy)
  void destroy() {}
  // MCX.EXE 2.99.7.2601 @ 0x006583e0 ?getId@MoverGroup@@UAEJXZ (MoverGroup::getId)
  int32_t getId() { return id; }
  // MCX.EXE 2.99.7.2601 @ 0x006583f0 ?setId@MoverGroup@@UAEXJ@Z (MoverGroup::setId)
  void setId(int32_t newId) { id = newId; }
  // MCX.EXE 2.99.7.2601 @ 0x00658400 ?getPoint@MoverGroup@@UAEPAVMover@@XZ (MoverGroup::getPoint)
  GameObject* getPoint() { return point; }
  // MCX.EXE 2.99.7.2601 @ 0x00658410 ?setDisbandOnNoPoint@MoverGroup@@UAEXH@Z (MoverGroup::setDisbandOnNoPoint)
  void setDisbandOnNoPoint(int32_t disband) { disbandOnNoPoint = disband; }
  // MCX.EXE 2.99.7.2601 @ 0x00658420 ?getDisbandOnNoPoint@MoverGroup@@UAEHXZ (MoverGroup::getDisbandOnNoPoint)
  int32_t getDisbandOnNoPoint() { return disbandOnNoPoint; }
  // MCX.EXE 2.99.7.2601 @ 0x00667940 ?getMovers@MoverGroup@@UAEJPAPAVMover@@@Z (MoverGroup::getMovers)
  // Copies its movers into list and answers how many. FIX (A): no more than the 12 the group holds are copied.
  int32_t getMovers(GameObject** list) {
    for (int32_t i = 0; i < numMovers && i < MAX_MOVERGROUP_COUNT; i++) list[i] = movers[i];
    return numMovers;
  }

  // MCX.EXE 2.99.7.2601 @ 0x00668b60 ?triggerAlarm@MoverGroup@@QAEXJK@Z (MoverGroup::triggerAlarm)
  void triggerAlarm(int32_t alarm, uint32_t cause);
  // MCX.EXE 2.99.7.2601 @ 0x00668c00 ?handleMateFiredWeapon@MoverGroup@@QAEXK@Z (MoverGroup::handleMateFiredWeapon)
  void handleMateFiredWeapon(uint32_t cause) { triggerAlarm(0xd, cause); }
  // MCX.EXE 2.99.7.2601 @ 0x00668bd0 ?handleMateDestroyed@MoverGroup@@QAEJK@Z (MoverGroup::handleMateDestroyed)
  int32_t handleMateDestroyed(uint32_t cause) {
    triggerAlarm(3, cause);
    return 0;
  }
  // MCX.EXE 2.99.7.2601 @ 0x00668bf0 ?handleMateEjected@MoverGroup@@QAEJK@Z (MoverGroup::handleMateEjected)
  int32_t handleMateEjected(uint32_t) { return 0; }

  // MCX.EXE 2.99.7.2601 @ 0x006677f0 ?isMember@MoverGroup@@UAEHPAVMover@@@Z (MoverGroup::isMember)
  int32_t isMember(GameObject* mover);
  // MCX.EXE 2.99.7.2601 @ 0x006678c0 ?selectPoint@MoverGroup@@QAEPAVMover@@H@Z (MoverGroup::selectPoint)
  GameObject* selectPoint(int32_t skipPoint);
  // MCX.EXE 2.99.7.2601 @ 0x00667960 ?getPointPilot@MoverGroup@@QAEPAVMechWarrior@@XZ (MoverGroup::getPointPilot)
  MechWarrior* getPointPilot();
  // MCX.EXE 2.99.7.2601 @ 0x00667980 ?statusCount@MoverGroup@@QAEXPAJ@Z (MoverGroup::statusCount)
  void statusCount(int32_t* counts);
  // MCX.EXE 2.99.7.2601 @ 0x006d3ff0 ?getMover@MoverGroup@@QAEPAVMover@@J@Z (MoverGroup::getMover)
  GameObject* getMover(int32_t index) { return movers[index]; }
  // MCX.EXE 2.99.7.2601 @ 0x00667f10 ?calcJumpGoals@MoverGroup@@QAEJVvector_3d@@PAV2@PAVGameObject@@@Z (MoverGroup::calcJumpGoals)
  int32_t calcJumpGoals(vector_3d goal, vector_3d* goals, GameObject* ignore);
  // +0x34 MCX.EXE 2.99.7.2601 @ 0x00667f40 ?handleTacticalOrder@MoverGroup@@UAEJVTacticalOrder@@JPAVvector_3d@@H@Z (MoverGroup::handleTacticalOrder)
  // The order handed to each awake member (by its place in the lance's delays, +0x18c); priority is an alarm's.
  int32_t handleTacticalOrder(TacticalOrder order, int32_t priority, vector_3d* goals, int32_t pack);
  // MCX.EXE 2.99.7.2601 @ 0x006686f0 ?orderMoveToPoint@MoverGroup@@QAEJHJVvector_3d@@K@Z (MoverGroup::orderMoveToPoint)
  int32_t orderMoveToPoint(int32_t now, int32_t origin, vector_3d goal, uint32_t flags);
  // MCX.EXE 2.99.7.2601 @ 0x00668770 ?orderMoveToObject@MoverGroup@@QAEJHJPAVGameObject@@K@Z (MoverGroup::orderMoveToObject)
  int32_t orderMoveToObject(int32_t now, int32_t origin, GameObject* object, uint32_t flags);
  // MCX.EXE 2.99.7.2601 @ 0x006687f0 ?orderTraversePath@MoverGroup@@QAEJJPAU_WayPath@@K@Z (MoverGroup::orderTraversePath)
  int32_t orderTraversePath(int32_t origin, _WayPath* way, uint32_t flags);
  // MCX.EXE 2.99.7.2601 @ 0x00668870 ?orderPatrolPath@MoverGroup@@QAEJJPAU_WayPath@@@Z (MoverGroup::orderPatrolPath)
  int32_t orderPatrolPath(int32_t origin, _WayPath* way);
  // MCX.EXE 2.99.7.2601 @ 0x006688f0 ?orderPowerDown@MoverGroup@@QAEJJ@Z (MoverGroup::orderPowerDown)
  int32_t orderPowerDown(int32_t origin);
  // MCX.EXE 2.99.7.2601 @ 0x00668960 ?orderPowerUp@MoverGroup@@QAEJJ@Z (MoverGroup::orderPowerUp)
  int32_t orderPowerUp(int32_t origin);
  // MCX.EXE 2.99.7.2601 @ 0x006689d0 ?orderAttackObject@MoverGroup@@QAEJJPAVGameObject@@JJJJK@Z (MoverGroup::orderAttackObject)
  int32_t orderAttackObject(int32_t origin, GameObject* target, int32_t type, int32_t method, int32_t range,
                            int32_t word, uint32_t flags);
  // MCX.EXE 2.99.7.2601 @ 0x00668a70 ?orderWithdraw@MoverGroup@@QAEJJVvector_3d@@@Z (MoverGroup::orderWithdraw)
  int32_t orderWithdraw(int32_t origin, vector_3d goal);
  // MCX.EXE 2.99.7.2601 @ 0x00668af0 ?orderEject@MoverGroup@@QAEJJ@Z (MoverGroup::orderEject)
  int32_t orderEject(int32_t origin);
  // MCX.EXE 2.99.7.2601 @ 0x00668ba0 ?handleMateCrippled@MoverGroup@@QAEJK@Z (MoverGroup::handleMateCrippled)
  int32_t handleMateCrippled(uint32_t cause) {
    triggerAlarm(4, cause);
    return 0;
  }
  // MCX.EXE 2.99.7.2601 @ 0x00668bc0 ?handleMateDisabled@MoverGroup@@QAEJK@Z (MoverGroup::handleMateDisabled)
  int32_t handleMateDisabled(uint32_t) { return 0; }

  int32_t add(GameObject* mover) { return groupHooks.add ? groupHooks.add(this, mover) : 0; }
  int32_t remove(GameObject* mover) { return groupHooks.remove ? groupHooks.remove(this, mover) : 0; }
  void disband() {
    if (groupHooks.disband) groupHooks.disband(this);
  }
  void setPoint(GameObject* mover) {
    if (groupHooks.setPoint) groupHooks.setPoint(this, mover);
  }
  void addToGUI(int32_t arg) {
    if (groupHooks.addToGUI) groupHooks.addToGUI(this, arg);
  }
};
