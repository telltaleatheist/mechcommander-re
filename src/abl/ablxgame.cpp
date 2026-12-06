// abl\Ablxstd, continued: the built-ins that reach the game's objects (the original's L:\mcx\abl\Ablxstd.cpp,
// its execHb functions). MC1-54 ports the object queries and the mission's own built-ins; the units' properties
// (MC1-66) and the pilots (MC1-67) follow. Each runs through ablGameRoutines by its key. Calls into classes not
// ported yet go through ablGameHooks (abl/ablgame.h). docs/abl.md, "The game's built-ins".
#include "abl/ablgame.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <vector>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Object/artlry.h"
#include "Object/bldng.h"
#include "Object/bridge.h"
#include "Object/cmponent.h"
#include "Object/comndr.h"
#include "Object/contact.h"
#include "Object/gameobj.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/gate.h"
#include "Object/tbldng.h"
#include "Object/team.h"
#include "Object/terrobj.h"
#include "Object/train.h"
#include "Object/turret.h"
#include "Object/warrior.h"
#include "Object/wchunk.h"
#include "Sound/radio.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "crt/ftol.h"
#include "crt/x87.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "mission/scenario.h"
#include "main.h"
#include "sprite/actor.h"
#include "sprite/bactor.h"

AblGameHooks ablGameHooks;
GameObject* moverList[kMoverListSize] = {};                        // 0x007d82b8
float WeaponRange[3] = {250.0f, 500.0f, 1000.0f};                   // 0x00791888
CreatedPartRoster createdPartRoster[kCreatedPartRosterSize] = {};   // 0x00808ca8
int32_t currentCreatorPart = 0;                                     // 0x00809438
int32_t CurAlarm = 0;                                               // 0x007d86b8

