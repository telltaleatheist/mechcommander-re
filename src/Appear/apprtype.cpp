// The original's L:\mcx\Appear\Apprtype.cpp. docs/appearance.md, "Appearance types".
#include "Appear/apprtype.h"

#include <cstring>
#include <new>

#include "Appear/lineappr.h"
#include "Lib/Cident.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "gui/asystem.h"
#include "sprite/actor.h"
#include "sprite/armactor.h"
#include "sprite/bactor.h"
#include "sprite/elmtree.h"
#include "sprite/gvactor.h"
#include "sprite/puactor.h"
#include "sprite/spritree.h"
#include "sprite/sprtmgr.h"

UserHeap* AppearanceTypeList::appearanceHeap = nullptr;
AppearanceTypeList* appearanceTypeList = nullptr;

namespace {
bool heapRunning() {
  return AppearanceTypeList::appearanceHeap != nullptr && AppearanceTypeList::appearanceHeap->heapSize != 0;
}
}  // namespace

void* AppearanceType::newBlock(size_t size, uint32_t originalSize) noexcept {
  return heapRunning() ? heapObjectNew(AppearanceTypeList::appearanceHeap, size, originalSize) : nullptr;
}

void AppearanceType::operator delete(void* p) {
  if (heapRunning()) heapObjectDelete(AppearanceTypeList::appearanceHeap, p);
}

uint32_t AppearanceType::blockOf(const void* object) {
  return heapObjectAddress(AppearanceTypeList::appearanceHeap, object);
}

AppearanceType::~AppearanceType() {
  AppearanceType::destroy();
  if (spriteManager != nullptr) spriteManager->forgetOwner(this);
}

// MCX.EXE 2.99.7.2601 @ 0x006ac830 ?init@AppearanceType@@UAEJPAVFile@@KJ@Z (AppearanceType::init)
int32_t AppearanceType::init(PacketFile*, uint32_t, int32_t) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x006ac840 ?removeShape@AppearanceType@@UAEXPAVShape@@@Z (AppearanceType::removeShape)
void AppearanceType::removeShape(Shape*) {}

// MCX.EXE 2.99.7.2601 @ 0x006ac0d0 ?initType@AppearanceType@@QAEJPAVFile@@K@Z (AppearanceType::initType)
// The Bounds block of the appearance's FIT file, if it has one (all four corners, or the first missing one's error).
int32_t AppearanceType::initType(File* file, uint32_t size) {
  FitIniFile fit;
  int32_t result = fit.open(file, size, 50);
  if (result != 0) return result;
  if (fit.seekBlock("Bounds") == 0) {
    result = fit.readIdLong("UpperLeftX", upperLeftX);
    if (result != 0) return result;
    result = fit.readIdLong("UpperLeftY", upperLeftY);
    if (result != 0) return result;
    result = fit.readIdLong("LowerRightX", lowerRightX);
    if (result != 0) return result;
    result = fit.readIdLong("LowerRightY", lowerRightY);
    if (result != 0) return result;
  }
  fit.close();
  return 0;
}

