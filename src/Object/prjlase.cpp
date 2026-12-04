// The original's L:\mcx\Object\prjlase.cpp: a projectile laser (a pulse laser's bolt) and its type. docs/shots.md.
#include "Object/prjlase.h"

#include <cmath>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Engine/ceglist.h"
#include "Engine/cepoly.h"
#include "Lib/Inifile.h"
#include "Object/bullet.h"
#include "Object/object.h"
#include "Object/objque.h"
#include "Object/smoke.h"
#include "Sound/soundsys.h"
#include "crt/ftol.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "sprite/armactor.h"

// ---- ProjectileLaserType

// MCX.EXE 2.99.7.2601 @ 0x00691490 ?createInstance@ProjectileLaserType@@UAEPAVBaseObject@@XZ (ProjectileLaserType::createInstance)
// A new projectile laser (GameObject's constructor, BigGameObject::init(), its frame the world's, then its fields;
// its shot and points left as the block held them), init(type) run; its id given. When init
// fails: none, its block left in objectCache (as the original).
GameObject* ProjectileLaserType::createInstance() {
  auto* bolt = new (0x130) ProjectileLaser;
  if (bolt == nullptr) return nullptr;
  bolt->GameObject::init();  // (GameObject's constructor: the same fields)
  bolt->BigGameObject::init();
  // (frame_of_ref::reset_to_world_frame, then the same axes set again)
  bolt->frame.i = UnitX;
  bolt->frame.j = UnitY;
  bolt->frame.k = UnitZ;
  bolt->smokeFlight.y = 0;
  bolt->smokeFlight.z = 0;
  bolt->smokeFlight.x = 0;
  bolt->ownerHotSpot = 0;
  bolt->targetHotSpot = 0;
  bolt->targetPosition = nullptr;
  bolt->justCreated = 1;
  bolt->appearance = nullptr;
  bolt->smoke = nullptr;
  bolt->closest = 0;
  bolt->target = nullptr;
  bolt->owner = nullptr;
  bolt->light = nullptr;
  bolt->depth = 0;
  if (bolt->init(this) != 0) return nullptr;
  bolt->field08 = int32_t(NextIdNumber++);
  return bolt;
}

// MCX.EXE 2.99.7.2601 @ 0x00691700 ?init@ProjectileLaserType@@UAEJPAVFile@@K@Z (ProjectileLaserType::init)
// Its hit and miss types are read and kept with it (even when it has no ProjectileLaserData block).
int32_t ProjectileLaserType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if (fit.seekBlock("ProjectileLaserData") == 0) {
    if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
    if ((result = fit.readIdULong("ProjectileHitEffect", hitEffect)) != 0) return result;
    if ((result = fit.readIdULong("ProjectileMissEffect", missEffect)) != 0) return result;
    if ((result = fit.readIdFloat("Velocity", velocity)) != 0) return result;
    if ((result = fit.readIdFloat("CloseDistance", closeDistance)) != 0) return result;
    if ((result = fit.readIdFloat("ProjectileLength", projectileLength)) != 0) return result;
    if ((result = fit.readIdFloat("BulgeLength", bulgeLength)) != 0) return result;
    if ((result = fit.readIdFloat("BulgeWidth", bulgeWidth)) != 0) return result;
    static const char* const eKeys[4] = {"e0Color", "e1Color", "e2Color", "e3Color"};
    static const char* const fKeys[4] = {"f0Color", "f1Color", "f2Color", "f3Color"};
    for (int i = 0; i < 4; i++) {
      if ((result = fit.readIdUChar(eKeys[i], eColor[i])) != 0) return result;
    }
    for (int i = 0; i < 4; i++) {
      if ((result = fit.readIdUChar(fKeys[i], fColor[i])) != 0) return result;
    }
    if (fit.readIdULong("SmokeObjectId", smokeObjectId) != 0) smokeObjectId = uint32_t(-1);
    if (fit.readIdULong("LightObjectId", lightObjectId) != 0) lightObjectId = uint32_t(-1);
  }
  result = ObjectType::init(&fit);
  objectTypeManager->load(int32_t(hitEffect), 1);
  objectTypeManager->load(int32_t(missEffect), 1);
  return result;
}

