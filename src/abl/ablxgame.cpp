// abl\Ablxstd, continued: the built-ins that reach the game's objects (the original's L:\mcx\abl\Ablxstd.cpp,
// its execHb functions). MC1-54 ports the object queries and the mission's own built-ins; the units' properties
// (MC1-66) and the pilots (MC1-67) follow. Each runs through ablGameRoutines by its key. Calls into classes not
// ported yet go through ablGameHooks (abl/ablgame.h). docs/abl.md, "The game's built-ins".
#include "abl/ablgame.h"

#include <cfloat>
#include <cmath>
#include <cstring>

#include "Lib/aError.h"
#include "Object/artlry.h"
#include "Object/gameobj.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "crt/ftol.h"
#include "crt/x87.h"
#include "gui/asystem.h"

AblGameHooks ablGameHooks;
GameObject* moverList[kMoverListSize] = {};                        // 0x007d82b8
float WeaponRange[3] = {250.0f, 500.0f, 1000.0f};                   // 0x00791888
TeamStandIn* alliedTeam = nullptr;                                  // 0x007e493c
CreatedPartRoster createdPartRoster[kCreatedPartRosterSize] = {};   // 0x00808ca8
int32_t currentCreatorPart = 0;                                     // 0x00809438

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
// The stand-in is the team until Team is ported (the hooks get the same pointer the game keeps).
Team* asTeam(TeamStandIn* team) { return reinterpret_cast<Team*>(team); }
GameObject* asGameObject(BaseObject* object) { return static_cast<GameObject*>(object); }
GameObject* findPart(int32_t partId) { return asGameObject(objectList->findObjectFromPart(partId)); }
GameObject* currentObject() { return asGameObject(static_cast<BaseObject*>(CurObject)); }
// A part id, or -1 for the object the script has selected.
GameObject* objectOrCurrent(int32_t partId) { return partId == -1 ? currentObject() : findPart(partId); }

int32_t groupMovers(int32_t commander, int32_t group) {
  return hooks.groupMovers ? hooks.groupMovers(commander, group, moverList) : 0;
}
int32_t teamRoster(TeamStandIn* team) { return hooks.teamRoster ? hooks.teamRoster(asTeam(team), moverList) : 0; }
int32_t teamEnemyCount(Team* team) { return hooks.teamEnemyCount ? hooks.teamEnemyCount(team) : 0; }
void teamScanBattlefield(TeamStandIn* team) {
  if (hooks.teamScanBattlefield) hooks.teamScanBattlefield(asTeam(team));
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
      ablPut32(tos, teamEnemyCount(asTeam(innerSphereTeam)));
    else if (id == 0x1f5)
      ablPut32(tos, teamEnemyCount(asTeam(clanTeam)));
    else if (id == 0x1f6 && alliedTeam)
      ablPut32(tos, teamEnemyCount(asTeam(alliedTeam)));
  } else if (GameObject* object = objectOrCurrent(id)) {
    int32_t cls = object->objectClass;
    if (cls == 2 || cls == 3 || cls == 4 || cls == 8) {
      ablPut32(tos, teamEnemyCount(object->getTeam()));
    } else if (cls == 7 || cls == 0x10 || cls == 0x1b) {
      int32_t side = object->getAlignment();
      if (side == -1)
        ablPut32(tos, teamEnemyCount(asTeam(clanTeam)));
      else if (side == 1)
        ablPut32(tos, teamEnemyCount(asTeam(innerSphereTeam)));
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
      TeamStandIn* team = id == 0x1f4 ? innerSphereTeam : id == 0x1f6 ? alliedTeam : id == 0x1f5 ? clanTeam : nullptr;
      if (team && hooks.teamStatusCount) hooks.teamStatusCount(asTeam(team), counts);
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
  TeamStandIn* team = id == 0x1f4 ? innerSphereTeam : id == 0x1f6 ? alliedTeam : id == 0x1f5 ? clanTeam : nullptr;
  int32_t targeting = 0;
  if (team && hooks.teamIsTargeting) targeting = hooks.teamIsTargeting(asTeam(team), target, attacker);
  pushInteger(targeting != 0 ? 1 : 0);
  getCodeToken();
  return BooleanTypePtr;
}

// A commander and a kind of strike (0 small, 1 large, 2 sensor, 3 camera drone) that exist.
bool strikeKind(int32_t commander, int32_t kind) {
  int32_t commanders = hooks.numCommanders ? hooks.numCommanders() : 0;
  return commander > -1 && commander < commanders && kind > -1 && kind < 4;
}
int32_t strikesLeft(int32_t commander, int32_t kind) {
  int32_t* left = artilleryHooks.strikesLeft ? artilleryHooks.strikesLeft(commander, kind) : nullptr;
  return left ? *left : 0;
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
  if (strikeKind(commander, kind) && hooks.setStrikes) hooks.setStrikes(commander, kind, count);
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
    if (hooks.setStrikes) hooks.setStrikes(commander, kind, total);
  }
  getCodeToken();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006368d0 ?execHbGetHomeTeam@@YAPAU_Type@@PAU_SymTableNode@@@Z (execHbGetHomeTeam)
// The player's team as a unit id (500 to 502).
AblAddr execHbGetHomeTeam(AblAddr /*routineIdPtr*/) {
  pushInteger(static_cast<int32_t>(static_cast<uint32_t>(homeTeam->number) + 0x1f4u));
  getCodeToken();
  return IntegerTypePtr;
}
}  // namespace

