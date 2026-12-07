#include "Appear/appear.h"

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Engine/ceglist.h"
#include "Engine/elements.h"
#include "Lib/Heap.h"
#include "Object/bldng.h"
#include "Object/gate.h"
#include "Object/gvehicl.h"
#include "Object/objstandin.h"
#include "Object/tbldng.h"
#include "Object/terrobj.h"
#include "Object/train.h"
#include "Object/turret.h"
#include "Object/tree.h"

namespace {
bool heapRunning() {
  return AppearanceTypeList::appearanceHeap != nullptr && AppearanceTypeList::appearanceHeap->heapSize != 0;
}
float zoom() { return eye->cameraScale == 1 ? 0.5f : 1.0f; }
}

void* Appearance::newBlock(size_t size, uint32_t originalSize) noexcept {
  return heapRunning() ? heapObjectNew(AppearanceTypeList::appearanceHeap, size, originalSize) : nullptr;
}

void Appearance::operator delete(void* p) {
  if (heapRunning()) heapObjectDelete(AppearanceTypeList::appearanceHeap, p);
}

int32_t Appearance::init(AppearanceType* /*type*/, GameObject* obj) {
  appearanceClass = 0x70000000;
  object = static_cast<ObjectStandIn*>(obj);
  field08 = 0;
  return 0;
}

int32_t Appearance::recalcBounds(Camera* /*camera*/) {
  upperLeftY = upperLeftX = 0;
  lowerRightY = lowerRightX = 0;
  return 0;
}

bool drawOffsetOf(ObjectStandIn* obj, int32_t& x, int32_t& y) {
  const int32_t c = obj->objectClass;
  if (c != 0x15 && c != 0x16 && c != 0x17 && c != 0x1b) return false;
  auto* object = reinterpret_cast<BaseObject*>(obj);
  if (auto* t = dynamic_cast<TerrainObject*>(object)) {
    x = t->pixelOffsetX;
    y = t->pixelOffsetY;
  } else if (auto* t = dynamic_cast<Tree*>(object)) {
    x = t->pixelOffsetX;
    y = t->pixelOffsetY;
  } else if (auto* t = dynamic_cast<TreeBuilding*>(object)) {
    x = t->pixelOffsetX;
    y = t->pixelOffsetY;
  } else if (auto* s = dynamic_cast<ObjectStandIn*>(object)) {
    x = s->drawOffsetX;
    y = s->drawOffsetY;
  } else {
    return false;
  }
  return true;
}

void turretDrawOffset(ObjectStandIn* obj, int32_t& x, int32_t& y) {
  if (auto* t = dynamic_cast<Turret*>(reinterpret_cast<BaseObject*>(obj))) {
    x = t->pixelOffsetX;
    y = t->pixelOffsetY;
  } else {
    x = obj->drawOffsetX;
    y = obj->drawOffsetY;
  }
}

float turretFacingOf(ObjectStandIn* obj) {
  if (auto* t = dynamic_cast<Turret*>(reinterpret_cast<BaseObject*>(obj))) return t->facing;
  return obj->turretFacing;
}

int32_t turretFieldE4(ObjectStandIn* obj) {
  if (auto* t = dynamic_cast<Turret*>(reinterpret_cast<BaseObject*>(obj))) return t->fieldE4;
  return obj->fieldE4;
}

bool buildingDrawOffsetOf(ObjectStandIn* obj, int32_t& x, int32_t& y) {
  if (obj == nullptr || obj->objectClass != 0x10) return false;
  auto* object = reinterpret_cast<BaseObject*>(obj);
  if (auto* b = dynamic_cast<Building*>(object)) {
    x = b->pixelOffsetX;
    y = b->pixelOffsetY;
  } else if (auto* s = dynamic_cast<ObjectStandIn*>(object)) {
    x = s->drawOffsetX;
    y = s->drawOffsetY;
  } else {
    return false;
  }
  return true;
}

bool popUpDrawOffsetOf(ObjectStandIn* obj, int32_t& x, int32_t& y) {
  if (obj->objectClass != 0x1e && obj->objectClass != 0x1f) return false;
  auto* object = reinterpret_cast<BaseObject*>(obj);
  if (auto* g = dynamic_cast<Gate*>(object)) {
    x = g->pixelOffsetX;
    y = g->pixelOffsetY;
  } else if (auto* t = dynamic_cast<Turret*>(object)) {
    x = t->pixelOffsetX;
    y = t->pixelOffsetY;
  } else if (auto* s = dynamic_cast<ObjectStandIn*>(object)) {
    x = s->drawOffsetX;
    y = s->drawOffsetY;
  } else {
    return false;
  }
  return true;
}