// ---- ProjectileLaser

// MCX.EXE 2.99.7.2601 @ 0x00692b30 ?init@ProjectileLaser@@UAEJPAVObjectType@@@Z (ProjectileLaser::init)
// Its appearance when its type names one (an ArmAppearance of an arm's appearance type, its owner the bolt), and its
// type's smoke trail and light made.
int32_t ProjectileLaser::init(ObjectType* type) {
  int32_t result = GameObject::init(type);
  if (result != 0) return result;
  justCreated = 1;
  if (type->appearanceType != 0) {
    AppearanceType* appType =
        appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
    if (appType == nullptr) return -0x2d;
    if ((appType->appearanceNum & 0xff000000u) != 0x6000000u) return -0x38;
    appearance = new ArmAppearance;
    if (appearance == nullptr) return -0x2e;
    result = appearance->init(appType, this);
    if (result != 0) return result;
    appearance->owner = this;
  }
  auto* own = static_cast<ProjectileLaserType*>(objectType);
  if (own->smokeObjectId != uint32_t(-1)) smoke = createObject(int32_t(own->smokeObjectId));
  if (own->lightObjectId != uint32_t(-1)) light = createObject(int32_t(own->lightObjectId));
  objectClass = 0x1a;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00692ac0 ?destroy@ProjectileLaser@@UAEXXZ (ProjectileLaser::destroy)
void ProjectileLaser::destroy() {
  delete targetPosition;
  targetPosition = nullptr;
  delete appearance;
  appearance = nullptr;
  delete smoke;
  smoke = nullptr;
  delete light;
  light = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00692c80 ?setTargetPosition@ProjectileLaser@@QAEXVvector_3d@@@Z (ProjectileLaser::setTargetPosition)
void ProjectileLaser::setTargetPosition(vector_3d newPosition) {
  if (targetPosition == nullptr) targetPosition = new vector_3d;
  *targetPosition = newPosition;
}

// MCX.EXE 2.99.7.2601 @ 0x0065f660 ?connect@ProjectileLaser@@QAEXPAVGameObject@@Vvector_3d@@PAU_WeaponShotInfo@@J@Z (ProjectileLaser::connect)
void ProjectileLaser::connect(GameObject* newOwner, vector_3d position, _WeaponShotInfo* info, int32_t hotSpot) {
  owner = newOwner;
  ownerHotSpot = uint32_t(hotSpot);
  setTargetPosition(position);
  if (info != nullptr) {
    const _WeaponShotInfo given = *info;
    shot.init(given.attacker, given.masterId, given.damage, given.hitLocation, given.entryAngle);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00691990 ?isVisible@ProjectileLaser@@QAEHXZ (ProjectileLaser::isVisible)
// On camera 1 (its screen position set) and inside its appearance's bounds: seen this turn. Without an appearance it
// is never seen.
int32_t ProjectileLaser::isVisible() {
  Camera* camera = projectOnScreen(this);
  if (camera == nullptr || appearance == nullptr || appearance->recalcBounds(camera) == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00691a40 ?update@ProjectileLaser@@UAEJXZ (ProjectileLaser::update)
// It starts ProjectileLength ahead of its owner's hot spot and flies at its type's Velocity towards its target's hot
// spot (or its target position); its bulge and tail are set back from its head along its flight. It has arrived once
// it is no nearer across the ground than the update before, or, with a smoke trail, once its tail is within a step and
// CloseDistance of the target (its smoke stopped): it hits its target with its shot (or makes a crater and sets off a
// mine on the ground), its hit or miss effect is made there, and it answers 0.
int32_t ProjectileLaser::update() {
  auto* type = static_cast<ProjectileLaserType*>(objectType);
  if (justCreated != 0) {
    GameObject* const firer = owner;
    justCreated = 0;
    field24 = 0;
    if (firer != nullptr) {
      position = firer->getPositionFromHS(ownerHotSpot);
      frame = firer->getFrame();
    }
    // FIX (A): no sound system (a world with no mission): the original called through the null one.
    if (type->soundEffectId != uint32_t(-1) && soundSystem != nullptr)
      soundSystem->playDigitalSample(type->soundEffectId, 1, this, 0, 0);
    head = position;
    closest = 1.0e8f;
    if (target != nullptr)
      setTargetPosition(target->getPositionFromHS(target->objectClass == 0x1e ? uint32_t(-1) : ownerHotSpot));
    // FIX (A): no target position (never connected): the original aims at whatever its stack held; here 0, 0, 0.
    vector_3d to{};
    if (targetPosition != nullptr) to = *targetPosition;
    const double dx = double(to.x) - position.x;
    const float dxf = float(dx);
    const float dyf = float(double(to.y) - position.y);
    const float dzf = float(double(to.z) - position.z);
    const double length = std::sqrt((double(dzf) * dzf + double(dyf) * dyf) + double(dxf) * dxf);
    double ux = dx;
    float uy = dyf, uz = dzf;
    if (length > 0.0 || length < 0.0) {
      const float lengthf = float(length);
      ux = double(dxf) / lengthf;
      uy = float(double(dyf) / lengthf);
      uz = float(double(dzf) / lengthf);
    }
    const float reach = type->projectileLength;
    head.x = float(ux * reach + head.x);
    head.y = float(double(float(double(uy) * reach)) + head.y);
    head.z = float(double(float(double(uz) * reach)) + head.z);
  }

  GameObject* const shooter = owner;
  if (shooter != nullptr) position = shooter->getPositionFromHS(ownerHotSpot);
  int32_t arrived = 0;
  const int32_t visible = isVisible();
  if (appearance != nullptr) {
    appearance->field08 = visible;
    appearance->update();
  }
  depth = shots::depthFor(shooter);

  // The head: on towards the target by a step, its least distance across the ground kept.
  const vector_3d from = head;
  if (target != nullptr)
    setTargetPosition(target->getPositionFromHS(target->objectClass == 0x1e ? uint32_t(-1) : ownerHotSpot));
  // FIX (A): no target position, as above.
  vector_3d to{};
  if (targetPosition != nullptr) to = *targetPosition;
  const double step = double(type->velocity) * shell.frameLength;
  const double dx = double(to.x) - from.x;
  const float dxf = float(dx);
  const float dyf = float(double(to.y) - from.y);
  const float dzf = float(double(to.z) - from.z);
  const double dy2 = double(dyf) * dyf;
  const double dx2 = double(dxf) * dxf;
  const double across = dx2 + dy2;
  if (!(across >= closest))
    closest = float(across);
  else
    arrived = 1;
  const double length = std::sqrt((double(dzf) * dzf + dx2) + dy2);
  double ux = dx;
  float uy = dyf, uz = dzf;
  if (length > 0.0 || length < 0.0) {
    const float lengthf = float(length);
    ux = double(dxf) / lengthf;
    uy = float(double(dyf) / lengthf);
    uz = float(double(dzf) / lengthf);
  }
  const double vx = ux * step;
  const float vy = float(double(uy) * step);
  const float vz = float(double(uz) * step);
  head.x = float(vx + head.x);
  head.y = float(double(vy) + head.y);
  head.z = float(double(vz) + head.z);

  // Backwards along the step, as a unit vector: the bulge BulgeLength back and BulgeWidth to each side (across the
  // ground), the tail ProjectileLength back.
  const float bxf = float(-vx);
  const float byf = -vy, bzf = -vz;
  const double backLength = std::sqrt((double(bzf) * bzf + double(byf) * byf) + double(bxf) * bxf);
  double bx = -vx;
  float by = byf, bz = bzf;
  if (backLength > 0.0 || backLength < 0.0) {
    const float backLengthf = float(backLength);
    bx = double(bxf) / backLengthf;
    by = float(double(byf) / backLengthf);
    bz = float(double(bzf) / backLengthf);
  }
  const float bulgeLength = type->bulgeLength, bulgeWidth = type->bulgeWidth;
  bulge.x = float(bx * bulgeLength + head.x);
  bulge.y = float(double(float(double(by) * bulgeLength)) + head.y);
  bulge.z = float(double(float(double(bz) * bulgeLength)) + head.z);
  const double side = double(by) * bulgeWidth;
  const float sideY = float(bx * bulgeWidth);
  bulgeRight = {float(side + bulge.x), float(double(bulge.y) - sideY), bulge.z};
  bulgeLeft = {float(double(bulge.x) - side), float(double(sideY) + bulge.y), bulge.z};
  const float length2 = type->projectileLength;
  tail.x = float(bx * length2 + head.x);
  tail.y = float(double(float(double(by) * length2)) + head.y);
  tail.z = float(double(float(double(bz) * length2)) + head.z);

  if (smoke != nullptr) {
    // With a smoke trail, arriving is the tail coming within a step and CloseDistance of the target.
    arrived = 0;
    const vector_3d at = tail;
    if (target != nullptr)
      setTargetPosition(target->getPositionFromHS(target->objectClass == 0x1e ? uint32_t(-1) : ownerHotSpot));
    // FIX (A): no target position, as above.
    vector_3d end{};
    if (targetPosition != nullptr) end = *targetPosition;
    const float stepf = float(double(type->velocity) * shell.frameLength);
    const float ex = float(double(end.x) - at.x);
    const float ey = float(double(end.y) - at.y);
    const float ez = float(double(end.z) - at.z);
    const double reach = double(stepf) + type->closeDistance;
    const float ey2 = float(double(ey) * ey);
    const double ex2 = double(ex) * ex;
    const float ex2f = float(ex2);
    // FIX (A): a smoke type that makes no Smoke (none on the disc): the original runs Smoke's code on it anyway.
    auto* trail = dynamic_cast<Smoke*>(smoke);
    if (reach * reach >= ex2 + ey2) {
      if (trail != nullptr) trail->stopSmoking();
      arrived = 1;
    }
    const double elength = std::sqrt((double(ez) * ez + ex2f) + ey2);
    float sx = ex, sy = ey, sz = ez;
    if (elength > 0.0 || elength < 0.0) {
      sx = float(double(ex) / elength);
      sy = float(double(ey) / elength);
      sz = float(double(ez) / elength);
    }
    const vector_3d velocity{float(double(sx) * stepf), float(double(sy) * stepf), float(double(sz) * stepf)};
    smokeFlight.x = float(double(velocity.x) + smokeFlight.x);
    smokeFlight.y = float(double(velocity.y) + smokeFlight.y);
    smokeFlight.z = float(double(velocity.z) + smokeFlight.z);
    if (trail != nullptr) {
      trail->setOwnerPosition(tail);
      trail->setOwnerVelocity(velocity);
    }
    smoke->update();
  }
  if (light != nullptr) {
    light->setPosition(tail);
    light->update();
  }
  if (arrived == 0) return 1;

  if (target != nullptr) shots::hit(target, &shot, 1);
  GameObject* const struck = target;
  GameObject* effect = createObject(int32_t(struck != nullptr ? type->hitEffect : type->missEffect));
  if (effect == nullptr) return 0;
  if (struck != nullptr)
    effect->setPosition(struck->getPositionFromHS(struck->objectClass == 0x1e ? uint32_t(-1) : targetHotSpot));
  else if (targetPosition != nullptr)
    effect->setPosition(*targetPosition);
  const int32_t offList = field2c;
  if (offList == 0) {
    // FIX (A): no object list (a world with no mission): the original reads through the null one.
    if (objectList != nullptr && objectList->head != nullptr) objectList->head->addNode(effect);
  } else {
    delete effect;
  }
  if (target == nullptr && targetPosition != nullptr) shots::groundHit(*targetPosition, 7, offList == 0);
  return 0;
}

namespace {

// Camera's projection of a point onto the screen, inline in render three ways, each rounding at its own steps.
// scale: 0.5 zoomed out (cameraScale 1), else 1.
float cameraScale(const Camera* eye) { return eye->cameraScale == 1 ? 0.5f : 1.0f; }

// The head's: x's difference scaled unrounded, the scaled x and y rounded, the screen x rounded.
void projectHead(const Camera* eye, const vector_3d& p, SCRNVERTEX& v) {
  const float scale = cameraScale(eye);
  const double dx = double(p.x) - eye->position.x;
  const float dy = float(double(p.y) - eye->position.y);
  const float dz = float(double(p.z) - eye->position.z);
  const float x = float(dx * scale);
  const float y = float(double(dy) * scale);
  const double z = double(scale) * dz;
  const float screenX = float((double(y) * eye->projCos + double(x) * eye->projCos) + eye->halfWidth);
  const double screenY = ((double(x) * eye->projSin + eye->halfHeight) - double(y) * eye->projSin) - z;
  v.vx = uint32_t(crt_ftol(screenX));
  v.vy = uint32_t(crt_ftol(screenY));
}

// The left bulge's: the differences rounded, scaled unrounded, the screen x rounded.
void projectLeft(const Camera* eye, const vector_3d& p, SCRNVERTEX& v) {
  const float scale = cameraScale(eye);
  const float dx = float(double(p.x) - eye->position.x);
  const float dy = float(double(p.y) - eye->position.y);
  const float dz = float(double(p.z) - eye->position.z);
  const double x = double(dx) * scale, y = double(dy) * scale, z = double(dz) * scale;
  const float screenX = float((y * eye->projCos + x * eye->projCos) + eye->halfWidth);
  const double screenY = ((x * eye->projSin + eye->halfHeight) - y * eye->projSin) - z;
  v.vx = uint32_t(crt_ftol(screenX));
  v.vy = uint32_t(crt_ftol(screenY));
}

// The others' (vector_3d's operators): the differences and scaled ones rounded, the screen y rounded.
void projectOther(const Camera* eye, const vector_3d& p, SCRNVERTEX& v) {
  const float scale = cameraScale(eye);
  const float x = float(double(float(double(p.x) - eye->position.x)) * scale);
  const float y = float(double(float(double(p.y) - eye->position.y)) * scale);
  const float z = float(double(float(double(p.z) - eye->position.z)) * scale);
  const double screenX = (double(y) * eye->projCos + double(x) * eye->projCos) + eye->halfWidth;
  const float screenY = float(((double(x) * eye->projSin + eye->halfHeight) - double(y) * eye->projSin) - z);
  v.vx = uint32_t(crt_ftol(screenX));
  v.vy = uint32_t(crt_ftol(screenY));
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006923d0 ?render@ProjectileLaser@@UAEXXZ (ProjectileLaser::render)
// From its second update on, on the map's lists: its appearance (at its depth), then two quads in a group of their
// own, head, a bulge side, tail and bulge middle, at the head's screen height; then its smoke and light. The head
// takes the type's f0Color for an owner on a side (alignment not -1), else e0Color; the other corners always take the
// e colors (the original tests for no owner where it meant an owner).
void ProjectileLaser::render() {
  if (events.gamePaused != 0) onScreen();
  if (justCreated != 0 || field2c != 0) return;
  if (appearance != nullptr) appearance->render(depth);
  auto* type = static_cast<ProjectileLaserType*>(objectType);
  // FIX (A): no camera or element list: the original reads through the null ones. The quads aren't drawn.
  if (eye != nullptr && ElementList != nullptr) {
    PolyElementData quad{};
    quad.numVertices = 4;
    projectHead(eye, head, quad.vertices[0]);
    GameObject* const firer = owner;
    const bool fColors = firer != nullptr && firer->getAlignment() != -1;
    quad.vertices[0].vc = uint32_t(fColors ? type->fColor[0] : type->eColor[0]) << 16;
    // FIX (A): no owner: the original calls getAlignment through the null one (for the e colors otherwise).
    projectLeft(eye, bulgeLeft, quad.vertices[1]);
    quad.vertices[1].vc = uint32_t(type->eColor[1]) << 16;
    projectOther(eye, tail, quad.vertices[2]);
    quad.vertices[2].vc = uint32_t(type->eColor[2]) << 16;
    projectOther(eye, bulge, quad.vertices[3]);
    quad.vertices[3].vc = uint32_t(type->eColor[3]) << 16;
    PolyElementData other = quad;
    projectOther(eye, bulgeRight, other.vertices[1]);
    const int32_t at = -int32_t(quad.vertices[0].vy);
    ElementList->openGroup(at, 1);
    ElementList->add(new PolygonElement(&quad, at));
    ElementList->add(new PolygonElement(&other, at));
  }
  if (smoke != nullptr) smoke->render();
  if (light != nullptr) light->render();
}
