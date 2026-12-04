// The original's L:\mcx\Object\explode.cpp: an explosion, its type and CreateExplosion. docs/effects.md.
#include "Object/explode.h"

#include <cmath>

#include "Appear/apprtype.h"
#include "Lib/Inifile.h"
#include "Object/collsn.h"
#include "Object/gate.h"
#include "Object/object.h"
#include "Object/turret.h"
#include "Object/wchunk.h"
#include "Sound/soundsys.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "sprite/actor.h"

namespace {

int32_t multiplayer() { return weaponChunkHooks.isMultiplayer != nullptr && weaponChunkHooks.isMultiplayer() != 0; }
int32_t multiplayerServer() { return weaponChunkHooks.isServer != nullptr && weaponChunkHooks.isServer() != 0; }

// A turret's or gate's little extent (their types' +0x58).
float littleExtent(GameObject* object) {
  if (auto* turret = dynamic_cast<TurretType*>(object->objectType)) return turret->littleExtent;
  if (auto* gate = dynamic_cast<GateType*>(object->objectType)) return gate->littleExtent;
  return 0;
}

}  // namespace

// ---- ExplosionType

// MCX.EXE 2.99.7.2601 @ 0x0065f780 ?createInstance@ExplosionType@@UAEPAVBaseObject@@XZ (ExplosionType::createInstance)
// A new explosion (its constructor inline: the bases' init(), then its fields), init(type) run; its id given. When
// init fails: none, its block left in objectCache (as the original).
GameObject* ExplosionType::createInstance() {
  auto* explosion = new (0x9c) Explosion;
  if (explosion == nullptr) return nullptr;
  explosion->BaseObject::init();
  explosion->GameObject::init();
  explosion->BigGameObject::init();
  explosion->appearance = nullptr;
  explosion->justCreated = 1;
  explosion->blastDone = 0;
  explosion->timer = 0;
  explosion->damageChunk = 0;
  explosion->light = nullptr;
  if (explosion->init(this) != 0) return nullptr;
  explosion->field08 = int32_t(NextIdNumber++);
  return explosion;
}

