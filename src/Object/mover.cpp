// object\mover: the base of every unit that moves (the original's L:\mcx\Object\Mover.cpp, its core). docs/movers.md.
#include "Object/mover.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>

#include "Appear/appear.h"
#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Object/contact.h"
#include "Object/control.h"
#include "Object/dyn.h"
#include "Object/group.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/Sortlist.h"
#include "Object/team.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "abl/ablgame.h"
#include "crt/acos.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "main.h"

MoverWorldHooks moverWorldHooks;

float FireArc[3] = {};                                                // 0x007dfea4 (bss: the mech files set them)
int32_t NumLocationCriticalSpaces[8] = {6, 12, 12, 12, 12, 12, 6, 6};  // 0x00790bdc
int32_t MechSalvageChance = 100;                                      // 0x00790e3c
WeaponFireChunk CurMoverWeaponFireChunk;                              // 0x007dfe38

int32_t Mover::numMovers = 0;         // 0x007e36f4
SortList* Mover::sortList = nullptr;  // 0x007e36f8

namespace {
// The frame's i and j turned 45 degrees about k, as the movers' facing math does (pi/4 in the original's double).
void turnEighth(vector_3d& i, vector_3d& j, double angle) {
  const float s = float(std::sin(angle));
  const float c = float(std::cos(angle));
  const vector_3d oldI = i;
  i = i * c + j * s;
  j = j * c - oldI * s;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0065b5d0 ?init@StatusChunk@@QAEXXZ (StatusChunk::init)
void StatusChunk::init() {
  field04 = 0;
  field08 = 0;
  field0c = 0;
  field10 = 0;
  field14 = 0;
  field18 = 0;
  field1a = -1;
  field1c = -1;
  field20 = 0;
  field24 = 0;
  field28 = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006858c0 ?init@Mover@@UAEXXZ (Mover::init)
// The base objects' fields written out (not their inits called), a network game's player name, then every field;
// the first mover makes the sort list. The order is the original's.
void Mover::init() {
  field08 = 0;
  position = {0.0f, 0.0f, 0.0f};
  queueNext = nullptr;
  partId = -1;
  objectType = nullptr;
  selected = 0;
  field2c = 0;
  field24 = 0;
  alignment = 0;
  status = 0;
  objectClass = 8;
  if (events.MPlayer != nullptr) {
    netPlayerName = reinterpret_cast<char*>(typeHeapMalloc(0x100));
    cLoadString(nullptr, 0xb9, netPlayerName, 0xfe);
  } else {
    netPlayerName = nullptr;
  }
  std::memset(field134, 0xff, sizeof field134);
  ecmItem = 0xff;
  field139 = 0xff;
  jammerItem = 0xff;
  selected = 0;
  statusChunk.init();
  ifaceName = nullptr;
  pilot = nullptr;
  inventory = nullptr;
  sensor = nullptr;
  ecm = nullptr;
  jammer = nullptr;
  curCV = 0;
  maxCV = 0;
  field100 = 0;
  body = nullptr;
  numBodyLocations = 0;
  armor = nullptr;
  numArmorLocations = 0;
  damageRateTally = 0.0f;
  damageRateCheckTime = 1.0f;
  field_f4 = 0.0f;
  status = 0;
  field170 = -1.0f;
  field174 = 0;
  field178 = 0;
  shutDownThisFrame = 0;
  startUpThisFrame = 0;
  disableThisFrame = 0;
  team = nullptr;
  group = nullptr;
  field18c = -1;
  field190 = -1;
  pilotCheckModifier = -1;
  field1a4 = 0;
  field19c = 0;
  field1a0 = 0;
  field1a8 = 0;
  field1ac = 0;
  field1b0 = -1.0f;
  field1b4 = 0;
  field1b8 = 0;
  field14c = -1.0f;
  appearance = nullptr;
  control = nullptr;
  dynamics = nullptr;
  field1d0 = 0;
  localMoverId = -1;
  netRosterIndex = -1;
  statusChunk.data = 0;
  moveChunk.init();
  numWeaponFireChunks[1] = 0;
  numWeaponFireChunks[0] = 0;
  numCriticalHitChunks[1] = 0;
  numCriticalHitChunks[0] = 0;
  numRadioChunks[1] = 0;
  numRadioChunks[0] = 0;
  field790 = 0;
  field794 = 1.0f;
  checkMapEdge = 0;
  field1c0 = 0xff;
  field7a0 = 0;
  field7a4 = 0;
  field7a8 = 0;
  field7c0 = -999.0f;
  field24 = 1;
  field1bc = 0;
  numMovers++;
  if (sortList == nullptr) {
    sortList = new (std::nothrow) SortList;  // the original's global new: the C library's malloc
    if (sortList == nullptr) Fatal(0, " Unable to create Mover::sortList", nullptr);
    sortList->init(0x64);
  }
  field7d0 = 1;
  field7d4 = 1;
  field7d8 = 1;
  field7dc = 1;
  ammoTypeTotals = nullptr;
  field7cc = 0;
  field7e0 = 1.5f;
  field7e4 = 0;
  overlayWeightClass = 0;
  timeToClearSelection = 0.0f;
  salvageRoll = -999;
  field89c = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006861e0 ?destroy@Mover@@UAEXXZ (Mover::destroy)
// Lets go of what init and the subclasses' inits took. The player name's block is freed but not cleared; of the
// inventory, only the non-weapon items' and the weapons' blocks. The last mover lets the sort list go.
void Mover::destroy() {
  if (netPlayerName != nullptr) typeHeapFree(netPlayerName);
  if (sensor != nullptr) {
    // FIX (A): no sensor manager (only in tests; the original calls through null).
    if (sensorSystemManager != nullptr) sensorSystemManager->freeSensor(sensor);
    sensor = nullptr;
  }
  // FIX (A): the ECMs and jammers an earlier setTeam left on a team's list name this mover after it is gone (the
  // original reads its freed block until the block is reused; the port's object is deleted). Taken off every list,
  // before the mover's own two (docs/movers.md).
  for (Team* t : TeamTable) {
    if (t == nullptr) continue;
    for (_SystemTracker* k = t->ecmList; k != nullptr;) {
      _SystemTracker* next = k->next;
      if (k->object == this && k != ecm) t->removeECM(k);
      k = next;
    }
    for (_SystemTracker* k = t->jammerList; k != nullptr;) {
      _SystemTracker* next = k->next;
      if (k->object == this && k != jammer) t->removeJammer(k);
      k = next;
    }
  }
  if (ecm != nullptr) {
    if (team != nullptr) team->removeECM(ecm);  // FIX (A): no team (the original reads its list through null)
    ecm = nullptr;
  }
  if (jammer != nullptr) {
    if (team != nullptr) team->removeJammer(jammer);  // FIX (A)
    jammer = nullptr;
  }
  if (ifaceName != nullptr) {
    systemHeapFree(ifaceName);
    ifaceName = nullptr;
  }
  if (body != nullptr) {
    for (int32_t i = 0; i < numBodyLocations; i++) {
      if (body[i].data != nullptr) {
        objectCache->free(body[i].data);
        body[i].data = nullptr;
      }
    }
    heapObjectDelete(objectCache, body);
    body = nullptr;
    numBodyLocations = 0;
  }
  if (armor != nullptr) {
    objectCache->free(armor);
    armor = nullptr;
    numArmorLocations = 0;
  }
  if (inventory != nullptr) {
    for (int32_t i = numOther; i < numOther + numWeapons; i++) {
      if (inventory[i].data != nullptr) {
        objectCache->free(inventory[i].data);
        inventory[i].data = nullptr;
      }
    }
    heapObjectDelete(objectCache, inventory);
    inventory = nullptr;
  }
  numAmmoTypes = 0;
  if (ammoTypeTotals != nullptr) {
    objectCache->free(ammoTypeTotals);
    ammoTypeTotals = nullptr;
  }
  if (potentialContact != nullptr) {
    // FIX (A) as BigGameObject::destroy: no contact manager.
    if (potentialContactManager != nullptr) potentialContactManager->remove(potentialContact);
    potentialContact = nullptr;
  }
  if (appearance != nullptr) {
    delete appearance;
    appearance = nullptr;
  }
  if (control != nullptr) {
    control->Control::destroy();
    delete control;
    control = nullptr;
  }
  if (dynamics != nullptr) {
    dynamics->Dynamics::destroy();
    delete dynamics;
    dynamics = nullptr;
  }
  numMovers--;
  if (numMovers == 0) {
    if (sortList != nullptr) {
      sortList->destroy();
      delete sortList;
    }
    sortList = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00685be0 ?setPartId@Mover@@UAEXJ@Z (Mover::setPartId)
// Also its place in the movers' roster (ids 0x200 to 0xfff).
void Mover::setPartId(int32_t id) {
  partId = id;
  // FIX (A): the original writes 0x007df6c0 + 4*id for any id; outside the roster that's another table's memory.
  if (id >= 0x200 && id < 0x1000) MoverRoster[id - 0x200] = this;
}

// MCX.EXE 2.99.7.2601 @ 0x00685c00 ?setPartId@Mover@@UAEXJJJ@Z (Mover::setPartId)
// A squad's group's mover: 0x200 + (squad * 32 + group) * 12 + mover, through the vtable.
void Mover::setPartId(int32_t squad, int32_t group, int32_t mover) {
  setPartId(mover + 0x200 + (squad * 0x20 + group) * 0xc);
}

// MCX.EXE 2.99.7.2601 @ 0x00685c30 ?setPosition@Mover@@UAEXAAVvector_3d@@@Z (Mover::setPosition)
// Kept inside the map's square (the caller's own vector is clamped); a mover that checks the map's edge and was
// clamped, or stands outside the diamond 1300 units in from the map's corners, has its type's handleDestruction
// called. docs/movers.md, "Where it stands".
void Mover::setPosition(const vector_3d& newPosition) {
  vector_3d& p = const_cast<vector_3d&>(newPosition);
  const double half = double(Terrain::metersMapSide) * 0.5;
  bool outside = false;
  if (p.x < -half) p.x = float(-half), outside = true;
  if (p.x > half) p.x = float(half), outside = true;
  if (p.y < -half) {
    p.y = float(-half), outside = true;
  } else if (p.y > half) {
    p.y = float(half), outside = true;
  }
  if (!outside) {
    const double lim = double(Terrain::verticesBlockSide * Terrain::blocksMapSide) *
                           double(Terrain::metersPerVertex) * double(0.5f) -
                       1300.0;
    const double diff = double(p.y) - double(p.x);
    const float sum = float(double(p.x) + double(p.y));
    const float negLim = float(-lim);
    outside = diff > lim || diff < negLim || sum > lim || sum < negLim;
  }
  if (outside && checkMapEdge != 0) {
    // FIX (A): no type to tell (the original reads its vtable through null).
    if (objectType != nullptr) objectType->handleDestruction(this, nullptr);
  }
  position = p;
  if (objPosition != nullptr) GameObjectMap->updateObject(this, 0);
}

// MCX.EXE 2.99.7.2601 @ 0x00685d80 ?setAwake@Mover@@UAEXH@Z (Mover::setAwake)
// Woken with a pilot while shut down (status 5): the pilot is ordered to power up.
void Mover::setAwake(int32_t awake) {
  flags &= ~1;
  if (awake == 0) return;
  flags |= 1;
  if (pilot != nullptr && int8_t(status) == 5 && moverWorldHooks.pilotOrderPowerUp)
    moverWorldHooks.pilotOrderPowerUp(pilot);
}

// MCX.EXE 2.99.7.2601 @ 0x00685dc0 ?relFacingDelta@Mover@@UAEMVvector_3d@@0@Z (Mover::relFacingDelta)
// How far apart two goals' relFacingTo angles are, in degrees; capped at 180 only when they're on opposite sides.
float Mover::relFacingDelta(vector_3d goalA, vector_3d goalB) {
  const float a = relFacingTo(goalA, -1);
  const float b = relFacingTo(goalB, -1);
  double d;
  if ((a < 0.0f) != (b < 0.0f)) {
    d = a < 0.0f ? double(b) - a : double(a) - b;
    if (d > 180.0) return 180.0f;
  } else {
    d = a > b ? double(a) - b : double(b) - a;
  }
  return float(d);
}

// MCX.EXE 2.99.7.2601 @ 0x00685e80 ?relFacingTo@Mover@@UAEMVvector_3d@@J@Z (Mover::relFacingTo)
// GameObject::relFacingTo from the mover's own frame: the angle from its facing (its frame's -j, turned 45 degrees)
// to the goal, in degrees, negative clockwise.
float Mover::relFacingTo(vector_3d goal, int32_t) {
  const float x0 = position.x, y0 = position.y;
  vector_3d i = frame.i, j = frame.j;
  turnEighth(i, j, 0.7853981633955001);
  const vector_3d fwd{-j.x, -j.y, -j.z};
  vector_3d d{goal.x - x0, goal.y - y0, 0.0f};
  const double length = std::sqrt(double(d.z) * d.z + double(d.y) * d.y + double(d.x) * d.x);
  if (length != 0.0) {
    d.x = float(d.x / length);
    d.y = float(d.y / length);
    d.z = float(d.z / length);
  }
  const double dot = double(d.z) * fwd.z + double(d.y) * fwd.y + double(d.x) * fwd.x;
  const float angle = float(crt_acos(dot) * 57.29578018188477);
  const float crossZ = float(double(d.y) * fwd.x - double(d.x) * fwd.y);
  return crossZ < 0.0f ? angle : -angle;
}

// MCX.EXE 2.99.7.2601 @ 0x0065ba10 ?relViewFacingTo@Mover@@UAEMVvector_3d@@@Z (Mover::relViewFacingTo)
// GameObject's (from the screen's up, not the mover's facing), called directly.
float Mover::relViewFacingTo(vector_3d goal) { return GameObject::relFacingTo(goal, -1); }

// MCX.EXE 2.99.7.2601 @ 0x00686040 ?getTerrainAngle@Mover@@UAEMXZ (Mover::getTerrainAngle)
// The ground's slope where it stands, in degrees.
float Mover::getTerrainAngle() { return float(crt_acos(double(positionNormal.z)) * 57.2957795132); }

// MCX.EXE 2.99.7.2601 @ 0x00686060 ?getVelocityTilt@Mover@@UAEMXZ (Mover::getVelocityTilt)
// The angle, in degrees, between its facing's axis (its frame's j turned 45 degrees) and the ground's normal.
float Mover::getVelocityTilt() {
  vector_3d i = frame.i, j = frame.j;
  turnEighth(i, j, 0.7853981633955001);
  const vector_3d& n = positionNormal;
  return float(crt_acos(double(j.z) * n.z + double(j.y) * n.y + double(j.x) * n.x) * 57.2957795132);
}

// MCX.EXE 2.99.7.2601 @ 0x006861b0 ?getFireArc@Mover@@UAEMXZ (Mover::getFireArc)
// By its class: a mech's, a vehicle's, an elemental's (FireArc), else 45 degrees.
float Mover::getFireArc() {
  switch (objectClass) {
    case 2:
      return FireArc[0];
    case 3:
      return FireArc[1];
    case 4:
      return FireArc[2];
    default:
      return 45.0f;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00686430 ?relativePosition@Mover@@UAE?AVvector_3d@@MMK@Z (Mover::relativePosition)
// GameObject's walk (docs/objects.md), from a far end placed by the angle in the world (flags bit 0) or, else,
// from the mover's facing turned by the angle in degrees plus 45. Its own precision: the reach is rounded to a
// float, the step isn't rounded before its halving. docs/movers.md, "relativePosition".
vector_3d Mover::relativePosition(float angle, float distance, uint32_t flags) {
  const float x0 = position.x, y0 = position.y;
  const float reach = float(-(double(worldUnitsPerMeter) * double(distance)));
  float endX, endY;
  if (flags & 1) {
    const float c = float(std::cos(double(angle)));
    endX = float(std::sin(double(angle)) * double(reach) + double(x0));
    endY = float(double(float(double(c) * reach)) + double(y0));
  } else {
    vector_3d i = frame.i, j = frame.j;
    turnEighth(i, j, (double(angle) + 45.0) * 0.0174532925199);
    endX = float(double(float(double(j.x) * reach)) + double(x0));
    endY = float(double(float(double(j.y) * reach)) + double(y0));
  }
  const uint32_t toward = flags & 2;
  vector_2d start, goal;  // walked from goal toward start
  if (toward) {
    start = {endX, endY}, goal = {x0, y0};
  } else {
    start = {x0, y0}, goal = {endX, endY};
  }
  const float dirX = float(double(start.x) - double(goal.x));
  float dirY = float(double(start.y) - double(goal.y));
  const float length = float(std::sqrt(double(dirY) * dirY + double(dirX) * dirX));
  double unitX = dirX;  // x's quotient stays on the x87 stack, unrounded
  if (length != 0.0f) {
    unitX = double(dirX) / length;
    dirY = float(double(dirY) / length);
  }
  const float step = float(double(Terrain::metersPerVertex) * double(0.33333334f) * 0.5);
  const float stepX = float(unitX * step);
  const float stepY = float(double(dirY) * step);
  if (std::sqrt(double(stepY) * stepY + double(stepX) * stepX) == 0.0) return {x0, y0, 0.0f};
  const float totalX = start.x - goal.x, totalY = start.y - goal.y;
  const float total = float(std::sqrt(double(totalY) * totalY + double(totalX) * totalX));
  vector_2d cur = goal, prev = goal;
  float walked = 0.0f;
  auto lineBit = [](vector_2d at) {
    int32_t tileRow, tileCol, cellRow, cellCol;
    GameMap->worldToMapPos({at.x, at.y, 0.0f}, tileRow, tileCol, cellRow, cellCol);
    return GameMap->cellAt(tileRow, tileCol).getCellPassable(cellRow, cellCol);
  };
  uint32_t set = lineBit(cur);
  while ((toward ? set != 0 : set == 0) && walked < total) {
    prev = cur;
    cur = {float(double(stepX) + cur.x), float(double(stepY) + cur.y)};
    const double dx = double(cur.x) - goal.x, dy = double(cur.y) - goal.y;
    walked = float(std::sqrt(dy * dy + dx * dx));
    set = lineBit(cur);
  }
  const vector_3d at{prev.x, prev.y, 0.0f};
  return {prev.x, prev.y, GameMap->getTerrainElevation(at)};
}

// MCX.EXE 2.99.7.2601 @ 0x00686940 ?lineOfFire@Mover@@UAEHPAVGameObject@@@Z (Mover::lineOfFire)
// From the mover's position to the target's, with the target's own cells cleared meanwhile. The target's map cell
// is found and never used.
int32_t Mover::lineOfFire(GameObject* target) {
  int32_t tileRow, tileCol, cellRow, cellCol;
  GameMap->worldToMapPos(target->getPosition(), tileRow, tileCol, cellRow, cellCol);
  target->clearLineOfFire();
  const int32_t clear = GameMap->lineOfFire(position, target->getPosition());
  target->restoreLineOfFire();
  return clear;
}

// MCX.EXE 2.99.7.2601 @ 0x006869e0 ?lineOfFire@Mover@@UAEHVvector_3d@@@Z (Mover::lineOfFire)
// To a point (its map cell found and never used, as above).
int32_t Mover::lineOfFire(vector_3d target) {
  int32_t tileRow, tileCol, cellRow, cellCol;
  GameMap->worldToMapPos(target, tileRow, tileCol, cellRow, cellCol);
  return GameMap->lineOfFire(position, target);
}

// MCX.EXE 2.99.7.2601 @ 0x00686a50 ?lineOfSensor@Mover@@UAEXPAVGameObject@@AAJ1@Z (Mover::lineOfSensor)
// From 10 meters above the mover to 10 meters above the target, both out of the way meanwhile (and in the way after,
// whatever they were before).
void Mover::lineOfSensor(GameObject* target, int32_t& terrainBlocks, int32_t& objectBlocks) {
  const vector_3d from{position.x, position.y, float(double(worldUnitsPerMeter) * 10.0 + position.z)};
  const vector_3d there = target->getPosition();
  const vector_3d to{there.x, there.y, float(double(worldUnitsPerMeter) * 10.0 + there.z)};
  setUseMe(0);
  target->setUseMe(0);
  GameMap->lineOfSensor(from, to, terrainBlocks, objectBlocks);
  setUseMe(1);
  target->setUseMe(1);
}

// MCX.EXE 2.99.7.2601 @ 0x0065b730 ?lineOfSight@Mover@@UAEHPAVGameObject@@@Z (Mover::lineOfSight)
// Whether its team sees the target's position.
int32_t Mover::lineOfSight(GameObject* target) {
  if (team == nullptr) return 0;  // FIX (A): no team (the original reads its alignment through null)
  return team->lineOfSight(target->getPosition());
}

// MCX.EXE 2.99.7.2601 @ 0x0065b770 ?lineOfSight@Mover@@UAEHVvector_3d@@@Z (Mover::lineOfSight)
int32_t Mover::lineOfSight(vector_3d target) {
  if (team == nullptr) return 0;  // FIX (A)
  return team->lineOfSight(target);
}

// MCX.EXE 2.99.7.2601 @ 0x0065b850 ?setAlignment@Mover@@UAEXJ@Z (Mover::setAlignment)
void Mover::setAlignment(int32_t newAlignment) {
  BigGameObject::setAlignment(newAlignment);
  // The pilot's side byte is the argument's (the same as the alignment just set).
  if (pilot != nullptr && moverWorldHooks.pilotSetByte)
    moverWorldHooks.pilotSetByte(pilot, 0x68, uint8_t(newAlignment));
}

// MCX.EXE 2.99.7.2601 @ 0x00687430 ?setTeam@Mover@@UAEJPAVTeam@@@Z (Mover::setTeam)
// Takes the team's side, its sensor joins the team, and the ECM and jammer it carries are the team's again.
int32_t Mover::setTeam(Team* newTeam) {
  team = newTeam;
  // FIX (A): no team (the original reads its alignment through null).
  if (newTeam != nullptr) setAlignment(newTeam->alignment);
  if (sensor != nullptr) {
    sensor->setTeam(team);
    sensor->scanFrequency = ContactUpdateFrequency;
  }
  if (team != nullptr) {
    if (ecmItem != 0xff) ecm = team->addECM(this, inventory[ecmItem].masterId);
    if (jammerItem != 0xff) jammer = team->addJammer(this, inventory[jammerItem].masterId);
  }
  if (pilot != nullptr && moverWorldHooks.pilotSetTeam) moverWorldHooks.pilotSetTeam(pilot, newTeam);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006874f0 ?setGroup@Mover@@UAEJPAVMoverGroup@@@Z (Mover::setGroup)
// Joining a group clears its pilot's current tactical order.
int32_t Mover::setGroup(MoverGroup* newGroup) {
  group = newGroup;
  if (newGroup != nullptr && pilot != nullptr) {
    if (moverWorldHooks.pilotClearCurTacOrder) moverWorldHooks.pilotClearCurTacOrder(pilot);
    if (moverWorldHooks.pilotSetByte) moverWorldHooks.pilotSetByte(pilot, 0x1e3c, 0);
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00687530 ?setPilot@Mover@@UAEXPAVMechWarrior@@@Z (Mover::setPilot)
// The sensor's range is set again (to its own), and the pilot takes the mover's side and the mover.
void Mover::setPilot(MechWarrior* newPilot) {
  pilot = newPilot;
  if (sensor != nullptr) sensor->setRange(sensor->range);
  // FIX (A): no pilot (the original writes its +0x68 through null).
  if (newPilot == nullptr) return;
  if (moverWorldHooks.pilotSetByte) moverWorldHooks.pilotSetByte(newPilot, 0x68, uint8_t(alignment));
  if (moverWorldHooks.pilotSetVehicle) moverWorldHooks.pilotSetVehicle(newPilot, this);
}

// MCX.EXE 2.99.7.2601 @ 0x00687570 ?setCommanderId@Mover@@UAEXJ@Z (Mover::setCommanderId)
void Mover::setCommanderId(int32_t id) { commanderId = int8_t(id); }

// MCX.EXE 2.99.7.2601 @ 0x00687580 ?getPoint@Mover@@QAEPAV1@XZ (Mover::getPoint)
// Its group's point (the mover leading it), none without a group.
GameObject* Mover::getPoint() {
  if (group == nullptr) return nullptr;
  return group->getPoint();
}

// MCX.EXE 2.99.7.2601 @ 0x0068cc30 ?disable@Mover@@UAEXK@Z (Mover::disable)
// Out of the fight (status 1): the pilot hears of it, the side's "destroyed" cue is set, and a single-player
// enemy mech rolls once (MechSalvageChance) whether it's left whole for salvage; one that isn't has every body
// location destroyed (status 2). docs/movers.md, "Disabled".
void Mover::disable(int32_t cause) {
  if (isDisabled()) return;
  if (pilot != nullptr && moverWorldHooks.pilotHandleAlarm) moverWorldHooks.pilotHandleAlarm(pilot, 6, cause);
  status = 1;
  disableThisFrame = 1;
  // FIX (A): no home team (the original reads its id through null): every mover counts as an enemy.
  if (homeTeam != nullptr && alignment == homeTeam->alignment) {
    friendlyDestroyed = 1;
  } else {
    if (events.MPlayer == nullptr && objectClass == 2) {
      if (salvageRoll == -999) salvageRoll = RollDice(MechSalvageChance);
      if (cause == 3 || cause == 2) {
        if (salvageRoll == 0 && events.CantBlowSalvage == 0) {
          for (int32_t i = 0; i < numBodyLocations; i++) destroyBodyLocation(i);
          status = 2;
        } else if (ablGameHooks.addSalvage) {
          ablGameHooks.addSalvage(this);
        }
      } else if (events.CantBlowSalvage == 0 && salvageRoll == 0) {
        for (int32_t i = 0; i < numBodyLocations; i++) destroyBodyLocation(i);
        status = 2;
        if (ablGameHooks.removeSalvage) ablGameHooks.removeSalvage(this, 1);
      }
    }
    enemyDestroyed = 1;
  }
  if (sensor != nullptr) sensor->disable();
}

// MCX.EXE 2.99.7.2601 @ 0x0068cd80 ?shutDown@Mover@@UAEXXZ (Mover::shutDown)
void Mover::shutDown() {
  if (isDisabled() || status == 5 || status == 4) return;
  status = 4;
  shutDownThisFrame = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0068cdb0 ?startUp@Mover@@UAEXXZ (Mover::startUp)
void Mover::startUp() {
  if (isDisabled() || status == 3 || status == 0) return;
  status = 3;
  startUpThisFrame = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0068cde0 ?isWithdrawing@Mover@@UAEHXZ (Mover::isWithdrawing)
// Its pilot's current order is 0x13 (withdraw).
int32_t Mover::isWithdrawing() {
  // FIX (A): no pilot (the original reads its +0x964 through null).
  if (pilot == nullptr || !moverWorldHooks.pilotField) return 0;
  return moverWorldHooks.pilotField(pilot, 0x964) == 0x13;
}

// MCX.EXE 2.99.7.2601 @ 0x0068ce00 ?getGroupId@Mover@@UAEJXZ (Mover::getGroupId)
int32_t Mover::getGroupId() {
  if (group == nullptr) return -1;
  return group->getId();
}

// MCX.EXE 2.99.7.2601 @ 0x0068ce20 ?getVitalInfo@Mover@@UAEJPAX@Z (Mover::getVitalInfo)
// The size of its vital-information record: BigGameObject's, its names, 28 bytes for each inventory item and
// nine more, and 8 for each critical space of a mech's eight locations. Nothing is written (BigGameObject's).
int32_t Mover::getVitalInfo(void* info) {
  int32_t size = BigGameObject::getVitalInfo(nullptr);
  // FIX (A): no interface name (the original's strlen reads through null).
  size += int32_t(std::strlen(name)) + (ifaceName != nullptr ? int32_t(std::strlen(ifaceName)) : 0);
  size += 4 * 7 * (numAmmos + numWeapons + numOther + 9);
  for (int32_t spaces : NumLocationCriticalSpaces) size += 8 * spaces;
  if (info != nullptr) BigGameObject::getVitalInfo(info);
  return size;
}

// MCX.EXE 2.99.7.2601 @ 0x0068ceb0 ?setSelected@Mover@@UAEXJ@Z (Mover::setSelected)
// Unselecting a mover another machine runs (localMoverId negative) only starts a one-second timer; it stays
// selected. docs/movers.md, "Quirks".
void Mover::setSelected(int32_t set) {
  if (set == 0 && localMoverId < 0) {
    timeToClearSelection = float(double(events.scenarioTime) + 1.0);
    return;
  }
  selected = set;
  timeToClearSelection = 0.0f;
}

// MCX.EXE 2.99.7.2601 @ 0x0065b940 ?getAmmoType@Mover@@UAEJJ@Z (Mover::getAmmoType)
int32_t Mover::getAmmoType(int32_t ammoIndex) {
  // FIX (A): an index outside the table (the original reads past its block).
  if (ammoTypeTotals == nullptr || ammoIndex < 0 || ammoIndex >= numAmmoTypes) return 0;
  return ammoTypeTotals[ammoIndex * 3];
}

// MCX.EXE 2.99.7.2601 @ 0x0065b960 ?getAmmoTypeTotal@Mover@@UAEJJ@Z (Mover::getAmmoTypeTotal)
int32_t Mover::getAmmoTypeTotal(int32_t ammoIndex) {
  // FIX (A): as getAmmoType.
  if (ammoTypeTotals == nullptr || ammoIndex < 0 || ammoIndex >= numAmmoTypes) return 0;
  return ammoTypeTotals[ammoIndex * 3 + 1];
}

// MCX.EXE 2.99.7.2601 @ 0x0065b980 ?getAmmoTypeStart@Mover@@UAEJJ@Z (Mover::getAmmoTypeStart)
int32_t Mover::getAmmoTypeStart(int32_t ammoIndex) {
  // FIX (A): as getAmmoType.
  if (ammoTypeTotals == nullptr || ammoIndex < 0 || ammoIndex >= numAmmoTypes) return 0;
  return ammoTypeTotals[ammoIndex * 3 + 2];
}

// MCX.EXE 2.99.7.2601 @ 0x0065ba70 ?getJumpRange@Mover@@UAEMPAJ0@Z (Mover::getJumpRange)
// A mover that can't jump: 8 offsets, no cost, no range.
float Mover::getJumpRange(int32_t* numOffsets, int32_t* jumpCost) {
  if (numOffsets != nullptr) *numOffsets = 8;
  if (jumpCost != nullptr) *jumpCost = 0;
  return 0.0f;
}

// MCX.EXE 2.99.7.2601 @ 0x0066dee0 ?setLastValidPosition@Mover@@QAEXVvector_3d@@@Z (Mover::setLastValidPosition)
void Mover::setLastValidPosition(vector_3d newPosition) { lastValidPosition = newPosition; }

// MCX.EXE 2.99.7.2601 @ 0x00684880 ?getMoverFromPartId@@YAPAVMover@@J@Z (getMoverFromPartId)
// The roster's mover for ids 1 to 0xfff.
Mover* getMoverFromPartId(int32_t partId) {
  if (partId <= 0 || partId > 0xfff) return nullptr;
  // FIX (A): ids 1 to 0x1ff read the 0x7fc bytes before the roster in the original (another table's).
  if (partId < 0x200) return nullptr;
  return static_cast<Mover*>(MoverRoster[partId - 0x200]);
}
