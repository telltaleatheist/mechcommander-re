// The original's L:\mcx\Object\fire.cpp: fires and their type. docs/fire.md.
#include "Object/fire.h"

#include <cstdio>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Camera/camlist.h"
#include "Engine/ceglist.h"
#include "Engine/elements.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Object/bridge.h"
#include "Object/bldng.h"
#include "Object/collsn.h"
#include "Object/object.h"
#include "Object/objque.h"
#include "Object/team.h"
#include "Object/terrobj.h"
#include "Object/tree.h"
#include "Object/wchunk.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Vfx/vfx.h"
#include "ai/move.h"
#include "crt/ftol.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "sprite/actor.h"

FireHooks fireHooks;
float maxFireBurnTime = 5.0f;
int32_t maxFiresBurning = 0;
int32_t currentFireIndex = 0;
Fire** Fire::maxFiresList = nullptr;

namespace {

int32_t multiplayer() { return weaponChunkHooks.isMultiplayer != nullptr && weaponChunkHooks.isMultiplayer() != 0; }
int32_t multiplayerServer() { return weaponChunkHooks.isServer != nullptr && weaponChunkHooks.isServer() != 0; }

// The slots maxFiresList was made with (the port's: maxFiresBurning may change after).
int32_t maxFiresListSize = 0;

}  // namespace

void freeMaxFiresList() {
  heapObjectDelete(systemHeap, Fire::maxFiresList);
  Fire::maxFiresList = nullptr;
  maxFiresListSize = 0;
}

