#pragma once
// object\dyn: how a unit moves, read from its type's Dynamics block (the original's L:\mcx\Object\Dyn.cpp).
// docs/objects.md, "Dynamics".
#include <cstddef>
#include <cstdint>
#include <new>

class FitIniFile;
class GameObject;
class Dynamics;

// The objects' heap made and running (objectCache, its heapSize +0x28 not 0): Dynamics, Control and ControlData
// come from it then, else their new answers nullptr.
bool objectHeapRunning();

// The body turn the mech's and ground vehicle's updates each write out inline (the same x87 code in both): the
// mover's frame turned by yawDegrees about its k axis, then set. docs/objects.md, "Dynamics".
void turnMoverFrame(GameObject* mover, float yawDegrees);
// The elemental's version of it, every product rounded to a float (it goes through vector_3d's operators).
void turnMoverFrameFloat(GameObject* mover, float yawDegrees);
// The speed step both the ground vehicle's and elemental's updates write inline: wanted (at the FPU's precision) less
// the velocity is the gap; the acceleration's sign is flipped to point at it, and the velocity moves by a frame of it,
// or by the whole gap when that is smaller (or a NaN).
void stepVelocity(float& velocity, float& accel, double wanted);
// The original's degrees-to-radians constant (0x0077c2a0), 0.0174532925199.
constexpr double kDegreesToRadians = 0x1.1df46a2526c7ap-6;

class DynamicsType {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0065a390 ??2DynamicsType@@SAPAXI@Z (DynamicsType::operator new)
  // From objectTypeCache while it runs (a block of the original's size), else nullptr.
  static void* operator new(size_t size, uint32_t originalSize) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x0065a3c0 ??3DynamicsType@@SAXPAX@Z (DynamicsType::operator delete)
  static void operator delete(void* p) noexcept;
  static void operator delete(void* p, uint32_t originalSize) noexcept;  // a constructor's throw: never
  static uint32_t blockOf(const void* p);

  // The vtable: init(FitIniFile*), destroy, createInstance, getDynamicsTypeClass. The original has no virtual
  // destructor: its owners set the base's vtable, call DynamicsType::destroy and delete (every destroy is empty).
  virtual int32_t init(FitIniFile* dynamicsFile);
  virtual ~DynamicsType() = default;
  virtual void destroy();
  virtual Dynamics* createInstance();
  virtual uint32_t getDynamicsTypeClass();
};

// How an object moves each frame: its DynamicsType and its object. Built by its type's createInstance, in objectCache.
// The original's vtable: init, destroy, update, brake, getDynamicsClass, getVelocity.
class Dynamics {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0065a450 ??2Dynamics@@SAPAXI@Z (Dynamics::operator new)
  // From objectCache while it runs (a block of the original's size), else nullptr.
  static void* operator new(size_t size, uint32_t originalSize) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x0065a480 ??3Dynamics@@SAXPAX@Z (Dynamics::operator delete)
  static void operator delete(void* p) noexcept;
  static void operator delete(void* p, uint32_t originalSize) noexcept;  // a constructor's throw: never
  static uint32_t blockOf(const void* p);

  DynamicsType* type = nullptr;  // +0x04
  GameObject* object = nullptr;  // +0x08

  virtual ~Dynamics() = default;
  virtual int32_t init(DynamicsType* dynamicsType, GameObject* owner);
  virtual void destroy();
  virtual int32_t update();
  virtual int32_t brake();
  virtual uint32_t getDynamicsClass();
  // MCX.EXE 2.99.7.2601 @ 0x0065a430 ?getVelocity@Dynamics@@UAEMXZ (Dynamics::getVelocity)
  virtual float getVelocity() { return 0.0f; }
};
