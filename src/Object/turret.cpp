// L:\mcx\Object\turret.cpp: TurretType::createInstance 0x0069d960, Turret 0x0069da60 to 0x006a15c0.
#include "Object/turret.h"

#include <cmath>
#include <cstring>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Engine/bitflag.h"
#include "Engine/ceglist.h"
#include "Engine/elements.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/bldng.h"
#include "Object/fire.h"
#include "Object/objevnt.h"
#include "Object/object.h"
#include "Object/smoke.h"
#include "Object/team.h"
#include "Object/terrobj.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Vfx/vfx.h"
#include "Object/wchunk.h"
#include "crt/ftol.h"
#include "crt/x87cmp.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "main.h"
#include "mission/scenario.h"
#include "network/multplyr.h"
#include "sprite/gvactor.h"
#include "sprite/puactor.h"

TurretHooks turretHooks;

// MCX.EXE 2.99.7.2601 @ 0x0069d960 ?createInstance@TurretType@@UAEPAVBaseObject@@XZ (TurretType::createInstance)
GameObject* TurretType::createInstance() {
  auto* object = new (0x168) Turret;
  if (object == nullptr) return nullptr;
  object->BaseObject::init();
  object->GameObject::init();
  object->BigGameObject::init();
  if (object->init(this) != 0) return nullptr;
  object->field08 = int32_t(NextIdNumber++);
  return object;
}

// MCX.EXE 2.99.7.2601 @ 0x0069de70 ?handleCollision@TurretType@@UAEHPAVGameObject@@0@Z (TurretType::handleCollision)
int32_t TurretType::handleCollision(GameObject* collidee, GameObject* collider) {
  return hookCollision(this, collidee, collider);
}

// MCX.EXE 2.99.7.2601 @ 0x0069db80 ?init@TurretType@@UAEJPAVFile@@K@Z (TurretType::init)
int32_t TurretType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("TurretData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  const int32_t closed = fit.readIdULong("DmgLevelClosed", dmgLevelClosed);
  if (closed != 0) dmgLevelClosed = dmgLevel;
  fit.readIdULong("BlownEffectId", blownEffectId);
  if (closed != 0) blownEffectId = uint32_t(-1);
  fit.readIdULong("NormalEffectId", normalEffectId);
  if (closed != 0) normalEffectId = uint32_t(-1);
  fit.readIdULong("DamageEffectId", damageEffectId);
  if (closed != 0) damageEffectId = uint32_t(-1);
  if (fit.readIdLong("BasePixelOffsetX", basePixelOffsetX) != 0) basePixelOffsetX = 0;
  if (fit.readIdLong("BasePixelOffsetY", basePixelOffsetY) != 0) basePixelOffsetY = 0;
  if (fit.readIdFloat("ExplosionRadius", explosionRadius) != 0) explosionRadius = 0.0f;
  if (fit.readIdFloat("ExplosionDamage", explosionDamage) != 0) explosionDamage = 0.0f;
  if (fit.readIdFloat("Tonnage", tonnage) != 0) tonnage = 20.0f;
  if ((result = fit.readIdFloat("AttackRadius", attackRadius)) != 0) return result;
  if ((result = fit.readIdFloat("MaxTurretYawRate", maxTurretYawRate)) != 0) return result;
  if ((result = fit.readIdLong("WeaponType", weaponType)) != 0) return result;
  if ((result = fit.readIdLong("PilotSkill", pilotSkill)) != 0) return result;
  if (fit.readIdFloat("LittleExtent", littleExtent) != 0) littleExtent = 20.0f;
  if (fit.readIdLong("BuildingName", buildingName) != 0) buildingName = 164;
  if (fit.readIdLong("FireOffsetX", fireOffsetX) != 0) fireOffsetX = 0;
  if (fit.readIdLong("FireOffsetY", fireOffsetY) != 0) fireOffsetY = 0;
  if (fit.readIdLong("CenterOffsetX", centerOffsetX) != 0) centerOffsetX = 0;
  if (fit.readIdLong("CenterOffsetY", centerOffsetY) != 0) centerOffsetY = 0;
  return ObjectType::init(&fit);
}

