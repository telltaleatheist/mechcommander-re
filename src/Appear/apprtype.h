#pragma once
#include <cstddef>
#include <cstdint>

#include "sprite/heaptable.h"

class Appearance;
class File;
class PacketFile;
class Shape;
class UserHeap;

// FIX (A): docs/fixes.md (AppearanceUser).
struct AppearanceUser {
  AppearanceUser* next = nullptr;
  Appearance* appearance = nullptr;
};

class AppearanceType {
 public:
  int32_t numUsers = 0;            // +0x04
  uint32_t appearanceNum = 0xffffffff;  // +0x08
  AppearanceType* next = nullptr;  // +0x0c
  int32_t keep = 0;                // +0x10
  AppearanceUser* usersHead = nullptr;  // +0x14
  AppearanceUser* usersTail = nullptr;  // +0x18
  int32_t upperLeftX = 0;          // +0x1c
  int32_t upperLeftY = 0;          // +0x20
  int32_t lowerRightX = 0;         // +0x24
  int32_t lowerRightY = 0;         // +0x28

  // MCX.EXE 2.99.7.2601 @ 0x006ac080 ??2AppearanceType@@SAPAXI@Z (AppearanceType::operator new)
// FIX (A): docs/fixes.md (AppearanceType::operator new).
  static void* newBlock(size_t size, uint32_t originalSize) noexcept;
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x2c); }
  // MCX.EXE 2.99.7.2601 @ 0x006ac0b0 ??3AppearanceType@@SAXPAX@Z (AppearanceType::operator delete)
  static void operator delete(void* p);

  AppearanceType() = default;
  AppearanceType(const AppearanceType&) = delete;
  AppearanceType& operator=(const AppearanceType&) = delete;
// FIX (A): docs/fixes.md (SpriteManager::forgetOwner).
  virtual ~AppearanceType();

  // vtable 0x007803c8
  virtual int32_t init(PacketFile* file, uint32_t size, int32_t keepIt);
  virtual void destroy();
  virtual void removeShape(Shape* shape);
  virtual HeapTable<Shape>* frameTable() { return nullptr; }
  virtual void addUsers(Appearance* appearance);
  virtual void removeUsers(Appearance* appearance);

  int32_t initType(File* file, uint32_t size);

  static uint32_t blockOf(const void* object);
};

class AppearanceTypeList {
 public:
  AppearanceType* head = nullptr;   // +0x00
  AppearanceType* tail = nullptr;   // +0x04
  PacketFile* spriteFile = nullptr; // +0x08

  int32_t init(const char* fileName, uint32_t heapSize);
  AppearanceType* getAppearance(uint32_t appearanceNum, int32_t keep);
  int32_t removeAppearance(AppearanceType* which);
  void destroy();

  static UserHeap* appearanceHeap;  // 0x007f04fc
};

extern AppearanceTypeList* appearanceTypeList;  // 0x007f0500