// The built-ins by their keys (the dispatcher's, execStandardRoutineCall); null for those not ported yet.
AblGameRoutine ablGameRoutines[0xc9] = {
    nullptr, nullptr, nullptr, nullptr,  // 0x00
    nullptr, nullptr, nullptr, nullptr,  // 0x04
    nullptr, nullptr, nullptr, nullptr,  // 0x08
    nullptr, nullptr, nullptr, nullptr,  // 0x0c
    nullptr, nullptr, nullptr, execHbGetId,  // 0x10
    nullptr, nullptr, nullptr, nullptr,  // 0x14
    nullptr, execHbSelectObject, nullptr, execHbGetEnemyCount,  // 0x18
    nullptr, nullptr, nullptr, nullptr,  // 0x1c
    nullptr, nullptr, nullptr, nullptr,  // 0x20
    nullptr, nullptr, nullptr, nullptr,  // 0x24
    nullptr, nullptr, nullptr, nullptr,  // 0x28
    nullptr, nullptr, nullptr, execHbGetObjectPosition,  // 0x2c
    nullptr, nullptr, nullptr, nullptr,  // 0x30
    execHbGetFireRanges, nullptr, nullptr, nullptr,  // 0x34
    nullptr, nullptr, nullptr, nullptr,  // 0x38
    nullptr, nullptr, nullptr, nullptr,  // 0x3c
    nullptr, nullptr, nullptr, nullptr,  // 0x40
    nullptr, nullptr, nullptr, nullptr,  // 0x44
    nullptr, nullptr, nullptr, nullptr,  // 0x48
    nullptr, nullptr, execHbGetUnitMates, nullptr,  // 0x4c
    nullptr, nullptr, nullptr, nullptr,  // 0x50
    nullptr, nullptr, nullptr, nullptr,  // 0x54
    nullptr, nullptr, nullptr, nullptr,  // 0x58
    nullptr, nullptr, nullptr, nullptr,  // 0x5c
    nullptr, nullptr, nullptr, nullptr,  // 0x60
    nullptr, nullptr, nullptr, nullptr,  // 0x64
    nullptr, nullptr, execHbObjectChangeSides, execHbDistanceToObject,  // 0x68
    execHbDistanceToPosition, execHbObjectSuicide, execHbObjectCreate, execHbObjectExists,  // 0x6c
    execHbObjectStatus, execHbObjectVisible, execHbObjectClass, execHbObjectSide,  // 0x70
    execHbObjectCommander, execHbSetTimer, nullptr, execHbEndTimer,  // 0x74
    execHbSetObjectiveTimer, execHbCheckObjectiveTimer, execHbSetObjectiveStatus, execHbCheckObjectiveStatus,  // 0x78
    execHbSetObjectiveType, execHbCheckObjectiveType, execHbPlayDigitalMusic, execHbStopMusic,  // 0x7c
    execHbPlaySoundEffect, execHbPlayVideo, nullptr, execHbPlayBetty,  // 0x80
    execHbSetObjActive, execHbObjInWithdraw, execHbObjTypeId, nullptr,  // 0x84
    nullptr, nullptr, execHbObjectStatusCount, execHbInArea,  // 0x88
    nullptr, execHbRelPosObject, nullptr, nullptr,  // 0x8c
    nullptr, nullptr, nullptr, nullptr,  // 0x90
    nullptr, nullptr, execHbGetObjActive, nullptr,  // 0x94
    nullptr, nullptr, nullptr, nullptr,  // 0x98
    nullptr, execHbSetObjectivePos, nullptr, nullptr,  // 0x9c
    execHbSetPotentialContact, nullptr, nullptr, nullptr,  // 0xa0
    nullptr, nullptr, nullptr, nullptr,  // 0xa4
    nullptr, nullptr, execHbSetRevealed, nullptr,  // 0xa8
    nullptr, nullptr, nullptr, nullptr,  // 0xac
    nullptr, nullptr, nullptr, execHbCallStrike,  // 0xb0
    nullptr, nullptr, nullptr, nullptr,  // 0xb4
    nullptr, nullptr, nullptr, nullptr,  // 0xb8
    execHbCallStrikeEx, nullptr, nullptr, nullptr,  // 0xbc
    nullptr, execHbIsTeamTargeting, nullptr, nullptr,  // 0xc0
    execHbGetHomeTeam, execHbSetStrikes, execHbGetStrikes, nullptr,  // 0xc4
    execHbAddStrikes,  // 0xc8
};
