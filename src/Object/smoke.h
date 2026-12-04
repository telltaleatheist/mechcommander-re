#pragma once
// object\smoke: a smoke trail and its type (the original's L:\mcx\Object\smoke.cpp). docs/effects.md.
#include "Object/gameobj.h"
#include "Object/objtype.h"

class UserHeap;

// A puff of smoke: 0x38 bytes, as the original's, in the smoke manager's puffs' heap (the port's are the original's
// bytes: its shape is held as the shape's address in that heap).
struct SmokeSphere {
  uint32_t shape;        // +0x00 its type's shape (an address in smokeManager's sphereHeap), 0 for none
  vector_3d position;    // +0x04
  vector_3d velocity;    // +0x10
  int32_t active;        // +0x1c
  vector_2d screen;      // +0x20 where isVisible last put it
  int32_t frame;         // +0x28
  int32_t lastCount;     // +0x2c the frames its time had come to at the last render
  float time;            // +0x30 its age, in seconds
  int32_t landed;        // +0x34 it came down on the ground (its speed then sideways, and slow upward)
};
static_assert(sizeof(SmokeSphere) == 0x38);

class SmokeType : public ObjectType {
 public:
  float zVelocity = 0;          // +0x30 read in meters, kept in world units
  float smokePerSecond = 0;     // +0x34
  float slowDownPercent = 0;    // +0x38
  uint32_t maxSmokeSpheres = 0; // +0x3c (unset by the constructor)
  uint8_t* shape = nullptr;     // +0x40 SmokeShape's shape file, in the smoke manager's heap
  int32_t duration = 0;         // +0x44
  float randomVelX = 0;         // +0x48
  float randomVelY = 0;         // +0x4c
  float randomVelZ = 0;         // +0x50
  float randomPosX = 0;         // +0x54
  float randomPosY = 0;         // +0x58
  float randomPosZ = 0;         // +0x5c
  int32_t hasRotation = 0;      // +0x60
  int32_t numRotations = 0;     // +0x64 read only with HasRotation (unset by the constructor)
  float frameRate = 0;          // +0x68 15 when not given (unset by the constructor)

  int32_t init(File* objFile, uint32_t fileSize) override;
  // MCX.EXE 2.99.7.2601 @ 0x006905f0 ??_ESmokeType@@UAEPAXI@Z (SmokeType::`vector deleting destructor')
  ~SmokeType() override { SmokeType::destroy(); }
  void destroy() override;
  GameObject* createInstance() override;
  // MCX.EXE 2.99.7.2601 @ 0x00693b30 ?handleCollision@SmokeType@@UAEHPAVGameObject@@0@Z (SmokeType::handleCollision)
  int32_t handleCollision(GameObject*, GameObject*) override { return 0; }
  // MCX.EXE 2.99.7.2601 @ 0x00693b40 ?handleDestruction@SmokeType@@UAEHPAVGameObject@@0@Z (SmokeType::handleDestruction)
  int32_t handleDestruction(GameObject*, GameObject*) override { return 0; }
};

// ---- Smoke: 0xb4 bytes, vtable 0x0077f6c4, in smokeManager's objects' heap. Class 0x11.
class Smoke : public BigGameObject {
 public:
  int32_t starting = 1;               // +0x84 its first update still to run
  uint32_t endTime = 0;               // +0x88 the tick it stops making puffs
  uint32_t nextTime = 0;              // +0x8c the tick of its next puff
  int32_t nextSphere = 0;             // +0x90 the puff the next takes, round the ring
  BaseObject* owner = nullptr;        // +0x94 what it trails from, or none
  uint32_t ownerHotSpot = 0;          // +0x98
  vector_3d* ownerPosition = nullptr; // +0x9c the puffs' starting point (made when first set)
  vector_3d* ownerVelocity = nullptr; // +0xa0 its owner's speed (made when first set)
  SmokeSphere* spheres = nullptr;     // +0xa4 its puffs, from smokeManager
  int32_t fieldA8 = 0;                // +0xa8
  int32_t numSpheres = 0;             // +0xac
  int32_t depth = -200;               // +0xb0 its group's depth, before the screen's height

  Smoke() { objectClass = 0x11; }
  // MCX.EXE 2.99.7.2601 @ 0x00693710 ??_ESmoke@@UAEPAXI@Z (Smoke's vector deleting destructor)
  ~Smoke() override { Smoke::destroy(); }

  // MCX.EXE 2.99.7.2601 @ 0x00693b50 ??2Smoke@@SAPAXI@Z (Smoke::operator new)
  // From smokeManager's objects' heap (heapObjectNew): none without a manager or when it's full. Counted either way.
  static void* operator new(size_t size, uint32_t originalSize) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00693b80 ??3Smoke@@SAXPAX@Z (Smoke::operator delete)
  static void operator delete(void* p) noexcept;
  static void operator delete(void* p, uint32_t originalSize) noexcept;

  int32_t init(ObjectType* type) override;
  // MCX.EXE 2.99.7.2601 @ 0x006936e0 ?init@Smoke@@UAEXXZ (Smoke::init)
  void init() override {}
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006936f0 ?kill@Smoke@@UAEJXZ (Smoke::kill)
  int32_t kill() override { return 0; }
  int32_t update() override;
  void render() override;
  // MCX.EXE 2.99.7.2601 @ 0x00693700 ?getAppearancePtr@Smoke@@UAEPAVAppearance@@XZ (Smoke::getAppearancePtr)
  virtual void* getAppearancePtr() { return nullptr; }  // +0x1d0

  void stopSmoking();
  void startSmoking();
  int32_t isVisible(int32_t index);
  void newSmokeSphere();
  // MCX.EXE 2.99.7.2601 @ 0x006949f0 ?setOwner@Smoke@@QAEXPAVBaseObject@@@Z (Smoke::setOwner)
  void setOwner(BaseObject* newOwner) { owner = newOwner; }
  void setOwnerPosition(vector_3d position);
  void setOwnerVelocity(vector_3d velocity);

  // The puff's shape, or none.
  static uint8_t* shapeOf(const SmokeSphere& sphere);
};

extern uint32_t totalSmokes;  // 0x007e3fc4 the Smoke objects made and not deleted
