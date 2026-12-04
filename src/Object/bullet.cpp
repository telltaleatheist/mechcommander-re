// The original's L:\mcx\Object\bullet.cpp: a bullet (an autocannon's or machine gun's round, a missile) and its
// type. docs/shots.md.
#include "Object/bullet.h"

#include <cmath>

#include "Appear/apprtype.h"
#include "Engine/crater.h"
#include "Lib/Inifile.h"
#include "Object/artlry.h"
#include "Object/explode.h"
#include "Object/object.h"
#include "Object/smoke.h"
#include "Sound/soundsys.h"
#include "ai/move.h"
#include "crt/acos.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "sprite/armactor.h"

// ---- BulletType

// MCX.EXE 2.99.7.2601 @ 0x006551a0 ?createInstance@BulletType@@UAEPAVBaseObject@@XZ (BulletType::createInstance)
// A new bullet (its constructor inline: the bases' init(), then its fields; its shots and flight left as the block
// held them), init(type) run; its id given. When init fails: none, its block left in objectCache (as the original).
GameObject* BulletType::createInstance() {
  auto* bullet = new (0x124) Bullet;
  if (bullet == nullptr) return nullptr;
  bullet->BaseObject::init();
  bullet->GameObject::init();
  bullet->BigGameObject::init();
  bullet->ownerHotSpot = 0;
  bullet->targetHotSpot = 0;
  bullet->targetPosition = nullptr;
  bullet->justCreated = 1;
  bullet->appearance = nullptr;
  bullet->numShots = 0;
  bullet->smoke = nullptr;
  bullet->closest = 0;
  bullet->target = nullptr;
  bullet->owner = nullptr;
  bullet->light = nullptr;
  bullet->depth = 0;
  if (bullet->init(this) != 0) return nullptr;
  bullet->field08 = int32_t(NextIdNumber++);
  return bullet;
}

// MCX.EXE 2.99.7.2601 @ 0x006552f0 ?init@BulletType@@UAEJPAVFile@@K@Z (BulletType::init)
// Its hit, miss and smoke types are read and kept with it (even when it has no BulletData block).
int32_t BulletType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if (fit.seekBlock("BulletData") == 0) {
    if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
    if ((result = fit.readIdULong("BulletHitEffect", hitEffect)) != 0) return result;
    if ((result = fit.readIdULong("BulletMissEffect", missEffect)) != 0) return result;
    if ((result = fit.readIdFloat("Velocity", velocity)) != 0) return result;
    if ((result = fit.readIdFloat("CloseDistance", closeDistance)) != 0) return result;
    if ((result = fit.readIdULong("SmokeObjectId", smokeObjectId)) != 0) return result;
    if (fit.readIdULong("LightObjectId", lightObjectId) != 0) lightObjectId = uint32_t(-1);
  }
  result = ObjectType::init(&fit);
  objectTypeManager->load(int32_t(hitEffect), 1);
  objectTypeManager->load(int32_t(missEffect), 1);
  objectTypeManager->load(int32_t(smokeObjectId), 1);
  return result;
}

// ---- The shots' shared steps