// MCX.EXE 2.99.7.2601 @ 0x006a1300 ?init@Turret@@UAEJPAVObjectType@@@Z (Turret::init)
int32_t Turret::init(ObjectType* type) {
  int32_t result = GameObject::init(type);
  if (result != 0) return result;
  justCreated = 1;
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType == nullptr) return int32_t(0xdcdc0007);  // FIX (A): no appearance type list (0x6a1324)
  const uint32_t appearanceClass = uint32_t(type->appearanceType) & 0xff000000;
  if (appearanceClass == 0x5000000) {
    auto* actor = new GVAppearance;
    appearance = actor;
    if (actor == nullptr) return int32_t(0xfffd0001);
    if ((appType->appearanceNum & 0xff000000) != 0x5000000) return int32_t(0xfffd000a);
    if ((result = actor->init(appType, this)) != 0) return result;
    fieldE4 = 1;
    groundAppearance = 1;
  } else if (appearanceClass == 0x9000000) {
    auto* actor = new PUAppearance;
    appearance = actor;
    if (actor == nullptr) return int32_t(0xfffd0001);
    if ((appType->appearanceNum & 0xff000000) != 0x9000000) return int32_t(0xfffd000a);
    if ((result = actor->init(appType, this)) != 0) return result;
    fieldE4 = 0;
    groundAppearance = 0;
  } else {
    return int32_t(0xfffd000a);
  }
  auto* own = static_cast<TurretType*>(objectType);
  objectClass = 0x1e;
  destroyed = 0;
  fieldEc = 1;
  if (!x87Equal(double(own->attackRadius), 0.0)) own->extentRadius = own->attackRadius;
  alignment = -1;
  field108 = 0;
  if (own->extentRadius > 0.0f) field24 = 1;
  setPotentialContact(2);
  tonnage = own->tonnage;
  explDmg = own->explosionDamage;
  explRad = own->explosionRadius;
  name = buildingNameCopy(own->buildingName);
  fieldDc = 0;
  field118 = 0;
  smoke = nullptr;
  target = nullptr;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006a1290 ?destroy@Turret@@UAEXXZ (Turret::destroy)
