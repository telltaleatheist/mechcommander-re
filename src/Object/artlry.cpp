// The original's L:\mcx\Object\artlry.cpp: an artillery strike, the camera drone a sensor strike launches, and their
// types. docs/objects.md, "Artillery and the camera drone".
#include "Object/artlry.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Camera/camlist.h"
#include "Engine/ceglist.h"
#include "Engine/cfont.h"
#include "Engine/elements.h"
#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/objevnt.h"
#include "Object/object.h"
#include "Object/objque.h"
#include "Object/gate.h"
#include "Object/turret.h"
#include "Object/wchunk.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Vfx/vfx.h"
#include "ai/move.h"
#include "crt/ftol.h"
#include "fixes/fixes.h"
#include "gui/afont.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "sprite/gvactor.h"
#include "sprite/sprtmgr.h"

ArtilleryHooks artilleryHooks;
TeamStandIn* clanTeam = nullptr;
GameObject* BadGuy = nullptr;
int32_t MineExplosion = 0;
float MineSplashDamage = 0;
float MineSplashRange = 0;
int32_t NumCameraDrones = 0;
uint8_t launchedColor = 0x1f;
const int32_t ArtilleryTypes[8] = {0xf9, 0xf8, 0xfa, 0x204, 0x1fc, 0x1fb, 0x1fd, 0x204};

namespace {

int32_t multiplayer() { return weaponChunkHooks.isMultiplayer != nullptr && weaponChunkHooks.isMultiplayer() != 0; }
int32_t multiplayerServer() { return weaponChunkHooks.isServer != nullptr && weaponChunkHooks.isServer() != 0; }

// objectList's first list's tail, as CallArtillery and Artillery::update add inline (nothing when there is no list
// or no object). FIX (A): no objectList at all: the original read through the null one.
void addToFirstList(GameObject* object) {
  if (objectList == nullptr) return;
  ObjectQueueNode* list = objectList->head;
  if (list == nullptr || object == nullptr) return;
  object->queueNext = nullptr;
  if (list->tail == nullptr) {
    list->tail = object;
    list->head = object;
  } else {
    list->tail->queueNext = object;
    list->tail = object;
  }
}

// Artillery's and the drone's onScreen: where camera 1 shows the object (from the terrain's projection of it), in
// screenPos. The camera and turn are BigGameObject::onScreen's.
Camera* projectOnScreen(BigGameObject* object) {
  Camera* camera = cameraList ? cameraList->findCameraFromIDNumber(1) : nullptr;
  if (camera == nullptr || camera->active == 0) return nullptr;
  // FIX (A): with no terrain the original used two uninitialized stack vectors; 0 here.
  vector_2d at100{}, at50{};
  if (land != nullptr) land->projectTerrain(object->position, at100, at50);
  if (camera->cameraScale == 1) {
    object->screenPos.x = float(double(at50.x) - camera->screen50.x + camera->halfWidth);
    object->screenPos.y = float(double(at50.y) - camera->screen50.y + camera->halfHeight);
  } else {
    object->screenPos.x = float(double(at100.x) - camera->screen100.x + camera->halfWidth);
    object->screenPos.y = float(double(at100.y) - camera->screen100.y + camera->halfHeight);
  }
  return camera;
}

// Artillery's and the drone's handleEvent: selected and the +0x2c flag set or cleared by events 0x1c to 0x1f.
void selectionEvent(GameObject* object, ObjectEvent* event) {
  if (event->type != 0) return;
  switch (event->value) {
    case 0x1c: object->selected = 1; break;
    case 0x1d: object->selected = 0; break;
    case 0x1e: object->field2c = 1; break;
    case 0x1f: object->field2c = 0; break;
    default: break;
  }
}

}  // namespace

// ---- CallArtillery and ArtilleryChunk

// MCX.EXE 2.99.7.2601 @ 0x0064dda0 ?CallArtillery@@YAXJJVvector_3d@@JH@Z (CallArtillery)
// A strike of strikeType (0 to 7: big, small, sensor, sensor again, and the four again; 4 to 6 the first three in
// multiplayer) by a commander, if it has one left: the artillery made, given the commander's side, put on objectList
// and placed. The home commander's strike buttons refreshed. Its time to impact the time given (-1 for its type's,
// and anything under 3 is its type's too); in multiplayer the server sends it on.
void CallArtillery(int32_t commanderId, int32_t strikeType, vector_3d position, int32_t time, int32_t commanderLast) {
  if (uint32_t(strikeType) > 7) {
    Fatal(0, " ArtilleryStrike: Bad StrikeType ");
    // FIX (A): the game ends at Fatal; the original went on and read its type past the table's 8.
    return;
  }
  if (artilleryHooks.strikesLeft != nullptr) {
    int32_t* left = artilleryHooks.strikesLeft(commanderId, strikeType & 3);
    if (left != nullptr) {
      if (*left <= 0) return;
      --*left;
    }
  }
  if (multiplayer()) {
    if (strikeType == 4)
      strikeType = 0;
    else if (strikeType == 5)
      strikeType = 1;
    else if (strikeType == 6)
      strikeType = 2;
  }
  auto* strike = static_cast<Artillery*>(createObject(ArtilleryTypes[strikeType]));
  // FIX (A): none made (no type manager, the heap full): the original went on through the null object.
  if (strike == nullptr) return;
  strike->commanderLast = commanderLast;
  if (artilleryHooks.commanderTeamId != nullptr) strike->setAlignment(artilleryHooks.commanderTeamId(commanderId));
  addToFirstList(strike);
  strike->setPosition(position);
  if (artilleryHooks.isHomeCommander != nullptr && artilleryHooks.isHomeCommander(commanderId) != 0 &&
      artilleryHooks.refreshStrikeButtons != nullptr)
    artilleryHooks.refreshStrikeButtons();
  if (time != -1) strike->timeToImpact = float(time);
  if (time < 3) strike->timeToImpact = -1.0f;
  if (multiplayer() && multiplayerServer() && artilleryHooks.addArtilleryChunk != nullptr)
    artilleryHooks.addArtilleryChunk(commanderId, strikeType, position, time);
}