// MCX.EXE 2.99.7.2601 @ 0x0065fa20 ?handleCollision@ExplosionType@@UAEHPAVGameObject@@0@Z (ExplosionType::handleCollision)
// The explosion (collidee) hits what it touches with its damage, in chunks of DamageChunkSize: a mover each chunk at
// a hit location of its own; a turret or gate (measured from its edge, out of reach past the blast's radius) each
// chunk at location 0; anything else all of it at once. Not on a multiplayer client.
int32_t ExplosionType::handleCollision(GameObject* collidee, GameObject* collider) {
  if (multiplayer() && !multiplayerServer()) return 0;
  float damage = collidee->getExplDmg();
  if (damage == 0.0f) return 0;
  const float chunk = damage > damageChunkSize ? damageChunkSize : damage;
  const int32_t cls = collider->objectClass;
  _WeaponShotInfo shot;
  if (cls == 2 || cls == 3 || cls == 4 || cls == 8) {
    shot.init(nullptr, -1, chunk, 0, 0);
    if (!(damage > 0.0f)) return 0;
    double left;
    do {
      shot.hitLocation = collider->calcHitLocation(collidee, -1, 4, 0);
      collider->handleWeaponHit(&shot, multiplayer());
      left = double(damage) - damageChunkSize;
      damage = float(left);
    } while (left > 0.0);
    return 0;
  }
  if (cls != 0x1e && cls != 0x1f) {
    shot.init(nullptr, -1, collidee->getExplDmg(), 0, 0);
    collider->handleWeaponHit(&shot, multiplayer());
    return 0;
  }
  const vector_3d to = collider->getPosition();
  const vector_3d from = collidee->getPosition();
  const double dx = double(to.x) - from.x;
  const double dy = double(to.y) - from.y;
  const double dz = double(to.z) - from.z;
  const double distance = std::sqrt((dz * dz + dy * dy) + dx * dx);
  const float little = littleExtent(collider);
  if (!(little >= distance)) {
    const float beyond = float(distance - little);
    if (!(collidee->getExtentRadius() >= beyond)) return 0;
  }
  // A turret's damage is asked again (the original kept the distance in its slot); a gate's is the first answer.
  if (cls == 0x1e) damage = collidee->getExplDmg();
  shot.init(nullptr, -1, chunk, 0, 0);
  if (!(damage > 0.0f)) return 0;
  double left;
  do {
    shot.hitLocation = 0;
    collider->handleWeaponHit(&shot, multiplayer());
    left = double(damage) - damageChunkSize;
    damage = float(left);
  } while (left > 0.0);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0065f8f0 ?init@ExplosionType@@UAEJPAVFile@@K@Z (ExplosionType::init)
int32_t ExplosionType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("ExplosionData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
  if (fit.readIdLong("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0;
  if (fit.readIdULong("LightObjectId", lightObjectId) != 0) lightObjectId = uint32_t(-1);
  if (fit.readIdFloat("DamageChunkSize", damageChunkSize) != 0) damageChunkSize = 5.0f;
  return ObjectType::init(&fit);
}

// ---- Explosion

// MCX.EXE 2.99.7.2601 @ 0x0065f820 ?init@Explosion@@UAEXXZ (Explosion::init)
void Explosion::init() {
  justCreated = 1;
  appearance = nullptr;
  blastDone = 0;
  timer = 0;
  damageChunk = 0;
  light = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006602c0 ?init@Explosion@@UAEJPAVObjectType@@@Z (Explosion::init)
// Its appearance (a VFXAppearance of an effect's appearance type), its radius and damage when the type gives a
// radius, and its type's light made.
int32_t Explosion::init(ObjectType* type) {
  int32_t result = GameObject::init(type);
  if (result != 0) return result;
  justCreated = 1;
  field24 = 0;
  blastDone = 0;
  timer = 0;
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType == nullptr) return int32_t(0xdcdc0003);
  if ((appType->appearanceNum & 0xff000000u) != 0x2000000u) return int32_t(0xdcdc0005);
  appearance = new VFXAppearance;
  if (appearance == nullptr) return int32_t(0xdcdc0004);
  result = appearance->init(appType, this);
  if (result != 0) return result;
  objectClass = 5;
  auto* explosionType = static_cast<ExplosionType*>(type);
  if (explosionType->explosionRadius != 0) {
    setExtentRadius(float(explosionType->explosionRadius));
    setExplDmg(float(explosionType->dmgLevel));
  }
  auto* own = static_cast<ExplosionType*>(objectType);
  if (own->lightObjectId != uint32_t(-1)) light = createObject(int32_t(own->lightObjectId));
  damageChunk = own->damageChunkSize;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00660280 ?destroy@Explosion@@UAEXXZ (Explosion::destroy)
void Explosion::destroy() {
  delete appearance;
  appearance = nullptr;
  delete light;
  light = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0065fd60 ?onScreen@Explosion@@UAEHXZ (Explosion::onScreen)
int32_t Explosion::onScreen() {
  Camera* camera = projectOnScreen(this);
  if (camera == nullptr || appearance == nullptr || appearance->recalcBounds(camera) == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0065fe10 ?handleStaticCollision@Explosion@@UAEXXZ (Explosion::handleStaticCollision)
// In its blast's frame (field24): everything on the 3x3 terrain blocks round its own is checked against it.
void Explosion::handleStaticCollision() {
  if (field24 == 0) return;
  int32_t block = 0, vertex = 0;
  getBlockAndVertexNumber(block, vertex);
  checkBlockObjects(this, block, [](GameObject* object, GameObject* other) {
    // FIX (A): no collision system (a world with no mission): the original called through the null one.
    if (collisionSystem != nullptr) collisionSystem->detectStaticCollision(object, other);
  });
}

// MCX.EXE 2.99.7.2601 @ 0x00660150 ?update@Explosion@@UAEJXZ (Explosion::update)
// Its sound at the first update; its blast (field24, what handleStaticCollision waits for) for the one update that
// passes half a second; its light kept on it. Its appearance's update's answer (0 when the animation ends).
int32_t Explosion::update() {
  const int32_t visible = onScreen();
  if (justCreated != 0) {
    justCreated = 0;
    field24 = 0;
    const uint32_t sound = static_cast<ExplosionType*>(objectType)->soundEffectId;
    // FIX (A): no sound system (a world with no mission): the original called through the null one.
    if (sound != uint32_t(-1) && soundSystem != nullptr) soundSystem->playDigitalSample(sound, 1, this, 0, 0);
  }
  const int32_t wasDone = blastDone;
  if (wasDone != 0) field24 = 0;
  const double time = double(shell.frameLength) + timer;
  timer = float(time);
  if (time > 0.5 && wasDone == 0) {
    blastDone = 1;
    field24 = 1;
  }
  if (light != nullptr) {
    light->setPosition(position);
    light->update();
  }
  appearance->field08 = visible;
  return appearance->update();
}

// MCX.EXE 2.99.7.2601 @ 0x00660230 ?render@Explosion@@UAEXXZ (Explosion::render)
// Drawn (depth -150) from its second frame on, when onScreen saw it this turn; its light after it.
void Explosion::render() {
  if (events.gamePaused != 0) onScreen();
  if (justCreated == 0 && windowsVisible == events.turn) appearance->render(-150);
  if (light != nullptr) light->render();
}

// ---- CreateExplosion

void CreateExplosion(int32_t explosionType, vector_3d& position, float damage, float radius) {
  if (explosionType == -1) return;
  GameObject* explosion = createObject(explosionType);
  if (explosion == nullptr) return;
  explosion->setPosition(position);
  if (radius != 0.0f) {
    explosion->setExtentRadius(radius);
    explosion->setExplDmg(damage);
  }
  addToFirstList(explosion);
}