Fire* asFire(GameObject* object) {
  return object != nullptr && object->objectClass == 6 ? static_cast<Fire*>(object) : nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006604b0 ?createInstance@FireType@@UAEPAVBaseObject@@XZ (FireType::createInstance)
// A new fire (its constructor inline: the bases' init(), then its fields), init(type) run; its id given. When init
// fails: none, its block left in objectCache (as the original).
GameObject* FireType::createInstance() {
  auto* fire = new (0xb4) Fire;
  if (fire == nullptr) return nullptr;
  fire->BaseObject::init();
  fire->GameObject::init();
  fire->BigGameObject::init();
  fire->Fire::init();
  if (fire->init(this) != 0) return nullptr;
  fire->field08 = int32_t(NextIdNumber++);
  return fire;
}

// MCX.EXE 2.99.7.2601 @ 0x00660ad0 ?handleCollision@FireType@@UAEHPAVGameObject@@0@Z (FireType::handleCollision)
// A fire reaching a building, tree, class 0x18 object (wall, bridge, forest) or tree building sets it burning one
// time in ten: 15 seconds (a building: 10 over its type's TimeToBurnDamage). Not on a multiplayer client.
int32_t FireType::handleCollision(GameObject* collidee, GameObject* collider) {
  (void)collidee;
  if (multiplayer() && !multiplayerServer()) return 0;
  if (collider->isDestroyed() != 0) return 0;
  switch (collider->objectClass) {
    case 0x10: {
      if (RollDice(10) == 0) break;
      const float time = 10.0f / static_cast<BuildingType*>(collider->getObjectType())->timeToBurnDamage;
      if (fireHooks.buildingLightOnFire != nullptr) fireHooks.buildingLightOnFire(collider, time);
      if (multiplayer() && fireHooks.addLightOnFireChunk != nullptr)
        fireHooks.addLightOnFireChunk(collider, crt_ftol(time));
      break;
    }
    case 0x15:
      if (RollDice(10) == 0) break;
      static_cast<Tree*>(collider)->lightOnFire(15.0f);
      if (multiplayer() && fireHooks.addLightOnFireChunk != nullptr) fireHooks.addLightOnFireChunk(collider, 15);
      break;
    case 0x18:
      if (RollDice(10) == 0) break;
      if (fireHooks.miscTerrainObjectLightOnFire != nullptr) fireHooks.miscTerrainObjectLightOnFire(collider, 15.0f);
      if (multiplayer() && fireHooks.addLightOnFireChunk != nullptr) fireHooks.addLightOnFireChunk(collider, 15);
      break;
    case 0x1b:
      if (RollDice(10) == 0) break;
      if (fireHooks.treeBuildingLightOnFire != nullptr) fireHooks.treeBuildingLightOnFire(collider, 15.0f);
      if (multiplayer() && fireHooks.addLightOnFireChunk != nullptr) fireHooks.addLightOnFireChunk(collider, 15);
      break;
    default:
      break;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00660c50 ?handleStaticCollision@Fire@@UAEXXZ (Fire::handleStaticCollision)
// While it collides (field24): the objects round its block, as Explosion's, but the row above is walked twice and
// the row below never (docs/discoveries.md). Its block is BaseObject's (none set): 0.
void Fire::handleStaticCollision() {
  if (field24 == 0) return;
  int32_t block = 0, vertex = 0;
  getBlockAndVertexNumber(block, vertex);
  const int32_t start = block - Terrain::blocksMapSide - 1;
  const int32_t rows[3] = {start, start, start + Terrain::blocksMapSide};
  checkBlockRows(this, rows, CollisionSystem::detectStaticCollision);
}

// MCX.EXE 2.99.7.2601 @ 0x00660e90 ?isVisible@Fire@@QAEHJ@Z (Fire::isVisible)
// Camera 1's view of a flame (screenPos where the terrain projects it); on screen when its appearance's bounds are.
// In a network game always seen.
int32_t Fire::isVisible(int32_t flame) {
  int32_t visible = 0;
  Camera* camera = cameraList != nullptr ? cameraList->findCameraFromIDNumber(1) : nullptr;
  if (camera != nullptr && camera->active != 0) {
    // FIX (A): with no terrain the original used two uninitialized stack vectors; 0 here.
    vector_2d at100{}, at50{};
    if (land != nullptr) {
      vector_3d at{position.x + offsets[flame].x, position.y + offsets[flame].y, position.z + offsets[flame].z};
      land->projectTerrain(at, at100, at50);
    }
    if (camera->cameraScale == 1) {
      screenPos.x = float(double(at50.x) - camera->screen50.x + camera->halfWidth);
      screenPos.y = float(double(at50.y) - camera->screen50.y + camera->halfHeight);
    } else {
      screenPos.x = float(double(at100.x) - camera->screen100.x + camera->halfWidth);
      screenPos.y = float(double(at100.y) - camera->screen100.y + camera->halfHeight);
    }
    if (appearances[flame] != nullptr) {
      visible = appearances[flame]->recalcBounds(camera);
      if (visible != 0) lastSeen = events.turn;
    }
  }
  if (!multiplayer() && visible == 0) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00660fb0 ?finishFireNow@Fire@@QAEXXZ (Fire::finishFireNow)
// Every flame put out at once (another fire took its slot).
void Fire::finishFireNow() {
  const int32_t count = static_cast<FireType*>(objectType)->totalFireShapes;
  for (int32_t i = 0; i < count; i++) {
    states[i] = 2;
    done = 1;
    delays[i] = 0.0f;
    timeLeft[i] = 0.0f;
  }
  done = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00661010 ?addTimeLeftToBurn@Fire@@QAEXM@Z (Fire::addTimeLeftToBurn)
// Each flame's time left grown by time, unless that takes it to maxFireBurnTime or past.
void Fire::addTimeLeftToBurn(float time) {
  const int32_t count = static_cast<FireType*>(objectType)->totalFireShapes;
  for (int32_t i = 0; i < count; i++) {
    const double sum = double(time) + timeLeft[i];
    if (!(sum >= maxFireBurnTime)) timeLeft[i] = float(sum);  // as the x87's: a NaN adds
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00661050 ?isRevealed@Fire@@UAEHXZ (Fire::isRevealed)
// Whether the home side sees any of the four vertices from its map cell's to the next row and column.
int32_t Fire::isRevealed() {
  if (GameMap == nullptr) return 0;  // FIX (A): no map: the original read through 0
  int32_t tileRow = 0, tileCol = 0, cellRow = 0, cellCol = 0;
  GameMap->worldToMapPos(position, tileRow, tileCol, cellRow, cellCol);
  return seenCorners(tileRow, tileCol) != 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00661120 ?update@Fire@@UAEJXZ (Fire::update)
// Its first update puts it on the first object list when it's on none. Each flame waits out its delay, then burns
// its time left; one burnt out ends the fire (it spreads: its extent grows to the type's MaxExtentRadius and it
// collides). Done once every flame is out (at once when nobody sees it): a forest it burned takes its type's
// forest damage, its owner lets it go, its slot is freed and it goes (0).
int32_t Fire::update() {
  if (justCreated != 0) {
    justCreated = 0;
    setPotentialContact(3);
    bool listed = false;
    if (objectList != nullptr) {  // FIX (A): no object list
      BaseObject* at = nullptr;
      while (objectList->traverse(at) != nullptr) {
        if (at == this) {
          listed = true;
          break;
        }
      }
    }
    if (!listed) addToFirstList(this);
  }
  if (done != 0) field24 = 0;
  auto* type = static_cast<FireType*>(objectType);
  for (int32_t i = 0; i < type->totalFireShapes; i++) {
    if (delays[i] > 0.0f) {
      delays[i] = delays[i] - shell.frameLength;
    } else if (states[i] != 0) {
      const float left = timeLeft[i] - shell.frameLength;
      timeLeft[i] = left;
      // FIX (A): a flame with no appearance (its init failed): the original read through 0.
      if (!(left > 0.0f) && uint32_t(states[i]) > 2 && appearances[i] != nullptr && appearances[i]->state != 2) {
        extentRadius = type->maxExtentRadius;
        field24 = 1;
        done = 1;
        states[i] = 2;
      } else if (left > 0.0f) {
        states[i] = 999;
      }
    }
  }
  int32_t finished = done != 0;
  if (finished != 0 && (isRevealed() != 0 || multiplayer())) {
    for (int32_t i = 0; i < type->totalFireShapes; i++)
      if (states[i] != 0) finished = 0;
  }
  if (light != nullptr) {
    light->setPosition(position);
    light->update();
  }
  if (finished == 0) return 1;
  if (owner != nullptr) {
    // A forest (a class 0x18 object of kind 6) burnt out takes its type's ForestDmgLevel.
    if (owner->objectClass == 0x18 && fireHooks.miscTerrainObjectKind != nullptr &&
        fireHooks.miscTerrainObjectKind(owner) == 6) {
      auto* ownerType = static_cast<MiscTerrainObjectType*>(owner->getObjectType());
      _WeaponShotInfo shot;
      shot.init(nullptr, -3, float(int32_t(ownerType->forestDmgLevel)), 0, 0.0f);
      owner->handleWeaponHit(&shot, multiplayer());
    }
    owner->killFireObject();
  }
  // FIX (A): no list (no fire made one): the original read through 0.
  for (int32_t i = 0; maxFiresList != nullptr && i < maxFiresBurning && i < maxFiresListSize; i++)
    if (maxFiresList[i] == this) maxFiresList[i] = nullptr;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006613a0 ?render@Fire@@UAEXXZ (Fire::render)
// Seen (its owner's corners, or its own, or a network game): each burning flame's appearance played on (to its
// burning loop, counted down by its state, then its dying one; out when that ends) and drawn while on screen, then
// its light. Unseen but a sensor contact: the sensor's blip by its tonnage, playing on at 15 frames a second.
void Fire::render() {
  int32_t tagged = 0;
  const int32_t contact = homeTeam != nullptr ? getContactType(homeTeam->id, tagged) : 0;  // FIX (A): no team
  const int32_t revealed = owner != nullptr ? owner->isRevealed() : isRevealed();
  if (revealed != 0 || multiplayer()) {
    auto* type = static_cast<FireType*>(objectType);
    for (int32_t i = 0; i < type->totalFireShapes; i++) {
      if (states[i] == 0) continue;
      int32_t out = 0;
      const int32_t visible = isVisible(i);
      VFXAppearance* appearance = appearances[i];
      if (appearance == nullptr) continue;  // FIX (A): no appearance (its init failed): the original wrote to 0
      appearance->field08 = visible;
      if (delays[i] > 0.0f) continue;
      if (appearance->update() == 0) {
        if (appearance->state == 2) {
          out = 1;
          states[i] = 0;
        } else {
          if (appearance->state == 0) {
            appearance->setTypeId(1, 0xff);
            appearance->update();
          }
          if (--states[i] == 1) {
            appearance->setTypeId(2, 0xff);
            appearance->update();
          }
        }
      }
      if (justCreated == 0 && out == 0 && isRevealed() != 0 && lastSeen == events.turn) {
        somethingOnFire = 1;
        appearances[i]->render(-150);
      }
    }
    if (light != nullptr) light->render();
    return;
  }
  if (contact != 2 || isVisible(0) == 0) return;
  if (events.scenario == nullptr || ElementList == nullptr) return;  // FIX (A): no mission or element list
  const float tons = getTonnage();
  uint8_t* shape = tons > 50.0f   ? events.scenario->sensorShapes[0]
                   : tons > 35.0f ? events.scenario->sensorShapes[2]
                                  : events.scenario->sensorShapes[4];
  if (shape == nullptr) return;
  if (field78 >= VFX_shape_count(shape)) {
    if (soundSystem != nullptr && useSound != 0) soundSystem->playDigitalSample(0x14, 1, this, 0, 1);
    field78 = 0;
  }
  ElementList->openGroup(-100000, 1);
  ElementList->add(new VFXElement(shape, screenPos.x, screenPos.y, field78, 0, nullptr, 0, 0));
  const double time = double(shell.frameLength) + field7c;
  field7c = float(time);
  if (time > 0.067) {
    field78 = crt_ftol(time * 14.925373134328357 + field78 + 0.5);
    field7c = 0.0f;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006617a0 ?destroy@Fire@@UAEXXZ (Fire::destroy)
// Off the contact lists, its flames' appearances and arrays freed, its light deleted.
void Fire::destroy() {
  setPotentialContact(0);
  // FIX (A): arrays never made (init failed before them, or destroy run twice): the original read through 0.
  if (appearances != nullptr && objectType != nullptr) {
    const int32_t count = static_cast<FireType*>(objectType)->totalFireShapes;
    for (int32_t i = 0; i < count; i++) {
      delete appearances[i];
      appearances[i] = nullptr;
    }
  }
  heapObjectDelete(systemHeap, appearances);
  appearances = nullptr;
  systemHeap->free(offsets);
  offsets = nullptr;
  systemHeap->free(delays);
  delays = nullptr;
  systemHeap->free(states);
  states = nullptr;
  systemHeap->free(timeLeft);
  timeLeft = nullptr;
  delete light;
  light = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00661880 ?init@Fire@@UAEJPAVObjectType@@@Z (Fire::init)
// Its type's flames: each an appearance (a VFXAppearance) at its offset moved a random amount either way, after its
// delay plus a random one (in tenths of a second), with maxFireBurnTime to burn. It takes the next of maxFiresList's
// slots (the first fire slot 1), finishing the fire there. Its type's light.
int32_t Fire::init(ObjectType* objType) {
  int32_t result = GameObject::init(objType);
  if (result != 0) return result;
  auto* type = static_cast<FireType*>(objType);
  const int32_t count = type->totalFireShapes;
  justCreated = 1;
  // FIX (A): the pointers are 8 bytes: a block of the original's size, the array beside it (heapObjectNew).
  appearances = static_cast<VFXAppearance**>(
      heapObjectNew(systemHeap, size_t(count > 0 ? count : 0) * sizeof(VFXAppearance*), uint32_t(count * 4)));
  offsets = static_cast<vector_3d*>(systemHeap->malloc(uint32_t(count * 0xc)));
  delays = static_cast<float*>(systemHeap->malloc(uint32_t(count * 4)));
  states = static_cast<int32_t*>(systemHeap->malloc(uint32_t(count * 4)));
  timeLeft = static_cast<float*>(systemHeap->malloc(uint32_t(count * 4)));
  for (int32_t i = 0; i < count; i++) {
    offsets[i] = {0.0f, 0.0f, 0.0f};
    delays[i] = 0.0f;
    states[i] = int32_t(static_cast<FireType*>(objectType)->numLoops);
    timeLeft[i] = maxFireBurnTime;
    AppearanceType* appType =
        appearanceTypeList != nullptr ? appearanceTypeList->getAppearance(uint32_t(type->appearanceType), 0) : nullptr;
    if (appType == nullptr) return int32_t(0xdcdc0003);
    appearanceClass = appType->appearanceNum >> 24;
    if (appearanceClass != 2) return int32_t(0xdcdc0005);
    appearances[i] = new VFXAppearance;
    if (appearances[i] == nullptr) return int32_t(0xdcdc0004);
    result = appearances[i]->init(appType, this);
    if (result != 0) return result;
    appearances[i]->setTypeId(0, 0xff);
    vector_3d& offset = offsets[i];
    offset.x = type->fireOffsetX[i] + offset.x;
    offset.y = type->fireOffsetY[i] + offset.y;
    // The random number is drawn before the roll for its side.
    float r = float(RandomNumber(type->fireRandomOffsetX[i]));
    offset.x = RollDice(50) != 0 ? r + offset.x : offset.x - r;
    r = float(RandomNumber(type->fireRandomOffsetY[i]));
    offset.y = RollDice(50) != 0 ? r + offset.y : offset.y - r;
    const float delay = type->fireDelay[i] + delays[i];
    delays[i] = delay;
    delays[i] = float((double(RandomNumber(type->fireRandomDelay[i])) + delay) * 0.1);
  }
  objectClass = 6;
  field24 = 0;
  done = 0;
  field78 = 0;
  if (maxFiresList == nullptr) {
    // FIX (A): as the appearances' array (8-byte pointers beside the original's block).
    maxFiresList = static_cast<Fire**>(heapObjectNew(
        systemHeap, size_t(maxFiresBurning > 0 ? maxFiresBurning : 0) * sizeof(Fire*), uint32_t(maxFiresBurning * 4)));
    maxFiresListSize = maxFiresList != nullptr && maxFiresBurning > 0 ? maxFiresBurning : 0;
    for (int32_t i = 0; i < maxFiresListSize; i++) maxFiresList[i] = nullptr;
  }
  if (++currentFireIndex == maxFiresBurning) currentFireIndex = 0;
  // FIX (A): a slot past the list (MaxFiresBurning 0 or grown since the list was made): the original wrote on
  // past its block. Here the fire takes no slot.
  if (currentFireIndex >= 0 && currentFireIndex < maxFiresListSize) {
    if (maxFiresList[currentFireIndex] != nullptr) maxFiresList[currentFireIndex]->finishFireNow();
    maxFiresList[currentFireIndex] = this;
  }
  if (static_cast<FireType*>(objectType)->lightObjectId != uint32_t(-1))
    light = createObject(int32_t(static_cast<FireType*>(objectType)->lightObjectId));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00660640 ?destroy@FireType@@UAEXXZ (FireType::destroy)
void FireType::destroy() {
  systemHeap->free(fireOffsetX);
  systemHeap->free(fireOffsetY);
  systemHeap->free(fireDelay);
  fireOffsetX = nullptr;
  fireOffsetY = nullptr;
  fireDelay = nullptr;
  systemHeap->free(fireRandomOffsetX);
  systemHeap->free(fireRandomOffsetY);
  systemHeap->free(fireRandomDelay);
  fireRandomOffsetX = nullptr;
  fireRandomOffsetY = nullptr;
  fireRandomDelay = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006606c0 ?init@FireType@@UAEJPAVFile@@K@Z (FireType::init)
// The FireData block and each of its TotalFireShapes flames' offset and delay (0 when not given).
int32_t FireType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("FireData")) != 0) return result;
  if ((result = fit.readIdULong("DmgLevel", dmgLevel)) != 0) return result;
  if ((result = fit.readIdULong("SoundEffectId", soundEffectId)) != 0) return result;
  if (fit.readIdULong("LightObjectId", lightObjectId) != 0) lightObjectId = uint32_t(-1);
  if ((result = fit.readIdULong("startLoopFrame", startLoopFrame)) != 0) return result;
  if ((result = fit.readIdULong("numLoops", numLoops)) != 0) return result;
  if ((result = fit.readIdULong("endLoopFrame", endLoopFrame)) != 0) return result;
  if (fit.readIdFloat("maxExtentRadius", maxExtentRadius) != 0) maxExtentRadius = 0.0f;
  if (fit.readIdFloat("TimeToMaxExtent", timeToMaxExtent) != 0) timeToMaxExtent = 0.0f;
  if (fit.readIdLong("TotalFireShapes", totalFireShapes) != 0) totalFireShapes = 1;
  const int32_t count = totalFireShapes;
  const uint32_t size = uint32_t(count) * 4;
  fireOffsetX = static_cast<float*>(systemHeap->malloc(size));
  fireOffsetY = static_cast<float*>(systemHeap->malloc(size));
  fireDelay = static_cast<float*>(systemHeap->malloc(size));
  fireRandomOffsetX = static_cast<int32_t*>(systemHeap->malloc(size));
  fireRandomOffsetY = static_cast<int32_t*>(systemHeap->malloc(size));
  fireRandomDelay = static_cast<int32_t*>(systemHeap->malloc(size));
  char offsetX[52], offsetY[52], delay[52], randomX[52], randomY[52], randomDelay[52];
  for (int32_t i = 0; i < count; i++) {
    std::snprintf(offsetX, sizeof offsetX, "FireOffsetX%d", i);
    std::snprintf(offsetY, sizeof offsetY, "FireOffsetY%d", i);
    std::snprintf(delay, sizeof delay, "FireDelay%d", i);
    std::snprintf(randomX, sizeof randomX, "FireRandomOffsetX%d", i);
    std::snprintf(randomY, sizeof randomY, "FireRandomOffsetY%d", i);
    std::snprintf(randomDelay, sizeof randomDelay, "FireRandomDelay%d", i);
    if (fit.readIdFloat(offsetX, fireOffsetX[i]) != 0) fireOffsetX[i] = 0.0f;
    if (fit.readIdFloat(offsetY, fireOffsetY[i]) != 0) fireOffsetY[i] = 0.0f;
    if (fit.readIdFloat(delay, fireDelay[i]) != 0) fireDelay[i] = 0.0f;
    if (fit.readIdLong(randomX, fireRandomOffsetX[i]) != 0) fireRandomOffsetX[i] = 0;
    if (fit.readIdLong(randomY, fireRandomOffsetY[i]) != 0) fireRandomOffsetY[i] = 0;
    if (fit.readIdLong(randomDelay, fireRandomDelay[i]) != 0) fireRandomDelay[i] = 0;
  }
  return ObjectType::init(&fit);
}
