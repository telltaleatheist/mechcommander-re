#pragma once
// object\dyn: how a unit moves, read from its type's Dynamics block (the original's L:\mcx\Object\Dyn.cpp).
// docs/objects.md, "Dynamics".
#include <cstddef>
#include <cstdint>
#include <new>

class FitIniFile;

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
  // MCX.EXE 2.99.7.2601 @ 0x0065a3f0 ?createInstance@DynamicsType@@UAEPAVDynamics@@XZ (DynamicsType::createInstance)
  // The Dynamics for an object (a later story's): nullptr here.
  virtual void* createInstance() { return nullptr; }
  virtual uint32_t getDynamicsTypeClass();
};