namespace {
AblGameHooks& hooks = ablGameHooks;

float bitsToFloat(int32_t w) {
  float f;
  memcpy(&f, &w, 4);
  return f;
}
AblAddr oneArgument() {
  getCodeToken();
  getCodeToken();
  return execExpression();
}
// The next argument's value on the stack: "," expression.
void nextArgument() {
  getCodeToken();
  execExpression();
}
// The address of the variable passed by reference next.
AblAddr refArgument() {
  getCodeToken();
  baseType(execVariable(getCodeSymTableNodePtr(), USE_REFPARAM));
  return static_cast<AblAddr>(ablGet32(tos));
}
// A double stored as a float as the x87's fstp does it: rounded to nearest, infinity past the float range (a
// C++ cast leaves that undefined).
float storeFloat(double v) {
  if (v > FLT_MAX || v < -FLT_MAX) {
    float f = std::fabs(v) >= 0x1.ffffffp+127 ? INFINITY : FLT_MAX;
    return v < 0 ? -f : f;
  }
  return static_cast<float>(v);
}
// A float copied through the x87 (fld then fstp): a signaling NaN comes out quiet.
float x87Copy(float v) {
  uint32_t u;
  memcpy(&u, &v, 4);
  if ((u & 0x7f800000u) == 0x7f800000u && (u & 0x7fffffu) != 0) u |= 0x400000u;
  memcpy(&v, &u, 4);
  return v;
}

bool isUnit(int32_t id) { return id >= 1 && id <= 0x1ff; }
GameObject* asGameObject(BaseObject* object) { return static_cast<GameObject*>(object); }
GameObject* findPart(int32_t partId) { return asGameObject(objectList->findObjectFromPart(partId)); }
GameObject* currentObject() { return asGameObject(static_cast<BaseObject*>(CurObject)); }
// A part id, or -1 for the object the script has selected.
GameObject* objectOrCurrent(int32_t partId) { return partId == -1 ? currentObject() : findPart(partId); }

int32_t groupMovers(int32_t commander, int32_t group) {
  return hooks.groupMovers ? hooks.groupMovers(commander, group, moverList) : 0;
}
// A team's movers (Team::getRoster, its vtable +0xc: the call the original makes with &moverList) put in moverList:
// how many. FIX (A): no team made: none; no more than moverList holds (the original writes the whole roster).
int32_t teamRoster(Team* team) {
  if (team == nullptr) return 0;
  std::vector<GameObject*> all(team->rosterSize > 0 ? static_cast<size_t>(team->rosterSize) : 0);
  int32_t n = team->getRoster(all.data());
  if (n > kMoverListSize) n = kMoverListSize;
  for (int32_t i = 0; i < n; i++) moverList[i] = all[static_cast<size_t>(i)];
  return n;
}
// The enemies a team has in contact: its +0x410 (execHbGetEnemyCount, 0x0062fe10), the count of its sight list.
// FIX (A): no team: 0 (the original reads the field through address 0).
int32_t teamEnemyCount(Team* team) { return team != nullptr ? team->lists.numLOSContacts : 0; }
// Team::scanBattlefield (its vtable +0x2c). FIX (A): no team: nothing.
void teamScanBattlefield(Team* team) {
  if (team != nullptr) team->scanBattlefield();
}
void activateMech(int32_t partId) {
  if (hooks.activateMech) hooks.activateMech(partId);
}

// A unit's movers (an id from 1 to 511) put in moverList: how many. 1 to 32 are the Inner Sphere commander's
// groups, 165 to 196 the Clans', 329 to 360 the allies'; 500, 501 and 502 the Inner Sphere's, the Clans' and the
// allies' teams. Written out in each built-in in the original, in this order.
int32_t unitMovers(int32_t id) {
  if (id < 0x21) return groupMovers(0, id - 1);
  if (id >= 0x149 && id < 0x169) return groupMovers(2, id - 0x149);
  if (id >= 0xa5 && id < 0xc5) return groupMovers(1, id - 0xa5);
  if (id == 0x1f4) return teamRoster(innerSphereTeam);
  if (id == 0x1f6) return alliedTeam ? teamRoster(alliedTeam) : 0;
  if (id == 0x1f5) return teamRoster(clanTeam);
  return 0;
}

// The flat distance from (x, y) to a position, in world units (the z difference is taken as 0).
double flatDistance(float x, float y, const vector_3d& p) {
  float dx = x87Result(storeFloat(double(x) - double(p.x)), x, p.x);
  float dy = x87Result(storeFloat(double(y) - double(p.y)), y, p.y);
  float dz = 0.0f;
  return std::sqrt(double(dz) * dz + double(dy) * dy + double(dx) * dx);
}

// Each mover's part id into an array of integers. FIX (A): only what lands in ABL's memory; the original writes
// as many as the unit has, past the array. docs/fixes.md.
void putPartIds(AblAddr array, int32_t count) {
  for (int32_t i = 0; i < count; i++) {
    AblAddr slot = array + static_cast<AblAddr>(i) * 4;
    if (ablIsMemory(slot, 4)) ablPut32(slot, moverList[i]->partId);
  }
}

// Takes an object out of the mission: the first of objectList's lists that has it removes and deletes it.
void removeObject(BaseObject* object) {
  for (ObjectQueueNode* list = objectList->head; list != nullptr; list = list->next)
    if (list->remove(object)) break;
}

// MCX.EXE 2.99.7.2601 @ 0x0062f8a0 ?execHbGetId@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetId)
// The selected object's part id; 0 with none.
AblAddr execHbGetId(AblAddr /*routineIdPtr*/) {
  pushInteger(0);
  if (CurObject) ablPut32(tos, currentObject()->partId);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062fc10 ?execHbSelectObject@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSelectObject)
// Selects an object by part id: the one selected before's id (0 for none), or -1 when there is no such object
// (the selection then stays).
AblAddr execHbSelectObject(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t partId = ablGet32(tos);
  int32_t previous = CurObject ? currentObject()->partId : 0;
  if (BaseObject* found = objectList->findObjectFromPart(partId)) {
    CurObject = found;
    ablPut32(tos, previous);
  } else {
    ablPut32(tos, -1);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062fe10 ?execHbGetEnemyCount@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetEnemyCount)
// The enemies a team has in contact (500 to 502), or a unit's team: a mover's own; a building's or turret's
// (classes 7, 16 and 27) by its side. -1 for anything else, a commander's group included.
AblAddr execHbGetEnemyCount(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, -1);
  if (isUnit(id)) {
    if (id == 0x1f4)
      ablPut32(tos, teamEnemyCount(innerSphereTeam));
    else if (id == 0x1f5)
      ablPut32(tos, teamEnemyCount(clanTeam));
    else if (id == 0x1f6 && alliedTeam)
      ablPut32(tos, teamEnemyCount(alliedTeam));
  } else if (GameObject* object = objectOrCurrent(id)) {
    int32_t cls = object->objectClass;
    if (cls == 2 || cls == 3 || cls == 4 || cls == 8) {
      ablPut32(tos, teamEnemyCount(object->getTeam()));
    } else if (cls == 7 || cls == 0x10 || cls == 0x1b) {
      int32_t side = object->getAlignment();
      if (side == -1)
        ablPut32(tos, teamEnemyCount(clanTeam));
      else if (side == 1)
        ablPut32(tos, teamEnemyCount(innerSphereTeam));
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630290 ?execHbSetPotentialContact@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetPotentialContact)
// setpotentialcontact(unit, level): each of a unit's movers, or one object, made a potential contact. Gives back
// the level.
AblAddr execHbSetPotentialContact(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  int32_t level = ablGet32(tos);
  if (isUnit(id)) {
    int32_t count = unitMovers(id);
    for (int32_t i = 0; i < count; i++) moverList[i]->setPotentialContact(level);
  } else if (GameObject* object = objectOrCurrent(id)) {
    object->setPotentialContact(level);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630c30 ?execHbGetObjectPosition@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetObjectPosition)
// getobjectposition(object, position): an object's position into the variable; a unit's is (0, 0, 0). Gives 0.
AblAddr execHbGetObjectPosition(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  AblAddr position = refArgument();
  pop();
  pushInteger(0);
  if (isUnit(id)) {
    ablPut32(position, 0);
    ablPut32(position + 4, 0);
    ablPut32(position + 8, 0);
  } else if (GameObject* object = objectOrCurrent(id)) {
    vector_3d p = object->getPosition();
    ablPutReal(position, x87Copy(p.x));
    ablPutReal(position + 4, p.y);
    ablPutReal(position + 8, p.z);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630e40 ?execHbGetUnitMates@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetUnitMates)
// getunitmates(unit, ids): the part ids of a unit's movers, or of a mover's group, into the array; how many (0
// for anything else). The unit's id stays on the stack under the result (docs/discoveries.md).
AblAddr execHbGetUnitMates(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  AblAddr ids = refArgument();
  ablPut32(tos, 0);
  if (isUnit(id)) {
    int32_t count = unitMovers(id);
    putPartIds(ids, count);
    ablPut32(tos, count);
  } else if (GameObject* object = objectOrCurrent(id)) {
    int32_t cls = object->objectClass;
    if (cls == 2 || cls == 3 || cls == 4 || cls == 8) {
      int32_t count = hooks.moverGroupMovers ? hooks.moverGroupMovers(object, moverList) : -1;
      if (count != -1) {
        putPartIds(ids, count);
        ablPut32(tos, count);
      }
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00631800 ?execHbObjectChangeSides@@YAXPAU_SymTableNode@@@Z (execHbObjectChangeSides)
// objectchangesides(object, side): a procedure (0). Movers can't change sides: a unit's id stops the game.
AblAddr execHbObjectChangeSides(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  int32_t side = ablGet32(tos);
  pop();
  if (isUnit(id)) {
    Fatal(0, " Cannot ABL:ObjectChangeSides for Mover Units ", nullptr);
    getCodeToken();
    return 0;
  }
  GameObject* object = findPart(id);
  if (object && object->getObjectType()) object->setAlignment(side);
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00631890 ?execHbDistanceToObject@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbDistanceToObject)
// distancetoobject(unit, object): meters, flat, from an object or the nearest of a unit's movers that exist and
// are awake; -1 with no such object. A unit with none of them gives about 1.0e38 (docs/discoveries.md).
AblAddr execHbDistanceToObject(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  int32_t targetId = ablGet32(tos);
  ablPutReal(tos, -1.0f);
  if (GameObject* target = objectOrCurrent(targetId)) {
    vector_3d p = target->getPosition();
    float x = p.x, y = p.y;
    if (isUnit(id)) {
      float nearest = bitsToFloat(0x7f7fc99e);  // 3.4e38 as a float: just under the 3.4e38 it is checked against
      int32_t count = unitMovers(id);
      for (int32_t i = 0; i < count; i++) {
        GameObject* mover = moverList[i];
        if (!mover->getExistsAndAwake()) continue;
        double distance = flatDistance(x, y, mover->getPosition());
        if (!(distance >= nearest)) nearest = storeFloat(distance);
      }
      if (!(double(nearest) >= 3.4e38)) ablPutReal(tos, storeFloat(double(metersPerWorldUnit) * nearest));
    } else if (GameObject* object = objectOrCurrent(id)) {
      ablPutReal(tos, storeFloat(flatDistance(x, y, object->getPosition()) * metersPerWorldUnit));
    }
  }
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00631b20 ?execHbDistanceToPosition@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbDistanceToPosition)
// distancetoposition(unit, position): as distancetoobject, from a position's x and y.
AblAddr execHbDistanceToPosition(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  AblAddr position = refArgument();
  pop();
  pushReal(-1.0f);
  float x = ablGetReal(position), y = ablGetReal(position + 4);
  if (isUnit(id)) {
    int32_t count = unitMovers(id);
    float nearest = bitsToFloat(0x7f7fc99e);
    for (int32_t i = 0; i < count; i++) {
      GameObject* mover = moverList[i];
      if (!mover->getExistsAndAwake()) continue;
      double distance = flatDistance(x, y, mover->getPosition());
      if (!(distance >= nearest)) nearest = storeFloat(distance);
    }
    if (!(double(nearest) >= 3.4e38)) ablPutReal(tos, storeFloat(double(metersPerWorldUnit) * nearest));
  } else if (GameObject* object = objectOrCurrent(id)) {
    ablPutReal(tos, storeFloat(flatDistance(x, y, object->getPosition()) * metersPerWorldUnit));
  }
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00631da0 ?execHbObjectSuicide@@YAXPAU_SymTableNode@@@Z (execHbObjectSuicide)
// objectsuicide(object): a procedure (0). An object, or each of a unit's movers, taken out of the mission and
// deleted.
AblAddr execHbObjectSuicide(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  if (isUnit(id)) {
    int32_t count = unitMovers(id);
    for (int32_t i = 0; i < count; i++) removeObject(moverList[i]);
  } else if (GameObject* object = findPart(id)) {
    removeObject(object);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00631f20 ?execHbObjectCreate@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjectCreate)
// objectcreate(part): a part the mission held back put into the world, once (the teams then look again). The
// part's id, or 0 when it isn't one or is made already.
AblAddr execHbObjectCreate(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t part = ablGet32(tos);
  ablPut32(tos, 0);
  // FIX (A): the count kept within the roster's 100 (the scenario's loader keeps it there). docs/fixes.md.
  int32_t count = currentCreatorPart < kCreatedPartRosterSize ? currentCreatorPart : kCreatedPartRosterSize;
  for (int32_t i = 0; i < count; i++) {
    if (createdPartRoster[i].part != part) continue;
    if (createdPartRoster[i].created == 0) {
      if (hooks.createScenarioObject) hooks.createScenarioObject(part);
      teamScanBattlefield(innerSphereTeam);
      if (alliedTeam) teamScanBattlefield(alliedTeam);
      ablPut32(tos, part);
    }
    break;
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00631fb0 ?execHbObjectExists@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjectExists)
// 1 for an object that is there or a unit with movers, else 0.
AblAddr execHbObjectExists(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, 0);
  if (isUnit(id)) {
    if (unitMovers(id) > 0) ablPut32(tos, 1);
  } else if (objectOrCurrent(id)) {
    ablPut32(tos, 1);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006320d0 ?execHbObjectStatus@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjectStatus)
// An object's status (0 fine, 1 disabled, 2 destroyed), -1 with no object. A unit: 1 when it is out of the
// fight (each mover disabled, destroyed, without a pilot or with its pilot gone), else 0; one with no movers is
// out too.
AblAddr execHbObjectStatus(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, -1);
  if (isUnit(id)) {
    int32_t count = unitMovers(id);
    for (int32_t i = 0; i < count; i++) {
      GameObject* mover = moverList[i];
      uint8_t status = static_cast<uint8_t>(mover->status);
      if (status == 2 || status == 1) continue;
      MechWarrior* pilot = mover->getPilot();
      if (pilot == nullptr) continue;
      if ((hooks.pilotStatus ? hooks.pilotStatus(pilot) : 0) != 2) {
        ablPut32(tos, 0);
        getCodeToken();
        return IntegerTypePtr;
      }
    }
    ablPut32(tos, 1);
  } else if (GameObject* object = objectOrCurrent(id)) {
    ablPut32(tos, static_cast<uint8_t>(object->status));
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632250 ?execHbObjectStatusCount@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjectStatusCount)
// objectstatuscount(unit, counts): one more in the array at each mover's status (an object's, for an object).
// Gives back no type (0).
AblAddr execHbObjectStatusCount(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  AblAddr counts = refArgument();
  pop();
  if (isUnit(id)) {
    int32_t commander = -1, group = 0;
    if (id < 0x21) {
      commander = 0, group = id - 1;
    } else if (id >= 0x149 && id < 0x169) {
      commander = 2, group = id - 0x149;
    } else if (id >= 0xa5 && id < 0xc5) {
      commander = 1, group = id - 0xa5;
    }
    if (commander != -1) {
      if (hooks.groupStatusCount) hooks.groupStatusCount(commander, group, counts);
    } else {
      Team* team = id == 0x1f4 ? innerSphereTeam : id == 0x1f6 ? alliedTeam : id == 0x1f5 ? clanTeam : nullptr;
      if (team) ablTeamStatusCount(team, counts);
    }
  } else if (GameObject* object = objectOrCurrent(id)) {
    // FIX (A): only a count in ABL's memory; the original adds one wherever the status points. docs/fixes.md.
    AblAddr slot = counts + 4u * static_cast<uint8_t>(object->status);
    if (ablIsMemory(slot, 4)) ablPut32(slot, static_cast<int32_t>(static_cast<uint32_t>(ablGet32(slot)) + 1u));
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006323d0 ?execHbObjectVisible@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjectVisible)
// objectvisible(unit, target): whether an object, or any mover of a unit's, can see the target. 0 with no target.
AblAddr execHbObjectVisible(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  GameObject* target = findPart(ablGet32(tos));
  ablPut32(tos, 0);
  if (target) {
    if (isUnit(id)) {
      for (BaseObject* o = objectList->findObjectInGroup(nullptr, id); o; o = objectList->findObjectInGroup(o, id)) {
        if (asGameObject(o)->lineOfSight(target)) {
          ablPut32(tos, 1);
          break;
        }
      }
    } else if (GameObject* object = findPart(id)) {
      ablPut32(tos, object->lineOfSight(target));
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006324c0 ?execHbObjectSide@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjectSide)
// An object's side; 0 with none or one without a type.
AblAddr execHbObjectSide(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  ablPut32(tos, object && object->getObjectType() ? object->getAlignment() : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632530 ?execHbObjectCommander@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjectCommander)
// An object's commander; -1 with none, or for a unit.
AblAddr execHbObjectCommander(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, -1);
  if (!isUnit(id))
    if (GameObject* object = objectOrCurrent(id)) ablPut32(tos, object->getCommanderId());
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006325a0 ?execHbObjectClass@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjectClass)
// An object's class; -1 with none.
AblAddr execHbObjectClass(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  ablPut32(tos, object ? object->objectClass : -1);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632600 ?execHbInArea@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbInArea)
// inarea(unit, position, radius, count): whether objects are within the radius of a position. An object: 1 when
// it exists, is awake, and is neither disabled nor destroyed (a count of 0 always gives 1). A unit, count -1:
// 1 when every mover not disabled that exists and is awake is inside, and there is a mover not disabled. Another
// count: 1 once that many movers that are in the fight are inside (so 0 never). A distance that is NaN counts as
// inside (docs/discoveries.md).
AblAddr execHbInArea(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  AblAddr positionAddr = refArgument();
  pop();
  nextArgument();
  float radius = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  int32_t wanted = ablGet32(tos);
  vector_3d position;
  position.x = ablGetReal(positionAddr);
  position.y = ablGetReal(positionAddr + 4);
  position.z = ablGetReal(positionAddr + 8);
  auto inFight = [](GameObject* o) { return o->getExists() && o->getAwake() && !o->isDisabled() && !o->isDestroyed(); };
  if (isUnit(id)) {
    int32_t count = unitMovers(id);
    if (wanted == -1) {
      ablPut32(tos, 1);
      int32_t notDisabled = 0;
      for (int32_t i = 0; i < count; i++) {
        GameObject* mover = moverList[i];
        if (mover->isDisabled()) continue;
        notDisabled++;
        if (!mover->getExists() || !mover->getAwake()) continue;
        if (mover->distanceFrom(position) > radius) {
          ablPut32(tos, 0);
          break;
        }
      }
      if (notDisabled == 0) ablPut32(tos, 0);
    } else {
      ablPut32(tos, 0);
      int32_t inside = 0;
      for (int32_t i = 0; i < count; i++) {
        GameObject* mover = moverList[i];
        if (!inFight(mover) || mover->distanceFrom(position) > radius) continue;
        if (++inside == wanted) {
          ablPut32(tos, 1);
          break;
        }
      }
    }
  } else {
    ablPut32(tos, 1);
    if (wanted != 0) {
      ablPut32(tos, 0);
      GameObject* object = objectOrCurrent(id);
      if (object && inFight(object) && !(object->distanceFrom(position) > radius)) ablPut32(tos, 1);
    }
  }
  getCodeToken();
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632960 ?execHbSetTimer@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetTimer)
// settimer(id, seconds): starts one of the mission's timers (7 to 14). Its id, or 0 for another.
AblAddr execHbSetTimer(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int16_t id = static_cast<int16_t>(ablGet32(tos));
  pop();
  nextArgument();
  if (id >= 7 && id <= 14) {
    int32_t milliseconds = crt_ftol(double(ablGetReal(tos)) * 1000.0);
    if (hooks.addTimer)
      hooks.addTimer(id, milliseconds);
    else
      application->AddTimer(application, id, milliseconds, 0x1406, 0, 0);
  } else {
    id = 0;
  }
  ablPut32(tos, id);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632a60 ?execHbEndTimer@@YAXPAU_SymTableNode@@@Z (execHbEndTimer)
// endtimer(id): a procedure (0). Stops one of the mission's timers (7 to 14).
AblAddr execHbEndTimer(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int16_t id = static_cast<int16_t>(ablGet32(tos));
  pop();
  if (id >= 7 && id <= 14) {
    if (hooks.removeTimer)
      hooks.removeTimer(id);
    else
      application->RemoveTimer(application, id);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00632aa0 ?execHbSetObjectiveTimer@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetObjectiveTimer)
// setobjectivetimer(objective, seconds): the scenario's answer.
AblAddr execHbSetObjectiveTimer(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t objective = ablGet32(tos);
  pop();
  nextArgument();
  float milliseconds = storeFloat(double(ablGetReal(tos)) * 1000.0);
  ablPut32(tos, hooks.setObjectiveTimer ? hooks.setObjectiveTimer(objective, milliseconds) : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632b10 ?execHbCheckObjectiveTimer@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbCheckObjectiveTimer)
AblAddr execHbCheckObjectiveTimer(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t objective = ablGet32(tos);
  ablPutReal(tos, hooks.checkObjectiveTimer ? hooks.checkObjectiveTimer(objective) : 0.0f);
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632b50 ?execHbSetObjectiveStatus@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetObjectiveStatus)
AblAddr execHbSetObjectiveStatus(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t objective = ablGet32(tos);
  pop();
  nextArgument();
  uint32_t status = static_cast<uint32_t>(ablGet32(tos));
  ablPut32(tos, hooks.setObjectiveStatus ? hooks.setObjectiveStatus(objective, status) : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632ba0 ?execHbCheckObjectiveStatus@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbCheckObjectiveStatus)
AblAddr execHbCheckObjectiveStatus(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t objective = ablGet32(tos);
  ablPut32(tos, static_cast<int32_t>(hooks.checkObjectiveStatus ? hooks.checkObjectiveStatus(objective) : 0));
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632be0 ?execHbSetObjectiveType@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetObjectiveType)
AblAddr execHbSetObjectiveType(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t objective = ablGet32(tos);
  pop();
  nextArgument();
  uint32_t type = static_cast<uint32_t>(ablGet32(tos));
  ablPut32(tos, hooks.setObjectiveType ? hooks.setObjectiveType(objective, type) : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632c30 ?execHbCheckObjectiveType@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbCheckObjectiveType)
AblAddr execHbCheckObjectiveType(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t objective = ablGet32(tos);
  ablPut32(tos, static_cast<int32_t>(hooks.checkObjectiveType ? hooks.checkObjectiveType(objective) : 0));
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632c70 ?execHbPlayDigitalMusic@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbPlayDigitalMusic)
// Each of these four plays only with a sound system, and gives 0.
AblAddr execHbPlayDigitalMusic(AblAddr /*routineIdPtr*/) {
  oneArgument();
  if (soundSystem) {
    int32_t tune = ablGet32(tos);
    if (hooks.playABLDigitalMusic)
      hooks.playABLDigitalMusic(tune);
    else
      soundSystem->playABLDigitalMusic(tune);
  }
  ablPut32(tos, 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632cb0 ?execHbStopMusic@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbStopMusic)
// The 0 goes over whatever is on top of the stack: nothing is pushed for it (docs/discoveries.md).
AblAddr execHbStopMusic(AblAddr /*routineIdPtr*/) {
  getCodeToken();
  if (soundSystem) {
    if (hooks.stopABLMusic)
      hooks.stopABLMusic();
    else
      soundSystem->stopABLMusic();
  }
  ablPut32(tos, 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632ce0 ?execHbPlaySoundEffect@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbPlaySoundEffect)
AblAddr execHbPlaySoundEffect(AblAddr /*routineIdPtr*/) {
  oneArgument();
  if (soundSystem) {
    int32_t effect = ablGet32(tos);
    if (hooks.playABLSFX)
      hooks.playABLSFX(effect);
    else
      soundSystem->playABLSFX(effect);
  }
  ablPut32(tos, 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632d20 ?execHbPlayVideo@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbPlayVideo)
AblAddr execHbPlayVideo(AblAddr /*routineIdPtr*/) {
  oneArgument();
  if (soundSystem) {
    int32_t video = ablGet32(tos);
    if (hooks.playABLVideo)
      hooks.playABLVideo(video);
    else
      soundSystem->playABLVideo(video);
  }
  ablPut32(tos, 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632e80 ?execHbPlayBetty@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbPlayBetty)
// Betty's sample: what the sound system answers.
AblAddr execHbPlayBetty(AblAddr /*routineIdPtr*/) {
  oneArgument();
  uint32_t sample = static_cast<uint32_t>(ablGet32(tos));
  pop();
  pushInteger(hooks.playBettySample ? hooks.playBettySample(sample) : soundSystem->playBettySample(sample));
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00633070 ?execHbObjInWithdraw@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjInWithdraw)
// 1 unless an object, or a mover of a unit's, isn't withdrawing (an object without a type, or none, gives 1).
AblAddr execHbObjInWithdraw(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, 1);
  if (isUnit(id)) {
    for (BaseObject* o = objectList->findObjectInGroup(nullptr, id); o && ablGet32(tos) == 1;
         o = objectList->findObjectInGroup(o, id))
      if (!asGameObject(o)->isWithdrawing()) ablPut32(tos, 0);
  } else if (GameObject* object = findPart(id)) {
    if (object->getObjectType() && !object->isWithdrawing()) ablPut32(tos, 0);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00633140 ?execHbObjTypeId@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjTypeId)
// An object's type's number in the object file; -1 with none.
AblAddr execHbObjTypeId(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, -1);
  GameObject* object = findPart(id);
  if (object && object->getObjectType()) ablPut32(tos, object->getObjectType()->objTypeNum);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632ec0 ?execHbSetObjActive@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetObjActive)
// setobjactive(unit, active): wakes an object (active 1) or puts it to sleep (anything else); how many changed.
// A unit's movers stop at the first already so: those after it are left (docs/discoveries.md).
AblAddr execHbSetObjActive(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  int32_t active = ablGet32(tos) == 1 ? 1 : 0;
  int32_t changed = 0;
  if (isUnit(id)) {
    for (BaseObject* o = objectList->findObjectInGroup(nullptr, id); o; o = objectList->findObjectInGroup(o, id)) {
      GameObject* mover = asGameObject(o);
      if (mover->getAwake() == active) break;
      mover->setAwake(active);
      activateMech(mover->partId);
      changed++;
    }
  } else if (GameObject* object = objectOrCurrent(id)) {
    if (object->getAwake() != active) {
      object->setAwake(active);
      activateMech(object->partId);
      changed = 1;
    }
  }
  ablPut32(tos, changed);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00633710 ?execHbGetObjActive@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetObjActive)
// 1 for an object that is awake; for a unit, how many of its movers are.
AblAddr execHbGetObjActive(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, 0);
  if (isUnit(id)) {
    int32_t awake = 0;
    for (BaseObject* o = objectList->findObjectInGroup(nullptr, id); o && ablGet32(tos) == 0;
         o = objectList->findObjectInGroup(o, id))
      if (asGameObject(o)->getAwake()) awake++;
    ablPut32(tos, awake);
  } else if (GameObject* object = objectOrCurrent(id)) {
    if (object->getAwake()) ablPut32(tos, 1);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00635ce0 ?execHbRelPosObject@@YAXPAU_SymTableNode@@@Z (execHbRelPosObject)
// relposobject(object, angle, distance, flags, result): a procedure (0). The point at an angle and distance from
// an object, as the object works it out. The angle and distance are read as reals whatever their type.
AblAddr execHbRelPosObject(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  float angle = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  float distance = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  uint32_t flags = static_cast<uint32_t>(ablGet32(tos));
  pop();
  AblAddr result = refArgument();
  pop();
  if (GameObject* object = objectOrCurrent(id)) {
    vector_3d p = object->relativePosition(angle, distance, flags);
    ablPutReal(result, x87Copy(p.x));
    ablPutReal(result + 4, p.y);
    ablPutReal(result + 8, p.z);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006307b0 ?execHbGetFireRanges@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetFireRanges)
// getfireranges(ranges): the short, medium and long weapon ranges and the scenario's fourth into the array. Gives
// back no type (0) and pushes nothing.
AblAddr execHbGetFireRanges(AblAddr /*routineIdPtr*/) {
  getCodeToken();
  AblAddr ranges = refArgument();
  pop();
  ablPutReal(ranges, WeaponRange[0]);
  ablPutReal(ranges + 4, WeaponRange[1]);
  ablPutReal(ranges + 8, WeaponRange[2]);
  ablPut32(ranges + 12, hooks.fireRangeWord ? hooks.fireRangeWord() : 0);
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006340e0 ?execHbSetObjectivePos@@YAXPAU_SymTableNode@@@Z (execHbSetObjectivePos)
// setobjectivepos(objective, x, y, z): a procedure (0). The coordinates are read as reals whatever their type.
AblAddr execHbSetObjectivePos(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t objective = ablGet32(tos);
  pop();
  nextArgument();
  float x = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  float y = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  float z = bitsToFloat(ablGet32(tos));
  pop();
  if (hooks.setObjectivePos) hooks.setObjectivePos(objective, x, y, z);
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00634700 ?execHbSetRevealed@@YAXPAU_SymTableNode@@@Z (execHbSetRevealed)
// setrevealed(side, radius, position): a procedure (0). The map seen by a side around a point (x, y); then the
// Inner Sphere's team (side 1) or the Clans' (any other), and the allies', look again.
AblAddr execHbSetRevealed(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t side = ablGet32(tos);
  pop();
  nextArgument();
  float radius = bitsToFloat(ablGet32(tos));
  pop();
  AblAddr positionAddr = refArgument();
  pop();
  vector_3d position;
  position.x = ablGetReal(positionAddr);
  position.y = ablGetReal(positionAddr + 4);
  position.z = 0.0f;
  vector_3d facing;
  facing.x = facing.y = facing.z = 0.0f;
  if (hooks.markRadiusSeen)
    hooks.markRadiusSeen(position, facing, 360.0f, radius, static_cast<uint8_t>(side));
  else
    land->markRadiusSeen(position, facing, 360.0f, radius, static_cast<uint8_t>(side));
  teamScanBattlefield(side == 1 ? innerSphereTeam : clanTeam);
  if (alliedTeam) teamScanBattlefield(alliedTeam);
  getCodeToken();
  return 0;
}

float terrainElevation(vector_3d& position) {
  return hooks.terrainElevation ? hooks.terrainElevation(position) : land->getTerrainElevation(position);
}
void callStrike(int32_t type, vector_3d* position, GameObject* target, int32_t arg4, int32_t arg5, float arg6) {
  if (hooks.callStrike) hooks.callStrike(type, position, target, arg4, arg5, arg6);
}

// MCX.EXE 2.99.7.2601 @ 0x00634f90 ?execHbCallStrike@@YAXPAU_SymTableNode@@@Z (execHbCallStrike)
// callstrike(type, target, x, y, z, flag): a procedure (0). An artillery strike on an object, or on the ground at
// (x, y) (z taken from the terrain). Stops a network game.
AblAddr execHbCallStrike(AblAddr /*routineIdPtr*/) {
  if (hooks.networkGame && hooks.networkGame()) Fatal(0, " ABL: Calling ArtilleryStrike in Multiplayer game ", nullptr);
  oneArgument();
  int32_t type = ablGet32(tos);
  pop();
  nextArgument();
  int32_t targetId = ablGet32(tos);
  pop();
  vector_3d position;
  nextArgument();
  position.x = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  position.y = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  position.z = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  int32_t flag = ablGet32(tos);
  pop();
  if (GameObject* target = findPart(targetId)) {
    callStrike(type, nullptr, target, 0, 0, -1.0f);
  } else {
    position.z = terrainElevation(position);
    callStrike(type, &position, nullptr, 0, flag == 1 ? 1 : 0, -1.0f);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006350c0 ?execHbCallStrikeEx@@YAXPAU_SymTableNode@@@Z (execHbCallStrikeEx)
// callstrikeex(type, target, x, y, z, flag, time): a procedure (0). As callstrike, with a time (below 0 or NaN:
// 0) and the flag passed for an object too.
AblAddr execHbCallStrikeEx(AblAddr /*routineIdPtr*/) {
  if (hooks.networkGame && hooks.networkGame()) Fatal(0, " ABL: Calling ArtilleryStrike in Multiplayer game ", nullptr);
  oneArgument();
  int32_t type = ablGet32(tos);
  pop();
  nextArgument();
  int32_t targetId = ablGet32(tos);
  pop();
  vector_3d position;
  nextArgument();
  position.x = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  position.y = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  position.z = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  int32_t flag = ablGet32(tos) == 1 ? 1 : 0;
  pop();
  nextArgument();
  float time = bitsToFloat(ablGet32(tos));
  pop();
  if (!(double(time) >= 0.0)) time = 0.0f;
  if (GameObject* target = findPart(targetId)) {
    callStrike(type, nullptr, target, 0, flag, time);
  } else {
    position.z = terrainElevation(position);
    callStrike(type, &position, nullptr, 0, flag, time);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006360c0 ?execHbIsTeamTargeting@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbIsTeamTargeting)
// isteamtargeting(team, target, attacker): whether a team (500 to 502) is targeting; false for another id.
AblAddr execHbIsTeamTargeting(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  uint32_t target = static_cast<uint32_t>(ablGet32(tos));
  pop();
  nextArgument();
  uint32_t attacker = static_cast<uint32_t>(ablGet32(tos));
  pop();
  Team* team = id == 0x1f4 ? innerSphereTeam : id == 0x1f6 ? alliedTeam : id == 0x1f5 ? clanTeam : nullptr;
  int32_t targeting = 0;
  if (team) targeting = team->isTargeting(target, attacker);
  pushInteger(targeting != 0 ? 1 : 0);
  getCodeToken();
  return BooleanTypePtr;
}

// A commander and a kind of strike (0 small, 1 large, 2 sensor, 3 camera drone) that exist.
// FIX (A): a commander not made (or past the table): the original reads and writes through it.
bool strikeKind(int32_t commander, int32_t kind) {
  return commander > -1 && commander < NumCommanders && kind > -1 && kind < 4 && commanderAt(commander) != nullptr;
}
int32_t strikesLeft(int32_t commander, int32_t kind) { return *strikesLeft(commanderAt(commander), kind); }
void setStrikes(int32_t commander, int32_t kind, int32_t count) {
  Commander* c = commanderAt(commander);
  switch (kind) {
    case 0: c->setNumSmallStrikes(count); break;
    case 1: c->setNumLargeStrikes(count); break;
    case 2: c->setNumSensorStrikes(count); break;
    default: c->setNumCameraDrones(count); break;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006365c0 ?execHbGetStrikes@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetStrikes)
// getstrikes(commander, kind): the strikes a commander has left; 0 for one that doesn't exist.
AblAddr execHbGetStrikes(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t commander = ablGet32(tos);
  pop();
  nextArgument();
  int32_t kind = ablGet32(tos);
  ablPut32(tos, 0);
  if (strikeKind(commander, kind)) ablPut32(tos, strikesLeft(commander, kind));
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006366a0 ?execHbSetStrikes@@YAXPAU_SymTableNode@@@Z (execHbSetStrikes)
// setstrikes(commander, kind, count): a procedure (0).
AblAddr execHbSetStrikes(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t commander = ablGet32(tos);
  pop();
  nextArgument();
  int32_t kind = ablGet32(tos);
  pop();
  nextArgument();
  int32_t count = ablGet32(tos);
  pop();
  if (strikeKind(commander, kind)) setStrikes(commander, kind, count);
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00636780 ?execHbAddStrikes@@YAXPAU_SymTableNode@@@Z (execHbAddStrikes)
// addstrikes(commander, kind, count): a procedure (0).
AblAddr execHbAddStrikes(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t commander = ablGet32(tos);
  pop();
  nextArgument();
  int32_t kind = ablGet32(tos);
  pop();
  nextArgument();
  int32_t count = ablGet32(tos);
  pop();
  if (strikeKind(commander, kind)) {
    uint32_t left = static_cast<uint32_t>(strikesLeft(commander, kind));
    int32_t total = static_cast<int32_t>(left + static_cast<uint32_t>(count));
    setStrikes(commander, kind, total);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006368d0 ?execHbGetHomeTeam@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetHomeTeam)
// The player's team as a unit id (500 to 502).
AblAddr execHbGetHomeTeam(AblAddr /*routineIdPtr*/) {
  pushInteger(static_cast<int32_t>(static_cast<uint32_t>(homeTeam->id) + 0x1f4u));
  getCodeToken();
  return IntegerTypePtr;
}
// ---- MC1-66: what the scripts ask and set of a unit (docs/abl.md, "The game's built-ins").

// A field by its offset in the original's object: a building's or tree building's own (bldng.h), else a class's
// still to come (hooks.classField).
template <class T>
T& classField(GameObject* object, int32_t offset) {
  // FIX (A): those classes' layouts aren't ours yet; with no hook, a cleared field of our own. docs/fixes.md.
  static uint64_t none[4];
  void* at = buildingField(object, offset);
  if (at == nullptr && hooks.classField) at = hooks.classField(object, offset);
  if (at == nullptr) {
    std::memset(none, 0, sizeof none);
    at = none;
  }
  return *static_cast<T*>(at);
}
template <class T>
T& pilotField(MechWarrior* pilot, int32_t offset) {
  static uint64_t none[2];
  void* at = hooks.pilotField ? hooks.pilotField(pilot, offset) : nullptr;
  if (at == nullptr) {
    std::memset(none, 0, sizeof none);
    at = none;
  }
  return *static_cast<T*>(at);
}

bool isMover(GameObject* object) {
  int32_t cls = object->objectClass;
  return cls == 2 || cls == 3 || cls == 4 || cls == 8;
}
// A network game's client (MPlayer set, its +0x2e8 not): the server deals the damage.
bool networkClient() {
  return hooks.networkGame && hooks.networkGame() && !(ablGameState.isServer && ablGameState.isServer());
}
bool networkGame() { return hooks.networkGame && hooks.networkGame(); }

// The damage that destroys a building or terrain object, from its type (getObjectType, called again): classes
// 0x10, 0x16, 0x1b and 0x1e their type's +0x30; a MiscTerrainObject (0x18) by its kind (+0x4c: 5 a bridge, 6 a
// forest, 7 to 9 the walls). False for the other classes and kinds.
bool damageLevel(GameObject* object, int32_t& level) {
  switch (object->objectClass) {
  case 0x10:
    level = static_cast<int32_t>(static_cast<BuildingType*>(object->getObjectType())->dmgLevel);
    return true;
  case 0x16:
    level = static_cast<int32_t>(static_cast<TerrainObjectType*>(object->getObjectType())->dmgLevel);
    return true;
  case 0x1b:
    level = static_cast<int32_t>(static_cast<TreeBuildingType*>(object->getObjectType())->dmgLevel);
    return true;
  case 0x1e:
    level = static_cast<int32_t>(static_cast<TurretType*>(object->getObjectType())->dmgLevel);
    return true;
  case 0x18: {
    int32_t kind = classField<int32_t>(object, 0x4c);
    if (kind < 5 || kind > 9) return false;
    auto* type = static_cast<MiscTerrainObjectType*>(object->getObjectType());
    const uint32_t levels[5] = {type->bridgeDmgLevel, type->forestDmgLevel, type->wallDmgLevel,
                                type->mediumWallDmgLevel, type->lightWallDmgLevel};
    level = static_cast<int32_t>(levels[kind - 5]);
    return true;
  }
  default:
    return false;
  }
}
// What the damage built-ins take: an object with a type that is a building, a terrain object or a
// MiscTerrainObject.
bool damageable(GameObject* object) {
  if (object == nullptr || object->getObjectType() == nullptr) return false;
  return object->isBuilding() || object->objectClass == 0x16 || object->objectClass == 0x18;
}

// MCX.EXE 2.99.7.2601 @ 0x00633360 ?execHbGetBRValue@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetBRValue)
// getcurrentbrvalue(object): its battle rating (getCurCV); -1 with no object.
AblAddr execHbGetBRValue(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = objectOrCurrent(ablGet32(tos));
  ablPut32(tos, object ? object->getCurCV() : -1);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006333d0 ?execHbSetBRValue@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetBRValue)
// Sets an object's battle rating. Never called; preserved (no key reaches it: setcurrentbrvalue's has none).
AblAddr execHbSetBRValue(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  int32_t value = ablGet32(tos);
  pop();
  if (GameObject* object = objectOrCurrent(id)) object->setCurCV(value);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00633440 ?execHbGetArmor@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetArmor)
// getarmorpts(part): a mover's armor left, every location's added (truncated at each step); 0 for the rest.
AblAddr execHbGetArmor(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  int32_t total = 0;
  if (object && isMover(object)) {
    int32_t count = classField<int8_t>(object, 0x110);
    ArmorLocationStandIn* armor = classField<ArmorLocationStandIn*>(object, 0x10c);
    for (int32_t i = 0; i < count; i++) total = crt_ftol(double(total) + double(armor[i].curArmor));
  }
  ablPut32(tos, total);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006334e0 ?execHbGetMaxArmor@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetMaxArmor)
// A mover's full armor. Never called; preserved (getmaxarmor's key has nothing in the dispatcher).
AblAddr execHbGetMaxArmor(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  int32_t total = 0;
  if (object && isMover(object)) {
    int32_t count = classField<int8_t>(object, 0x110);
    ArmorLocationStandIn* armor = classField<ArmorLocationStandIn*>(object, 0x10c);
    for (int32_t i = 0; i < count; i++) total += armor[i].maxArmor;
  }
  ablPut32(tos, total);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00633570 ?execHbGetPilotId@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetPilotId)
// getpilotid(part): a mover's pilot's id; -1 for the rest.
AblAddr execHbGetPilotId(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  if (object && isMover(object))
    ablPut32(tos, pilotField<int32_t>(object->getPilot(), 0x18));
  else
    ablPut32(tos, -1);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006335f0 ?execHbGetPilotWounds@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetPilotWounds)
// getpilotwounds(part), and setpilotwounds (the compiler gives it this key): a mover's pilot's wounds; 0.
AblAddr execHbGetPilotWounds(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  if (object && isMover(object))
    ablPutReal(tos, x87Copy(pilotField<float>(object->getPilot(), 0x2c)));
  else
    ablPut32(tos, 0);
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00633670 ?execHbSetPilotWounds@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetPilotWounds)
// Sets a mover's pilot's wounds (at most 6). Never called; preserved (setpilotwounds compiles to getpilotwounds).
AblAddr execHbSetPilotWounds(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t part = ablGet32(tos);
  pop();
  nextArgument();
  int32_t wounds = ablGet32(tos);
  pop();
  if (wounds > 6) wounds = 6;
  GameObject* object = findPart(part);
  if (object && isMover(object)) pilotField<float>(object->getPilot(), 0x2c) = static_cast<float>(wounds);
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006337e0 ?execHbGetObjDamage@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetObjDamage)
// getobjectdamage(part): a building's or terrain object's damage, a percentage of what destroys it (rounded down);
// with no level for its class, the damage times 100. 0 for the rest.
AblAddr execHbGetObjDamage(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  int32_t result = 0;
  if (damageable(object)) {
    double damage = object->getDamage();
    int32_t level = 0;
    if (damageLevel(object, level)) damage = double(static_cast<float>(damage)) / double(level);
    result = crt_ftol(std::floor(damage * 100.0));
  }
  ablPut32(tos, result);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00633950 ?execHbGetObjDmgPts@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetObjDmgPts)
// getobjectmaxdmg(part) (getobjectdmgpts's key reaches nothing): a building's or terrain object's damage points.
AblAddr execHbGetObjDmgPts(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  ablPut32(tos, damageable(object) ? crt_ftol(object->getDamage()) : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006339e0 ?execHbGetMaxDmg@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetMaxDmg)
// The damage that destroys a building or terrain object. Never called; preserved (no key).
AblAddr execHbGetMaxDmg(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  int32_t level = 0;
  if (damageable(object) && !damageLevel(object, level)) level = 0;
  ablPut32(tos, level);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00633b70 ?execHbSetObjDamage@@YAXPAU_SymTableNode@@@Z (execHbSetObjDamage)
// setobjectdamage(part, percent): a building or terrain object hit until its damage is that much of what destroys
// it (at most 100); never repaired. On a network game's client, nothing (the server's hit comes to it).
AblAddr execHbSetObjDamage(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t part = ablGet32(tos);
  pop();
  nextArgument();
  int32_t percent = ablGet32(tos);
  pop();
  if (percent > 100) percent = 100;
  GameObject* object = findPart(part);
  if (object && object->getObjectType() && double(percent) > 0.0) {
    int32_t level = 0;
    float full = 0.0f;
    double damage = 0.0;
    if (damageLevel(object, level)) {
      full = static_cast<float>(level);
      damage = object->getDamage();
    }
    double more = double(percent) * 0.01 * double(full) - damage;
    if (more > 0.0) {
      _WeaponShotInfo shot;
      shot.init(nullptr, -1, storeFloat(more), 0, 0.0f);
      if (!networkClient()) object->handleWeaponHit(&shot, networkGame() ? 1 : 0);
    }
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00633d20 ?execHbDamageObject@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbDamageObject)
// damageobject(target, attacker, weapon, damage, location, (unused), angle): a shot at an object, or at each of a
// unit's movers: how many were hit (1 for an object), -1 with no attacker, -2 with no target. On a network game's
// client, nothing is hit but the count is the same.
AblAddr execHbDamageObject(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t target = ablGet32(tos);
  pop();
  nextArgument();
  int32_t attackerId = ablGet32(tos);
  pop();
  nextArgument();
  int32_t masterId = ablGet32(tos);
  pop();
  nextArgument();
  float damage = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  int32_t location = ablGet32(tos);
  pop();
  nextArgument();
  pop();
  nextArgument();
  float angle = bitsToFloat(ablGet32(tos));
  GameObject* attacker = objectOrCurrent(attackerId);
  if (attacker == nullptr) {
    ablPut32(tos, -1);
  } else if (isUnit(target)) {
    int32_t count = unitMovers(target);
    _WeaponShotInfo shot;
    shot.init(attacker, masterId, damage, location, angle);
    if (!networkClient())
      for (int32_t i = 0; i < count; i++) moverList[i]->handleWeaponHit(&shot, networkGame() ? 1 : 0);
    ablPut32(tos, count);
  } else if (GameObject* object = objectOrCurrent(target)) {
    _WeaponShotInfo shot;
    shot.init(attacker, masterId, damage, location, angle);
    if (!networkClient()) object->handleWeaponHit(&shot, networkGame() ? 1 : 0);
    ablPut32(tos, 1);
  } else {
    ablPut32(tos, -2);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// An object for the setters below: none for a unit's id, the selected object for -1.
GameObject* notUnit(int32_t id) { return isUnit(id) ? nullptr : objectOrCurrent(id); }
// id, then a word: both taken off the stack.
int32_t twoArguments(int32_t& word) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  word = ablGet32(tos);
  pop();
  return id;
}

// MCX.EXE 2.99.7.2601 @ 0x00634180 ?execHbSetTonnage@@YAXPAU_SymTableNode@@@Z (execHbSetTonnage)
// settonnage(object, tons): not for a unit.
AblAddr execHbSetTonnage(AblAddr /*routineIdPtr*/) {
  int32_t tons = 0;
  if (GameObject* object = notUnit(twoArguments(tons))) object->setTonnage(bitsToFloat(tons));
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00634200 ?execHbSetSensorRange@@YAXPAU_SymTableNode@@@Z (execHbSetSensorRange)
// setsensorrange(object, range): a mech's, vehicle's or elemental's sensors (not a plain mover's), artillery's,
// or a building's (its stack slot -1 when it has none).
AblAddr execHbSetSensorRange(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  float range = bitsToFloat(ablGet32(tos));
  ablPut32(tos, 0);
  auto setRange = [&](SensorSystem* sensor) {
    if (sensor != nullptr) sensor->setRange(range);  // FIX (A): none (artillery's): the original calls through 0
  };
  if (GameObject* object = notUnit(id)) {
    int32_t cls = object->objectClass;
    if (cls == 2 || cls == 3 || cls == 4) {
      if (SensorSystem* sensor = classField<SensorSystem*>(object, 0x128)) setRange(sensor);
    } else if (cls == 7) {
      auto* artillery = static_cast<Artillery*>(object);
      artillery->sensorRange = range;
      setRange(artillery->sensor);
    } else if (cls == 0x10) {
      if (SensorSystem* sensor = classField<SensorSystem*>(object, 0xdc))
        setRange(sensor);
      else
        ablPut32(tos, -1);
    }
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00634320 ?execHbSetExplDmg@@YAXPAU_SymTableNode@@@Z (execHbSetExplDmg)
// setexplosiondamage(object, damage): not for a unit.
AblAddr execHbSetExplDmg(AblAddr /*routineIdPtr*/) {
  int32_t value = 0;
  if (GameObject* object = notUnit(twoArguments(value))) object->setExplDmg(bitsToFloat(value));
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006343a0 ?execHbSetExplRad@@YAXPAU_SymTableNode@@@Z (execHbSetExplRad)
// setexplosionradius(object, radius): not for a unit.
AblAddr execHbSetExplRad(AblAddr /*routineIdPtr*/) {
  int32_t value = 0;
  if (GameObject* object = notUnit(twoArguments(value))) object->setExplRad(bitsToFloat(value));
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00634420 ?execHbSetSalvage@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetSalvage)
// setsalvage(object, a, b): an item (the two numbers' low bytes) put at the end of an object's salvage; true once
// made (not for a unit).
AblAddr execHbSetSalvage(AblAddr /*routineIdPtr*/) {
  int32_t first = 0;
  GameObject* object = notUnit(twoArguments(first));
  nextArgument();
  int32_t second = ablGet32(tos);
  int32_t made = 0;
  if (object) {
    SalvageItem* last = object->getSalvage();
    auto* item = new SalvageItem;
    item->next = nullptr;
    made = 1;
    item->field00 = static_cast<uint8_t>(first);
    item->field01 = static_cast<uint8_t>(second);
    if (last)
      while (last->next) last = last->next;
    if (object->getSalvage())
      last->next = item;
    else
      object->setSalvage(item);
  }
  ablPut32(tos, made);
  getCodeToken();
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00634530 ?execHbSetSalvageStatus@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetSalvageStatus)
// setsalvagestatus(object, on): a mover's or building's salvage shown on the tactical map (on 1) or taken off;
// what the map answers, 0 for the rest.
AblAddr execHbSetSalvageStatus(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  bool on = ablGet32(tos) == 1;
  int32_t result = 0;
  GameObject* object = notUnit(id);
  if (object && Terrain::terrainTacticalMap && (isMover(object) || object->isBuilding())) {
    if (on)
      result = hooks.addSalvage ? hooks.addSalvage(object) : 0;
    else
      result = hooks.removeSalvage ? hooks.removeSalvage(object, 1) : 0;
  }
  ablPut32(tos, result);
  getCodeToken();
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00634600 ?execHbSetAnimation@@YAXPAU_SymTableNode@@@Z (execHbSetAnimation)
// setanimation(object, state, sub): a building's animation state (-1, none, past its type's states); a tree
// building's appearance's state and sub-state (setTypeId).
AblAddr execHbSetAnimation(AblAddr /*routineIdPtr*/) {
  int32_t state = 0;
  int32_t id = twoArguments(state);
  nextArgument();
  int32_t sub = ablGet32(tos);
  pop();
  if (GameObject* object = notUnit(id)) {
    if (object->objectClass == 0x10) {
      auto* appearance = classField<VFXBuildingAppearance*>(object, 0x88);
      appearance->field94 =
          static_cast<uint32_t>(state) < appearance->buildingType->numAnimStates ? state : -1;
      appearance->currentFrame = 0;
    } else if (object->objectClass == 0x1b) {
      classField<VFXAppearance*>(object, 0x88)->setTypeId(state, static_cast<uint8_t>(sub));
    }
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006347e0 ?execHbGetSalvage@@YAXPAU_SymTableNode@@@Z (execHbGetSalvage)
// getsalvage(part, count, firsts, seconds): count entries of both arrays made -1, then an object's salvage items'
// two numbers put in (as many as it has, up to count).
AblAddr execHbGetSalvage(AblAddr routineIdPtr) {
  int32_t count = 0;
  int32_t part = twoArguments(count);
  // FIX (A): called by its own name (key 0xa6), the code holds the token its compiler skipped before the first array
  // (docs/abl.md), so the original reads that array's symbol pointer one byte off and crashes reading through it.
  // Read as it does, then the script stops with ABL's runtime error "Invalid function argument"; passed over, the
  // arrays are read where the compiler put them (from the byte after the skipped token). docs/fixes.md.
  if (sym(routineIdPtr)->defn.routine.key == 0xa6) {
    getCodeToken();
    getCodeSymTableNodePtr();
    runtimeError(6);
    codeSegmentPtr -= 4;
  }
  AblAddr firsts = refArgument();
  pop();
  AblAddr seconds = refArgument();
  pop();
  // FIX (A): only what lands in ABL's memory; the original writes count entries, past the arrays. docs/fixes.md.
  auto put = [](AblAddr array, int32_t i, int32_t value) {
    AblAddr slot = array + static_cast<AblAddr>(i) * 4;
    if (ablIsMemory(slot, 4)) ablPut32(slot, value);
  };
  for (int32_t i = 0; i < count; i++) {
    put(firsts, i, -1);
    put(seconds, i, -1);
  }
  if (GameObject* object = findPart(part)) {
    int32_t i = 0;
    for (SalvageItem* item = object->getSalvage(); item && i < count; item = item->next, i++) {
      put(firsts, i, item->field00);
      put(seconds, i, item->field01);
    }
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00634980 ?execHbSetCaptured@@YAXPAU_SymTableNode@@@Z (execHbSetCaptured)
// setcaptured(part).
AblAddr execHbSetCaptured(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t part = ablGet32(tos);
  pop();
  if (GameObject* object = findPart(part)) object->setCaptured();
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006349c0 ?execHbCaptureObject@@YAXPAU_SymTableNode@@@Z (execHbCaptureObject)
// captureobject(part, how): the selected mover's pilot ordered to capture it.
AblAddr execHbCaptureObject(AblAddr /*routineIdPtr*/) {
  int32_t how = 0;
  int32_t part = twoArguments(how);
  GameObject* current = currentObject();
  // FIX (A): with no mover selected the original went on with an unset word for the target (and the selection's
  // pilot, none or not a mover's); nothing here. docs/fixes.md.
  if (current && isMover(current)) {
    if (GameObject* target = findPart(part)) {
      MechWarrior* pilot = currentObject()->getPilot();
      if (hooks.orderCapture) hooks.orderCapture(pilot, 1, target, how);
    }
  }
  getCodeToken();
  return 0;
}

// The flag that says an object can be captured: a vehicle's, a building's, a tree building's or a turret's;
// nullptr for the other classes.
int32_t* captureableFlag(GameObject* object) {
  switch (object->objectClass) {
  case 3:
    return &classField<int32_t>(object, 0x8c4);
  case 0x10:
    return &classField<int32_t>(object, 0xe0);
  case 0x1b:
  case 0x1e:
    return &classField<int32_t>(object, 0x110);
  default:
    return nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00634a60 ?execHbSetCaptureable@@YAXPAU_SymTableNode@@@Z (execHbSetCaptureable)
// setcaptureable(part, on): whether it can be captured (on 1). In a network game it is first let go.
AblAddr execHbSetCaptureable(AblAddr /*routineIdPtr*/) {
  int32_t on = 0;
  int32_t part = twoArguments(on);
  int32_t flag = on == 1 ? 1 : 0;
  if (GameObject* object = findPart(part)) {
    if (networkGame()) object->clearCaptured();
    if (int32_t* field = captureableFlag(object)) *field = flag;
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00634b40 ?execHbIsCaptured@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbIsCaptured)
// iscaptured(id): how many of a unit's movers are captured, or 1 for a captured object (0).
AblAddr execHbIsCaptured(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  int32_t captured = 0;
  if (isUnit(id)) {
    int32_t count = unitMovers(id);
    for (int32_t i = 0; i < count; i++)
      if (moverList[i]->isCaptured()) captured++;
  } else if (GameObject* object = findPart(id)) {
    if (object->isCaptured()) captured = 1;
  }
  ablPut32(tos, captured);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00634c90 ?execHbIsCapturable@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbIsCapturable)
// iscapturable(part): whether it can be captured now (isCaptureable).
AblAddr execHbIsCapturable(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t yes = 0;
  if (GameObject* object = findPart(ablGet32(tos))) yes = object->isCaptureable();
  ablPut32(tos, yes != 0 ? 1 : 0);
  getCodeToken();
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00634ce0 ?execHbWasEverCapturable@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbWasEverCapturable)
// wasevercapturable(part): its flag (setcaptureable's), whatever it is now.
AblAddr execHbWasEverCapturable(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t yes = 0;
  if (GameObject* object = findPart(ablGet32(tos)))
    if (int32_t* field = captureableFlag(object)) yes = *field;
  ablPut32(tos, yes != 0 ? 1 : 0);
  getCodeToken();
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00634d80 ?execHbSetBuildingName@@YAXPAU_SymTableNode@@@Z (execHbSetBuildingName)
// setbuildingname(part, text id): a building's, tree building's or turret's name, from the string table, a copy
// of its own in systemHeap (the old one let go).
AblAddr execHbSetBuildingName(AblAddr /*routineIdPtr*/) {
  int32_t textId = 0;
  int32_t part = twoArguments(textId);
  GameObject* object = findPart(part);
  if (object && object->isBuilding()) {
    for (auto [cls, offset] : {std::pair{0x10, 0xec}, std::pair{0x1b, 0x118}, std::pair{0x1e, 0xf4}}) {
      if (object->objectClass != cls) continue;
      char text[0x104];
      cLoadString(nullptr, static_cast<uint32_t>(textId), text, 0xfe);
      char*& name = classField<char*>(object, offset);
      if (name) systemHeapFree(name);
      size_t size = std::strlen(text) + 1;
      name = static_cast<char*>(systemHeapMalloc(static_cast<uint32_t>(size)));
      if (name) std::memcpy(name, text, size);
    }
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006352e0 ?execHbAddPrisoner@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbAddPrisoner)
// addprisoner(building, pilot id): the mission's pilot of that id put in every empty cell of a building or tree
// building: 0, or -1 (no such building or pilot, or a class with no cells). With no pilots at all the "pilot" put
// in is -1 (docs/discoveries.md).
AblAddr execHbAddPrisoner(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t part = ablGet32(tos);
  pop();
  nextArgument();
  int32_t pilotId = ablGet32(tos);
  int32_t result = -1;
  GameObject* object = findPart(part);
  int32_t count = 0;
  MechWarrior** warriors = nullptr;
  if (object && object->isBuilding() && scenarioHooks.warriors && (warriors = scenarioHooks.warriors(&count))) {
    // The original's pilot is its result's word, -1, when the mission has none: the loop never ran.
    MechWarrior* pilot = reinterpret_cast<MechWarrior*>(static_cast<intptr_t>(-1));
    bool found = count < 1;
    for (int32_t i = 1; !found && i <= count; i++) {
      MechWarrior* p = warriors[i];
      if (p && pilotField<int32_t>(p, 0x18) == pilotId) pilot = p, found = true;
    }
    if (found && pilot) {
      int32_t cells = object->objectClass == 0x10 ? 0xf0 : object->objectClass == 0x1b ? 0x11c : 0;
      if (cells) {
        MechWarrior** cell = &classField<MechWarrior*>(object, cells);
        for (int32_t i = 0; i < 4; i++)
          if (cell[i] == nullptr) cell[i] = pilot, result = 0;
      }
    }
  }
  ablPut32(tos, result);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006353f0 ?execHbSetTrainSpeed@@YAXPAU_SymTableNode@@@Z (execHbSetTrainSpeed)
// settrainspeed(car, speed): its train's speed, held to its top speed either way (past it backward, or NaN, the
// top speed backward).
AblAddr execHbSetTrainSpeed(AblAddr /*routineIdPtr*/) {
  int32_t bits = 0;
  GameObject* object = findPart(twoArguments(bits));
  if (object && object->objectClass == 0x1d) {
    float speed = bitsToFloat(bits);
    TrainStandIn* train = classField<TrainStandIn*>(object, 0xd0);
    if (!(double(train->maxSpeed) >= std::fabs(double(speed))))
      train->speed = speed > 0.0f ? train->maxSpeed : -train->maxSpeed;
    else
      train->speed = x87Copy(speed);
  }
  getCodeToken();
  return 0;
}

// A gate's locks (its +0xd8 open, +0xdc closed).
void lockGate(int32_t part, int32_t open, int32_t closed) {
  GameObject* object = findPart(part);
  if (object && object->objectClass == 0x1f) {
    classField<int32_t>(object, 0xd8) = open;
    classField<int32_t>(object, 0xdc) = closed;
  }
}
int32_t onePart() {
  oneArgument();
  int32_t part = ablGet32(tos);
  pop();
  return part;
}

// MCX.EXE 2.99.7.2601 @ 0x00635490 ?execHbLockGateOpen@@YAXPAU_SymTableNode@@@Z (execHbLockGateOpen)
AblAddr execHbLockGateOpen(AblAddr /*routineIdPtr*/) {
  lockGate(onePart(), 1, 0);
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006354e0 ?execHbLockGateClosed@@YAXPAU_SymTableNode@@@Z (execHbLockGateClosed)
AblAddr execHbLockGateClosed(AblAddr /*routineIdPtr*/) {
  lockGate(onePart(), 0, 1);
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00635530 ?execHbReleaseGateLock@@YAXPAU_SymTableNode@@@Z (execHbReleaseGateLock)
AblAddr execHbReleaseGateLock(AblAddr /*routineIdPtr*/) {
  lockGate(onePart(), 0, 0);
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00635580 ?execHbIsGateOpen@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbIsGateOpen)
// isgateopen(part): a gate's +0xe4 (0 for a unit and the rest).
AblAddr execHbIsGateOpen(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  int32_t open = 0;
  if (!isUnit(id)) {
    GameObject* object = findPart(id);
    if (object && object->objectClass == 0x1f) open = classField<int32_t>(object, 0xe4) != 0 ? 1 : 0;
  }
  ablPut32(tos, open);
  getCodeToken();
  return IntegerTypePtr;
}

// The pilot's share of a mover's status, by its wounds: the 7 of the original's table, then (8 to 11 wounds,
// past it) the words its frame holds after the table, as it reads them. FIX (A): past those, 0. docs/abl.md.
double woundsFactor(GameObject* mover, const float* afterTable) {
  static const float table[7] = {1.0f, 0.95f, 0.85f, 0.75f, 0.5f, 0.3f, 0.0f};
  int32_t wounds = crt_ftol(pilotField<float>(mover->getPilot(), 0x2c));
  if (wounds >= 0 && wounds < 7) return table[wounds];
  if (wounds >= 7 && wounds < 11) return afterTable[wounds - 7];
  return 0.0;
}

// An armor location's share: 0.4 to 1 as it goes from none to full.
double armorShare(const ArmorLocationStandIn& a) { return double(a.curArmor) / double(a.maxArmor) * 0.6 + 0.4; }

// A building's, tree building's, turret's or gate's type's +0x30 (what destroys it).
int32_t level30(GameObject* object) {
  ObjectType* type = object->getObjectType();
  switch (object->objectClass) {
  case 0x10:
    return static_cast<int32_t>(static_cast<BuildingType*>(type)->dmgLevel);
  case 0x1b:
    return static_cast<int32_t>(static_cast<TreeBuildingType*>(type)->dmgLevel);
  case 0x1e:
    return static_cast<int32_t>(static_cast<TurretType*>(type)->dmgLevel);
  default:
    return static_cast<int32_t>(static_cast<GateType*>(type)->dmgLevel);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00635600 ?execHbGetUnitStatus@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetUnitStatus)
// getunitstatus(part): how whole an object is, a percentage: a mech's or vehicle's from its armor, speed and
// pilot (0 once disabled or destroyed); a building's, a terrain piece's, a turret's or a gate's from its damage;
// a train car's is its damage instead (docs/discoveries.md). 0 with no object.
AblAddr execHbGetUnitStatus(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* object = findPart(ablGet32(tos));
  ablPut32(tos, 0);
  if (object == nullptr) {
    getCodeToken();
    return RealTypePtr;
  }
  double status = 0.0;
  // A damage over a level, the damage taken first: min(ftol(damage), level) / level.
  auto damageShare = [&](auto level) {
    int32_t damage = crt_ftol(object->getDamage());
    int32_t full = level();
    if (damage > full) damage = full;
    return double(damage) / double(full);
  };
  switch (object->objectClass) {
  case 2:
  case 3: {
    // The frame's words after the wounds table, as the pilot's share reads them: [ebp-0x10] to [ebp-4].
    float after[4] = {0, 0, 0, 0};
    float speed = 0, shape = 0;
    ArmorLocationStandIn* a = classField<ArmorLocationStandIn*>(object, 0x10c);
    float topSpeed = classField<float>(object, 0x144), now = classField<float>(object, 0x148);
    if (object->objectClass == 2) {
      speed = storeFloat(double(now) / double(topSpeed));
      float head = storeFloat(armorShare(a[0]));
      const ArmorLocationStandIn& centre = a[1].curArmor > a[8].curArmor ? a[8] : a[1];
      float legs = storeFloat(0.75 + 0.25 * ((double(a[5].curArmor) + double(a[4].curArmor)) /
                                             double(int32_t(a[5].maxArmor) + int32_t(a[4].maxArmor))));
      int32_t bodyMax = int32_t(a[10].maxArmor) + int32_t(a[9].maxArmor) + int32_t(a[3].maxArmor) +
                        int32_t(a[2].maxArmor);
      double body = 0.75 + 0.25 * ((double(a[10].curArmor) + double(a[9].curArmor) + double(a[3].curArmor) +
                                    double(a[2].curArmor)) / double(bodyMax));
      double centreShare = (double(centre.curArmor) / double(centre.maxArmor) + 1.0) * 0.5;
      shape = storeFloat(body * centreShare * double(legs) * double(legs) * double(head));
      after[0] = head;
      std::memcpy(&after[3], &bodyMax, 4);
    } else {
      speed = (topSpeed == 0.0f || std::isnan(topSpeed)) ? 1.0f : storeFloat(double(now) / double(topSpeed));
      double a0 = armorShare(a[0]), a1 = armorShare(a[1]), a2 = armorShare(a[2]), a3 = armorShare(a[3]);
      float full4 = static_cast<float>(a[4].maxArmor);
      double a4 = full4 == 0.0f ? 1.0 : double(a[4].curArmor) / double(full4) * 0.6 + 0.4;
      shape = storeFloat(a4 * a3 * a2 * a1 * a0);
      int32_t full4Word = a[4].maxArmor;
      std::memcpy(&after[0], &full4Word, 4);
      // [ebp-4] is never set for a vehicle. FIX (A): 0 (the original read what its stack held). docs/fixes.md.
    }
    after[1] = shape;
    after[2] = speed;
    float pilot = storeFloat(woundsFactor(object, after));
    if (object->isDestroyed() || object->isDisabled())
      status = 0.0 * double(shape) * double(speed);
    else
      status = double(pilot) * double(shape) * double(speed);
    break;
  }
  case 0x10:
  case 0x1b: {
    float left = storeFloat(double(static_cast<float>(level30(object))) - double(object->getDamage()));
    if (!(left >= 0.0f)) left = 0.0f;
    status = double(left) / double(level30(object));
    break;
  }
  case 0x18: {
    int32_t kind = classField<int32_t>(object, 0x4c);
    if (kind >= 5 && kind <= 9) {
      status = 1.0 - damageShare([&] {
                 int32_t level = 0;
                 damageLevel(object, level);
                 return level;
               });
    } else {
      status = 1.0 - std::nan("");  // the original's 0 / 0
    }
    break;
  }
  case 0x1d:
    status = damageShare([&] { return static_cast<TrainCarType*>(object->getObjectType())->damage; });
    break;
  case 0x1e:
  case 0x1f:
    status = 1.0 - damageShare([&] { return level30(object); });
    break;
  default:
    // FIX (A): the original multiplied an unset word of its stack; 0 here. docs/fixes.md.
    status = 0.0;
    break;
  }
  // A NaN made here is the x87's (its real indefinite).
  ablPutReal(tos, x87Result(storeFloat(status * 100.0), 0.0f, 0.0f));
  getCodeToken();
  return RealTypePtr;
}

// The state of the body location behind armor location j of n body locations (the rear armor, past them, reads
// location j - n + 1's). FIX (A): past the body, not destroyed. docs/fixes.md.
int32_t armorState(BodyLocationStandIn* body, int32_t bodyCount, int32_t j) {
  int32_t k = j < bodyCount ? j : j - bodyCount + 1;
  return k >= 0 && k < bodyCount ? body[k].damageState : 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00635dd0 ?execHbRepair@@YAXPAU_SymTableNode@@@Z (execHbRepair)
// repair(part, points): a mech's body, then its armor, mended in order with the points until they run out (a
// destroyed location's left as it is).
AblAddr execHbRepair(AblAddr /*routineIdPtr*/) {
  int32_t bits = 0;
  GameObject* object = findPart(twoArguments(bits));
  if (object && object->objectClass == 2) {
    double points = bitsToFloat(bits);
    int32_t bodyCount = classField<int8_t>(object, 0xfc);
    BodyLocationStandIn* body = classField<BodyLocationStandIn*>(object, 0xf8);
    bool spent = false;
    for (int32_t i = 0; i < bodyCount && !spent; i++) {
      BodyLocationStandIn& b = body[i];
      float full = static_cast<float>(b.maxInternalStructure);
      float need = storeFloat(double(full) - double(b.curInternalStructure));
      if (b.damageState == 2 || !(need > 0.0f)) continue;
      if (!(double(need) >= points)) {
        points -= double(need);
        b.curInternalStructure = full;
      } else {
        b.curInternalStructure = storeFloat(points + double(b.curInternalStructure));
        points = 0.0, spent = true;
      }
    }
    int32_t armorCount = classField<int8_t>(object, 0x110);
    ArmorLocationStandIn* armor = classField<ArmorLocationStandIn*>(object, 0x10c);
    for (int32_t j = 0; j < armorCount; j++) {
      ArmorLocationStandIn& a = armor[j];
      float full = static_cast<float>(a.maxArmor);
      float need = storeFloat(double(full) - double(a.curArmor));
      if (armorState(body, int32_t(classField<int8_t>(object, 0xfc)), j) == 2 || !(need > 0.0f)) continue;
      if (!(double(need) >= points)) {
        points -= double(need);
        a.curArmor = full;
      } else {
        a.curArmor = storeFloat(points + double(a.curArmor));
        break;
      }
    }
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00635f80 ?execHbGetRepairState@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetRepairState)
// getrepairstate(part): how whole a mover's body and armor are, a percentage (destroyed locations left out). With
// no mover (or nothing to count) 0 over 0: -2147483648 (docs/discoveries.md).
AblAddr execHbGetRepairState(AblAddr /*routineIdPtr*/) {
  int32_t part = onePart();
  GameObject* object = findPart(part);
  double have = 0.0;
  int32_t full = 0;
  if (object && isMover(object)) {
    int32_t bodyCount = classField<int8_t>(object, 0xfc);
    BodyLocationStandIn* body = classField<BodyLocationStandIn*>(object, 0xf8);
    for (int32_t i = 0; i < bodyCount; i++)
      if (body[i].damageState != 2) have += double(body[i].curInternalStructure), full += body[i].maxInternalStructure;
    int32_t armorCount = classField<int8_t>(object, 0x110);
    ArmorLocationStandIn* armor = classField<ArmorLocationStandIn*>(object, 0x10c);
    for (int32_t j = 0; j < armorCount; j++)
      if (armorState(body, int32_t(classField<int8_t>(object, 0xfc)), j) != 2)
        have += double(armor[j].curArmor), full += armor[j].maxArmor;
  }
  pushInteger(crt_ftol(have * 100.0 / double(full)));
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00636170 ?execHbGetFixed@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetFixed)
// getfixed(mover, repair bay, how): the mover's pilot ordered to the bay: 0 given (-1 refused), or why not: 1 the
// bay has no refit points, 2 the wrong bay (a mech's or a vehicle's), 3 already there, 4 the bay is busy, 5 the
// mover is already being refit, 6 it needs none, 7 not a mech or vehicle, 8 not a repair bay, 9 not its side's.
AblAddr execHbGetFixed(AblAddr /*routineIdPtr*/) {
  int32_t moverPart = onePart();
  nextArgument();
  int32_t bayPart = ablGet32(tos);
  pop();
  nextArgument();
  int32_t how = ablGet32(tos);
  pop();
  int32_t result = -1;
  GameObject* bay = findPart(bayPart);
  if (bay == nullptr || bay->objectClass != 0x1b || classField<int32_t>(bay, 0x12c) == 0) {
    result = 8;
  } else if (!(double(bay->getRefitPoints()) > 0.0)) {
    result = 1;
  } else {
    GameObject* mover = findPart(moverPart);
    int32_t cls = mover ? mover->objectClass : 0;
    if (cls != 2 && cls != 3) {
      result = 7;
    } else if (mover->getAlignment() != bay->getAlignment()) {
      result = 9;
    } else if (GameObject* busy = classField<GameObject*>(bay, 0x134)) {
      result = busy != mover ? 4 : 3;
    } else if ((classField<int32_t>(bay, 0x130) == 0) == (cls == 2)) {
      result = 2;
    } else if (classField<void*>(mover, 0x7cc) != nullptr) {
      result = 5;
    } else if (!(hooks.needsRefit ? hooks.needsRefit(mover, 0) : 0)) {
      result = 6;
    } else {
      MechWarrior* pilot = mover->getPilot();
      int32_t refused = hooks.orderGetFixed ? hooks.orderGetFixed(pilot, 1, bay, how) : 0;
      result = refused != 0 ? -1 : 0;
    }
  }
  pushInteger(result);
  getCodeToken();
  return IntegerTypePtr;
}
// ---- MC1-67: the pilots' built-ins (docs/abl.md, "The game's built-ins").

MechWarrior* currentWarrior() { return static_cast<MechWarrior*>(CurWarrior); }
MoverGroup* currentGroup() { return static_cast<MoverGroup*>(CurGroup); }
GameObject* currentContact() { return static_cast<GameObject*>(CurContact); }
// The selected object, a mover. FIX (A): the original reads its class without a test; with none selected, as an
// object that isn't one. docs/fixes.md.
bool currentIsMover() { return CurObject != nullptr && isMover(currentObject()); }
// MechWarrior::getLastTarget (0x006a3180). FIX (A): no pilot, no target (the original reads its target through 0).
GameObject* lastTarget(MechWarrior* pilot) { return pilot ? pilot->getLastTarget() : nullptr; }
int32_t partIdOf(GameObject* object) { return object->partId; }
// A real from the x87 (a hook's answer, or a field loaded and stored): a signaling NaN comes out quiet.
float fromX87(float v) { return x87Copy(v); }

// The mission's pilot n (counted from 1, its +0x218), or nullptr past its count (its +0x214, compared unsigned).
// FIX (A): with no scenario the original reads its count through null; here there is none. docs/fixes.md.
MechWarrior* missionWarrior(int32_t n) {
  int32_t count = 0;
  MechWarrior** list = scenarioHooks.warriors ? scenarioHooks.warriors(&count) : nullptr;
  if (list == nullptr || n < 1 || static_cast<uint32_t>(n) > static_cast<uint32_t>(count)) return nullptr;
  return list[n];
}
// A pilot named as the radio built-ins take one: -1 the selected pilot, else the mission's pilot n.
MechWarrior* namedWarrior(int32_t n) { return n == -1 ? currentWarrior() : missionWarrior(n); }

// A memory cell of the selected pilot (its +0x2c0, four bytes each), nullptr when none. FIX (A): the original
// takes any index, and no pilot, through the pilot's block; only cells inside the pilot's own 0x1e5c bytes here
// (reads 0, writes nothing past them). docs/fixes.md.
int32_t* memoryCell(int32_t index) {
  MechWarrior* pilot = currentWarrior();
  int64_t offset = 0x2c0 + int64_t(index) * 4;
  if (pilot == nullptr || offset < 0 || offset > kMechWarriorSize - 4) return nullptr;
  return &pilotField<int32_t>(pilot, static_cast<int32_t>(offset));
}

// MCX.EXE 2.99.7.2601 @ 0x0062f950 ?execHbGetTarget@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetTarget)
// gettarget(object): its pilot's target's part id, 0 for none (and for a unit's id). In a unit's orders the
// group's point pilot's, whatever the argument.
AblAddr execHbGetTarget(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, 0);
  if (IsUnitOrder) {
    MechWarrior* point = hooks.pointPilot ? hooks.pointPilot(currentGroup()) : nullptr;
    GameObject* target = lastTarget(point);
    // FIX (A): the original reads the part id through the target without a test; none leaves 0. docs/fixes.md.
    if (target) ablPut32(tos, partIdOf(target));
  } else if (!isUnit(id)) {
    GameObject* object = objectOrCurrent(id);
    if (object && isMover(object)) {
      MechWarrior* pilot = object->getPilot();
      Assert(pilot != nullptr, 0, " execHbGetTarget:No pilot in mover! ");
      if (GameObject* target = lastTarget(pilot)) ablPut32(tos, partIdOf(target));
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}

// One mover's pilot given a target, its mover's best range worked out again for it.
void setPilotTarget(GameObject* mover, GameObject* target) {
  MechWarrior* pilot = mover->getPilot();
  if (pilot == nullptr) return;
  pilot->setCurrentTarget(target);  // MechWarrior::setCurrentTarget (0x006a32e0)
  // FIX (A): the original calls through the pilot's vehicle (its +0x64) without a test. docs/fixes.md.
  GameObject* vehicle = pilotField<GameObject*>(pilot, 0x64);
  if (vehicle && hooks.calcOptimalRange) hooks.calcOptimalRange(vehicle, nullptr);
}

// MCX.EXE 2.99.7.2601 @ 0x0062fa30 ?execHbSetTarget@@YAXPAU_SymTableNode@@@Z (execHbSetTarget)
// settarget(who, target): the pilot of an object (any class), or of each of a unit's movers, given the target
// (-1 the selected object; none when no such part).
AblAddr execHbSetTarget(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t who = ablGet32(tos);
  pop();
  nextArgument();
  int32_t targetId = ablGet32(tos);
  pop();
  GameObject* target = objectOrCurrent(targetId);
  if (isUnit(who)) {
    int32_t count = unitMovers(who);
    for (int32_t i = 0; i < count; i++) setPilotTarget(moverList[i], target);
  } else if (GameObject* object = objectOrCurrent(who)) {
    setPilotTarget(object, target);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0062fc80 ?execHbSelectWarrior@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSelectWarrior)
// selectwarrior(n): the mission's pilot n selected (none past their count); the one selected before's id, 0 for
// none.
AblAddr execHbSelectWarrior(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t n = ablGet32(tos);
  int32_t previous = currentWarrior() ? pilotField<int32_t>(currentWarrior(), 0x18) : 0;
  ablPut32(tos, previous);
  CurWarrior = missionWarrior(n);
  getCodeToken();
  return IntegerTypePtr;
}

// The selected mover's team, nullptr when it has none. FIX (A): the original calls through the team without a
// test; with none, as an object that isn't a mover. docs/fixes.md.
Team* currentTeam() { return currentObject()->getTeam(); }

// MCX.EXE 2.99.7.2601 @ 0x0062fd60 ?execHbGetContacts@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetContacts)
// getcontacts(list, a, b): the selected mover's team's contacts into the list (Team::getContacts), how many; -1
// when the selection isn't a mover.
AblAddr execHbGetContacts(AblAddr /*routineIdPtr*/) {
  getCodeToken();
  AblAddr list = refArgument();
  pop();
  nextArgument();
  int32_t a = ablGet32(tos);
  pop();
  nextArgument();
  int32_t b = ablGet32(tos);
  ablPut32(tos, -1);
  if (currentIsMover()) {
    if (Team* team = currentTeam())
      ablPut32(tos, ablTeamContacts(team, currentObject(), list, a, b));
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062ff40 ?execHbSelectContact@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSelectContact)
// selectcontact(unused, object): the object selected as the contact when the selected mover's team has it as one
// (getContactType): 0; 1 when not (the contact stays); -1 when the selection isn't a mover.
AblAddr execHbSelectContact(AblAddr /*routineIdPtr*/) {
  oneArgument();
  pop();
  nextArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, -1);
  if (currentIsMover()) {
    GameObject* object = objectOrCurrent(id);
    Team* team = object ? currentTeam() : nullptr;
    if (team && team->getContactType(object) != 0) {
      CurContact = object;
      ablPut32(tos, 0);
    } else {
      ablPut32(tos, 1);
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x0062fff0 ?execHbIsContact@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbIsContact)
// iscontact(object, how, select): the object's id when the selected mover's team has it as a contact
// (Team::isContact), selected as the contact when select isn't 0; 0 when not; -1 when the selection isn't a mover.
AblAddr execHbIsContact(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  int32_t how = ablGet32(tos);
  pop();
  nextArgument();
  int32_t select = ablGet32(tos);
  ablPut32(tos, -1);
  if (currentIsMover()) {
    GameObject* object = objectOrCurrent(id);
    Team* team = currentObject()->getTeam();
    // FIX (A): no team, or no object with that id: not a contact (the original reads both through address 0).
    if (team && object && team->isContact(object, how)) {
      ablPut32(tos, id);
      if (select) CurContact = object;
    } else {
      ablPut32(tos, 0);
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006300e0 ?execHbGetContactId@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetContactId)
// The selected contact's part id, 0 for none.
AblAddr execHbGetContactId(AblAddr /*routineIdPtr*/) {
  pushInteger(currentContact() ? partIdOf(currentContact()) : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630110 ?execHbGetContactStatus@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetContactStatus)
// getcontactstatus(tagged): the selected contact's contact type for the selected object's team, and whether
// it's tagged into the variable; 0 with no contact.
AblAddr execHbGetContactStatus(AblAddr /*routineIdPtr*/) {
  getCodeToken();
  AblAddr tagged = refArgument();
  ablPut32(tos, 0);
  ablPut32(tagged, 0);
  // FIX (A): the original reads the selection's team's number through null with no selection or no team; as
  // no contact here. docs/fixes.md.
  Team* team = currentContact() && CurObject ? currentTeam() : nullptr;
  if (team) {
    int32_t isTagged = 0;
    int32_t type = currentContact()->getContactType(team->id, isTagged);
    ablPut32(tos, type);
    ablPut32(tagged, isTagged == 1 ? 1 : 0);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006301a0 ?execHbGetContactRelativePosition@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetContactRelativePosition)
// getcontactrelativeposition(distance, facing): from the selected object to the selected contact: 0, or 1 with
// either missing (distance -1, facing 0).
AblAddr execHbGetContactRelativePosition(AblAddr /*routineIdPtr*/) {
  getCodeToken();
  AblAddr distance = refArgument();
  pop();
  AblAddr facing = refArgument();
  ablPutReal(distance, -1.0f);
  ablPut32(tos, 1);
  ablPut32(facing, 0);
  if (currentContact() && CurObject) {
    vector_3d where = currentContact()->getPosition();
    ablPutReal(distance, fromX87(currentObject()->distanceFrom(where)));
    where = currentContact()->getPosition();
    ablPutReal(facing, fromX87(currentObject()->relFacingTo(where, -1)));
    ablPut32(tos, 0);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006303f0 ?execHbGetWeapons@@YAPAU_Type@@PAU_SymTableNode@@J@Z (execHbGetWeapons)
// getweaponsready, getweaponslocked, getweaponsinrange (list, count), by the key: the selected mover's weapons
// into the list, how many; -1 when not a mover (or, in range, with no target). The pilot's target is asked for
// every time.
AblAddr execHbGetWeapons(AblAddr /*routineIdPtr*/, int32_t key) {
  getCodeToken();
  AblAddr list = refArgument();
  pop();
  nextArgument();
  int32_t count = ablGet32(tos);
  GameObject* target = lastTarget(currentWarrior());
  ablPut32(tos, -1);
  if (currentIsMover()) {
    GameObject* mover = currentObject();
    if (key == 0x2a) {
      ablPut32(tos, hooks.weaponsReady ? hooks.weaponsReady(mover, list, count) : 0);
    } else if (key == 0x2b) {
      ablPut32(tos, hooks.weaponsLocked ? hooks.weaponsLocked(mover, list, count) : 0);
    } else if (key == 0x2c && target) {
      float distance = fromX87(mover->distanceFrom(target->getPosition()));
      ablPut32(tos, hooks.weaponsInRange ? hooks.weaponsInRange(mover, list, count, distance) : 0);
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}
// The dispatcher's call: the routine's own key (execStandardRoutineCall's).
AblAddr execHbGetWeaponsByKey(AblAddr routineIdPtr) {
  return execHbGetWeapons(routineIdPtr, sym(routineIdPtr)->defn.routine.key);
}

// MCX.EXE 2.99.7.2601 @ 0x006304f0 ?execHbGetWeaponShots@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetWeaponShots)
// getweaponshots(weapon): the selected mover's shots left for it; -1 when not a mover.
AblAddr execHbGetWeaponShots(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t weapon = ablGet32(tos);
  ablPut32(tos, -1);
  if (currentIsMover()) ablPut32(tos, hooks.weaponShots ? hooks.weaponShots(currentObject(), weapon) : 0);
  getCodeToken();
  return IntegerTypePtr;
}

float fireRange(GameObject* mover, int32_t which) {
  return fromX87(hooks.fireRange ? hooks.fireRange(mover, which) : 0.0f);
}

// MCX.EXE 2.99.7.2601 @ 0x00630550 ?execHbGetWeaponRanges@@YAXPAU_SymTableNode@@@Z (execHbGetWeaponRanges)
// getweaponranges(object, ranges): a mover's ranges into three reals: its current weapon's short range (-1 with
// none, its +0x141), its fire range (worked out first when -1) and its other (getFireRange -1 and -2); 0, 0, 0 for
// anything else.
AblAddr execHbGetWeaponRanges(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  AblAddr ranges = refArgument();
  pop();
  GameObject* mover = id == -1 ? currentObject() : findPart(id);
  if (mover && isMover(mover)) {
    uint8_t weapon = classField<uint8_t>(mover, 0x141);
    if (weapon == 0xff) {
      ablPutReal(ranges, -1.0f);
    } else {
      uint8_t master = classField<InventoryStandIn*>(mover, 0x114)[weapon].masterID;
      // FIX (A): a part past MasterComponentList is read past its block in the original; -1 here (none on the
      // disc). docs/fixes.md.
      float range = -1.0f;
      if (MasterComponentList && master < NumMasterComponents)
        range = x87Copy(MasterComponentList[master].weapon.range[1]);
      ablPutReal(ranges, range);
    }
    float fire = fireRange(mover, -1);
    ablPutReal(ranges + 4, fire);
    // The original's test (fcomp, then C3) takes a NaN as equal to -1 too.
    if (fire == -1.0f || std::isnan(fire)) {
      if (hooks.calcOptimalRange) hooks.calcOptimalRange(mover, nullptr);
      ablPutReal(ranges + 4, fireRange(mover, -1));
    }
    ablPutReal(ranges + 8, fireRange(mover, -2));
  } else {
    ablPut32(ranges + 8, 0);
    ablPut32(ranges + 4, 0);
    ablPut32(ranges, 0);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00630680 ?execHbSetMoveGoal@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetMoveGoal)
// setmovegoal(how, position): the selected pilot's move goal (setMoveGoal, which may move the position: the
// array gets it back), marked set (its +0xdc8). 0.
AblAddr execHbSetMoveGoal(AblAddr /*routineIdPtr*/) {
  oneArgument();
  uint32_t how = static_cast<uint32_t>(ablGet32(tos));
  pop();
  AblAddr position = refArgument();
  if (MechWarrior* pilot = currentWarrior()) {
    vector_3d goal;
    goal.x = bitsToFloat(ablGet32(position));
    goal.y = bitsToFloat(ablGet32(position + 4));
    goal.z = bitsToFloat(ablGet32(position + 8));
    pilot->setMoveGoal(static_cast<int32_t>(how), &goal, nullptr);  // MechWarrior::setMoveGoal (0x006a3410)
    int32_t words[3];
    std::memcpy(words, &goal, sizeof words);
    ablPut32(position, words[0]);
    ablPut32(position + 4, words[1]);
    ablPut32(position + 8, words[2]);
    pilotField<int32_t>(currentWarrior(), 0xdc8) = 1;
  }
  ablPut32(tos, 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630730 ?execHbGetChallenger@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetChallenger)
// getchallenger(mover): its challenger's part id, 0 for none (and for a unit's id).
AblAddr execHbGetChallenger(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  ablPut32(tos, 0);
  if (!isUnit(id)) {
    GameObject* mover = objectOrCurrent(id);
    if (mover && isMover(mover) && hooks.challenger) {
      if (GameObject* challenger = hooks.challenger(mover)) ablPut32(tos, partIdOf(challenger));
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630810 ?execHbGetAttackers@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetAttackers)
// getattackers(list, seconds): who attacked the selected pilot in that time into the list, how many; 0 with no
// pilot.
AblAddr execHbGetAttackers(AblAddr /*routineIdPtr*/) {
  getCodeToken();
  AblAddr list = refArgument();
  pop();
  nextArgument();
  float seconds = bitsToFloat(ablGet32(tos));
  ablPut32(tos, 0);
  if (MechWarrior* pilot = currentWarrior())
    ablPut32(tos, hooks.attackers ? hooks.attackers(pilot, list, seconds) : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630890 ?execHbGetAttackerInfo@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetAttackerInfo)
// getattackerinfo(attacker): the seconds since it last attacked the selected pilot; a million when it never did
// (or for a unit's id, or with no pilot).
AblAddr execHbGetAttackerInfo(AblAddr /*routineIdPtr*/) {
  oneArgument();
  uint32_t id = static_cast<uint32_t>(ablGet32(tos));
  ablPut32(tos, 0x49742400);
  if ((id < 1 || id > 0x1ff) && currentWarrior()) {
    AttackerRecStandIn* rec = hooks.attackerInfo ? hooks.attackerInfo(currentWarrior(), id) : nullptr;
    if (rec) {
      float now = events.scenarioTime;
      ablPutReal(tos, x87Result(storeFloat(double(now) - double(rec->lastTime)), now, rec->lastTime));
    }
  }
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006308f0 ?execHbGetTimeWithoutOrders@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetTimeWithoutOrders)
// The seconds since the selected pilot's last orders (its +0x124); 0 with no pilot, or no orders time (below 0).
AblAddr execHbGetTimeWithoutOrders(AblAddr /*routineIdPtr*/) {
  pushReal(0.0f);
  if (MechWarrior* pilot = currentWarrior()) {
    float since = pilotField<float>(pilot, 0x124);
    if (!(since < 0.0f) && !std::isnan(since)) {
      float now = events.scenarioTime;
      ablPutReal(tos, x87Result(storeFloat(double(now) - double(since)), now, since));
    }
  }
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630940 ?execHbSetChallenger@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetChallenger)
// setchallenger(mover, challenger): the mover's challenger set (none when no such part): 0; -1 for a unit's id as
// the challenger, -2 when the first isn't a mover.
AblAddr execHbSetChallenger(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t moverId = ablGet32(tos);
  pop();
  nextArgument();
  int32_t challengerId = ablGet32(tos);
  ablPut32(tos, 0);
  if (isUnit(challengerId)) {
    ablPut32(tos, -1);
  } else {
    GameObject* challenger = objectOrCurrent(challengerId);
    GameObject* mover = objectOrCurrent(moverId);
    if (mover && isMover(mover)) {
      if (hooks.setChallenger) hooks.setChallenger(mover, challenger);
    } else {
      ablPut32(tos, -2);
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630a20 ?execHbSetMemoryInteger@@YAXPAU_SymTableNode@@@Z (execHbSetMemoryInteger)
// setintegermemory(cell, value): the selected pilot's memory cell.
AblAddr execHbSetMemoryInteger(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t index = ablGet32(tos);
  pop();
  nextArgument();
  int32_t value = ablGet32(tos);
  pop();
  if (int32_t* cell = memoryCell(index)) *cell = value;
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00630a70 ?execHbSetMemoryReal@@YAXPAU_SymTableNode@@@Z (execHbSetMemoryReal)
// setrealmemory(cell, value): the same cells as reals.
AblAddr execHbSetMemoryReal(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t index = ablGet32(tos);
  pop();
  nextArgument();
  float value = x87Copy(bitsToFloat(ablGet32(tos)));
  pop();
  if (int32_t* cell = memoryCell(index)) std::memcpy(cell, &value, 4);
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00630ad0 ?execHbHasMoveGoal@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbHasMoveGoal)
// Whether the selected pilot has a move goal: set (its +0xdc8) and not -1 (its +0xda4).
AblAddr execHbHasMoveGoal(AblAddr /*routineIdPtr*/) {
  MechWarrior* pilot = currentWarrior();
  bool has = pilot && pilotField<int32_t>(pilot, 0xdc8) != 0 && pilotField<int32_t>(pilot, 0xda4) != -1;
  pushInteger(has ? 1 : 0);
  getCodeToken();
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630b20 ?execHbHasMovePath@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbHasMovePath)
// Whether the selected pilot has a move path and no move goal set.
AblAddr execHbHasMovePath(AblAddr /*routineIdPtr*/) {
  bool has = false;
  if (MechWarrior* pilot = currentWarrior()) {
    void* path = pilot->getMovePath();  // MechWarrior::getMovePath (0x006a3700)
    has = path != nullptr && pilotField<int32_t>(currentWarrior(), 0xdc8) == 0;
  }
  pushInteger(has ? 1 : 0);
  getCodeToken();
  return BooleanTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630b80 ?execHbSortWeapons@@YAXPAU_SymTableNode@@@Z (execHbSortWeapons)
// sortweapons(list, a, b): the selected mover's weapons in the list sorted (Mover::sortWeapons, with 50 words of
// its own to work in).
AblAddr execHbSortWeapons(AblAddr /*routineIdPtr*/) {
  getCodeToken();
  AblAddr list = refArgument();
  pop();
  nextArgument();
  int32_t a = ablGet32(tos);
  pop();
  nextArgument();
  int32_t b = ablGet32(tos);
  pop();
  if (CurObject && isMover(currentObject())) {
    int32_t scratch[50] = {};
    if (hooks.sortWeapons) hooks.sortWeapons(currentObject(), list, scratch, a, b, 1);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00630d10 ?execHbGetVisualRange@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetVisualRange)
// getvisualrange(mover): how far it sees; -1 for a unit's id. Anything not a mover leaves the argument there, as
// the real's bits.
AblAddr execHbGetVisualRange(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  if (isUnit(id)) {
    ablPutReal(tos, -1.0f);
  } else {
    GameObject* mover = objectOrCurrent(id);
    if (mover && isMover(mover)) ablPutReal(tos, fromX87(hooks.visualRange ? hooks.visualRange(mover) : 0.0f));
  }
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630d90 ?execHbGetMemoryInteger@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetMemoryInteger)
// getintegermemory(cell): the selected pilot's memory cell.
AblAddr execHbGetMemoryInteger(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t* cell = memoryCell(ablGet32(tos));
  ablPut32(tos, cell ? *cell : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630dc0 ?execHbGetMemoryReal@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetMemoryReal)
// getrealmemory(cell): the cell as a real.
AblAddr execHbGetMemoryReal(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t* cell = memoryCell(ablGet32(tos));
  ablPutReal(tos, cell ? x87Copy(bitsToFloat(*cell)) : 0.0f);
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630df0 ?execHbGetAlarmTriggers@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetAlarmTriggers)
// getalarmtriggers(list): what set off the alarm the selected pilot's brain runs for, into the list; how many.
AblAddr execHbGetAlarmTriggers(AblAddr /*routineIdPtr*/) {
  getCodeToken();
  AblAddr list = refArgument();
  ablPut32(tos, ablAlarmTriggers(currentWarrior(), CurAlarm, list));
  getCodeToken();
  return IntegerTypePtr;
}

// gettacorder's and getlasttacorder's: a mover's pilot's order at that offset, its parameters into the two
// variables (TacticalOrder::getParamData): what that gives; 0 for a unit's id or anything else. The object's id
// stays on ABL's stack under the answer (the original never pops it): each call leaves a word there.
AblAddr tacOrder(int32_t offset) {
  oneArgument();
  int32_t id = ablGet32(tos);
  AblAddr reals = refArgument();
  pop();
  AblAddr ints = refArgument();
  ablPut32(tos, 0);
  if (!isUnit(id)) {
    GameObject* mover = objectOrCurrent(id);
    if (mover && isMover(mover)) {
      if (MechWarrior* pilot = mover->getPilot())
        ablPut32(tos, ablTacOrderParams(pilot, offset, reals, ints));
    }
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00630ff0 ?execHbGetTacOrder@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetTacOrder)
// gettacorder(mover, reals, ints): its pilot's current order (its +0x94c).
AblAddr execHbGetTacOrder(AblAddr /*routineIdPtr*/) { return tacOrder(0x94c); }

// MCX.EXE 2.99.7.2601 @ 0x006310d0 ?execHbGetLastTacOrder@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetLastTacOrder)
// getlasttacorder(mover, reals, ints): its pilot's last order (its +0x814).
AblAddr execHbGetLastTacOrder(AblAddr /*routineIdPtr*/) { return tacOrder(0x814); }

// MCX.EXE 2.99.7.2601 @ 0x006311f0 ?execHbWait@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbWait)
// orderwait(seconds, flag): the selected pilot ordered to wait, the seconds rounded to nearest (the original's
// own: add 1.5 * 2^52, keep the double's low word). A unit's orders stop the game (not supported).
AblAddr execHbWait(AblAddr /*routineIdPtr*/) {
  oneArgument();
  float seconds = bitsToFloat(ablGet32(tos));
  pop();
  nextArgument();
  int32_t flag = ablGet32(tos) == 1 ? 1 : 0;
  int32_t result = 0;
  if (IsUnitOrder) {
    Fatal(0, " Team orderwait needs support ", nullptr);
  } else {
    double sum = double(seconds) + 6755399441055744.0;
    uint64_t sumBits;
    std::memcpy(&sumBits, &sum, 8);
    int32_t rounded = static_cast<int32_t>(static_cast<uint32_t>(sumBits));
    result = hooks.orderWait ? hooks.orderWait(currentWarrior(), 0, 1, rounded, flag) : 0;
  }
  ablPut32(tos, result);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00631290 ?execHbSetAttackRadius@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbSetAttackRadius)
// setattackradius(radius): the selected pilot's (its +0x2bc); the one before.
AblAddr execHbSetAttackRadius(AblAddr /*routineIdPtr*/) {
  oneArgument();
  // FIX (A): with no pilot the original swaps through null; the argument stays here. docs/fixes.md.
  if (MechWarrior* pilot = currentWarrior()) {
    float radius = x87Copy(bitsToFloat(ablGet32(tos)));
    float& field = pilotField<float>(pilot, 0x2bc);
    ablPutReal(tos, x87Copy(field));
    field = radius;
  }
  getCodeToken();
  return RealTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006312d0 ?execHbMoveToPoint@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbMoveToPoint)
// ordermoveto(position, flag): the selected pilot (or, in a unit's orders, the group) ordered there: what the
// order gives.
AblAddr execHbMoveToPoint(AblAddr /*routineIdPtr*/) {
  getCodeToken();
  AblAddr position = refArgument();
  pop();
  nextArgument();
  uint32_t flag = ablGet32(tos) == 1 ? 1 : 0;
  vector_3d goal;
  goal.x = bitsToFloat(ablGet32(position));
  goal.y = bitsToFloat(ablGet32(position + 4));
  goal.z = bitsToFloat(ablGet32(position + 8));
  int32_t result = 0;
  if (IsUnitOrder)
    result = hooks.groupMoveToPoint ? hooks.groupMoveToPoint(currentGroup(), 1, 1, goal, flag) : 0;
  else
    result = hooks.orderMoveToPoint ? hooks.orderMoveToPoint(currentWarrior(), 0, 1, 1, goal, -1, flag) : 0;
  ablPut32(tos, result);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006313a0 ?execHbMoveToObject@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbMoveToObject)
// ordermovetoobject(object, flag): ordered to the object (the unit's order takes 1 for the flag): what the order
// gives; 1 for a unit's id or no such object.
AblAddr execHbMoveToObject(AblAddr /*routineIdPtr*/) {
  oneArgument();
  uint32_t id = static_cast<uint32_t>(ablGet32(tos));
  pop();
  nextArgument();
  uint32_t flag = ablGet32(tos) == 1 ? 1 : 0;
  GameObject* object = (id >= 1 && id <= 0x1ff) ? nullptr : objectOrCurrent(static_cast<int32_t>(id));
  if (object == nullptr) {
    ablPut32(tos, 1);
  } else if (IsUnitOrder) {
    ablPut32(tos, hooks.groupMoveToObject ? hooks.groupMoveToObject(currentGroup(), 1, 1, object, 1) : 0);
  } else {
    ablPut32(tos, hooks.orderMoveToObject ? hooks.orderMoveToObject(currentWarrior(), 0, 1, 1, object, -1, flag)
                                          : 0);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00631480 ?execHbMoveToContact@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbMoveToContact)
// ordermovetocontact(flag): ordered to the selected contact: what the order gives; -1 with no contact.
AblAddr execHbMoveToContact(AblAddr /*routineIdPtr*/) {
  oneArgument();
  uint32_t flag = ablGet32(tos) == 1 ? 1 : 0;
  int32_t result = -1;
  if (GameObject* contact = currentContact()) {
    if (IsUnitOrder)
      result = hooks.groupMoveToObject ? hooks.groupMoveToObject(currentGroup(), 1, 1, contact, 1) : 0;
    else
      result = hooks.orderMoveToObject ? hooks.orderMoveToObject(currentWarrior(), 0, 1, 1, contact, -1, flag) : 0;
  }
  ablPut32(tos, result);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00631510 ?execHbOrderPowerDown@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbOrderPowerDown)
// orderpowerdown: the selected pilot (or the unit's group) powered down, as TacOrderOrigin says; what that gives.
AblAddr execHbOrderPowerDown(AblAddr /*routineIdPtr*/) {
  pushInteger(0);
  if (IsUnitOrder)
    ablPut32(tos, hooks.groupPowerDown ? hooks.groupPowerDown(currentGroup(), TacOrderOrigin) : 0);
  else
    ablPut32(tos, hooks.orderPowerDown ? hooks.orderPowerDown(currentWarrior(), 0, TacOrderOrigin) : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00631570 ?execHbOrderPowerUp@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbOrderPowerUp)
// orderpowerup: the same, powered up.
AblAddr execHbOrderPowerUp(AblAddr /*routineIdPtr*/) {
  pushInteger(0);
  if (IsUnitOrder)
    ablPut32(tos, hooks.groupPowerUp ? hooks.groupPowerUp(currentGroup(), TacOrderOrigin) : 0);
  else
    ablPut32(tos, hooks.orderPowerUp ? hooks.orderPowerUp(currentWarrior(), 0, TacOrderOrigin) : 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006315d0 ?execHbOrderAttackObject@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbOrderAttackObject)
// orderattackobject(object, a, b, c, flag): ordered to attack it (0: no target; the flag as 0x10): what the order
// gives; 1 for a unit's id.
AblAddr execHbOrderAttackObject(AblAddr /*routineIdPtr*/) {
  oneArgument();
  uint32_t id = static_cast<uint32_t>(ablGet32(tos));
  pop();
  nextArgument();
  int32_t a = ablGet32(tos);
  pop();
  nextArgument();
  int32_t b = ablGet32(tos);
  pop();
  nextArgument();
  int32_t c = ablGet32(tos);
  pop();
  nextArgument();
  uint32_t flag = ablGet32(tos) != 0 ? 0x10 : 0;
  if (id >= 1 && id <= 0x1ff) {
    ablPut32(tos, 1);
  } else {
    GameObject* target = id > 0 ? findPart(static_cast<int32_t>(id)) : nullptr;
    int32_t result = 0;
    if (IsUnitOrder)
      result = hooks.groupAttackObject ? hooks.groupAttackObject(currentGroup(), 1, target, a, b, c, -1, flag) : 0;
    else
      result = hooks.orderAttackObject
                   ? hooks.orderAttackObject(currentWarrior(), 0, 1, target, a, b, c, -1, flag)
                   : 0;
    ablPut32(tos, result);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00631700 ?execHbOrderAttackContact@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbOrderAttackContact)
// orderattackcontact(a, b, c, flag): the selected pilot ordered to attack the selected contact (in a unit's orders
// too): what the order gives; -2 with no contact.
AblAddr execHbOrderAttackContact(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t a = ablGet32(tos);
  pop();
  nextArgument();
  int32_t b = ablGet32(tos);
  pop();
  nextArgument();
  int32_t c = ablGet32(tos);
  pop();
  nextArgument();
  uint32_t flag = ablGet32(tos) != 0 ? 0x10 : 0;
  int32_t result = -2;
  if (GameObject* contact = currentContact())
    result = hooks.orderAttackObject ? hooks.orderAttackObject(currentWarrior(), 0, 1, contact, a, b, c, -1, flag)
                                     : 0;
  ablPut32(tos, result);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632d60 ?execHbSetRadio@@YAXPAU_SymTableNode@@@Z (execHbSetRadio)
// setradio(pilot, on): a pilot's radio (its +0x1e4c) on or off (-1 the selected pilot, else the mission's n).
AblAddr execHbSetRadio(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t n = ablGet32(tos);
  pop();
  nextArgument();
  int32_t on = ablGet32(tos) == 1 ? 1 : 0;
  pop();
  if (MechWarrior* pilot = namedWarrior(n)) {
    if (Radio* radio = pilotField<Radio*>(pilot, 0x1e4c)) radio->enabled = on;
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00632e00 ?execHbPlaySpeech@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbPlaySpeech)
// playspeech(pilot, message): the pilot's radio message played (as setradio names pilots). 0.
AblAddr execHbPlaySpeech(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t n = ablGet32(tos);
  pop();
  nextArgument();
  int32_t message = ablGet32(tos);
  if (MechWarrior* pilot = namedWarrior(n)) {
    pilot->radioMessage(message, 1);  // MechWarrior::radioMessage (0x006a2280)
  }
  ablPut32(tos, 0);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00632fd0 ?execHbObjWithdraw@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbObjWithdraw)
// orderwithdraw: the selected pilot (or the unit's group) ordered to withdraw (to 0, 0, 0): 0; -1 with no group,
// -2 with no pilot. It pushes two words (the original's): each call leaves one on ABL's stack.
AblAddr execHbObjWithdraw(AblAddr /*routineIdPtr*/) {
  pushInteger(0);
  pushInteger(0);
  vector_3d nowhere;
  nowhere.x = nowhere.y = nowhere.z = 0.0f;
  if (IsUnitOrder) {
    if (currentGroup()) {
      if (hooks.groupWithdraw) hooks.groupWithdraw(currentGroup(), 1, nowhere);
    } else {
      ablPut32(tos, -1);
    }
  } else if (currentWarrior()) {
    if (hooks.orderWithdraw) hooks.orderWithdraw(currentWarrior(), 0, 1, nowhere);
  } else {
    ablPut32(tos, -2);
  }
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x00633230 ?execHbGetWeaponAmmo@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetWeaponAmmo)
// getweaponammo(mover, weapon): its shots left for the weapon (the number through a real first: past 2^24 it
// rounds); -1 when not a mover.
AblAddr execHbGetWeaponAmmo(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  float weapon = static_cast<float>(ablGet32(tos));
  GameObject* mover = findPart(id);
  if (mover && isMover(mover))
    ablPut32(tos, hooks.weaponShots ? hooks.weaponShots(mover, crt_ftol(weapon)) : 0);
  else
    ablPut32(tos, -1);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006332e0 ?execHbGetSensors@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetSensors)
// getsensorsworking(mover): whether its sensors work (SensorSystem::enabled); -1 when not a mover or with none.
AblAddr execHbGetSensors(AblAddr /*routineIdPtr*/) {
  oneArgument();
  GameObject* mover = findPart(ablGet32(tos));
  SensorSystem* sensor = mover && isMover(mover) ? classField<SensorSystem*>(mover, 0x128) : nullptr;
  if (sensor)
    ablPut32(tos, sensor->enabled());
  else
    ablPut32(tos, -1);
  getCodeToken();
  return IntegerTypePtr;
}

// MCX.EXE 2.99.7.2601 @ 0x006348f0 ?execHbRefit@@YAXPAU_SymTableNode@@@Z (execHbRefit)
// orderrefit(bay, how): the selected mover's pilot ordered to refit from a part of class 2 (a refit vehicle's
// bay).
AblAddr execHbRefit(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  nextArgument();
  uint32_t how = static_cast<uint32_t>(ablGet32(tos));
  pop();
  if (CurObject && isMover(currentObject())) {
    if (MechWarrior* pilot = currentObject()->getPilot()) {
      GameObject* bay = findPart(id);
      if (bay && bay->objectClass == 2 && hooks.orderRefit) hooks.orderRefit(pilot, 1, bay, how);
    }
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00635220 ?execHbLoadElementals@@YAXPAU_SymTableNode@@@Z (execHbLoadElementals)
// orderloadelementals(carrier): the selected elemental (class 4) ordered into a carrier (a vehicle, class 3,
// that carries them: its +0x8e8).
AblAddr execHbLoadElementals(AblAddr /*routineIdPtr*/) {
  oneArgument();
  int32_t id = ablGet32(tos);
  pop();
  if (CurObject && currentObject()->objectClass == 4) {
    GameObject* carrier = findPart(id);
    if (carrier && carrier->objectClass == 3 && classField<void*>(carrier, 0x8e8) != nullptr) {
      MechWarrior* pilot = currentObject()->getPilot();
      if (hooks.orderLoadIntoCarrier) hooks.orderLoadIntoCarrier(pilot, 1, carrier, 0);
    }
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00635290 ?execHbDeployElementals@@YAXPAU_SymTableNode@@@Z (execHbDeployElementals)
// orderdeployelementals(arg): the selected carrier (a vehicle with elementals, its +0x8e8) ordered to let them
// out.
AblAddr execHbDeployElementals(AblAddr /*routineIdPtr*/) {
  oneArgument();
  uint32_t arg = static_cast<uint32_t>(ablGet32(tos));
  pop();
  if (CurObject && currentObject()->objectClass == 3 && classField<void*>(currentObject(), 0x8e8) != nullptr) {
    MechWarrior* pilot = currentObject()->getPilot();
    if (hooks.orderDeployElementals) hooks.orderDeployElementals(pilot, 1, arg);
  }
  getCodeToken();
  return 0;
}
}  // namespace

// Team::statusCount (0x00698180) on an array of counts at an ABL address (it adds one to a slot of the nine for each
// mover). FIX (A): only the slots that are ABL's memory are read and written back (the original writes into them
// wherever they are).
void ablTeamStatusCount(Team* team, AblAddr counts) {
  int32_t values[9] = {};
  bool inMemory[9];
  for (int32_t i = 0; i < 9; i++) {
    inMemory[i] = ablIsMemory(counts + 4u * static_cast<uint32_t>(i), 4);
    if (inMemory[i]) values[i] = ablGet32(counts + 4u * static_cast<uint32_t>(i));
  }
  team->statusCount(values);
  for (int32_t i = 0; i < 9; i++)
    if (inMemory[i]) ablPut32(counts + 4u * static_cast<uint32_t>(i), values[i]);
}
// Team::getContacts (its vtable +0x24) into an array at an ABL address: how many. The team's lists hold no more than
// 1006 entries (team.h), so the buffer holds what it can write. FIX (A): each id is written only where it is ABL's
// memory (the original writes them all, past a short array).
int32_t ablTeamContacts(Team* team, GameObject* looker, AblAddr list, int32_t flags, int32_t sortType) {
  int32_t ids[1024] = {};
  const int32_t n = team->getContacts(looker, ids, flags, sortType);
  for (int32_t i = 0; i < n && i < 1024; i++) {
    AblAddr slot = list + 4u * static_cast<uint32_t>(i);
    if (ablIsMemory(slot, 4)) ablPut32(slot, ids[i]);
  }
  return n;
}

// MechWarrior::getAlarmTriggers (0x006a7410): the causes of an alarm this round into a list at an ABL address, how
// many. FIX (A): no pilot or an alarm that isn't one of the pilot's 0x11 is none (the original reads the pilot's
// block through address 0 or past its alarms); each cause is written only where it is ABL's memory (the original
// writes them all).
int32_t ablAlarmTriggers(MechWarrior* pilot, int32_t alarm, AblAddr list) {
  if (pilot == nullptr || alarm < 0 || alarm >= NUM_ALARMS) return 0;
  uint32_t causes[0x100] = {};
  const int32_t n = pilot->getAlarmTriggers(alarm, causes);
  for (int32_t i = 0; i < n; i++) {
    AblAddr slot = list + 4u * static_cast<uint32_t>(i);
    if (ablIsMemory(slot, 4)) ablPut32(slot, static_cast<int32_t>(causes[i]));
  }
  return n;
}
// TacticalOrder::getParamData (0x006c5830) on the pilot's order at that offset (+0x94c its current one, +0x814 its
// last), its parameters into the two variables at ABL addresses (a time, and up to 14 words). FIX (A): each word is
// written only where it is ABL's memory (the original writes all of those it has, past a short array).
int32_t ablTacOrderParams(MechWarrior* pilot, int32_t offset, AblAddr reals, AblAddr ints) {
  TacticalOrder& order = offset == 0x814 ? pilot->lastTacOrder : pilot->curTacOrder;
  float time = 0;
  int32_t words[14] = {};
  const bool timeThere = ablIsMemory(reals, 4);
  bool wordThere[14];
  if (timeThere) {
    const int32_t bits = ablGet32(reals);
    std::memcpy(&time, &bits, 4);
  }
  for (int32_t i = 0; i < 14; i++) {
    wordThere[i] = ablIsMemory(ints + 4u * static_cast<uint32_t>(i), 4);
    if (wordThere[i]) words[i] = ablGet32(ints + 4u * static_cast<uint32_t>(i));
  }
  const int32_t code = order.getParamData(&time, words);
  if (timeThere) {
    int32_t bits;
    std::memcpy(&bits, &time, 4);
    ablPut32(reals, bits);
  }
  for (int32_t i = 0; i < 14; i++)
    if (wordThere[i]) ablPut32(ints + 4u * static_cast<uint32_t>(i), words[i]);
  return code;
}

// The built-ins by their keys (the dispatcher's, execStandardRoutineCall); null for those not ported yet.
AblGameRoutine ablGameRoutines[0xc9] = {
    nullptr, nullptr, nullptr, nullptr,  // 0x00
    nullptr, nullptr, nullptr, nullptr,  // 0x04
    nullptr, nullptr, nullptr, nullptr,  // 0x08
    nullptr, nullptr, nullptr, nullptr,  // 0x0c
    nullptr, nullptr, nullptr, execHbGetId,  // 0x10
    nullptr, nullptr, nullptr, nullptr,  // 0x14
    execHbSelectWarrior, execHbSelectObject, execHbGetContacts, execHbGetEnemyCount,  // 0x18
    execHbSelectContact, execHbGetContactId, execHbIsContact, execHbGetContactStatus,  // 0x1c
    execHbGetContactRelativePosition, nullptr, nullptr, nullptr,  // 0x20
    nullptr, nullptr, nullptr, nullptr,  // 0x24
    execHbGetTarget, execHbSetTarget, execHbGetWeaponsByKey, execHbGetWeaponsByKey,  // 0x28
    execHbGetWeaponsByKey, execHbGetWeaponShots, execHbGetWeaponRanges, execHbGetObjectPosition,  // 0x2c
    execHbGetMemoryInteger, execHbGetMemoryReal, execHbGetAlarmTriggers, execHbGetChallenger,  // 0x30
    execHbGetFireRanges, execHbGetAttackers, execHbGetAttackerInfo, execHbSetChallenger,  // 0x34
    execHbGetTimeWithoutOrders, execHbSetRadio, nullptr, nullptr,  // 0x38
    nullptr, nullptr, execHbSetMoveGoal, execHbSetMemoryInteger,  // 0x3c
    execHbSetMemoryReal, nullptr, nullptr, nullptr,  // 0x40
    nullptr, nullptr, nullptr, nullptr,  // 0x44
    execHbHasMoveGoal, execHbHasMovePath, execHbSortWeapons, nullptr,  // 0x48
    nullptr, execHbGetVisualRange, execHbGetUnitMates, execHbGetTacOrder,  // 0x4c
    execHbGetLastTacOrder, nullptr, nullptr, execHbWait,  // 0x50
    execHbMoveToPoint, execHbMoveToObject, execHbMoveToContact, nullptr,  // 0x54
    nullptr, execHbOrderPowerUp, execHbOrderPowerDown, execHbOrderAttackObject,  // 0x58
    execHbOrderAttackContact, nullptr, nullptr, nullptr,  // 0x5c
    nullptr, execHbObjWithdraw, nullptr, nullptr,  // 0x60
    nullptr, execHbDamageObject, execHbSetAttackRadius, nullptr,  // 0x64
    nullptr, nullptr, execHbObjectChangeSides, execHbDistanceToObject,  // 0x68
    execHbDistanceToPosition, execHbObjectSuicide, execHbObjectCreate, execHbObjectExists,  // 0x6c
    execHbObjectStatus, execHbObjectVisible, execHbObjectClass, execHbObjectSide,  // 0x70
    execHbObjectCommander, execHbSetTimer, nullptr, execHbEndTimer,  // 0x74
    execHbSetObjectiveTimer, execHbCheckObjectiveTimer, execHbSetObjectiveStatus, execHbCheckObjectiveStatus,  // 0x78
    execHbSetObjectiveType, execHbCheckObjectiveType, execHbPlayDigitalMusic, execHbStopMusic,  // 0x7c
    execHbPlaySoundEffect, execHbPlayVideo, execHbPlaySpeech, execHbPlayBetty,  // 0x80
    execHbSetObjActive, execHbObjInWithdraw, execHbObjTypeId, nullptr,  // 0x84
    nullptr, execHbGetWeaponAmmo, execHbObjectStatusCount, execHbInArea,  // 0x88
    nullptr, execHbRelPosObject, execHbGetSensors, execHbGetBRValue,  // 0x8c
    nullptr, execHbGetArmor, nullptr, execHbGetPilotId,  // 0x90
    execHbGetPilotWounds, execHbSetPilotWounds, execHbGetObjActive, nullptr,  // 0x94
    execHbGetObjDmgPts, execHbGetObjDamage, execHbSetObjDamage, nullptr,  // 0x98
    nullptr, execHbSetObjectivePos, nullptr, nullptr,  // 0x9c
    execHbSetPotentialContact, execHbSetSensorRange, execHbSetTonnage, nullptr,  // 0xa0
    execHbSetExplDmg, execHbSetExplRad, execHbGetSalvage, execHbSetSalvage,  // 0xa4
    execHbSetSalvageStatus, execHbSetAnimation, execHbSetRevealed, execHbRefit,  // 0xa8
    execHbCaptureObject, execHbSetCaptured, execHbSetCaptureable, execHbIsCaptured,  // 0xac
    execHbIsCapturable, execHbWasEverCapturable, execHbSetBuildingName, execHbCallStrike,  // 0xb0
    execHbLoadElementals, execHbDeployElementals, execHbAddPrisoner, execHbSetTrainSpeed,  // 0xb4
    execHbLockGateOpen, execHbLockGateClosed, execHbReleaseGateLock, execHbIsGateOpen,  // 0xb8
    execHbCallStrikeEx, execHbGetUnitStatus, execHbRepair, execHbGetFixed,  // 0xbc
    execHbGetRepairState, execHbIsTeamTargeting, nullptr, nullptr,  // 0xc0
    execHbGetHomeTeam, execHbSetStrikes, execHbGetStrikes, nullptr,  // 0xc4
    execHbAddStrikes,  // 0xc8
};

// The built-ins the dispatcher has no key for: never called; preserved.
const AblPreservedRoutine ablPreservedGameRoutines[kAblPreservedRoutines] = {
    {0x006333d0, execHbSetBRValue},
    {0x006334e0, execHbGetMaxArmor},
    {0x006339e0, execHbGetMaxDmg},
};