void* ArtilleryChunk::operator new(size_t size) {
  return systemHeap != nullptr ? systemHeap->malloc(uint32_t(size)) : std::malloc(size);
}

void ArtilleryChunk::operator delete(void* p) {
  if (systemHeap != nullptr)
    systemHeap->free(p);
  else
    std::free(p);
}

// MCX.EXE 2.99.7.2601 @ 0x0064e000 ?build@ArtilleryChunk@@QAEXJJVvector_3d@@J@Z (ArtilleryChunk::build)
void ArtilleryChunk::build(int32_t commander, int32_t type, vector_3d position, int32_t secs) {
  commanderId = int8_t(commander);
  strikeType = int8_t(type);
  worldCoordToMapCell(position, row, col);
  seconds = int8_t(secs);
  data = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064e050 ?pack@ArtilleryChunk@@QAEXXZ (ArtilleryChunk::pack)
// commander 3 bits, type 3, column 10, row 10, seconds + 1 the rest (the bytes sign-extended, as the original).
void ArtilleryChunk::pack() {
  uint32_t w = (uint32_t(row) << 10) | uint32_t(col);
  w = (w << 3) | uint32_t(int32_t(strikeType));
  w <<= 3;
  w |= uint32_t(int32_t(seconds) + 1) << 26;
  w |= uint32_t(int32_t(commanderId));
  data = w;
}

// MCX.EXE 2.99.7.2601 @ 0x0064e080 ?unpack@ArtilleryChunk@@QAEXXZ (ArtilleryChunk::unpack)
void ArtilleryChunk::unpack() {
  uint32_t w = data;
  commanderId = int8_t(w & 7);
  w >>= 3;
  strikeType = int8_t(w & 7);
  w >>= 3;
  col = int32_t(w & 0x3ff);
  w >>= 10;
  row = int32_t(w & 0x3ff);
  seconds = int8_t(((w >> 10) & 0x3f) - 1);
}

// MCX.EXE 2.99.7.2601 @ 0x0064e0c0 ?equalTo@ArtilleryChunk@@QAEHPAV1@@Z (ArtilleryChunk::equalTo)
int32_t ArtilleryChunk::equalTo(ArtilleryChunk* chunk) {
  return commanderId == chunk->commanderId && strikeType == chunk->strikeType && row == chunk->row &&
         col == chunk->col && seconds == chunk->seconds;
}

// ---- ArtilleryType's objects

// MCX.EXE 2.99.7.2601 @ 0x0064e120 ?createInstance@ArtilleryType@@UAEPAVBaseObject@@XZ (ArtilleryType::createInstance)
// A new strike (its constructor inline: the bases' init() and its own, then its fields), init(type) run; its id
// given. When init fails: none, the strike's block left in objectCache (as the original).
GameObject* ArtilleryType::createInstance() {
  auto* strike = new (0xd8) Artillery;
  if (strike == nullptr) return nullptr;
  strike->BaseObject::init();
  strike->GameObject::init();
  strike->BigGameObject::init();
  strike->Artillery::init();
  strike->timeToImpact = -1.0f;
  strike->timeToLaunch = -1.0f;
  strike->justCreated = 1;
  strike->commanderLast = 1;
  strike->currentFrame = 0;
  strike->frameTime = 0;
  strike->lastFrame = 0;
  strike->startTime = 0;  // (init() set it to the mission's clock)
  strike->sensor = nullptr;
  strike->sensorRange = 0;
  strike->sensorTime = 0;
  strike->impactDone = 0;
  strike->soundPlayed = 0;
  if (strike->init(this) != 0) return nullptr;
  strike->field08 = int32_t(NextIdNumber++);
  return strike;
}

// MCX.EXE 2.99.7.2601 @ 0x0064f5b0 ?handleCollision@ArtilleryType@@UAEHPAVGameObject@@0@Z (ArtilleryType::handleCollision)
// A strike that has landed hits what it touches: within its major range the major hits, beyond it the minor ones,
// each the type's damage (a mover's hit location by how far, its entry angle from the strike). A building (classes
// 0x1e and 0x1f, a turret or gate) is measured from its edge and is out of reach past the major range. Not on a
// multiplayer client.
int32_t ArtilleryType::handleCollision(GameObject* collidee, GameObject* collider) {
  if (multiplayer() && !multiplayerServer()) return 0;
  auto* strike = static_cast<Artillery*>(collidee);
  if (strike->impactDone == 0) return 0;
  const vector_3d to = collider->getPosition();
  const vector_3d from = strike->getPosition();
  const double dx = double(to.x) - from.x;
  const double dy = double(to.y) - from.y;
  const float distance = float(std::sqrt(dx * dx + dy * dy) * metersPerWorldUnit);
  const int32_t colliderClass = collider->objectClass;
  if (colliderClass == 0x1e || colliderClass == 0x1f) {
    // A turret's or gate's little extent (their types' +0x58), in meters.
    float little = 0;
    if (auto* turret = dynamic_cast<TurretType*>(collider->objectType))
      little = turret->littleExtent;
    else if (auto* gate = dynamic_cast<GateType*>(collider->objectType))
      little = gate->littleExtent;
    const double edge = double(little) * metersPerWorldUnit;
    if (edge < distance) {
      const float beyond = float(distance - edge);
      if (beyond > static_cast<ArtilleryType*>(strike->getObjectType())->nominalMajorRange) return 0;
    }
  }
  const bool major = !(distance > static_cast<ArtilleryType*>(strike->getObjectType())->nominalMajorRange);
  for (int32_t i = 0;; i++) {
    auto* type = static_cast<ArtilleryType*>(strike->getObjectType());
    if (!(float(i) < (major ? type->nominalMajorHits : type->nominalMinorHits))) break;
    _WeaponShotInfo shot;
    shot.init(nullptr, -3, static_cast<ArtilleryType*>(strike->getObjectType())->nominalDamage, 0, 0);
    if (colliderClass == 2 || colliderClass == 3 || colliderClass == 4 || colliderClass == 8) {
      const int32_t source = float(minArtilleryHeadRange) < distance ? 4 : 2;
      shot.hitLocation = collider->calcHitLocation(strike, -1, source, 0);
      shot.setEntryAngle(collider->relFacingTo(strike->getPosition(), -1));
    }
    collider->handleWeaponHit(&shot, multiplayer());
  }
  return 0;
}

// ---- Artillery

// MCX.EXE 2.99.7.2601 @ 0x0064eed0 ??_EArtillery@@UAEPAXI@Z (Artillery's vector deleting destructor)
Artillery::~Artillery() { Artillery::destroy(); }

// MCX.EXE 2.99.7.2601 @ 0x0064eec0 ?kill@Artillery@@UAEJXZ (Artillery::kill)
int32_t Artillery::kill() { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x00650b20 ?init@Artillery@@UAEJPAVObjectType@@@Z (Artillery::init)
// A flag for each of its type's explosions, when it does damage.
int32_t Artillery::init(ObjectType* type) {
  const int32_t result = GameObject::init(type);
  if (result != 0) return result;
  setExists(1);
  justCreated = 1;
  objectClass = 7;
  impactDone = 0;
  timeToImpact = -1.0f;
  auto* artType = static_cast<ArtilleryType*>(type);
  if (artType->nominalDamage != 0.0f) {
    const uint32_t size = uint32_t(artType->numExplosions) * 4;
    explosionsDone = static_cast<int32_t*>(systemHeap->malloc(size));
    // FIX (A): the heap full: the original cleared through the null pointer.
    if (explosionsDone != nullptr) std::memset(explosionsDone, 0, size);
  } else {
    explosionsDone = nullptr;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064fe10 ?init@Artillery@@UAEXXZ (Artillery::init)
void Artillery::init() { startTime = events.scenarioTime; }

// MCX.EXE 2.99.7.2601 @ 0x00650ad0 ?destroy@Artillery@@UAEXXZ (Artillery::destroy)
// Its sensor let go; its explosion flags freed (the pointer left as it was, as the original: destroy runs once more
// from the destructor, freeing it again, which systemHeap's free shrugs off).
void Artillery::destroy() {
  if (sensor != nullptr) {
    if (artilleryHooks.setSensorTeam != nullptr) artilleryHooks.setSensorTeam(sensor, nullptr);
    if (artilleryHooks.freeSensor != nullptr) artilleryHooks.freeSensor(sensor);
    sensor = nullptr;
  }
  if (systemHeap != nullptr) systemHeap->free(explosionsDone);
}

// MCX.EXE 2.99.7.2601 @ 0x006507c0 ?drawSelectBox@Artillery@@QAEXE@Z (Artillery::drawSelectBox)
void Artillery::drawSelectBox(uint8_t) {}

// MCX.EXE 2.99.7.2601 @ 0x006507d0 ?handleEvent@Artillery@@UAEJPAVObjectEvent@@@Z (Artillery::handleEvent)
int32_t Artillery::handleEvent(ObjectEvent* event) {
  selectionEvent(this, event);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064fec0 ?setJustCreated@Artillery@@QAEXXZ (Artillery::setJustCreated)
// Its first update or render (nothing after): the type's times and range taken up, and a sensor made for a sensor
// strike, seeing for the Clans (alignment -1) or the Inner Sphere (1).
void Artillery::setJustCreated() {
  auto* type = static_cast<ArtilleryType*>(objectType);
  if (justCreated == 0) return;
  justCreated = 0;
  if (timeToImpact == -1.0f) timeToImpact = type->nominalTimeToImpact;
  sensorTime = 0;
  field24 = 0;
  sensorActive = 0;
  sensorRange = type->nominalSensorRange;
  currentFrame = type->startFrame;
  timeToLaunch = type->nominalTimeToLaunch;
  if (sensorRange != 0.0f) {
    sensor = artilleryHooks.newSensor != nullptr ? artilleryHooks.newSensor() : nullptr;
    if (alignment == -1)
      setSensorData(reinterpret_cast<Team*>(clanTeam), -1.0f, -1.0f);
    else if (alignment == 1)
      setSensorData(reinterpret_cast<Team*>(innerSphereTeam), -1.0f, -1.0f);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00650750 ?setSensorData@Artillery@@QAEXPAVTeam@@MM@Z (Artillery::setSensorData)
// -1 keeps the time or range it has; the range is passed on as given, -1 included.
void Artillery::setSensorData(Team* team, float time, float range) {
  if (time != -1.0f) sensorTime = time;
  if (range != -1.0f) sensorRange = range;
  // FIX (A): no sensor (the sensors full, or none made): the original wrote through the null one.
  if (sensor == nullptr) return;
  sensor->owner = this;
  if (artilleryHooks.setSensorTeam != nullptr) artilleryHooks.setSensorTeam(sensor, team);
  if (artilleryHooks.setSensorRange != nullptr) artilleryHooks.setSensorRange(sensor, range);
  sensor->field48 = 0.5f;
}

// MCX.EXE 2.99.7.2601 @ 0x00650610 ?recalcBounds@Artillery@@QAEHPAVCamera@@@Z (Artillery::recalcBounds)
// The box its shape's frame covers on screen; 1 when any of it is in the camera's view.
int32_t Artillery::recalcBounds(Camera* camera) {
  boundsLeft = boundsRight = screenPos.x;
  boundsTop = boundsBottom = screenPos.y;
  auto* type = static_cast<ArtilleryType*>(objectType);
  if (type->shape != nullptr) {
    const uint32_t minxy = VFX_shape_minxy(type->shape, int32_t(currentFrame));
    boundsLeft = float(double(int32_t(minxy) >> 16) + screenPos.x);
    boundsTop = float(double(int16_t(minxy)) + screenPos.y);
    const uint32_t res = VFX_shape_resolution(type->shape, int32_t(currentFrame));
    boundsRight = float(double(int32_t(res) >> 16) + boundsLeft);
    boundsBottom = float(double(int16_t(res)) + boundsTop);
  }
  if (boundsRight < 0.0f || boundsBottom < 0.0f) return 0;
  if (float(int16_t(crt_ftol(std::floor(double(camera->width))))) < boundsLeft) return 0;
  if (float(int16_t(crt_ftol(std::floor(double(camera->height))))) < boundsTop) return 0;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0064fe20 ?onScreen@Artillery@@UAEHXZ (Artillery::onScreen)
int32_t Artillery::onScreen() {
  Camera* camera = projectOnScreen(this);
  if (camera == nullptr || recalcBounds(camera) == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00650830 ?render@Artillery@@UAEXXZ (Artillery::render)
// The strike's marker and its countdown ("m:ss"), yellow before impact, blue after; the other side's only in its last
// 4 seconds. A sensor strike's once it has landed too.
void Artillery::render() {
  if (onScreen() == 0) return;
  if (objectType == nullptr) return;
  uint8_t* shape = static_cast<ArtilleryType*>(objectType)->shape;
  if (justCreated != 0) setJustCreated();
  if (getAlignment() != homeTeam->id && !(timeToImpact < 4.0f)) return;
  if (shape == nullptr) return;
  if (!(timeToImpact > 0.0f) && static_cast<ArtilleryType*>(objectType)->nominalSensorTime == 0.0f) return;
  int32_t frame = int32_t(currentFrame);
  if (selected != 0) {
    recalcBounds(eye);
    drawSelectBox(0xfd);
  }
  if (eye->cameraScale == 1) frame += int32_t(static_cast<ArtilleryType*>(objectType)->frameCount);
  ElementList->openGroup(-40000, 1);
  ElementList->add(new VFXElement(shape, screenPos.x, screenPos.y, frame, 0, nullptr, 1, 0));
  const int32_t whole = crt_ftol(std::floor(double(timeToImpact)));
  const int32_t seconds = whole < 0 ? int32_t(0u - uint32_t(whole)) : whole;
  // FIX (A): snprintf: past 9999 minutes the original's sprintf ran on past the 8 bytes.
  std::snprintf(timeString, sizeof timeString, "%01d:%02d", seconds / 60, seconds % 60);
  auto* type = static_cast<ArtilleryType*>(objectType);
  screenPos.x = float(double(type->fontXOffset) + screenPos.x + 6.0);
  screenPos.y = float(double(type->fontYOffset) + screenPos.y);
  aFont* font = timeToImpact > 0.0f ? guiFonts.yellowDropFont : guiFonts.blueDropFont;
  ElementList->add(new FontElement(font, screenPos, timeString, -40000));
}

// Part of update (0x0064ff90), inline there twice: each explosion whose delay has passed since impact, scattered by
// the type's random offsets, its ExplosionsPerExplosion times. 1 once the last of them has gone off.
int32_t Artillery::fireExplosions() {
  auto* type = static_cast<ArtilleryType*>(objectType);
  for (int32_t i = 0; i < type->numExplosions; i++) {
    if (!(type->explosionDelay[i] < std::fabs(timeToImpact)) || explosionsDone == nullptr || explosionsDone[i] != 0)
      continue;
    const float x = float(double(position.x) + type->explosionOffsetX[i]);
    const float y = float(double(position.y) + type->explosionOffsetY[i]);
    const float z = position.z;
    for (int32_t j = 0; j < type->explosionsPerExplosion; j++) {
      float rx = float(RandomNumber(static_cast<ArtilleryType*>(getObjectType())->explosionRandomOffsetX));
      float ry = float(RandomNumber(static_cast<ArtilleryType*>(getObjectType())->explosionRandomOffsetY));
      if (RollDice(50) != 0) rx = -rx;
      if (RollDice(50) != 0) ry = -ry;
      vector_3d at{float(double(rx) + x), float(double(ry) + y), z};
      type->createExplosion(at, 0, 0);
    }
    explosionsDone[i] = 1;
    if (i + 1 == type->numExplosions) return 1;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064ff90 ?update@Artillery@@UAEJXZ (Artillery::update)
// Its animation and clocks run on; its sound in the last seconds; at impact its explosions, and then the damage
// (handleCollision, through field24). A sensor strike, once landed, watches for its type's sensor time (its range
// shrinking with it), or launches a camera drone when it has none. 0 when it is done with.
int32_t Artillery::update() {
  if (justCreated != 0) setJustCreated();
  auto* type = static_cast<ArtilleryType*>(objectType);
  if (type != nullptr && type->shape != nullptr) {
    const double elapsed = double(shell.frameLength) + frameTime;
    frameTime = float(elapsed);
    const int32_t frames = crt_ftol(std::floor(elapsed * type->frameRate));
    if (frames > lastFrame) {
      const int32_t delta = frames - lastFrame;
      lastFrame = frames;
      currentFrame += uint32_t(delta);
      // FIX (A): a type of no frames: the original divided by 0.
      if (currentFrame >= type->frameCount && type->frameCount != 0) currentFrame %= type->frameCount;
    }
  }
  timeToImpact = float(double(timeToImpact) - shell.frameLength);
  timeToLaunch = float(double(timeToLaunch) - shell.frameLength);
  if (impactDone != 0 && type->nominalDamage > 0.0f) {
    field24 = 0;
    if (fireExplosions() != 0) return 0;
  }
  if (timeToImpact <= 5.0f && soundPlayed == 0 && soundSystem != nullptr && type->nominalDamage > 0.0f) {
    uint32_t bite = 0;
    const int32_t typeNum = getObjectType()->objTypeNum;
    if (typeNum >= 0x1fb && typeNum <= 0x1fd && timeToImpact < 4.0f)
      bite = 0x3f;
    else if (timeToImpact < 2.0f)
      bite = 0x3e;
    if (bite != 0) {
      soundPlayed = 1;
      soundSystem->playDigitalSample(bite, 1, this, 0, 0);
    }
  }
  if (impactDone == 0 && timeToImpact <= 0.0f && type->nominalDamage > 0.0f) {
    if (fireExplosions() != 0) return 0;
    if (commanderLast != 0) {
      RandomNumber(500);
      RandomNumber(500);
    }
    impactDone = 1;
    field24 = 1;
  }
  if (sensorTime > 0.0f && sensorActive != 0) {
    const double left = double(sensorTime) - shell.frameLength;
    sensorTime = float(left);
    const double range = left / type->nominalSensorTime * type->nominalSensorRange * worldUnitsPerMeter;
    sensorRange = float(range);
    // FIX (A): no sensor (none made): the original called through the null one.
    if (sensor != nullptr && artilleryHooks.setSensorRange != nullptr)
      artilleryHooks.setSensorRange(sensor, float(range * metersPerWorldUnit));
  } else if (sensorTime <= 0.0f && sensorActive != 0) {
    return 0;
  }
  if (type->nominalDamage == 0.0f && timeToImpact <= 0.0f && sensorActive == 0) {
    if (type->nominalSensorTime > 0.0f) {
      sensorActive = 1;
      sensorTime = type->nominalSensorTime;
      return 1;
    }
    if (NumCameraDrones == 1000) Fatal(0, " Artillery.update: Too many camera drones ");
    auto* drone = static_cast<CameraDrone*>(createObject(0x205));
    // FIX (A): no drone made (no type manager, the heap full): the original went on through the null object.
    if (drone == nullptr) return 0;
    const int32_t id = 0x802c8 + NumCameraDrones++;
    drone->startTime = events.scenarioTime;
    drone->setPartId(id);
    drone->setPosition(getPosition());
    drone->direction = -1;
    drone->setAlignment(alignment);
    if (artilleryHooks.addToObjectMap != nullptr) artilleryHooks.addToObjectMap(drone);
    addToFirstList(drone);
    drone->findNextTargetTile();
    return 0;
  }
  return 1;
}

namespace {

// handleStaticCollision's blast on a mined vertex: the mine's explosion at the vertex's middle cell, the cell marked,
// and in multiplayer the change sent.
void explodeMine(int32_t r, int32_t c, uint32_t mark, int32_t state) {
  vector_3d at{};
  if (artilleryHooks.mapTileCellToWorldPos != nullptr) artilleryHooks.mapTileCellToWorldPos(r, c, 1, 1, at);
  GameMap->map[GameMap->width * r + c].word1 |= mark;
  if (multiplayer() && artilleryHooks.addMineChunk != nullptr) artilleryHooks.addMineChunk(r * 3, c * 3, state, 3, 2);
  if (artilleryHooks.createExplosion != nullptr)
    artilleryHooks.createExplosion(MineExplosion, at, MineSplashDamage, float(double(worldUnitsPerMeter) * MineSplashRange));
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0064f900 ?handleStaticCollision@Artillery@@UAEXXZ (Artillery::handleStaticCollision)
// At impact (field24): the mines on the 3x3 vertices round it set off, then everything on the 3x3 terrain blocks
// round its own is checked against it (the collision system calls handleCollision for what it touches).
void Artillery::handleStaticCollision() {
  if (field24 == 0) return;
  int32_t block = 0, vertex = 0;
  getBlockAndVertexNumber(block, vertex);
  int32_t tileRow = 0, tileCol = 0, cellRow = 0, cellCol = 0;
  if (GameMap != nullptr) {
    GameMap->worldToMapPos(getPosition(), tileRow, tileCol, cellRow, cellCol);
    for (int32_t r = tileRow - 1; r <= tileRow + 1; r++) {
      for (int32_t c = tileCol - 1; c <= tileCol + 1; c++) {
        if (r < 0 || r >= GameMap->height || c < 0 || c >= GameMap->width) continue;
        const uint32_t word = GameMap->map[GameMap->width * r + c].word1;
        const uint32_t mine = (word >> 11) & 3;
        if ((word & 0x6000) == 0x4000) explodeMine(r, c, 0x6000, 1);
        if (mine == 2) explodeMine(r, c, 0x1800, 0);
      }
    }
  }
  const int32_t start = block - Terrain::blocksMapSide - 1;
  for (int32_t row = 0; row < 3; row++) {
    int32_t current = start + row * Terrain::blocksMapSide;
    for (int32_t col = 0; col < 3; col++, current++) {
      for (const char* format : {"TBlk%d", "RBlk%d"}) {
        char name[32];
        std::snprintf(name, sizeof name, format, current);
        ObjectQueueNode* list = objectList != nullptr ? objectList->findList(name) : nullptr;
        if (list == nullptr) continue;
        BaseObject* object = list->head;
        while (object != nullptr) {
          if (object->getObjectType() == nullptr) {
            // A list object with no type: the original never steps on, and the game hangs here. Play can't make
            // one (every block-list object comes from createObject, with its type). FIX (bug): step on.
            if (mcfix::bugFixes()) object = object->queueNext;
            continue;
          }
          const int32_t cls = object->objectClass;
          if (cls == 0x10 || cls == 0x15 || cls == 0x16 || cls == 0x18 || cls == 0x1b || cls == 0x1c) {
            int32_t b = -1, v = -1;
            object->getBlockAndVertexNumber(b, v);
          }
          if (artilleryHooks.detectStaticCollision != nullptr)
            artilleryHooks.detectStaticCollision(this, static_cast<GameObject*>(object));
          object = object->queueNext;
        }
      }
    }
  }
}

// ---- CameraDrone

// MCX.EXE 2.99.7.2601 @ 0x00650d80 ??_ECameraDrone@@UAEPAXI@Z (CameraDrone's vector deleting destructor)
CameraDrone::~CameraDrone() { CameraDrone::destroy(); }

// MCX.EXE 2.99.7.2601 @ 0x00650cc0 ?init@CameraDrone@@UAEXXZ (CameraDrone::init)
// The constructor's fields, the frame aside (never called: createInstance sets them itself).
void CameraDrone::init() {
  direction = -1;
  targetCol = -1;
  targetRow = -1;
  appearance = nullptr;
  step = 1;
  startTime = -1.0f;
  velocity = 0;
  health = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00650d00 ?getAppearance@CameraDrone@@UAEPAVAppearance@@XZ (CameraDrone::getAppearance)
void* CameraDrone::getAppearance() { return appearance; }
// MCX.EXE 2.99.7.2601 @ 0x00650d10 ?kill@CameraDrone@@UAEJXZ (CameraDrone::kill)
int32_t CameraDrone::kill() { return 0; }
// MCX.EXE 2.99.7.2601 @ 0x00650d20 ?getFrame@CameraDrone@@UAE?AVframe_of_ref@@XZ (CameraDrone::getFrame)
frame_of_ref CameraDrone::getFrame() { return frame; }

// MCX.EXE 2.99.7.2601 @ 0x00650eb0 ?init@CameraDrone@@UAEJPAVObjectType@@@Z (CameraDrone::init)
// Its appearance (a GVAppearance of a ground-vehicle appearance type), speed, health and combat value; its frame
// turned 45 degrees.
int32_t CameraDrone::init(ObjectType* type) {
  int32_t result = GameObject::init(type);
  if (result != 0) return result;
  AppearanceType* appType =
      appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
  if (appType == nullptr) return int32_t(0xdefd0003);
  appearance = new GVAppearance;
  if (appearance == nullptr) return int32_t(0xdefd0004);
  if ((appType->appearanceNum & 0xff000000u) != 0x5000000u) return int32_t(0xdcdc0009);
  result = appearance->init(appType, this);
  if (result != 0) return result;
  auto* droneType = static_cast<CameraDroneType*>(type);
  objectClass = 0x1c;
  velocity = droneType->maxVelocity;
  health = droneType->maxDamage;
  curCV = maxCV = droneType->brValue;
  if (droneType->brValue > 0) setPotentialContact(1);
  frame = {UnitX, UnitY, UnitZ};
  const float s = float(std::sin(0.7853981633955001));
  const float c = float(std::cos(0.7853981633955001));
  const float oldI = frame.i.x;
  frame.i.x = float(s * frame.j.x) + float(c * frame.i.x);
  frame.j.x = float(c * frame.j.x) - float(s * oldI);
  const float oldIy = frame.i.y;
  frame.i.y = float(s * frame.j.y) + float(c * frame.i.y);
  frame.j.y = float(c * frame.j.y) - float(s * oldIy);
  const float oldIz = frame.i.z;
  frame.i.z = float(s * frame.j.z) + float(c * frame.i.z);
  frame.j.z = float(c * frame.j.z) - float(s * oldIz);
  field24 = 1;
  startTime = events.scenarioTime;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006512d0 ?destroy@CameraDrone@@UAEXXZ (CameraDrone::destroy)
void CameraDrone::destroy() {
  delete appearance;
  appearance = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006512f0 ?onScreen@CameraDrone@@UAEHXZ (CameraDrone::onScreen)
int32_t CameraDrone::onScreen() {
  Camera* camera = projectOnScreen(this);
  if (camera == nullptr) return 0;
  // FIX (A): no appearance (its init failed): the original called through the null one.
  if (appearance == nullptr || appearance->recalcBounds(camera) == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00651640 ?handleEvent@CameraDrone@@UAEJPAVObjectEvent@@@Z (CameraDrone::handleEvent)
int32_t CameraDrone::handleEvent(ObjectEvent* event) {
  selectionEvent(this, event);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006516a0 ?render@CameraDrone@@UAEXXZ (CameraDrone::render)
void CameraDrone::render() {
  const int32_t visible = onScreen();
  if (appearance == nullptr) return;  // FIX (A), as onScreen
  appearance->field08 = visible;
  appearance->update();
  if (visible != 0) {
    windowsVisible = events.turn;
    appearance->field84 = 0;
    appearance->render(-150);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006516f0 ?handleWeaponHit@CameraDrone@@UAEJPAU_WeaponShotInfo@@H@Z (CameraDrone::handleWeaponHit)
// A hit takes its damage off the drone's health (rounded as the original's _ftol); at 0 it is destroyed, explodes and
// shows its wreck.
int32_t CameraDrone::handleWeaponHit(_WeaponShotInfo* shot, int32_t addMultiplayChunk) {
  if (shot == nullptr) return 0;
  if (addMultiplayChunk != 0 && artilleryHooks.addWeaponHitChunk != nullptr)
    artilleryHooks.addWeaponHitChunk(this, shot, 0);
  if (isDestroyed() != 0) return 0;
  if (!(shot->damage > 0.0f)) return 0;
  BadGuy = shot->attacker;
  health = crt_ftol(double(health) - shot->damage);
  if (health <= 0) {
    objectType->handleDestruction(this, nullptr);
    objectType->createExplosion(position, 0, 0);
    if (appearance != nullptr) appearance->setTypeId(2);  // FIX (A), as onScreen
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00651790 ?findNextTargetTile@CameraDrone@@QAEXXZ (CameraDrone::findNextTargetTile)
// The next leg of its square spiral out from where it was launched: its frame turned a right angle, the next
// direction (north, east, south, west), each second leg a tile longer.
void CameraDrone::findNextTargetTile() {
  const double s = std::sin(1.5707963267910001);
  const float c = float(std::cos(1.5707963267910001));
  const vector_3d oldI = frame.i;
  frame.i.x = float(double(c) * frame.i.x + s * frame.j.x);
  frame.i.y = float(double(float(c * frame.i.y)) + float(s * frame.j.y));
  frame.i.z = float(double(float(c * frame.i.z)) + float(s * frame.j.z));
  frame.j.x = float(c * frame.j.x) - float(s * oldI.x);
  frame.j.y = float(c * frame.j.y) - float(s * oldI.y);
  frame.j.z = float(c * frame.j.z) - float(s * oldI.z);
  direction = int8_t(direction + 1);
  if (direction > 3) direction = 0;
  if (direction % 2 != 0) step++;
  _ObjectPosition* at = getObjPosition();
  if (at == nullptr) return;  // FIX (A): no tile yet: the original read through the null one.
  switch (direction) {
    case 0: targetCol = at->col; targetRow = at->row - step; break;
    case 1: targetCol = at->col + step; targetRow = at->row; break;
    case 2: targetCol = at->col; targetRow = at->row + step; break;
    case 3: targetCol = at->col - step; targetRow = at->row; break;
    default: break;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006513a0 ?update@CameraDrone@@UAEJXZ (CameraDrone::update)
// It flies at its speed toward its target tile, held inside the map, and reveals the land round it (360 degrees, half
// the mission's sight range) for its side; within a tile of the target it turns to the next leg. 0 when it reaches
// the map's edge (and stops there).
int32_t CameraDrone::update() {
  const float speed = velocity;
  if (isDestroyed() != 0) return 1;
  const double distance = double(shell.frameLength) * speed * worldUnitsPerMeter;
  const double half = double(Terrain::metersMapSide) * 0.5;
  const float tx = float(double(targetCol) * Terrain::metersPerVertex - half);
  const double ty = half - double(targetRow) * Terrain::metersPerVertex;
  const float dx = float(double(tx) - position.x);
  const float dy = float(ty - position.y);
  const double length = std::sqrt(double(dy) * dy + double(dx) * dx);
  const float lengthF = float(length);
  double ux;
  float uy, uz;
  if (length != 0.0) {
    ux = double(dx) / lengthF;
    uy = float(double(dy) / lengthF);
    uz = float(0.0 / lengthF);
  } else {
    ux = dx;
    uy = dy;
    uz = 0;
  }
  position.x = float(ux * distance + position.x);
  position.y = float(double(float(uy * distance)) + position.y);
  position.z = float(double(float(uz * distance)) + position.z);
  bool clamped = false;
  if (-half > position.x) {
    position.x = float(-half);
    clamped = true;
  }
  if (position.x > half) {
    position.x = float(half);
    clamped = true;
  }
  if (-half > position.y) {
    position.y = float(-half);
    clamped = true;
  }
  if (half < position.y) {
    position.y = float(half);
    return 0;
  }
  if (clamped) return 0;
  int32_t tileRow = 0, tileCol = 0;
  if (GameMap == nullptr) return 0;  // FIX (A): no map
  GameMap->worldToMapTilePos(position, tileRow, tileCol);
  if (tileRow <= -1 || tileRow >= GameMap->height || tileCol <= -1 || tileCol >= GameMap->width) return 0;
  if (artilleryHooks.updateObjectMap != nullptr) artilleryHooks.updateObjectMap(this, 0);
  {
    vector_3d facing = getFrame().j;
    const float sight = artilleryHooks.scenarioSightRange != nullptr ? artilleryHooks.scenarioSightRange() : 0.0f;
    const float range = float(double(sight) * 0.5);
    const uint8_t who = alignment == 1 ? 1 : 2;
    if (artilleryHooks.markRadiusSeen != nullptr)
      artilleryHooks.markRadiusSeen(position, facing, 360.0f, range, who);
    else if (land != nullptr)  // FIX (A): no terrain (the original's land is always there in a mission)
      land->markRadiusSeen(position, facing, 360.0f, range, who);
  }
  if (std::abs(targetCol - tileCol) <= 1 && std::abs(targetRow - tileRow) <= 1) findNextTargetTile();
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x0064ef20 ?destroy@ArtilleryType@@UAEXXZ (ArtilleryType::destroy)
void ArtilleryType::destroy() {
  shapeHold.release();
  spriteManager->freeShapeRAM(shape);
  shape = nullptr;
  systemHeap->free(explosionOffsetX);
  explosionOffsetX = nullptr;
  systemHeap->free(explosionOffsetY);
  explosionOffsetY = nullptr;
  systemHeap->free(explosionDelay);
  explosionDelay = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0064ef80 ?init@ArtilleryType@@UAEJPAVFile@@K@Z (ArtilleryType::init)
// The Artillery block; with damage, its explosions (each one's delay and offset). The shape file goes in the sprite
// manager's shape RAM, its least recently used shapes let go first when there isn't room.
int32_t ArtilleryType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  char spriteName[80];
  if ((result = fit.seekBlock("Artillery")) != 0) return result;
  if ((result = fit.readIdString("ArtillerySpriteName", spriteName, 79)) != 0) return result;
  if ((result = fit.readIdULong("FrameCount", frameCount)) != 0) return result;
  if ((result = fit.readIdULong("StartFrame", startFrame)) != 0) return result;
  if ((result = fit.readIdFloat("FrameRate", frameRate)) != 0) return result;
  if ((result = fit.readIdFloat("NominalTimeToImpact", nominalTimeToImpact)) != 0) return result;
  if (fit.readIdFloat("NominalTimeToLaunch", nominalTimeToLaunch) != 0) {
    nominalTimeToLaunch = float(double(nominalTimeToImpact) - 10.0);
  }
  if ((result = fit.readIdFloat("NominalDamage", nominalDamage)) != 0) return result;
  if ((result = fit.readIdFloat("NominalMajorRange", nominalMajorRange)) != 0) return result;
  if ((result = fit.readIdFloat("NominalMajorHits", nominalMajorHits)) != 0) return result;
  if ((result = fit.readIdFloat("NominalMinorRange", nominalMinorRange)) != 0) return result;
  if ((result = fit.readIdFloat("NominalMinorHits", nominalMinorHits)) != 0) return result;
  if ((result = fit.readIdFloat("NominalSensorTime", nominalSensorTime)) != 0) return result;
  if ((result = fit.readIdFloat("NominalSensorRange", nominalSensorRange)) != 0) return result;
  if ((result = fit.readIdFloat("fontScale", fontScale)) != 0) return result;
  if ((result = fit.readIdFloat("fontXOffset", fontXOffset)) != 0) return result;
  if ((result = fit.readIdFloat("fontYOffset", fontYOffset)) != 0) return result;
  if ((result = fit.readIdULong("fontColor", fontColor)) != 0) return result;
  if (nominalDamage == 0.0f) {
    explosionDelay = nullptr;
    explosionOffsetY = nullptr;
    explosionOffsetX = nullptr;
  } else {
    if ((result = fit.readIdLong("NumExplosions", numExplosions)) != 0) return result;
    const int32_t count = numExplosions;
    const uint32_t size = uint32_t(count) * 4;
    explosionOffsetX = static_cast<float*>(systemHeap->malloc(size));
    explosionOffsetY = static_cast<float*>(systemHeap->malloc(size));
    explosionDelay = static_cast<float*>(systemHeap->malloc(size));
    char key[52];
    for (int32_t i = 0; i < count; i++) {
      std::snprintf(key, sizeof key, "ExplosionDelay%d", i);
      if ((result = fit.readIdFloat(key, explosionDelay[i])) != 0) return result;
      std::snprintf(key, sizeof key, "ExplosionOffsetX%d", i);
      if ((result = fit.readIdFloat(key, explosionOffsetX[i])) != 0) return result;
      std::snprintf(key, sizeof key, "ExplosionOffsetY%d", i);
      if ((result = fit.readIdFloat(key, explosionOffsetY[i])) != 0) return result;
    }
    if ((result = fit.readIdLong("ExplosionsPerExplosion", explosionsPerExplosion)) != 0) return result;
    if ((result = fit.readIdLong("ExplosionRandomOffsetX", explosionRandomOffsetX)) != 0) return result;
    if ((result = fit.readIdLong("ExplosionRandomOffsetY", explosionRandomOffsetY)) != 0) return result;
    if (fit.readIdLong("MinArtilleryHeadRange", minArtilleryHeadRange) != 0) minArtilleryHeadRange = 5;
  }
  FullPathFileName name;
  name.init(shapesPath, spriteName, ".shp");
  File file;
  if ((result = file.open(name.fullName, READ, 50)) != 0) return result;
  const uint32_t size = file.fileSize();
  shape = spriteManager->mallocShapeRAM(size);
  if (shape == nullptr) {
    spriteManager->dumpLRU(size);
    shape = spriteManager->mallocShapeRAM(size);
    if (shape == nullptr) return int32_t(0xdefd0001);
  }
  file.read(shape, int32_t(size));
  file.close();
  shapeHold.hold(shape, size);  // FIX (A): the VFX reads only registered tables
  return ObjectType::init(&fit);
}

// MCX.EXE 2.99.7.2601 @ 0x00650bc0 ?createInstance@CameraDroneType@@UAEPAVBaseObject@@XZ (CameraDroneType::createInstance)
// A new drone (its constructor inline: the bases' init(), then its frame and fields), init(type) run; its id given.
// When init fails: none, the drone's block left in objectCache (as the original).
GameObject* CameraDroneType::createInstance() {
  auto* drone = new (0xc4) CameraDrone;
  if (drone == nullptr) return nullptr;
  drone->BaseObject::init();
  drone->GameObject::init();
  drone->BigGameObject::init();
  drone->frame = {UnitX, UnitY, UnitZ};
  drone->direction = -1;
  drone->targetCol = -1;
  drone->targetRow = -1;
  drone->appearance = nullptr;
  drone->step = 1;
  drone->startTime = -1.0f;
  drone->velocity = 0;
  drone->health = 0;
  if (drone->init(this) != 0) return nullptr;
  drone->field08 = int32_t(NextIdNumber++);
  return drone;
}

// MCX.EXE 2.99.7.2601 @ 0x00650e90 ?handleDestruction@CameraDroneType@@UAEHPAVGameObject@@0@Z (CameraDroneType::handleDestruction)
int32_t CameraDroneType::handleDestruction(GameObject* collidee, GameObject*) {
  collidee->status = 2;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00650dd0 ?init@CameraDroneType@@UAEJPAVFile@@K@Z (CameraDroneType::init)
// Its extent radius is always -1, whatever the FIT says.
int32_t CameraDroneType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("General")) != 0) return result;
  if ((result = fit.readIdFloat("maxVelocity", maxVelocity)) != 0) return result;
  if ((result = fit.readIdLong("maxDamage", maxDamage)) != 0) return result;
  if (fit.readIdLong("BRValue", brValue) != 0) brValue = 0;
  result = ObjectType::init(&fit);
  extentRadius = -1.0f;
  return result;
}
