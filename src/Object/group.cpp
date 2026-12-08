// object\group: a group of movers (the original's L:\mcx\Object\group.cpp; only its memory so far). docs/teams.md.
#include "Object/group.h"
#include "Object/gameobj.h"
#include "Object/mover.h"
#include "Object/warrior.h"
#include "Object/Sortlist.h"
#include "Object/objque.h"
#include "ai/move.h"
#include "gui/events.h"
#include "network/multplyr.h"

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Lib/cvmath.h"
#include "crt/x87cmp.h"

#include <cstdio>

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

namespace {
// tileMulMAPCELL_DIM's place for a tile: the word before the table (0x00807be0, the first read past OverlayWeightTable
// in .bss) is zero, and so is one past either end of it (FIX (A): the original reads what is there).
int32_t tileMul(int32_t tile) { return tile >= 0 && tile < MAX_MAP_TILES ? tileMulMAPCELL_DIM[tile] : 0; }

// 0x0078fa50 (0xa2 bytes): the steps of the spiral out from a cell, a row and a column step each.
const int8_t CellSpiralIncrement[0xa2] = {
    -1, 0, 0, 1, 1, 0, 1, 0, 0, -1, 0, -1, -1, 0, -1, 0, -1, 0, 0, 1, 0, 1, 0, 1, 1, 0, 1, 0,
    1, 0, 1, 0, 0, -1, 0, -1, 0, -1, 0, -1, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, 0, 1, 0, 1, 0, 1,
    0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1,
    -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1,
    1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1,
    0, -1, 0, -1, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, -1, 0, 0, 0};
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00667a60 ?CalcJumpGoals@@YAJVvector_3d@@JPAV1@PAVGameObject@@@Z (CalcJumpGoals)
// The nine tiles about goal's as 81 cells: -1 a free cell, -2 not (off the map, blocked, a bridge's sides or
// all of it, a mech's cell). Each of the count movers takes the free cell nearest goal on the spiral. FIX (A):
// docs/fixes.md (CalcJumpGoals).
int32_t CalcJumpGoals(vector_3d goal, int32_t count, vector_3d* goals, GameObject* ignore) {
  int32_t grid[9][9];
  int32_t jumpCount = 0;
  int32_t tileRow = 0, tileCol = 0, cellRow = 0, cellCol = 0;
  if (GameMap == nullptr) {  // FIX (A): no map, no cell to jump to
    for (int32_t k = 0; k < count && goals != nullptr; ++k) goals[k].x = goals[k].y = goals[k].z = -99999.0f;
    return 0;
  }
  GameMap->worldToMapPos(goal, tileRow, tileCol, cellRow, cellCol);  // 0x667aa1
  const int32_t cellsRow = cellRow + tileMul(tileRow);  // 0x667ab2
  const int32_t cellsCol = cellCol + tileMul(tileCol);  // 0x667ac9
  const int32_t originRow = tileMul(tileRow - 1);                  // 0x667ad5
  const int32_t originCol = tileMul(tileCol - 1);                  // 0x667ae4
  for (int32_t tr = 0; tr < 3; ++tr) {
    for (int32_t tc = 0; tc < 3; ++tc) {
      const int32_t row = tileRow - 1 + tr, col = tileCol - 1 + tc;
      if (row <= -1 || row >= GameMap->height || col <= -1 || col >= GameMap->width) {  // 0x667b23
        for (int32_t r = 0; r < 3; ++r)
          for (int32_t c = 0; c < 3; ++c) grid[tr * 3 + r][tc * 3 + c] = -2;  // 0x667cd1
        continue;
      }
      Assert(row < GameMap->height && col < GameMap->width, 0, " Map Tile out of bounds ", nullptr);  // 0x667b6a
      const MapTile tile = GameMap->cellAt(row, col);
      for (int32_t r = 0; r < 3; ++r)
        for (int32_t c = 0; c < 3; ++c) {
          const uint32_t bit = uint32_t(2 * (r * 3 + c));  // 0x667b95
          grid[tr * 3 + r][tc * 3 + c] = ((0x4000u << bit) & tile.word0) >> (bit + 14) != 0 ? -1 : -2;
        }
      const uint32_t overlay = tile.word1 & 0x7f;
      if (overlay >= 76 || OverlayIsBridge[overlay] == 0) continue;  // 0x667bdc. FIX (A): an overlay past the table
      int32_t (*block)[9] = &grid[tr * 3];
      const int32_t at = tc * 3;
      switch (overlay) {  // 0x667bea
        case 0x25:
        case 0x37:
          for (int32_t r = 0; r < 3; ++r) block[r][at] = block[r][at + 2] = -2;  // 0x667c05
          break;
        case 0x26:
        case 0x28:
        case 0x38:
        case 0x3a:
          for (int32_t r = 0; r < 3; ++r)
            for (int32_t c = 0; c < 3; ++c) block[r][at + c] = -2;  // 0x667c80
          break;
        case 0x27:
        case 0x39:
          for (int32_t c = 0; c < 3; ++c) block[0][at + c] = block[2][at + c] = -2;  // 0x667c44
          break;
        default:
          break;
      }
    }
  }
  for (ObjectQueueNode* list : {innerSphereMechList, clanMechList}) {  // 0x667d31, 0x667da4
    if (list == nullptr) continue;  // FIX (A): no list
    for (BaseObject* o = list->head; o != nullptr; o = o->queueNext) {
      GameObject* const mech = static_cast<GameObject*>(o);
      if (mech->objectClass == 4 || mech == ignore || mech->isDisabled() != 0) continue;
      const _ObjectPosition* const at = mech->getObjPosition();  // vt +0x16c
      if (at == nullptr) continue;  // FIX (A): no position
      const int32_t r = at->mapCellRow - originRow, c = at->mapCellCol - originCol;  // +0x14, +0x18
      if (r >= 0 && r < 9 && c >= 0 && c < 9) grid[r][c] = -2;  // 0x667d88
    }
  }
  for (int32_t k = 0; k < count && goals != nullptr; ++k, ++goals) {  // 0x667e29. FIX (A): no goals
    int32_t r = cellsRow - originRow, c = cellsCol - originCol;  // 0x667e29
    int32_t step = 0;
    bool found = false;
    // FIX (A): a goal whose cell is not in the nine tiles (off the map): the original reads the stack past the cells
    for (; r >= 0 && r < 9 && c >= 0 && c < 9;) {
      if (grid[r][c] == -1) {  // 0x667e42
        found = true;
        break;
      }
      if (step == 0xa2) break;  // 0x667e4c
      bool inside = false;
      do {
        r += CellSpiralIncrement[step++];  // 0x667e54
        c += CellSpiralIncrement[step++];  // 0x667e5e
        inside = r >= 0 && r < 9 && c >= 0 && c < 9;  // 0x667e68
        if (inside || step == 0xa2) break;  // 0x667e7a
      } while (true);
      if (!inside) break;
    }
    if (!found) {
      goals->x = goals->y = goals->z = -99999.0f;  // 0x667eb3
      continue;
    }
    grid[r][c] = k;  // 0x667e8f
    mapCellToWorldPos(r + originRow, c + originCol, *goals);  // 0x667ea2
    ++jumpCount;  // 0x667ead
  }
  return jumpCount;
}

// MCX.EXE 2.99.7.2601 @ 0x00667f10 ?calcJumpGoals@MoverGroup@@QAEJVvector_3d@@PAV2@PAVGameObject@@@Z (MoverGroup::calcJumpGoals)
// FIX (A): docs/fixes.md (MoverGroup::handleTacticalOrder): no more goals than the group holds members.
int32_t MoverGroup::calcJumpGoals(vector_3d goal, vector_3d* goals, GameObject* ignore) {
  const int32_t members = numMovers < 0 ? 0 : numMovers < MAX_MOVERGROUP_COUNT ? numMovers : MAX_MOVERGROUP_COUNT;
  return CalcJumpGoals(goal, members, goals, ignore);  // 0x667f2d
}

namespace {
// 0x0078fa00 (10 of them): the angle and distance of each follower from the lance's goal, and where a count of 1 to 4
// followers starts in them (0x0078f9f0).
const float GroupMoveOffsets[10][2] = {{180.0f, 50.0f},  {-135.0f, 50.0f}, {135.0f, 50.0f},  {-135.0f, 50.0f}, {135.0f, 50.0f},
                                       {180.0f, 50.0f},  {-135.0f, 50.0f}, {135.0f, 50.0f},  {180.0f, 50.0f},  {180.0f, 75.0f}};
const int32_t GroupMoveStart[5] = {0x20, 0, 1, 3, 6};  // 0x0078f9ec
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00667f40 ?handleTacticalOrder@MoverGroup@@UAEJVTacticalOrder@@JPAVvector_3d@@H@Z (MoverGroup::handleTacticalOrder)
// FIX (A): docs/fixes.md (MoverGroup::handleTacticalOrder).
int32_t MoverGroup::handleTacticalOrder(TacticalOrder order, int32_t priority, vector_3d* goals, int32_t pack) {
  if (numMovers == 0) {  // 0x667f53
    order.destroy();
    return 0;
  }
  const int32_t members = numMovers < 0 ? 0 : numMovers < MAX_MOVERGROUP_COUNT ? numMovers : MAX_MOVERGROUP_COUNT;
  if (pack != 0) order.pack(nullptr, nullptr);  // 0x667f78
  int32_t sorted = 0, jumping = 0;
  const vector_3d goal = order.getWayPoint(0);  // 0x667f8b
  (void)getPoint();  // vt +0x24, 0x667fa5
  if (order.code == 0x10 && order.attackKind == 1) {  // 0x667fab, 0x667fb0
    order.code = 5;
    order.fieldec = 0;
    order.fieldd8 = 0;
    if (order.target != nullptr) order.setWayPoint(0, order.target->getPosition());  // vt +0x6c, 0x667fe1, 0x667ffd
  }
  if (order.code == 5) {  // 0x668005
    GameObject* const jumpTo = order.target;  // +0x11c
    order.code = 4;  // 0x66801f
    Assert(jumpTo != nullptr, 0, " JumpToObject is NULL ", nullptr);  // 0x668028
    if (jumpTo != nullptr) order.setWayPoint(0, jumpTo->getPosition());  // vt +0x6c, 0x668038, 0x668054
  }
  vector_3d jumpGoals[MAX_MOVERGROUP_COUNT];
  switch (order.code) {  // 0x66805c
    case 2:
    case 3:
      sorted = 1;  // 0x66807d
      if (SortList* const list = Mover::sortList) {  // 0x668077
        list->clear(0);  // 0x668093
        int32_t awake = 0;
        for (int32_t i = 0; i < members; ++i) {
          GameObject* const member = movers[i];
          if (member == nullptr || member->isDisabled() != 0) continue;  // vt +0xb8
          if (awake >= 0 && awake < list->maxSize) list->list[awake].id = i;  // 0x6680d5
          const float distance = member->distanceFrom(goal);  // vt +0xd8
          if (awake >= 0 && awake < list->maxSize) list->list[awake].value = distance;  // 0x6680f2
          ++awake;
        }
        list->sort(0);  // 0x66811e
        int32_t followers = awake - 1;
        if (followers > 4) followers = 4;  // 0x668126
        [[maybe_unused]] vector_3d followerGoals[4];
        for (int32_t k = 0; k < followers; ++k) {  // 0x668139
          const float* const offset = GroupMoveOffsets[GroupMoveStart[followers] + k];
          followerGoals[k] = relativePositionToPoint(goal, offset[0], offset[1], 2);  // 0x668169
        }
        int32_t delay = 1;
        for (int32_t k = 0; k < awake && k < list->maxSize; ++k) {  // 0x6681a8
          const int32_t id = list->list[k].id;
          if (id < 0 || id >= MAX_MOVERGROUP_COUNT || movers[id] == nullptr) continue;  // FIX (A): no such member
          Mover* const member = asMover(movers[id]);
          if (member == asMover(point)) {  // 0x6681bc
            member->field18c = 0;
          } else {
            member->field18c = delay++;  // 0x6681d2
          }
        }
      }
      break;
    case 4:
    case 5:
      jumping = 1;  // 0x6681f0
      if (goals == nullptr) {  // 0x6681f7
        calcJumpGoals(order.getWayPoint(0), jumpGoals, order.target);  // 0x66824f
      } else {
        for (int32_t i = 0; i < members; ++i) jumpGoals[i] = goals[i];  // 0x66820b
      }
      for (int32_t i = 0; i < members; ++i) {  // 0x668266
        if (movers[i] == nullptr) continue;  // FIX (A): no member
        asMover(movers[i])->field18c = x87BelowOrEqual(double(jumpGoals[i].x), -99000.0) ? -2 : 0;  // 0x668268
      }
      break;
    case 1:
    case 6: case 7: case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17:
    case 18: case 19: case 21: case 22: case 23: case 24:
      break;
    default: {
      char text[0x1fc];
      std::snprintf(text, sizeof text, "Unit::handleTacticalOrder->Bad TacOrder Code (%d)", order.code);  // 0x78fb14
      Assert(0, 1, text, nullptr);  // 0x66869c
      order.destroy();
      return 1;
    }
  }
  order.unitOrder = 1;  // 0x668299
  for (int32_t i = 0; i < members; ++i) {  // 0x6682bd
    GameObject* const member = movers[i];
    if (member == nullptr || member->isDisabled() != 0) continue;  // vt +0xb8
    Mover* const mover = asMover(member);
    const int32_t delay = mover->field18c;  // +0x18c
    if (delay != -2) {  // 0x6682df
      order.field124 = delay;  // 0x6682eb
      if (delay != -1) {
        if (sorted != 0) {
          order.setWayPoint(0, goal);  // 0x668333
        } else if (jumping != 0) {
          order.setWayPoint(0, jumpGoals[i]);  // 0x668333
        }
        order.field8 = float(double(mover->field18c) * double(DelayedOrderTime) + double(events.scenarioTime));  // 0x668338
      }
      MechWarrior* const pilot = member->getPilot();  // vt +0x110
      if (events.MPlayer != nullptr) {  // 0x66834d
        order.id = 0;
        if (pilot != nullptr) order.setId(pilot);  // 0x66836b. FIX (A): no pilot
      }
      if (pilot != nullptr) {  // FIX (A): no pilot
        switch (order.origin) {  // 0x668370
          case 0:
            if (pack != 0) {  // 0x6684da
              pilot->addQueuedTacOrder(order);  // 0x6685fe
              pilot->fieldd7c = 1;  // 0x668613
            } else {
              pilot->setPlayerTacOrder(order, 0);  // 0x66863e
            }
            break;
          case 1:
            pilot->setGeneralTacOrder(order);  // 0x6684ca
            break;
          case 2:
            pilot->setAlarmTacOrder(order, priority);  // 0x6683aa
            break;
          default:
            break;
        }
      }
    }
    mover->field18c = -1;  // 0x668643
  }
  order.destroy();
  return 0;
}
