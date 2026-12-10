#pragma once
// G:\mcx\logistics.cpp (docs/logistics.md, L8)
#include <cstddef>
#include <cstdint>

#include "Object/cmponent.h"
#include "gui/aobject.h"
#include "logistics/lport.h"

class FitIniFile;

// _LogInventoryStat (0x1c bytes in the original): one of a component's copies. FIX (A): docs/fixes.md (LogInventoryStat).
struct LogInventoryStat {
  uint8_t id;               // +0x00 InventoryList::createStat's counter
  uint8_t hit;              // +0x01
  uint8_t pad02[2];
  int32_t field04;          // +0x04
  uint8_t pad08[4];
  uint8_t field0c;          // +0x0c
  uint8_t pad0d;
  int16_t field0e;          // +0x0e (the amount: getAmount)
  int16_t field10;          // +0x10 (what addItem counts the item with)
  uint8_t location;         // +0x12 (setStatLoc)
  uint8_t pad13;
  uint32_t field14;         // +0x14 (the order addItem keeps the copies in)
  LogInventoryStat* next;   // +0x18
};

class CompPurchaseBlock;
class CompInventoryBlock;

// _LogInventoryItem (0x48 bytes in the original)
struct LogInventoryItem {
  uint8_t masterId;                // +0x00
  uint8_t pad01[3];
  int32_t field04;                 // +0x04 MasterComponent +0x0
  int32_t field08;                 // +0x08 *globalLogPtr +0x149c + masterId * 4
  char name[0x1d];                 // +0x0c .. +0x28 (its last byte is set to 0)
  uint8_t pad29[3];
  int32_t count;                   // +0x2c
  int32_t field30;                 // +0x30 the index in *globalLogPtr +0x220
  char* description;               // +0x34
  LogInventoryStat* stats;         // +0x38
  CompPurchaseBlock* purchase;     // +0x3c
  CompInventoryBlock* inventory;   // +0x40
  LogInventoryItem* next;          // +0x44
};

// The blocks addItem makes beside a component (L17, L24b): lObjects of their own sizes. FIX (A): docs/fixes.md (CompBlocks).
class CompPurchaseBlock : public lObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006e7ce0 (InventoryList::addItem): lObject::operator new(0x594)
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x594); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  ~CompPurchaseBlock() override = default;
  int32_t index = 0;  // +0x4c0
};
class CompInventoryBlock : public lObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006e7ce0 (InventoryList::addItem): lObject::operator new(0x508)
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x508); }
  static void operator delete(void* p) { lObject::operator delete(p); }
  ~CompInventoryBlock() override = default;
  int32_t position = 0;  // +0x4c0 (Logistics::reIndexInventory)
  int32_t index = 0;     // +0x504
};

// CompPurchaseBlock::init and CompInventoryBlock::init (L24b, L17), called by InventoryList::addItem. FIX (A): docs/fixes.md (CompBlocks).
struct InventoryHooks {
  void (*initPurchaseBlock)(CompPurchaseBlock* block, LogInventoryItem* item) = nullptr;  // CompPurchaseBlock::init 0x00724bd0
  void (*initInventoryBlock)(CompInventoryBlock* block, LogInventoryItem* item) = nullptr;  // CompInventoryBlock::init 0x006d8920
};
extern InventoryHooks inventoryHooks;

extern char objectDesc[];  // 0x00797804 (logistics.obj): "desc.fit"

// _LogInventoryList's InventoryList (12 bytes in the original)
class InventoryList {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006e7c00 ?operator new@InventoryList@@SAPAXI@Z (InventoryList::operator new): the logistics heap
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006e7c20 ?operator delete@InventoryList@@SAXPAX@Z (InventoryList::operator delete)
  static void operator delete(void* p);

