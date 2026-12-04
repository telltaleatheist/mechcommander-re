// The original's L:\mcx\Object\smoke.cpp: a smoke trail and its type. docs/effects.md.
#include "Object/smoke.h"

#include <cmath>
#include <cstring>

#include "Camera/camera.h"
#include "Camera/camlist.h"
#include "Engine/ceglist.h"
#include "Engine/elements.h"
#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/smokmgr.h"
#include "Terrain/terrain.h"
#include "Vfx/canvas.h"
#include "Vfx/vfx.h"
#include "ai/move.h"
#include "crt/acos.h"
#include "crt/ftol.h"
#include "gui/asystem.h"
#include "gui/display.h"
#include "gui/events.h"

uint32_t totalSmokes = 0;  // 0x007e3fc4

namespace {
UserHeap* sphereHeap() { return smokeManager != nullptr ? smokeManager->sphereHeap : nullptr; }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00693630 ?createInstance@SmokeType@@UAEPAVBaseObject@@XZ (SmokeType::createInstance)
// A new trail from smokeManager's heap (its constructor inline: the bases' init(), its fields from +0x88 to +0xac
// cleared), init(type) run; its id given. When init fails: none, its block left in the heap (as the original).
GameObject* SmokeType::createInstance() {
  auto* smoke = new (0xb4) Smoke;
  if (smoke == nullptr) return nullptr;
  smoke->BaseObject::init();
  smoke->GameObject::init();
  smoke->BigGameObject::init();
  smoke->endTime = 0;
  smoke->nextTime = 0;
  smoke->nextSphere = 0;
  smoke->owner = nullptr;
  smoke->ownerHotSpot = 0;
  smoke->ownerPosition = nullptr;
  smoke->ownerVelocity = nullptr;
  smoke->spheres = nullptr;
  smoke->fieldA8 = 0;
  smoke->numSpheres = 0;
  if (smoke->init(this) != 0) return nullptr;
  smoke->field08 = int32_t(NextIdNumber++);
  return smoke;
}

// MCX.EXE 2.99.7.2601 @ 0x00693760 ?destroy@SmokeType@@UAEXXZ (SmokeType::destroy)
void SmokeType::destroy() {
  if (UserHeap* heap = sphereHeap()) {
    if (shape != nullptr) sprites::forgetTable(shape);
    heap->free(shape);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00693780 ?init@SmokeType@@UAEJPAVFile@@K@Z (SmokeType::init)
// Without a smoke manager the shape isn't kept (left as it was).
int32_t SmokeType::init(File* objFile, uint32_t fileSize) {
  FitIniFile fit;
  int32_t result = fit.open(objFile, fileSize, 50);
  if (result != 0) return result;
  if ((result = fit.seekBlock("SmokeData")) != 0) return result;
  if ((result = fit.readIdFloat("zVelocity", zVelocity)) != 0) return result;
  if ((result = fit.readIdLong("Duration", duration)) != 0) return result;
  if ((result = fit.readIdFloat("SmokePerSecond", smokePerSecond)) != 0) return result;
  if ((result = fit.readIdULong("MaxSmokeSpheres", maxSmokeSpheres)) != 0) return result;
  if ((result = fit.readIdFloat("SlowDownPercent", slowDownPercent)) != 0) return result;
  if ((result = fit.readIdFloat("randomVelX", randomVelX)) != 0) return result;
  if ((result = fit.readIdFloat("randomVelY", randomVelY)) != 0) return result;
  if ((result = fit.readIdFloat("randomVelZ", randomVelZ)) != 0) return result;
  if ((result = fit.readIdFloat("randomPosX", randomPosX)) != 0) return result;
  if ((result = fit.readIdFloat("randomPosY", randomPosY)) != 0) return result;
  if ((result = fit.readIdFloat("randomPosZ", randomPosZ)) != 0) return result;
  if (fit.readIdFloat("FrameRate", frameRate) != 0) frameRate = 15.0f;
  if (fit.readIdBoolean("HasRotation", hasRotation) == 0) {
    if ((result = fit.readIdLong("NumRotations", numRotations)) != 0) return result;
  } else {
    hasRotation = 0;
  }
  char shapeName[80];
  if ((result = fit.readIdString("SmokeShape", shapeName, 79)) != 0) return result;
  FullPathFileName name;
  name.init(shapesPath, shapeName, ".shp");
  File file;
  if ((result = file.open(name.fullName, READ, 50)) != 0) return result;
  const uint32_t size = file.fileSize();
  if (size != 0) {
    if (UserHeap* heap = sphereHeap()) shape = static_cast<uint8_t*>(heap->malloc(size));
    if (shape != nullptr) {
      file.read(shape, int32_t(size));
      sprites::registerTable(shape, size);  // FIX (A): its frames read inside its data (docs/sprites.md)
    }
  }
  zVelocity = worldUnitsPerMeter * zVelocity;
  return ObjectType::init(&fit);
}

// ---- Smoke

void* Smoke::operator new(size_t size, uint32_t originalSize) noexcept {
  totalSmokes++;
  if (smokeManager == nullptr || smokeManager->objectHeap == nullptr) return nullptr;
  return heapObjectNew(smokeManager->objectHeap, size, originalSize);
}

// Without the manager's heap the original left the block where it was; the port's side is let go.
void Smoke::operator delete(void* p) noexcept {
  totalSmokes--;
  if (smokeManager != nullptr && smokeManager->objectHeap != nullptr) {
    heapObjectDelete(smokeManager->objectHeap, p);
  } else {
    heapObjectAbandon(p);
  }
}
void Smoke::operator delete(void* p, uint32_t) noexcept { Smoke::operator delete(p); }

uint8_t* Smoke::shapeOf(const SmokeSphere& sphere) {
  UserHeap* heap = sphereHeap();
  return sphere.shape != 0 && heap != nullptr ? heap->at(sphere.shape) : nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00694940 ?init@Smoke@@UAEJPAVObjectType@@@Z (Smoke::init)
// Its type's MaxSmokeSpheres puffs from smokeManager (0xdcdc000d when it has none to give), each cleared but for
// its screen place and landed flag, and given the type's shape.
int32_t Smoke::init(ObjectType* objType) {
  int32_t result = GameObject::init(objType);
  if (result != 0) return result;
  auto* type = static_cast<SmokeType*>(objectType);
  starting = 1;
  numSpheres = int32_t(type->maxSmokeSpheres);
  // FIX (A): no smoke manager (the original's getSpheres ran on the null one): no puffs.
  spheres = smokeManager != nullptr ? smokeManager->getSpheres(numSpheres) : nullptr;
  if (spheres == nullptr) return int32_t(0xdcdc000d);
  UserHeap* heap = sphereHeap();
  const uint32_t shape = type->shape != nullptr && heap != nullptr ? heap->addressOf(type->shape) : 0;
  for (int32_t i = 0; i < numSpheres; i++) {
    SmokeSphere& sphere = spheres[i];
    sphere.position = {0, 0, 0};
    sphere.velocity = {0, 0, 0};
    sphere.active = 0;
    sphere.shape = shape;
    sphere.frame = 0;
    sphere.lastCount = 0;
    sphere.time = 0;
  }
  objectClass = 0x11;
  depth = -200;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00694610 ?destroy@Smoke@@UAEXXZ (Smoke::destroy)
void Smoke::destroy() {
  delete ownerPosition;
  ownerPosition = nullptr;
  delete ownerVelocity;
  ownerVelocity = nullptr;
  // FIX (A): no smoke manager (the original's freeSpheres ran on the null one).
  if (smokeManager != nullptr) smokeManager->freeSpheres(spheres, numSpheres);
  spheres = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00693bb0 ?stopSmoking@Smoke@@QAEXXZ (Smoke::stopSmoking)
void Smoke::stopSmoking() { endTime = ::display.tickCount(); }

// MCX.EXE 2.99.7.2601 @ 0x00693bd0 ?startSmoking@Smoke@@QAEXXZ (Smoke::startSmoking)
// Its timing starts again at the next update, and its puffs are all gone.
void Smoke::startSmoking() {
  starting = 1;
  for (int32_t i = 0; i < numSpheres; i++) spheres[i].active = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00693c00 ?isVisible@Smoke@@QAEHJ@Z (Smoke::isVisible)
// Puff index's place on camera 1's screen (kept in the puff and in screenPos), and whether its shape's frame
// falls on the screen. A shape that isn't VFX "1.10" stops the game (Fatal), and is used anyway.
int32_t Smoke::isVisible(int32_t index) {
  if (spheres == nullptr || index >= numSpheres) return 0;
  Camera* camera = cameraList != nullptr ? cameraList->findCameraFromIDNumber(1) : nullptr;
  if (camera == nullptr || camera->active == 0) return 0;
  SmokeSphere& sphere = spheres[index];
  vector_3d at = sphere.position;
  // FIX (A): with no terrain the original used two uninitialized stack vectors; 0 here.
  vector_2d at100{}, at50{};
  if (land != nullptr) land->projectTerrain(at, at100, at50);
  if (camera->cameraScale == 1) {
    sphere.screen.x = float(double(at50.x) - camera->screen50.x + camera->halfWidth);
    sphere.screen.y = float(double(at50.y) - camera->screen50.y + camera->halfHeight);
  } else {
    sphere.screen.x = float(double(at100.x) - camera->screen100.x + camera->halfWidth);
    sphere.screen.y = float(double(at100.y) - camera->screen100.y + camera->halfHeight);
  }
  screenPos = sphere.screen;
  uint8_t* shape = shapeOf(sphere);
  if (shape == nullptr) return 0;
  const float x = screenPos.x;
  const float y = screenPos.y;
  if (std::memcmp(shape, "1.10", 4) != 0) Fatal(0, " BAD VFX Shape ");
  const int32_t count = VFX_shape_count(shape);
  if (count <= sphere.frame) sphere.frame = count - 1;
  const uint32_t minxy = VFX_shape_minxy(shape, sphere.frame);
  const float minX = float(int32_t(minxy) >> 16);
  const float minY = float(int16_t(minxy));
  const uint32_t resolution = VFX_shape_resolution(shape, sphere.frame);
  const double resX = double(int32_t(resolution) >> 16);
  const float resY = float(int16_t(resolution));
  const double scale = camera->cameraScale == 1 ? 0.5 : 1.0;
  const float left = float(scale * minX + x);
  const float top = float(scale * minY + y);
  const float right = float(scale * resX + left);
  const double bottom = scale * resY + top;
  if (!(right >= 0) || !(bottom >= 0)) return 0;
  if (!(double(int16_t(crt_ftol(std::floor(double(camera->width))))) >= left)) return 0;
  if (!(double(int16_t(crt_ftol(std::floor(double(camera->height))))) >= top)) return 0;
  windowsVisible = events.turn;
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x00693e80 ?update@Smoke@@UAEJXZ (Smoke::update)
// Until its Duration is up, a new puff each 1/SmokePerSecond seconds; then each live puff moves. One that comes down
// to the ground (on a type without rotation) lands: it drifts sideways at random speeds up to half its upward speed
// and rises slowly. A puff off the screen is gone (isVisible). 0 with no puffs, or once its time is up and no puff
// is left; otherwise 1.
int32_t Smoke::update() {
  auto* type = static_cast<SmokeType*>(objectType);
  if (starting != 0) {
    starting = 0;
    const uint32_t length = uint32_t(type->duration) * 1000u;
    endTime = length;
    nextTime = 0;
    endTime = ::display.tickCount() + length;
  }
  if (spheres == nullptr) return 0;
  const uint32_t tick = ::display.tickCount();
  if (tick < endTime && nextTime <= tick) {
    nextTime = uint32_t(crt_ftol(std::floor((1.0 / double(type->smokePerSecond)) * 1000.0))) + tick;
    newSmokeSphere();
  }
  for (int32_t i = 0; i < numSpheres; i++) {
    SmokeSphere& sphere = spheres[i];
    if (sphere.active == 0) continue;
    const float length = shell.frameLength;
    const float stepY = length * sphere.velocity.y;
    const float stepZ = length * sphere.velocity.z;
    sphere.position.x = float(double(sphere.velocity.x) * length + sphere.position.x);
    sphere.position.y = float(double(stepY) + sphere.position.y);
    sphere.position.z = float(double(stepZ) + sphere.position.z);
    // FIX (A): no terrain (the original's getTerrainElevation ran on the null one): it never lands.
    if (sphere.landed == 0 && type->hasRotation == 0 && land != nullptr) {
      const float ground = land->getTerrainElevation(sphere.position);
      if (ground > sphere.position.z) {
        // The sideways speeds are drawn from the upward speed (not RandomVel), as the original.
        int32_t speed = RollDice(50) ? RandomNumber(crt_ftol(double(sphere.velocity.z) * 0.5))
                                     : -RandomNumber(crt_ftol(double(sphere.velocity.z) * 0.5));
        sphere.velocity.x = float(speed);
        speed = RollDice(50) ? RandomNumber(crt_ftol(double(sphere.velocity.z) * 0.5))
                             : -RandomNumber(crt_ftol(double(sphere.velocity.z) * 0.5));
        sphere.velocity.y = float(speed);
        sphere.velocity.z = 0.1f;
        sphere.position.z = ground;
        sphere.landed = 1;
      }
    }
    spheres[i].active = isVisible(i);
  }
  if (!(tick > endTime)) return 1;
  int32_t result = 0;
  for (int32_t i = 0; i < int32_t(type->maxSmokeSpheres); i++) {
    if (spheres[i].active != 0) result = 1;
  }
  return result;
}

namespace {

// The frame of a rotating puff's shape that faces along its velocity (Smoke::render's rotation, inline there): the
// angle from the screen's up (UnitY turned 45 degrees about Z, reversed) to the velocity, in 32 steps.
int32_t rotationFrame(const vector_3d& velocity) {
  vector_3d v = velocity;
  const double speed = std::sqrt(double(v.x) * v.x + double(v.y) * v.y + double(v.z) * v.z);
  if (speed != 0.0) {
    v.x = float(double(v.x) / speed);
    v.y = float(double(v.y) / speed);
    v.z = float(double(v.z) / speed);
  }
  vector_3d i = UnitX;
  vector_3d j = UnitY;
  const float sine = float(std::sin(0.7853981633955001));
  const float cosine = float(std::cos(0.7853981633955001));
  const vector_3d oldI = i;
  const vector_3d turned = j * sine;
  i = i * cosine + turned;
  j = j * cosine - oldI * sine;
  const float upX = -j.x;
  const float upY = -j.y;
  vector_3d up{upX, upY, -j.z};
  const double upLength = magnitude(up);
  if (upLength != 0.0) {
    up.x = float(double(up.x) / upLength);
    up.y = float(double(up.y) / upLength);
    up.z = float(double(up.z) / upLength);
  }
  vector_3d along = v;
  normalize(along);
  double degrees = crt_acos(up | along) * 57.2957795132;
  if (double(v.y) * upX - double(upY) * v.x >= 0) degrees = -degrees;
  double angle;
  if (degrees >= 0) {
    angle = double(360.0f) - degrees;
  } else {
    const int32_t n = crt_ftol(degrees);
    angle = double(int32_t(uint32_t(n ^ (n >> 31)) - uint32_t(n >> 31)));
  }
  return int16_t(crt_ftol(std::floor(angle * 32.0 * 0.002777777777777778)));
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x00694110 ?render@Smoke@@UAEXXZ (Smoke::render)
// Each live puff ages by the frame's length and steps its shape's frames at the type's FrameRate; one past its last
// frame (of its rotation's, for a rotating type) is gone. Each left is drawn where isVisible put it, in one group.
void Smoke::render() {
  if (events.gamePaused != 0) onScreen();
  if (starting != 0 || spheres == nullptr) return;
  // FIX (A): no element list (the original's openGroup ran on the null one).
  if (ElementList == nullptr) return;
  ElementList->openGroup(crt_ftol(double(depth) - screenPos.y), 1);
  auto* type = static_cast<SmokeType*>(objectType);
  // FIX (A): a rotating type with NumRotations 0 (the original divided by 0): one rotation.
  const int32_t rotations = type->numRotations != 0 ? type->numRotations : 1;
  for (int32_t index = 0; index < numSpheres; index++) {
    SmokeSphere& sphere = spheres[index];
    if (sphere.active == 0) continue;
    position = sphere.position;
    screenPos = sphere.screen;
    const double age = double(shell.frameLength) + double(sphere.time);
    sphere.time = float(age);
    const double frames = age * double(type->frameRate);
    const int32_t count = crt_ftol(std::floor(frames));
    if (count > sphere.lastCount) {
      const int32_t step = count - sphere.lastCount;
      sphere.lastCount = count;
      if (step != 0) {
        sphere.frame += step;
        int32_t last = VFX_shape_count(shapeOf(sphere));
        if (type->hasRotation != 0) last /= rotations;
        if (sphere.frame >= last) sphere.active = 0;
      }
    }
    if (sphere.active == 0) continue;
    uint8_t* shape = shapeOf(sphere);
    VFXElement* element;
    if (type->hasRotation == 0) {
      element = new VFXElement(shape, screenPos.x, screenPos.y, sphere.frame, 0, nullptr, 0, 0);
      std::strcpy(element->name, "smoke2");
    } else {
      const int32_t facing = rotationFrame(sphere.velocity);
      const int32_t frame = int32_t(uint32_t(VFX_shape_count(shape) / rotations) * uint32_t(facing) + uint32_t(sphere.frame));
      element = new VFXElement(shape, screenPos.x, screenPos.y, frame, 0, nullptr, 0, 0);
      std::strcpy(element->name, "smoke1");
    }
    ElementList->add(element);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00694680 ?newSmokeSphere@Smoke@@QAEXXZ (Smoke::newSmokeSphere)
// The next puff of the ring, at the owner's hot spot (or the position last set) give or take RandomPos, moving at
// the owner's speed slowed by SlowDownPercent give or take RandomVel, but its upward speed always zVelocity.
void Smoke::newSmokeSphere() {
  if (spheres == nullptr) return;
  if (owner != nullptr) setOwnerPosition(owner->getPositionFromHS(ownerHotSpot));
  if (ownerPosition == nullptr) return;
  auto* type = static_cast<SmokeType*>(objectType);
  SmokeSphere& sphere = spheres[nextSphere];
  sphere.position = *ownerPosition;
  const float offsetX =
      float(double(RandomNumber(crt_ftol(double(type->randomPosX) + type->randomPosX))) - type->randomPosX);
  const float offsetY =
      float(double(RandomNumber(crt_ftol(double(type->randomPosY) + type->randomPosY))) - type->randomPosY);
  const double offsetZ = double(RandomNumber(crt_ftol(double(type->randomPosZ) + type->randomPosZ))) - type->randomPosZ;
  sphere.position.x = float(double(offsetX) + sphere.position.x);
  sphere.position.y = float(double(offsetY) + sphere.position.y);
  sphere.position.z = float(offsetZ + sphere.position.z);
  if (owner != nullptr) setOwnerVelocity(static_cast<GameObject*>(owner)->getVelocity());
  if (ownerVelocity != nullptr) {
    sphere.velocity = *ownerVelocity;
    sphere.velocity.x = type->slowDownPercent * sphere.velocity.x;
    sphere.velocity.y = type->slowDownPercent * sphere.velocity.y;
    sphere.velocity.z = type->slowDownPercent * sphere.velocity.z;
    const float randomX =
        float(double(RandomNumber(crt_ftol(double(type->randomVelX) + type->randomVelX))) - type->randomVelX);
    const float randomY =
        float(double(RandomNumber(crt_ftol(double(type->randomVelY) + type->randomVelY))) - type->randomVelY);
    const double randomZ =
        double(RandomNumber(crt_ftol(double(type->randomVelZ) + type->randomVelZ))) - type->randomVelZ;
    sphere.velocity.x = float(double(randomX) + sphere.velocity.x);
    sphere.velocity.y = float(double(randomY) + sphere.velocity.y);
    sphere.velocity.z = float(randomZ + sphere.velocity.z);
  } else {
    sphere.velocity = {0, 0, 0};
  }
  sphere.velocity.z = type->zVelocity;
  sphere.active = 1;
  sphere.frame = 0;
  sphere.lastCount = 0;
  sphere.time = 0;
  sphere.landed = 0;
  if (++nextSphere == numSpheres) nextSphere = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00694a00 ?setOwnerPosition@Smoke@@QAEXVvector_3d@@@Z (Smoke::setOwnerPosition)
void Smoke::setOwnerPosition(vector_3d newPosition) {
  if (ownerPosition == nullptr) ownerPosition = new vector_3d;
  *ownerPosition = newPosition;
}

// MCX.EXE 2.99.7.2601 @ 0x00694a40 ?setOwnerVelocity@Smoke@@QAEXVvector_3d@@@Z (Smoke::setOwnerVelocity)
void Smoke::setOwnerVelocity(vector_3d newVelocity) {
  if (ownerVelocity == nullptr) ownerVelocity = new vector_3d;
  *ownerVelocity = newVelocity;
}