void Turret::destroy() {
  delete appearance;
  appearance = nullptr;
  if (fire != nullptr) {
    fire->setPotentialContact(0);
    static_cast<Fire*>(fire)->owner = nullptr;
    delete fire;
    fire = nullptr;
  }
  systemHeapFree(name);
  name = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0069da80 ?setTerrainPosition@Turret@@UAEXAAVvector_2d@@0@Z (Turret::setTerrainPosition)
void Turret::setTerrainPosition(const vector_2d& offset, const vector_2d& place) {
  pixelOffsetX = crt_ftol(offset.x);
  pixelOffsetY = crt_ftol(offset.y);
  vertexNumber = crt_ftol(place.x);
  blockNumber = crt_ftol(place.y);
}

// MCX.EXE 2.99.7.2601 @ 0x006a09a0 ?setAlignment@Turret@@UAEXJ@Z (Turret::setAlignment)
void Turret::setAlignment(int32_t newAlignment) {
  BigGameObject::setAlignment(newAlignment);
  target = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006a09c0 ?handleEvent@Turret@@UAEJPAVObjectEvent@@@Z (Turret::handleEvent)
int32_t Turret::handleEvent(ObjectEvent* event) {
  if (event->type != 0) return 0;
  switch (event->value) {
    case 0x1c: selected = 1; break;
    case 0x1d: selected = 0; break;
    case 0x1e: field2c = 1; break;
    case 0x1f: field2c = 0; break;
    default: break;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0069e010 ?isVisible@Turret@@QAEHPAVCamera@@@Z (Turret::isVisible)
int32_t Turret::isVisible(Camera* camera) {
  if (camera == nullptr || camera->active == 0) return 0;
  int32_t visible = camera->vertexProject(blockNumber, vertexNumber, screenPos);
  if (appearance != nullptr) visible = appearance->recalcBounds(camera);
  if (visible == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006a0b10 ?isRevealed@Turret@@UAEHXZ (Turret::isRevealed)
int32_t Turret::isRevealed() {
  return seenCorners(vertexRow(blockNumber, vertexNumber), vertexCol(blockNumber, vertexNumber)) != 0 ? 1 : 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006a0bf0 ?enemyRevealed@Turret@@QAEHXZ (Turret::enemyRevealed)
int32_t Turret::enemyRevealed() {
  // FIX (A): no home team (0x6a0bf6) or no visibility map: none seen.
  ByteFlag* bits =
      homeTeam != nullptr && homeTeam->alignment == -1 ? Terrain::terrainVisibleBits : Terrain::ClanVisibleBits;
  if (bits == nullptr) return 0;
  const int32_t row = vertexRow(blockNumber, vertexNumber), col = vertexCol(blockNumber, vertexNumber);
  if (bits->getFlag(uint32_t(row), uint32_t(col)) != 0) return 1;
  if (bits->getFlag(uint32_t(row + 1), uint32_t(col)) != 0) return 1;
  if (bits->getFlag(uint32_t(row + 1), uint32_t(col + 1)) != 0) return 1;
  return bits->getFlag(uint32_t(row), uint32_t(col + 1)) != 0 ? 1 : 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006a0a20 ?lightOnFire@Turret@@QAEXM@Z (Turret::lightOnFire)
void Turret::lightOnFire(float time) {
  const int32_t effect = int32_t(static_cast<TurretType*>(objectType)->blownEffectId);
  if (effect == -1) {
    _WeaponShotInfo shot;
    shot.init(0, -1, 1.0f, 0, 0);
    if (inNetworkGame()) {
      if (isNetworkServer()) handleWeaponHit(&shot, 1);
    } else {
      handleWeaponHit(&shot, 0);
    }
    return;
  }
  if (fire == nullptr) makeBuildingFire(this, effect, fire, onFire, 0);
  if (Fire* f = fire != nullptr ? asFire(fire) : nullptr) {
    f->addTimeLeftToBurn(time);
    onFire = 1;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0069edc0 ?getPositionFromHS@Turret@@UAE?AVvector_3d@@K@Z (Turret::getPositionFromHS)
vector_3d Turret::getPositionFromHS(uint32_t hotSpot) {
  float x = position.x, y = position.y, z = position.z;
  auto* own = static_cast<TurretType*>(objectType);
  if (own->fireOffsetX != 0 || own->fireOffsetY != 0 || own->centerOffsetX != 0 || own->centerOffsetY != 0) {
    float sinPart = 0.0f;
    double cosPart = 0.0, up = 0.0;
    if (int32_t(hotSpot) != -1) {
      const float offset = float(own->fireOffsetX);
      up = double(own->fireOffsetY);
      const double angle = (double(facing) + 45.0) * 0.017453292519943295;
      sinPart = float(std::sin(angle) * double(offset));
      cosPart = std::cos(angle) * double(offset);
    }
    x = float((double(x) + double(own->centerOffsetX)) + double(sinPart));
    y = float(double(y) - (double(own->centerOffsetY) + cosPart));
    z = float(double(z) + up);
  }
  return vector_3d{x, y, z};
}

// MCX.EXE 2.99.7.2601 @ 0x0069e080 ?update@Turret@@UAEJXZ (Turret::update)
int32_t Turret::update() {
  if (justCreated != 0) {
    justCreated = 0;
    placeOnVertex(position, blockNumber, vertexNumber, float(pixelOffsetX), double(pixelOffsetY));
    mapVertex(blockNumber, vertexNumber, tileCol, tileRow, tileX, tileY, tileElevation, " tbldg MapTile Out of Bounds ");
    if (appearance != nullptr) {  // FIX (A): no appearance (0x69e303)
      appearance->field08 = 1;
      appearance->update();
      appearance->recalcBounds(eye);
    }
  }
  if (destroyed != 0) {
    field24 = 0;
    return 1;
  }
  auto* net = static_cast<MultiPlayer*>(events.MPlayer);
  if ((net == nullptr || net->isServer != 0) && target != nullptr) {
    const vector_3d at = target->getPosition();
    const float dx = at.x - position.x;
    const float dy = at.y - position.y;
    const float reach = getExtentRadius();
    if (target->isDisabled() != 0 || target->isDestroyed() != 0 ||
        !(double(reach) * double(reach) >= double(dy) * double(dy) + double(dx) * double(dx)))
      target = nullptr;
  }
  awake = getAwake();
  const bool unseen = (alignment == 1 && sawIS == 0) || (alignment == -1 && sawClan == 0);
  if (events.turn > 1 && awake != 0 && unseen) {
    vector_3d facingOut = {0, 0, 0};
    const float sight = events.scenario != nullptr ? events.scenario->sightRange : 0.0f;  // FIX (A): no scenario
    if (alignment == 1) {
      if (land != nullptr) land->markSeen(position, facingOut, 360.0f, sight, 1);  // FIX (A): no terrain
      sawIS = 1;
    } else {
      if (land != nullptr) land->markSeen(position, facingOut, 360.0f, sight, 2);
      sawClan = 1;
    }
  }
  auto* pu = groundAppearance == 0 ? static_cast<PUAppearance*>(appearance) : nullptr;
  if (awake != 0) {
    if (target != nullptr) {
      const float rel = float(double(relFacingTo(target->getPosition(), -1)) + double(facing));
      // 0x69e4e4 to 0x69e54b: a turn outside -2..2 is taken whole (the clamp at 0x69e532 picks the same value).
      double turn = 0.0;
      if (rel < -2.0f || !(rel <= 2.0f)) turn = double(-rel);
      facing = float(turn + double(facing));
      int32_t mode = 0;
      if (pu != nullptr) mode = pu->setCombatMode(1);
      if (fieldE4 == 0) fieldE4 = pu != nullptr ? (mode == 2 ? 1 : 0) : 1;
    } else {
      int32_t mode = 0;
      if (pu != nullptr) mode = pu->setCombatMode(0);
      if (fieldE4 != 0) fieldE4 = pu != nullptr ? (mode == 2 ? 1 : 0) : 0;
    }
  } else if (pu != nullptr) {
    // 0x69e660 to 0x69e67b: a turret not awake closes; ecx at 0x69e5ec is setCombatMode's last (0 only in state 3, frame 0).
    const int32_t mode = pu->setCombatMode(0);
    if (mode == 2)
      fieldE4 = 1;
    else if (!(mode == 3 && pu->currentFrame == 0))
      fieldE4 = 0;
  }
  if (destroyed == 0 && target != nullptr && isWeaponReady() != 0 && awake != 0 &&
      (net == nullptr || net->isServer != 0))
    fireWeapon(target);
  if (numFireChunks > 0) updateWeaponFireChunks(1);
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006a15c0 ?handleWeaponHit@Turret@@UAEJPAU_WeaponShotInfo@@H@Z (Turret::handleWeaponHit)
int32_t Turret::handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) {
  if (shot == nullptr) return 0;
  if (addMultiplayChunk != 0) sendWeaponHitChunk(this, shot, 0);
  const float total = float(double(getDamage()) + shot->damage);
  setDamage(total);
  auto* own = static_cast<TurretType*>(objectType);
  if (double(int32_t(own->dmgLevel)) > double(total)) return 0;
  destroyed = 1;
  if (appearance != nullptr) {  // FIX (A): no appearance (0x6a1634)
    if (groundAppearance != 0)
      static_cast<GVAppearance*>(appearance)->setTypeId(2);
    else
      static_cast<PUAppearance*>(appearance)->setDestroyed();
    appearance->field08 = onScreen();
    appearance->update();
  }
  if (smoke != nullptr) {
    Smoke* puffs = smoke;
    puffs->setOwner(this);
    puffs->setOwnerPosition(position);
    puffs->update();
    smokeTime = float(double(smokeTime) - double(shell.frameLength));
    if (!(double(smokeTime) > -30.0)) {
      delete puffs;
      smoke = nullptr;
    }
  }
  field24 = 0;
  status = 2;
  if (onFire == 0) {
    const int32_t effect = int32_t(own->blownEffectId);
    if (effect != -1) {
      if (GameObject* made = createObject(effect)) {
        made->setPosition(position);
        if (made->objectClass == 6) {
          fire = made;
          made->setPotentialContact(3);
          static_cast<Fire*>(made)->owner = this;
          made->setTonnage(40.0f);
          onFire = 1;
        } else {
          addToFirstList(made);
        }
      }
    } else if (fire != nullptr) {
      static_cast<Fire*>(fire)->addTimeLeftToBurn(2.0f);
    }
    objectType->createExplosion(position, explDmg, explRad);
  }
  return 0;
}

// 0x006a0d0c to 0x006a0f86 (Turret::render)
static void drawTurretBlip(Turret* turret) {
  if (homeTeam == nullptr || turret->getContactType(homeTeam->id) != 2) return;  // FIX (A): no home team
  if (events.scenario == nullptr || ElementList == nullptr) return;  // FIX (A): scenario or element list null
  uint8_t* shape;
  const char* blip;
  if (turret->getTonnage() > 50.0f) {
    shape = events.scenario->sensorShapes[0], blip = "tblip1";
  } else if (turret->getTonnage() > 35.0f) {
    shape = events.scenario->sensorShapes[2], blip = "tblip2";
  } else {
    shape = events.scenario->sensorShapes[4], blip = "tblip3";
  }
  if (shape == nullptr) return;
  if (turret->field78 >= VFX_shape_count(shape)) {
    if (soundSystem != nullptr && useSound != 0) soundSystem->playDigitalSample(0x14, 1, turret, 0, 1);
    turret->field78 = 0;
  }
  ElementList->openGroup(-100000, 1);
  auto* element = new VFXElement(shape, turret->screenPos.x, turret->screenPos.y, turret->field78, 0, nullptr, 0, 0);
  std::strcpy(element->name, blip);
  ElementList->add(element);
  turret->field78++;
}

// MCX.EXE 2.99.7.2601 @ 0x006a0cd0 ?render@Turret@@UAEXXZ (Turret::render)
void Turret::render() {
  if (justCreated != 0) return;
  if (appearance != nullptr) {
    appearance->field08 = isVisible(eye);
    appearance->update();
  }
  drawTurretBlip(this);
  if (windowsVisible != events.turn) return;
  const int32_t corners = seenCorners(vertexRow(blockNumber, vertexNumber), vertexCol(blockNumber, vertexNumber));
  uint8_t* haze = cornerHaze(corners);
  // FIX (A): no appearance (0x6a1107): the original wrote through 0.
  if (appearance == nullptr) return;
  if (groundAppearance != 0)
    static_cast<GVAppearance*>(appearance)->hazeTable = haze;
  else
    static_cast<PUAppearance*>(appearance)->hazeTable = haze;
  const bool special = corners != 0 && groundAppearance == 0 && objectType->objTypeNum == 0x2f2;
  if ((corners != 0 && groundAppearance != 0) || (corners == 4 && groundAppearance == 0) || special) {
    appearance->render(0);
    if (fire != nullptr) fire->render();
  }
  if (drawExtents == 0 || eye == nullptr) return;  // FIX (A): no camera
  float radius = objectType->extentRadius;
  if (eye->cameraScale == 1) radius = float(double(radius) * 0.5);
  drawExtentEllipse(position, vector_2d{radius, radius});
}
