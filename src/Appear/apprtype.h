#pragma once
// Appearance types: how one kind of thing looks, loaded once from the sprite file and shared by every object of
// that kind (the original's L:\mcx\Appear\Apprtype.cpp and appear\apprtype.h). docs/appearance.md.
#include <cstddef>
#include <cstdint>

#include "sprite/heaptable.h"

class Appearance;
class File;
class PacketFile;
class Shape;
class UserHeap;

// The appearances using a type, a list in the sprite manager's data heap (8 bytes a node in the original: the next
// one and the appearance). FIX (A): the node lives beside a block of 8 bytes there, which holds the next node's and
// the appearance's blocks (docs/heaps.md, "Objects in a heap").
struct AppearanceUser {
  AppearanceUser* next = nullptr;
  Appearance* appearance = nullptr;
};

class AppearanceType {
 public:
  // +0x00 the vtable
  int32_t numUsers = 0;            // +0x04 getAppearance's count of those that asked for it
  uint32_t appearanceNum = 0xffffffff;  // +0x08 its id: the class in the top byte, the sprite file's packet below
  AppearanceType* next = nullptr;  // +0x0c the list's
  int32_t keep = 0;                // +0x10 init's third argument: kept when the last user lets it go
  AppearanceUser* usersHead = nullptr;  // +0x14
  AppearanceUser* usersTail = nullptr;  // +0x18
  int32_t upperLeftX = 0;          // +0x1c the FIT's Bounds block (in pixels from its hot spot)
  int32_t upperLeftY = 0;          // +0x20
  int32_t lowerRightX = 0;         // +0x24
  int32_t lowerRightY = 0;         // +0x28

  // MCX.EXE 2.99.7.2601 @ 0x006ac080 ??2AppearanceType@@SAPAXI@Z (AppearanceType::operator new)
  // From AppearanceTypeList's heap while it runs, else nullptr. FIX (A): a block of the original's size there, the
  // object beside it (heapObjectNew); each class's operator new names its size.
  static void* newBlock(size_t size, uint32_t originalSize) noexcept;
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x2c); }
  // MCX.EXE 2.99.7.2601 @ 0x006ac0b0 ??3AppearanceType@@SAXPAX@Z (AppearanceType::operator delete)
  static void operator delete(void* p);

  AppearanceType() = default;
  AppearanceType(const AppearanceType&) = delete;
  AppearanceType& operator=(const AppearanceType&) = delete;
  // The original's deleting destructors: the class's destroy, then AppearanceType::destroy, each called directly.
  // FIX (A): then the frames still naming it forget it (SpriteManager::forgetOwner).
  virtual ~AppearanceType();

  // In the vtable's order (0x007803c8): init, destroy, the deleting destructor, removeShape, addUsers, removeUsers.
  virtual int32_t init(PacketFile* file, uint32_t size, int32_t keepIt);
  virtual void destroy();
  virtual void removeShape(Shape* shape);
  // The port's: the type's table of frames (nullptr for a type without one), for SpriteManager::dropFromTables.
  virtual HeapTable<Shape>* frameTable() { return nullptr; }
  virtual void addUsers(Appearance* appearance);
  virtual void removeUsers(Appearance* appearance);

  int32_t initType(File* file, uint32_t size);

  // The port's: the 32-bit address of an object in the list's heap (an appearance's or a type's block), 0 for none.
  static uint32_t blockOf(const void* object);
};

class AppearanceTypeList {
 public:
  AppearanceType* head = nullptr;   // +0x00
  AppearanceType* tail = nullptr;   // +0x04
  PacketFile* spriteFile = nullptr; // +0x08 the sprite file: a FIT file a packet, one for each appearance

  int32_t init(const char* fileName, uint32_t heapSize);
  AppearanceType* getAppearance(uint32_t appearanceNum, int32_t keep);
  int32_t removeAppearance(AppearanceType* which);
  void destroy();

  static UserHeap* appearanceHeap;  // 0x007f04fc the types' and the appearances' heap
};

extern AppearanceTypeList* appearanceTypeList;  // 0x007f0500