namespace {
// A user node's 8 bytes in the data heap: the next node's block and the appearance's.
void mirrorUser(AppearanceUser* node) {
  if (node == nullptr) return;
  uint8_t* block = spriteManager->dataHeap->at(heapObjectAddress(spriteManager->dataHeap, node));
  const uint32_t words[2] = {heapObjectAddress(spriteManager->dataHeap, node->next),
                             AppearanceType::blockOf(node->appearance)};
  std::memcpy(block, words, 8);
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006ac1e0 ?addUsers@AppearanceType@@UAEXPAVAppearance@@@Z (AppearanceType::addUsers)
// An appearance onto the end of the users' list (8 bytes of the data heap).
void AppearanceType::addUsers(Appearance* appearance) {
  void* p = heapObjectNew(spriteManager->dataHeap, sizeof(AppearanceUser), 8);
  Assert(p != nullptr, 0, " Too much sprite data ");
  auto* node = new (p) AppearanceUser;
  node->next = nullptr;
  node->appearance = appearance;
  mirrorUser(node);
  if (usersHead == nullptr) {
    usersHead = node;
    usersTail = node;
    return;
  }
  AppearanceUser* last = usersTail;
  usersTail = node;
  last->next = node;
  mirrorUser(last);
}

// MCX.EXE 2.99.7.2601 @ 0x006ac280 ?removeUsers@AppearanceType@@UAEXPAVAppearance@@@Z (AppearanceType::removeUsers)
void AppearanceType::removeUsers(Appearance* appearance) {
  AppearanceUser* prev = nullptr;
  AppearanceUser* node = usersHead;
  if (node == nullptr) return;
  while (node->appearance != appearance) {
    prev = node;
    node = node->next;
    if (node == nullptr) return;
  }
  if (prev == nullptr) {
    usersHead = node->next;
  } else {
    prev->next = node->next;
    mirrorUser(prev);
  }
  if (node == usersTail) usersTail = prev;
  heapObjectDelete(spriteManager->dataHeap, node);
}

// MCX.EXE 2.99.7.2601 @ 0x006ac240 ?destroy@AppearanceType@@UAEXXZ (AppearanceType::destroy)
// The users' list let go.
void AppearanceType::destroy() {
  AppearanceUser* node = usersHead;
  while (node != nullptr) {
    usersHead = node->next;
    if (node == usersTail) {
      usersTail = nullptr;
      usersHead = nullptr;
    }
    heapObjectDelete(spriteManager->dataHeap, node);
    node = usersHead;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006ac2d0 ?init@AppearanceTypeList@@QAEJPADK@Z (AppearanceTypeList::init)
// The heap (heapSize bytes, the FIT's SpriteHeapSize) and the sprite file "<name>.pak", from the data files' place
// or the CD's.
int32_t AppearanceTypeList::init(const char* fileName, uint32_t heapSize) {
  appearanceHeap = new UserHeap;
  if (appearanceHeap == nullptr) return -0x5225ffff;
  int32_t result = appearanceHeap->init(heapSize, nullptr);
  if (result != 0) return result;
  FullPathFileName name;
  name.init(spritePath, fileName, ".pak");
  auto* file = new PacketFile;
  spriteFile = file;
  if (file == nullptr) return -0x5225fffe;
  result = file->open(name.fullName, READ, 50);
  if (result != 0) {
    FullPathFileName cd;
    cd.init(CDspritePath, fileName, ".pak");
    result = file->open(cd.fullName, READ, 50);
    if (result != 0) return result;
  }
  return 0;
}

namespace {
// getAppearance's new type of class `kind` (its operator new and constructor), nullptr for none (the heap full,
// or no such class: 3 and past 9).
AppearanceType* makeType(uint32_t kind) {
  switch (kind) {
    case 1: return new SpriteTree;
    case 2: return new VFXAppearanceType;
    case 4: return new LineAppearanceType;
    case 5: return new GVAppearanceType;
    case 6: return new ArmAppearanceType;
    case 7: return new VFXBuildingAppearanceType;
    case 8: return new ElementalTree;
    case 9: return new PUAppearanceType;
    default: return nullptr;
  }
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006ac400 ?getAppearance@AppearanceTypeList@@QAEPAVAppearanceType@@KJ@Z (AppearanceTypeList::getAppearance)
// The type with id `appearanceNum`, one more user counted; else made from its packet of the sprite file (its class
// from the id's top byte), its init and Bounds read, and put at the list's end with one user. nullptr for class 0,
// a packet the file lacks, an unknown class, or a type that didn't load (left taken in the heap, as the original).
AppearanceType* AppearanceTypeList::getAppearance(uint32_t appearanceNum, int32_t keep) {
  const uint32_t packet = appearanceNum & 0xffffff;
  const uint32_t kind = appearanceNum >> 24;
  if (kind == 0) return nullptr;
  for (AppearanceType* t = head; t != nullptr; t = t->next) {
    if (t->appearanceNum == appearanceNum) {
      t->numUsers += 1;
      return t;
    }
  }
  PacketFile* file = spriteFile;
  if (file->seekPacket(int32_t(packet)) != 0) return nullptr;
  const uint32_t size = uint32_t(file->getPacketSize());
  // FIX (A): a type that doesn't fit in the heap is nullptr; the original writes its id at address 8 and crashes.
  AppearanceType* type = makeType(kind);
  if (type == nullptr) return nullptr;
  type->appearanceNum = appearanceNum;
  if (type->init(file, size, keep) != 0) return nullptr;
  file->seekPacket(int32_t(packet));
  if (type->initType(file, size) != 0) return nullptr;
  type->numUsers = 1;
  type->next = nullptr;
  if (head == nullptr) {
    head = type;
    tail = type;
    return type;
  }
  AppearanceType* last = tail;
  tail = type;
  last->next = type;
  return type;
}

// MCX.EXE 2.99.7.2601 @ 0x006aca80 ?removeAppearance@AppearanceTypeList@@QAEJPAVAppearanceType@@@Z (AppearanceTypeList::removeAppearance)
// One user less; at none, a type not kept is unlinked and deleted. -0x5225fffd when it isn't in the list.
int32_t AppearanceTypeList::removeAppearance(AppearanceType* which) {
  AppearanceType* prev = nullptr;
  AppearanceType* t = head;
  while (true) {
    if (t == nullptr) return -0x5225fffd;
    if (t == which) break;
    prev = t;
    t = t->next;
  }
  t->numUsers -= 1;
  if (t->numUsers == 0 && t->keep == 0) {
    if (prev == nullptr) {
      head = t->next;
    } else {
      prev->next = t->next;
    }
    if (t == tail) tail = prev;
    delete t;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006acae0 ?destroy@AppearanceTypeList@@QAEXXZ (AppearanceTypeList::destroy)
// The sprite file closed and deleted, every type's destroy (not deleted: the heap goes with them), then the heap.
void AppearanceTypeList::destroy() {
  PacketFile* file = spriteFile;
  if (file != nullptr) {
    file->close();
    delete file;
  }
  spriteFile = nullptr;
  AppearanceType* t = head;
  while (t != nullptr) {
    AppearanceType* next = t->next;
    t->destroy();
    if (spriteManager != nullptr) spriteManager->forgetOwner(t);  // FIX (A), as ~AppearanceType
    heapObjectAbandon(t);  // the port's side only: its block goes with the heap
    t = next;
  }
  tail = nullptr;
  head = nullptr;
  delete appearanceHeap;
  appearanceHeap = nullptr;
}