// +0x8ac
float turretRotationOf(ObjectStandIn* o) {
  if (auto* g = dynamic_cast<GroundVehicle*>(reinterpret_cast<BaseObject*>(o))) return g->turretRotation;
  return o->turretRotation;
}
// +0x274
float totalEffectivenessOf(ObjectStandIn* o) {
  if (auto* m = dynamic_cast<Mover*>(reinterpret_cast<BaseObject*>(o))) return m->getTotalEffectiveness();
  return o->getTotalEffectiveness();
}
// +0x8c8
int32_t canRefitOf(ObjectStandIn* o) {
  if (auto* g = dynamic_cast<GroundVehicle*>(reinterpret_cast<BaseObject*>(o))) return g->canRefit;
  return o->refitVehicle;
}
// +0x10c, +0x24
uint8_t refitFullOf(ObjectStandIn* o) {
  if (auto* g = dynamic_cast<GroundVehicle*>(reinterpret_cast<BaseObject*>(o)))
    return static_cast<const uint8_t*>(g->armor)[0x24];
  return o->field10c[0x24];
}
// +0x10 getObjectType, +0x44
int32_t trainCarFullOf(ObjectStandIn* o) {
  if (auto* t = dynamic_cast<TrainCar*>(reinterpret_cast<BaseObject*>(o)))
    return static_cast<TrainCarType*>(t->getObjectType())->damage;
  return o->standInType()->field44;
}
// +0x148, +0x144
float weaponEffectivenessOf(ObjectStandIn* o) {
  if (auto* m = dynamic_cast<Mover*>(reinterpret_cast<BaseObject*>(o))) return m->weaponEffectiveness;
  return o->field148;
}
float maxWeaponEffectivenessOf(ObjectStandIn* o) {
  if (auto* m = dynamic_cast<Mover*>(reinterpret_cast<BaseObject*>(o))) return m->maxWeaponEffectiveness;
  return o->field144;
}

int32_t damageLevelOf(ObjectStandIn* obj) {
  auto* object = reinterpret_cast<BaseObject*>(obj);
  if (auto* g = dynamic_cast<Gate*>(object)) return int32_t(static_cast<GateType*>(g->objectType)->dmgLevel);
  if (auto* b = dynamic_cast<Building*>(object)) return int32_t(static_cast<BuildingType*>(b->objectType)->dmgLevel);
  if (auto* t = dynamic_cast<TreeBuilding*>(object))
    return int32_t(static_cast<TreeBuildingType*>(t->objectType)->dmgLevel);
  if (auto* u = dynamic_cast<Turret*>(object)) return int32_t(static_cast<TurretType*>(u->objectType)->dmgLevel);
  return obj->standInType()->damageLevel;
}

vector_2d Appearance::getScreenPos(Camera* camera) {
  if (camera == nullptr) return screenPos;
  const vector_3d p = object->getPosition();
  const double s = camera->cameraScale == 1 ? 0.5 : 1.0;
  const float dy = float(double(p.y) - double(camera->position.y));
  const float dz = float(double(p.z) - double(camera->position.z));
  const float a = float((double(p.x) - double(camera->position.x)) * s);
  const float b = float(double(dy) * s);
  const double c = double(dz) * s;
  vector_2d out;
  out.x = float(double(b) * camera->projCos + double(a) * camera->projCos + camera->halfWidth);
  out.y = float(double(a) * camera->projSin + camera->halfHeight - double(b) * camera->projSin - c);
  return out;
}

void Appearance::boxCorners(float& left, float& top, float& right, float& bottom) {
  AppearanceType* t = getAppearanceType();
  if (t == nullptr || (t->upperLeftX == 0 && t->upperLeftY == 0 && t->lowerRightX == 0 && t->lowerRightY == 0)) {
    left = upperLeftX, top = upperLeftY, right = lowerRightX, bottom = lowerRightY;
    return;
  }
  const int32_t shift = eye->cameraScale == 1 ? 1 : 0;
  left = float(double(t->upperLeftX >> shift) + screenPos.x);
  top = float(double(t->upperLeftY >> shift) + screenPos.y);
  right = float(double(t->lowerRightX >> shift) + screenPos.x);
  bottom = float(double(t->lowerRightY >> shift) + screenPos.y);
}

namespace {
void addLine(float x1, float y1, float x2, float y2, uint8_t color) {
  const vector_2d from{x1, y1}, to{x2, y2};
  ElementList->add(new LineElement(from, to, color, nullptr, -50000, -1));
}
}

void Appearance::drawSelectBox(uint8_t color) {
  float left, top, right, bottom;
  boxCorners(left, top, right, bottom);
  ElementList->openGroup(-50000, 1);
  const float d = zoom() * 5.0f;
  const float x0 = left - d, y0 = top - d;
  addLine(x0, y0, x0, top, color);
  addLine(x0, y0, left, y0, color);
  const float x1 = d + right;
  addLine(x1, y0, x1, top, color);
  addLine(x1, y0, right, y0, color);
  const float y1 = d + bottom;
  addLine(x1, y1, x1, bottom, color);
  addLine(x1, y1, right, y1, color);
  addLine(x0, y1, x0, bottom, color);
  addLine(x0, y1, left, y1, color);
}

void Appearance::drawSelectBrackets(uint8_t color) {
  const float d = zoom() * 5.0f;
  float left, top, right, bottom;
  boxCorners(left, top, right, bottom);
  ElementList->openGroup(-50000, 1);
  const float x0 = left - d, y0 = top - d;
  addLine(x0, top, x0, y0, color);
  addLine(x0, y0, left, y0, color);
  const float x1 = right + d;
  addLine(x0, y0, x1, y0, color);
  addLine(x1, top, x1, y0, color);
  const float y1 = bottom + d;
  addLine(x0, bottom, x0, y1, color);
  addLine(x0, y1, x1, y1, color);
  addLine(x1, y1, x1, bottom, color);
}