  // MCX.EXE 2.99.7.2601 @ 0x006e7980 ?__0InventoryList@@QAE@XZ (InventoryList::InventoryList)
  InventoryList();
  // MCX.EXE 2.99.7.2601 @ 0x006e7990 ?loadDescription@InventoryList@@QAEXJPAU_LogInventoryItem@@@Z
  void loadDescription(int32_t index, LogInventoryItem* item);
  // MCX.EXE 2.99.7.2601 @ 0x006e7af0 ?createStat@InventoryList@@QAEPAU_LogInventoryStat@@EEHEFFE@Z
  LogInventoryStat* createStat(uint8_t a, uint8_t b, int32_t c, uint8_t d, int16_t e, int16_t f, uint8_t g);
  // MCX.EXE 2.99.7.2601 @ 0x006e7b80 ?getItemInfo@InventoryList@@QAEPAU_LogInventoryItem@@J@Z
  LogInventoryItem* getItemInfo(int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x006e7bb0 ?addCountToItem@InventoryList@@QAEXJJ@Z
  void addCountToItem(int32_t amount, int32_t masterId);
  // MCX.EXE 2.99.7.2601 @ 0x006e7c40 ?destroy@InventoryList@@QAEXXZ
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x006e7ce0 ?addItem@InventoryList@@QAEJEPAU_LogInventoryStat@@J@Z
  int32_t addItem(uint8_t masterId, LogInventoryStat* stat, int32_t withBlocks);
  // MCX.EXE 2.99.7.2601 @ 0x006e80a0 ?removeItem@InventoryList@@QAEJEJ@Z
  int32_t removeItem(uint8_t masterId, int32_t statId);
  // MCX.EXE 2.99.7.2601 @ 0x006e81d0 ?getItemStatIndex@InventoryList@@QAEPAU_LogInventoryItem@@J@Z
  LogInventoryItem* getItemStatIndex(int32_t statId);
  // MCX.EXE 2.99.7.2601 @ 0x006e8210 ?getItemStatID@InventoryList@@QAEJEJ@Z (never called; preserved)
  int32_t getItemStatID(uint8_t masterId, int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x006e8260 ?getIndexFromMasterID@InventoryList@@QAEJE@Z
  int32_t getIndexFromMasterID(uint8_t masterId);
  // MCX.EXE 2.99.7.2601 @ 0x006e8290 ?getMasterIDFromIndex@InventoryList@@QAEJJ@Z
  int32_t getMasterIDFromIndex(int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x006e82c0 ?getMasterID@InventoryList@@QAEEE@Z (never called; preserved)
  uint8_t getMasterID(uint8_t statId);
  // MCX.EXE 2.99.7.2601 @ 0x006e8320 ?getFacing@InventoryList@@QAEEE@Z
  uint8_t getFacing(uint8_t statId);
  // MCX.EXE 2.99.7.2601 @ 0x006e8380 ?getAmount@InventoryList@@QAEJE@Z (never called; preserved)
  int32_t getAmount(uint8_t statId);
  // MCX.EXE 2.99.7.2601 @ 0x006e83f0 ?getItemName@InventoryList@@QAEPADE@Z (never called; preserved)
  char* getItemName(uint8_t index);
  // MCX.EXE 2.99.7.2601 @ 0x006e8420 ?getItemCount@InventoryList@@QAEJE@Z
  int32_t getItemCount(uint8_t masterId);
  // MCX.EXE 2.99.7.2601 @ 0x006e8450 ?hitItem@InventoryList@@QAEJEE@Z
  int32_t hitItem(uint8_t statId, uint8_t hit);
  // MCX.EXE 2.99.7.2601 @ 0x006e84c0 ?setStatLoc@InventoryList@@QAEJEJ@Z
  int32_t setStatLoc(uint8_t statId, int32_t location);
  // MCX.EXE 2.99.7.2601 @ 0x006e8530 ?getBinaryData@InventoryList@@QAEJPAX@Z. FIX (A): docs/fixes.md (InventoryList::getBinaryData).
  int32_t getBinaryData(void* buffer);
  // MCX.EXE 2.99.7.2601 @ 0x006e85e0 ?sortRange@InventoryList@@QAEPAJXZ (never called; preserved): a new array the caller frees
  int32_t* sortRange();
  // MCX.EXE 2.99.7.2601 @ 0x006e8a70 ?sortName@InventoryList@@QAEPAJXZ (never called; preserved): a new array the caller frees
  int32_t* sortName();

  LogInventoryItem* head = nullptr;  // +0x0
  int32_t count = 0;                 // +0x4
  uint8_t statCounter = 0;           // +0x8
};

// MCX.EXE 2.99.7.2601 @ 0x006e7910 ?logisticsCallback@@YAXXZ (an empty routine)
void logisticsCallback();  // never called; preserved

// FIX (A): docs/fixes.md (LogMech and the lists).
struct LogInvBlock {          // the inventory block a mech, a vehicle or a pilot keeps (L16): its index at +0x4c0
  int32_t index;              // +0x4c0
  void* mech;                 // +0x4d0 (a pilot's block: the mech it flies)
};
struct LogMech {
  int32_t id;                 // +0x08 (CompareLogMechIDs)
  int32_t type;               // +0x1c
  int32_t field30;            // +0x30
  int32_t deployed;           // +0x74
  int32_t field78;            // +0x78
  int32_t required;           // +0x7c
  int32_t pilot;              // +0xb4 the pilot's index in the warriors' list (-1 none)
  int32_t sortKey;            // +0xc4
  uint8_t part[0x50];         // +0xc8: the armor and structure bytes of the body locations (+0xc9, +0xd7, +0x101 + 2 * location)
  void* repairBlock;          // +0x244
  LogInvBlock* block;         // +0x248
  LogMech* next;              // +0x254
};
struct LogVehicle {
  int32_t id;                 // +0x08 (CompareLogVehicleIDs)
  int32_t type;               // +0x1c
  float tonnage;              // +0x24
  int32_t field30;            // +0x30
  int32_t deployed;           // +0x74
  int32_t field78;            // +0x78
  int32_t required;           // +0x7c
  uint8_t part[0x20];         // +0xa0: the bytes of the body locations (+0xa6, +0xab, +0xb0 + location)
  LogInvBlock* block;         // +0xc4
  LogVehicle* next;           // +0xcc
};
struct LogWarrior {
  LogWarrior* next;           // +0x0c
  const uint8_t* name;        // +0x1c
  int32_t rank;               // +0x34
  int8_t skills[0x10];        // +0x4c
  int32_t field8c;            // +0x8c
  LogInvBlock* block;         // +0x128
};
struct LogMechList { LogMech* head; int32_t count; };
struct LogVehicleList { LogVehicle* head; int32_t count; };
struct LogWarriorList { LogWarrior* head; int32_t count; };

// The routines of L6, L7 and L19 that Logistics' functions call. FIX (A): docs/fixes.md (LogisticsHooks).
struct LogisticsHooks {
  int32_t (*mechCount)(LogMechList* list) = nullptr;                            // LogMechList::getMechCount 0x006ed900
  void (*mechInfo)(LogMechList* list, int32_t index, LogMech** out) = nullptr;  // LogMechList::getMechInfo 0x006ed990
  void (*warriorInfo)(LogWarriorList* list, int32_t index, LogWarrior** out) = nullptr;  // LogWarriorList::getWarriorInfo 0x006eaa30
  void (*setPilotStats)(void* repairBlock, lPort* port) = nullptr;              // MechRepairBlock::setPilotStats 0x0071b3e0
  void (*setPilotHealth)(void* repairBlock, lPort* port) = nullptr;             // MechRepairBlock::setPilotHealth 0x0071b940
  void (*clearPilot)(void* repairBlock) = nullptr;                              // MechRepairBlock::clearPilot 0x0071b300
  void (*calcPilotModifier)(LogMech* mech) = nullptr;                           // LogMech::calcPilotModifier 0x006eaee0
};
extern LogisticsHooks logisticsHooks;

// MCX.EXE 2.99.7.2601 @ 0x006e7920 ?CompareLogMechIDs@@YAHPBX0@Z (CompareLogMechIDs, never called; preserved)
int32_t CompareLogMechIDs(const void* a, const void* b);
// MCX.EXE 2.99.7.2601 @ 0x006e7950 ?CompareLogVehicleIDs@@YAHPBX0@Z (CompareLogVehicleIDs, never called; preserved)
int32_t CompareLogVehicleIDs(const void* a, const void* b);

// DragIcon (0x4bc bytes, vtable 0x007811cc)
class DragIcon : public lObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006fc7d0 ?display@DragIcon@@UAEXXZ (DragIcon::display)
  void display() override;
};

// DropSlot: the multiplayer drop slots; its fields are M2's. MCX.EXE 2.99.7.2601 @ 0x006ffa10, 0x006ffa30.
class DropSlot {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006ffa10 ??2DropSlot@@SAPAXI@Z (DropSlot::operator new): the logistics heap
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006ffa30 ??3DropSlot@@SAXPAX@Z (DropSlot::operator delete)
  static void operator delete(void* p);
};

class Logistics {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006fae20 ?setPilot@Logistics@@QAEXJJ@Z
  void setPilot(int32_t mech, int32_t pilot);
  // MCX.EXE 2.99.7.2601 @ 0x006faf10 ?reorderMechs@Logistics@@QAEXXZ
  void reorderMechs();
  // MCX.EXE 2.99.7.2601 @ 0x006fb080 ?reorderVehicles@Logistics@@QAEXXZ
  void reorderVehicles();
  // MCX.EXE 2.99.7.2601 @ 0x006fb1f0 ?reorderWarriors@Logistics@@QAEXXZ
  void reorderWarriors();
  // MCX.EXE 2.99.7.2601 @ 0x006fb3e0 ?shiftPilots@Logistics@@QAEXJJ@Z
  void shiftPilots(int32_t from, int32_t by);
  // MCX.EXE 2.99.7.2601 @ 0x006fb420 ?requiredAssigned@Logistics@@QAEHXZ
  int32_t requiredAssigned();
  // MCX.EXE 2.99.7.2601 @ 0x006fd090 ?darken@Logistics@@QAEXJPADPAVlPort@@@Z
  void darken(int32_t row, const uint8_t* table, lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x006fd200 ?reIndexInventory@Logistics@@QAEJXZ
  int32_t reIndexInventory();
  // MCX.EXE 2.99.7.2601 @ 0x006fd8d0 ?addReorderPilotIndexes@Logistics@@QAEXPAVLogMech@@@Z (never called; preserved)
  void addReorderPilotIndexes(LogMech* first);
  // MCX.EXE 2.99.7.2601 @ 0x006fd900 ?removeReorderPilotIndexes@Logistics@@QAEXPAVLogMech@@J@Z (never called; preserved)
  void removeReorderPilotIndexes(LogMech* first, int32_t removed);
  // MCX.EXE 2.99.7.2601 @ 0x006fd930 ?addReorderPilotIndexes@Logistics@@QAEXPAVLogVehicle@@@Z (never called; preserved)
  void addReorderPilotIndexes(LogVehicle* first);
  // MCX.EXE 2.99.7.2601 @ 0x006fd940 ?removeReorderPilotIndexes@Logistics@@QAEXPAVLogVehicle@@0@Z (never called; preserved)
  void removeReorderPilotIndexes(LogVehicle* first, LogVehicle* removed);
  // MCX.EXE 2.99.7.2601 @ 0x0071b6d0 ?drawPilotSkillBar@Logistics@@QAEXPAVLogWarrior@@JJJJJJPAVlPort@@@Z
  void drawPilotSkillBar(LogWarrior* pilot, int32_t skill, int32_t x, int32_t y, int32_t row, int32_t length, int32_t rowHeight, lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x0071b700 ?drawPilotSkillBar@Logistics@@QAEXJJJJJJPAVlPort@@@Z
  void drawPilotSkillBar(int32_t value, int32_t x, int32_t y, int32_t row, int32_t length, int32_t rowHeight, lPort* port);
  // MCX.EXE 2.99.7.2601 @ 0x006d49e0 ?drawMechBodyLoc@Logistics@@QAEXPAVLogMech@@JPAVlPort@@JJ@Z
  void drawMechBodyLoc(LogMech* mech, int32_t location, lPort* port, int32_t x, int32_t y);
  // MCX.EXE 2.99.7.2601 @ 0x006d8780 ?drawVehicleBodyLoc@Logistics@@QAEXPAVLogVehicle@@JPAVlPort@@JJ@Z
  void drawVehicleBodyLoc(LogVehicle* vehicle, int32_t location, lPort* port, int32_t x, int32_t y);
};