namespace shots {

int32_t depthFor(GameObject* owner) {
  // FIX (A): no owner (a shot connected to none): the original reads its class through the null one.
  if (owner == nullptr || owner->objectClass != 2) return -150;
  const frame_of_ref frame = owner->getFrame();
  const double dot = (double(UnitX.z) * frame.i.z + double(UnitX.x) * frame.i.x) + double(UnitX.y) * frame.i.y;
  float c = float(dot);
  if (!(dot >= -1.0)) c = -1.0f;  // (NaN too)
  if (c > 1.0f) c = 1.0f;
  double degrees = crt_acos(c) * 57.2957795132;
  if (frame.i.y < 0.0f) degrees = -degrees;
  return std::fabs(degrees) > 90.0 ? 150 : -150;
}

void hit(GameObject* target, _WeaponShotInfo* shotList, int32_t count) {
  int32_t flag = 0;
  if (weaponChunkHooks.isMultiplayer != nullptr && weaponChunkHooks.isMultiplayer() != 0) {
    if (weaponChunkHooks.isServer == nullptr || weaponChunkHooks.isServer() == 0) return;
    flag = 1;
  }
  for (int32_t i = 0; i < count; i++) target->handleWeaponHit(&shotList[i], flag);
}

void groundHit(vector_3d& position, int32_t craterType, bool inList) {
  // FIX (A): no crater manager (a world with no mission): the original called through the null one.
  if (inList && craterManager != nullptr) craterManager->addCrater(craterType, position, 1);
  // FIX (A): no map, or a spot off it: the original reads through the null map, or past its tiles.
  if (GameMap == nullptr) return;
  int32_t tileRow = 0, tileCol = 0, cellRow = 0, cellCol = 0;
  GameMap->worldToMapPos(position, tileRow, tileCol, cellRow, cellCol);
  if (tileRow < 0 || tileRow >= GameMap->height || tileCol < 0 || tileCol >= GameMap->width) return;
  MapTile& tile = GameMap->map[GameMap->width * tileRow + tileCol];
  if ((tile.word1 & 0x1800) == 0x1000 || (tile.word1 & 0x6000) == 0x4000) {
    CreateExplosion(MineExplosion, position, MineSplashDamage, float(double(worldUnitsPerMeter) * MineSplashRange));
    tile.word1 |= 0x1800;
    tile.word1 |= 0x6000;
  }
}

}  // namespace shots

// ---- Bullet

// MCX.EXE 2.99.7.2601 @ 0x00655ba0 ?init@Bullet@@UAEJPAVObjectType@@@Z (Bullet::init)
// Its appearance when its type has one (an ArmAppearance of an arm's appearance type, its owner the bullet), and its
// type's smoke trail and light made.
int32_t Bullet::init(ObjectType* type) {
  int32_t result = GameObject::init(type);
  if (result != 0) return result;
  justCreated = 1;
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType != nullptr) {
    if ((appType->appearanceNum & 0xff000000u) != 0x6000000u) return int32_t(0xdcdc0010);
    appearance = new ArmAppearance;
    if (appearance == nullptr) return int32_t(0xdcdc000f);
    result = appearance->init(appType, this);
    if (result != 0) return result;
    appearance->owner = this;
  }
  auto* own = static_cast<BulletType*>(objectType);
  if (own->smokeObjectId != uint32_t(-1)) smoke = createObject(int32_t(own->smokeObjectId));
  if (own->lightObjectId != uint32_t(-1)) light = createObject(int32_t(own->lightObjectId));
  objectClass = 0x12;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00655b30 ?destroy@Bullet@@UAEXXZ (Bullet::destroy)
void Bullet::destroy() {
  delete targetPosition;
  targetPosition = nullptr;
  delete appearance;
  appearance = nullptr;
  delete smoke;
  smoke = nullptr;
  delete light;
  light = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00655d40 ?setTargetPosition@Bullet@@QAEXVvector_3d@@@Z (Bullet::setTargetPosition)
void Bullet::setTargetPosition(vector_3d newPosition) {
  if (targetPosition == nullptr) targetPosition = new vector_3d;
  *targetPosition = newPosition;
}

// MCX.EXE 2.99.7.2601 @ 0x00655460 ?isVisible@Bullet@@QAEHXZ (Bullet::isVisible)
// On camera 1 (its screen position set) and, with an appearance, inside its bounds: seen this turn.
int32_t Bullet::isVisible() {
  Camera* camera = projectOnScreen(this);
  if (camera == nullptr) return 0;
  if (appearance != nullptr && appearance->recalcBounds(camera) == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00655510 ?update@Bullet@@UAEJXZ (Bullet::update)
// It flies from its owner's hot spot at its type's Velocity towards its target's hot spot (or its target position),
// trailing its smoke and light. Once it is no nearer across the ground than the update before, it has arrived: it
// hits its target with each of its shots (or makes a crater and sets off a mine on the ground), its hit or miss
// effect is made there, and it answers 0 (taken off its list). A smoking bullet arrives with its smoke stopped.
int32_t Bullet::update() {
  auto* type = static_cast<BulletType*>(objectType);
  if (justCreated != 0) {
    justCreated = 0;
    field24 = 0;
    if (owner != nullptr) position = owner->getPositionFromHS(ownerHotSpot);
    // FIX (A): no sound system (a world with no mission): the original called through the null one.
    if (type->soundEffectId != uint32_t(-1) && soundSystem != nullptr)
      soundSystem->playDigitalSample(type->soundEffectId, 1, this, 0, 0);
    flight = position;
    closest = 1.0e8f;
  }
  GameObject* const shooter = owner;
  if (shooter != nullptr) position = shooter->getPositionFromHS(ownerHotSpot);
  const int32_t visible = isVisible();
  if (appearance != nullptr) {
    appearance->field08 = visible;
    appearance->update();
  }
  const vector_3d from = flight;
  if (target != nullptr)
    setTargetPosition(target->getPositionFromHS(target->objectClass == 0x1e ? uint32_t(-1) : ownerHotSpot));
  // FIX (A): no target position (never connected): the original flies at whatever its stack held; here 0, 0, 0.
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
  int32_t result = 0;
  int32_t passed = 0;
  if (!(across >= closest)) {
    closest = float(across);
    result = 1;
  } else {
    passed = 1;
  }
  const double length = std::sqrt((double(dzf) * dzf + dx2) + dy2);
  double ux = dx;
  float uy = dyf, uz = dzf;
  if (length > 0.0 || length < 0.0) {
    const float lengthf = float(length);
    ux = double(dxf) / lengthf;
    uy = float(double(dyf) / lengthf);
    uz = float(double(dzf) / lengthf);
  }
  const vector_3d velocity{float(ux * step), float(double(uy) * step), float(double(uz) * step)};
  flight.x = float(double(velocity.x) + flight.x);
  flight.y = float(double(velocity.y) + flight.y);
  flight.z = float(double(velocity.z) + flight.z);

  if (smoke != nullptr) {
    result = 1;
    // FIX (A): a smoke type that makes no Smoke (none on the disc): the original runs Smoke's code on it anyway.
    auto* trail = dynamic_cast<Smoke*>(smoke);
    if (trail != nullptr) {
      trail->setOwnerPosition(flight);
      trail->setOwnerVelocity(velocity);
    }
    smoke->update();
    if (passed != 0) {
      if (trail != nullptr) trail->stopSmoking();
      result = 0;
    }
  }
  if (light != nullptr) {
    light->setPosition(flight);
    light->update();
  }
  depth = shots::depthFor(shooter);
  if (result != 0) return result;

  // FIX (A): more than its 5 shots: the original reads on past them (its smoke and flight as shots, then past it).
  if (target != nullptr) shots::hit(target, shots, numShots < 5 ? numShots : 5);
  GameObject* const struck = target;
  GameObject* effect = createObject(int32_t(struck != nullptr ? type->hitEffect : type->missEffect));
  if (effect == nullptr) return 0;
  if (struck != nullptr)
    effect->setPosition(struck->getPositionFromHS(struck->objectClass == 0x1e ? uint32_t(-1) : targetHotSpot));
  else if (targetPosition != nullptr)
    effect->setPosition(*targetPosition);
  const int32_t offList = field2c;
  if (offList == 0)
    addToFirstList(effect);
  else
    delete effect;
  if (target == nullptr && targetPosition != nullptr) shots::groundHit(*targetPosition, 6, offList == 0);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00655ae0 ?render@Bullet@@UAEXXZ (Bullet::render)
// From its second update on: its appearance (at its depth) and its smoke; its light always.
void Bullet::render() {
  if (field2c != 0) return;
  if (justCreated == 0 && appearance != nullptr) appearance->render(depth);
  if (smoke != nullptr && justCreated == 0) smoke->render();
  if (light != nullptr) light->render();
}
