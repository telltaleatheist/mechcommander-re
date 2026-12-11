#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Object/cmponent.h"
#include "gui/asystem.h"
#include "logistics/invblock.h"
#include "logistics/logbri.h"
#include "logistics/loggen.h"
#include "logistics/logistics.h"
#include "logistics/misslog.h"
#include "logistics/mrblock.h"
#include "main.h"
#include "Object/objtype.h"
#include "mission/scenario.h"

LogVehicleHooks logVehicleHooks;

namespace {
char* copyText(const char* text) {
  const size_t length = std::strlen(text) + 1;
  char* copy = static_cast<char*>(logisticsHeap->malloc(uint32_t(length)));
  std::memcpy(copy, text, length);
  return copy;
}

void freeText(char*& text) {
  if (text != nullptr) {
    logisticsHeap->free(text);
    text = nullptr;
  }
}

LogVehicle* nodeAt(LogVehicle* head, int32_t index) {
  for (; 0 < index; --index) head = head->next;
  return head;
}

// FIX (A): docs/fixes.md (LogVehicle)
struct Slot {
  size_t offset;
  size_t at;
  size_t size;
};
#define SLOT(field, original) {offsetof(LogVehicle, field), original, sizeof(LogVehicle::field)}
const Slot slots[] = {
    SLOT(two, 0x00),        SLOT(fileName, 0x04),   SLOT(nameIndex, 0x1c),   SLOT(size, 0x20),
    SLOT(curTonnage, 0x24), SLOT(status, 0x2c),     SLOT(chassis, 0x30),     SLOT(descIndex, 0x40),
    SLOT(engineTonnage, 0x48), SLOT(engineRating, 0x4c), SLOT(armorType, 0x50), SLOT(armorTonnage, 0x54),
    SLOT(numOther, 0x58),   SLOT(numWeapons, 0x59), SLOT(numAmmo, 0x5a),     SLOT(field68, 0x68),
    SLOT(assigned, 0x74),   SLOT(deployed, 0x78),   SLOT(required, 0x7c),    SLOT(field80, 0x80),
    SLOT(field84, 0x84),    SLOT(part, 0x9c),
};
#undef SLOT

void unpackVehicle(LogVehicle* vehicle, const uint8_t* raw) {
  for (const Slot& s : slots) std::memcpy(reinterpret_cast<uint8_t*>(vehicle) + s.offset, raw + s.at, s.size);
}

void packVehicle(const LogVehicle* vehicle, uint8_t* raw) {
  std::memset(raw, 0, 0xd0);
  for (const Slot& s : slots) std::memcpy(raw + s.at, reinterpret_cast<const uint8_t*>(vehicle) + s.offset, s.size);
}

char* readBinaryText(FitIniFile* file) {
  char text[256];
  uint32_t length = 0;
  do {
    text[length] = char(file->readByte());
    if (text[length] == 0) break;
    ++length;
  } while (int32_t(length) < 0x100);
  // FIX (A): docs/fixes.md (LogVehicle)
  text[length < 0xff ? length : 0xff] = 0;
  return copyText(text);
}

const MasterComponent& master(uint8_t id) { return MasterComponentList[id]; }
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006eaf90 ?calcVehicleCost@LogVehicle@@QAEXXZ
void LogVehicle::calcVehicleCost() {
  cost = baseCost;
  for (LogInventoryItem* item = inventory->head; item != nullptr; item = item->next)
    cost += master(item->masterId).resourcePoints * item->count;
}

// MCX.EXE 2.99.7.2601 @ 0x006fd470 ?loadDescription@LogVehicle@@QAEXJ@Z
void LogVehicle::loadDescription(int32_t index) {
  if (-1 < index && description == nullptr) {
    auto* file = new FitIniFile;
    char buffer[1024];
    std::snprintf(buffer, sizeof buffer, "%s%s", objectPath, objectDesc);
    uint32_t result = uint32_t(file->open(buffer, READ, 0x32));
    Assert(result == 0, result, "Could not open description file", nullptr);
    std::snprintf(buffer, sizeof buffer, "Desc%d", descIndex);
    if (file->seekBlock(buffer) == 0) {
      result = uint32_t(file->readIdString("DescString", buffer, 0x3ff));
      Assert(result == 0 || result == 0xfada0003, result, "Could not read description string", nullptr);
      const size_t length = std::strlen(buffer);
      char* text = static_cast<char*>(logisticsHeap->malloc(uint32_t(length + 5)));
      description = text;
      std::snprintf(text, length + 5, "%%fc4%s", buffer);
      text[length + 4] = 0;
    }
    delete file;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006fb530 ?operator new@LogVehicleList@@SAPAXI@Z (LogVehicleList::operator new)
void* LogVehicleList::operator new(size_t size) noexcept { return heapObjectNew(logisticsHeap, size, 0xc); }
// MCX.EXE 2.99.7.2601 @ 0x006fb550 ?operator delete@LogVehicleList@@SAXPAX@Z (LogVehicleList::operator delete)
void LogVehicleList::operator delete(void* p) { heapObjectDelete(logisticsHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x006fb570 ?destroy@LogVehicleList@@QAEXXZ
void LogVehicleList::destroy() {
  while (count != 0) removeVehicle(uint8_t(0));
  head = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006fb5a0 ?getVehicleIndex@LogVehicleList@@QAEJPAVLogVehicle@@@Z
int32_t LogVehicleList::getVehicleIndex(LogVehicle* vehicle) {
  LogVehicle* node = head;
  for (int32_t i = 0; i < count; ++i) {
    if (vehicle == node) return i;
    node = node->next;
  }
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006fb5d0 ?addVehicle@LogVehicleList@@QAEPAVLogVehicle@@PADHHH@Z
LogVehicle* LogVehicleList::addVehicle(const char* name, int32_t required, int32_t sorted, int32_t) {
  FitIniFile file;
  FullPathFileName path;
  path.init(profilePath, name, ".fit");
  const uint32_t result = uint32_t(file.open(path.fullName, READ, 0x32));
  Assert(result == 0, result, " could not open vehicle Profile ", nullptr);
  LogVehicle* vehicle = addVehicle(&file, required, sorted, 1);  // 0x006fb630: the blocks argument is not read
  std::strncpy(vehicle->fileName, name, 9);
  file.close();
  return vehicle;
}

// MCX.EXE 2.99.7.2601 @ 0x006fb670 ?replaceVehicle@LogVehicleList@@QAEJPAVPacketFile@@J@Z (never called; preserved)
int32_t LogVehicleList::replaceVehicle(PacketFile*, int32_t) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x006fb680 ?addVehicle@LogVehicleList@@QAEPAVLogVehicle@@PAVPacketFile@@J@Z
LogVehicle* LogVehicleList::addVehicle(PacketFile* packets, int32_t packet) {
  FitIniFile file;
  int32_t result = packets->seekPacket(packet);
  Assert(result == 0, 0, " Vehicle Packet Not Found ", nullptr);
  const uint32_t size = uint32_t(packets->getPacketSize());
  result = file.open(packets, size, 0x32);
  Assert(result == 0, 0, " Vehicle file could not open ", nullptr);
  return addVehicle(&file, 0, 0, 1);
}

// MCX.EXE 2.99.7.2601 @ 0x006fb710 ?addVehicle@LogVehicleList@@QAEPAVLogVehicle@@PAVFitIniFile@@HHH@Z
LogVehicle* LogVehicleList::addVehicle(FitIniFile* file, int32_t required, int32_t sorted, int32_t blocks) {
  auto* vehicle = static_cast<LogVehicle*>(heapObjectNew(logisticsHeap, sizeof(LogVehicle), 0xd0));
  Assert(vehicle != nullptr, 0, "Not enough memory for LogVehicle", nullptr);
  // FIX (A): docs/fixes.md (LogVehicle)
  std::memset(static_cast<void*>(vehicle), 0, sizeof(LogVehicle));
  vehicle->field84 = 1;
  vehicle->two = 2;
  if (file->seekBlock("General") != 0) {
    // 0x006fb77f (saved vehicles; never called; preserved)
    file->seek(0, 0);
    int32_t left = file->readLong();
    if (0 < left) {
      do {
        uint8_t raw[0xd0];
        file->read(raw, 0xd0);
        unpackVehicle(vehicle, raw);
        vehicle->name = readBinaryText(file);
        Assert(vehicle->name != nullptr, 0, "Not enough memory for LogVehicle name", nullptr);
        vehicle->icon = readBinaryText(file);
        Assert(vehicle->icon != nullptr, 0, "Not enough memory for LogVehicle icon", nullptr);
        --left;
      } while (left != 0);
    }
    return vehicle;
  }
  static const char* const locations[5] = {"Front", "Left", "Right", "Rear", "Turret"};
  uint32_t found = uint32_t(file->seekBlock("Header"));
  Assert(found == 0, found, "Failed addVehicle - 1", nullptr);
  char fileType[128];
  found = uint32_t(file->readIdString("FileType", fileType, 0x7f));
  Assert(found == 0, found, "Failed addVehicle - 2", nullptr);
  Assert(std::strcmp(fileType, "GroundVehicleProfile") == 0, 0, "Failed addVehicle - 2", nullptr);
  found = uint32_t(file->seekBlock("General"));
  Assert(found == 0, found, "Failed addVehicle - 3", nullptr);
  vehicle->field0c8 = nullptr;
  found = uint32_t(file->readIdLong("NameIndex", vehicle->nameIndex));
  Assert(found == 0, found, "Could not read NameIndex in vehicle profile", nullptr);
  found = uint32_t(file->readIdFloat("CurTonnage", vehicle->curTonnage));
  Assert(found == 0, found, "Failed addVehicle - 4", nullptr);
  found = uint32_t(file->readIdChar("Status", vehicle->status));
  Assert(found == 0, found, "Failed addVehicle - 5", nullptr);
  found = uint32_t(file->readIdULong("Chassis", vehicle->chassis));
  Assert(found == 0, found, "Failed addVehicle - 6", nullptr);
  char text[1024];
  {
    auto* pak = new PacketFile;
    std::snprintf(text, sizeof text, "%s%s", objectPath, objectPakName);
    found = uint32_t(pak->open(text, READ, 0x32));
    Assert(found == 0, found, "Failed addVehicle - 7", nullptr);
    delete pak;
  }
  char crew[256];
  found = uint32_t(file->readIdString("Crew", crew, 0xff));
  Assert(found == 0, found, " Could not read crew in vehicle profile", nullptr);
  // FIX (A): docs/fixes.md (LogVehicle)
  std::strncpy(vehicle->crew, crew, sizeof vehicle->crew - 1);
  vehicle->crew[sizeof vehicle->crew - 1] = 0;
  if (file->readIdLong("ResourcePoints", vehicle->cost) != 0) vehicle->cost = 100;
  vehicle->baseCost = vehicle->cost;
  char icon[256];
  found = uint32_t(file->readIdString("icon", icon, 0xff));
  Assert(found == 0, found, "Failed addVehicle - 7", nullptr);
  vehicle->icon = copyText(icon);
  if (file->readIdBoolean("Assigned", vehicle->assigned) != 0) vehicle->assigned = 0;
  if (file->readIdBoolean("Deployed", vehicle->deployed) != 0) vehicle->deployed = 0;
  if (file->readIdBoolean("Required", vehicle->required) != 0) vehicle->required = 0;
  vehicle->description = nullptr;
  vehicle->descIndex = -1;
  file->readIdLong("DescIndex", vehicle->descIndex);
  vehicle->loadDescription(vehicle->descIndex);
  char name[256];
  cLoadString(thisInstance, uint32_t(vehicle->descIndex + 700), name, 0xfe);
  vehicle->name = copyText(name);
  found = uint32_t(file->seekBlock("Engine"));
  Assert(found == 0, found, "Failed addVehicle - 9", nullptr);
  found = uint32_t(file->readIdFloat("Tonnage", vehicle->engineTonnage));
  Assert(found == 0, found, "Failed addVehicle - 10", nullptr);
  found = uint32_t(file->readIdULong("Rating", vehicle->engineRating));
  Assert(found == 0, found, "Failed addVehicle - 11", nullptr);
  found = uint32_t(file->readIdUChar("MaxMoveSpeed", vehicle->maxMoveSpeed));
  Assert(found == 0, found, "Failed addVehicle - 12", nullptr);
  found = uint32_t(file->seekBlock("Armor"));
  Assert(found == 0, found, "Failed addVehicle - 13", nullptr);
  found = uint32_t(file->readIdUChar("Type", vehicle->armorType));
  Assert(found == 0, found, "Failed addVehicle - 14", nullptr);
  found = uint32_t(file->readIdFloat("Tonnage", vehicle->armorTonnage));
  Assert(found == 0, found, "Failed addVehicle - 15", nullptr);
  found = uint32_t(file->seekBlock("InventoryInfo"));
  Assert(found == 0, found, "Failed addVehicle - 16", nullptr);
  found = uint32_t(file->readIdUChar("NumOther", vehicle->numOther));
  Assert(found == 0, found, "Failed addVehicle - 17", nullptr);
  found = uint32_t(file->readIdUChar("NumWeapons", vehicle->numWeapons));
  Assert(found == 0, found, "Failed addVehicle - 18", nullptr);
  found = uint32_t(file->readIdUChar("NumAmmo", vehicle->numAmmo));
  Assert(found == 0, found, "Failed addVehicle - 19", nullptr);
  vehicle->inventory = new InventoryList;
  Assert(vehicle->inventory != nullptr, found, "Failed addVehicle - 19", nullptr);
  InventoryList* list = vehicle->inventory;
  const int32_t others = vehicle->numOther;
  int32_t item = 0;
  uint8_t masterId = 0;
  for (; item < others; ++item) {
    std::snprintf(text, sizeof text, "Item:%d", item);
    found = uint32_t(file->seekBlock(text));
    Assert(found == 0, found, "Failed addVehicle - 19a", nullptr);
    found = uint32_t(file->readIdUChar("MasterID", masterId));
    Assert(found == 0, found, "Failed addVehicle - 19b", nullptr);
    LogInventoryStat* stat = list->createStat(uint8_t(item), 0, 0, 0, 0, 1, 0xff);
    list->addItem(masterId, stat, -1);
  }
  const int32_t weaponsEnd = others + vehicle->numWeapons;
  for (; item < weaponsEnd; ++item) {
    std::snprintf(text, sizeof text, "Item:%d", item);
    found = uint32_t(file->seekBlock(text));
    Assert(found == 0, found, "Failed addVehicle - 20", nullptr);
    found = uint32_t(file->readIdUChar("MasterID", masterId));
    Assert(found == 0, found, "Failed addVehicle - 21", nullptr);
    uint8_t faces = 0;
    found = uint32_t(file->readIdUChar("FacesForward", faces));
    Assert(found == 0, found, "Failed addVehicle - 22", nullptr);
    LogInventoryStat* stat = list->createStat(uint8_t(item), 0, 0, faces, 0, 1, 0xff);
    list->addItem(masterId, stat, -1);
  }
  const int32_t ammoEnd = others + vehicle->numAmmo + vehicle->numWeapons;
  for (; item < ammoEnd; ++item) {
    std::snprintf(text, sizeof text, "Item:%d", item);
    found = uint32_t(file->seekBlock(text));
    Assert(found == 0, found, "Failed addVehicle - 23", nullptr);
    found = uint32_t(file->readIdUChar("MasterID", masterId));
    Assert(found == 0, found, "Failed addVehicle - 24", nullptr);
    int32_t amount = others;
    if (file->readIdLong("Amount", amount) != 0) {
      uint8_t byteAmount = uint8_t(vehicle->numWeapons);
      found = uint32_t(file->readIdUChar("Amount", byteAmount));
      Assert(found == 0, found, "Failed addVehicle - 25", nullptr);
      amount = byteAmount;
    }
    LogInventoryStat* stat = list->createStat(uint8_t(item), 0, 0, 0, 0, int16_t(amount), 0xff);
    list->addItem(masterId, stat, -1);
  }
  for (int32_t i = 0; i < 5; ++i) {
    found = uint32_t(file->seekBlock(locations[i]));
    Assert(found == 0, found, "Failed addVehicle - 26", nullptr);
    found = uint32_t(file->readIdUChar("CurInternalStructure", vehicle->internalStructure[i]));
    Assert(found == 0, found, "Failed addVehicle - 27", nullptr);
    found = uint32_t(file->readIdUChar("MaxArmorPoints", vehicle->maxArmor[i]));
    Assert(found == 0, found, "Failed addVehicle - 28", nullptr);
    found = uint32_t(file->readIdUChar("CurArmorPoints", vehicle->curArmor[i]));
    Assert(found == 0, found, "Failed addVehicle - 29", nullptr);
  }
  vehicle->field68 = 0;
  vehicle->field80 = 0;
  if (vehicle->required == 0) vehicle->required = required;
  vehicle->calcVehicleCost();
  if (blocks == 0) {
    vehicle->block = nullptr;
    vehicle->repairBlock = nullptr;
    vehicle->briefingBox = nullptr;
  } else {
    vehicle->block = logVehicleHooks.newInventoryBlock != nullptr ? logVehicleHooks.newInventoryBlock(vehicle) : newVehicleInventoryBlock(vehicle);
    Assert(vehicle->block != nullptr, 0, " Not enough memory for vehicleInvBlock block ", nullptr);
    if (logVehicleHooks.newRepairBlock != nullptr) {
      vehicle->repairBlock = logVehicleHooks.newRepairBlock(vehicle);
    } else {
      auto* repair = new VehicleRepairBlock;
      vehicle->repairBlock = repair;
      repair->init(vehicle);
    }
    Assert(vehicle->repairBlock != nullptr, 0, " Not enough memory for repair block ", nullptr);
    auto* box = new BriefingBox;
    vehicle->briefingBox = box;
    Assert(box != nullptr, 0, " Not enough memory for vehicle briefing block ", nullptr);
    box->init(nullptr, vehicle);
  }
  LogVehicle* walk = head;
  LogVehicle* previous = nullptr;
  if (sorted != 0 && walk != nullptr) {
    do {
      if (double(vehicle->curTonnage) <= double(walk->curTonnage)) break;
      previous = walk;
      walk = walk->next;
    } while (walk != nullptr);
  }
  if (previous != nullptr)
    previous->next = vehicle;
  else
    head = vehicle;
  ++count;
  vehicle->next = walk;
  return vehicle;
}

// MCX.EXE 2.99.7.2601 @ 0x006fc380 ?removeVehicle@LogVehicleList@@QAEJE@Z
int32_t LogVehicleList::removeVehicle(uint8_t index) {
  if (count <= int32_t(index)) return -1;
  LogVehicle* node = head;
  LogVehicle* previous = nullptr;
  for (uint32_t i = index; i != 0; --i) {
    previous = node;
    node = previous->next;
  }
  return deleteVehicle(node, previous);
}

// MCX.EXE 2.99.7.2601 @ 0x006fc3c0 ?removeVehicle@LogVehicleList@@QAEJPAVLogVehicle@@@Z
int32_t LogVehicleList::removeVehicle(LogVehicle* vehicle) {
  LogVehicle* node = head;
  LogVehicle* previous = nullptr;
  while (node != vehicle) {
    if (node == nullptr) return -1;
    previous = node;
    node = node->next;
  }
  if (node == nullptr) return -1;
  return deleteVehicle(vehicle, previous);
}

// MCX.EXE 2.99.7.2601 @ 0x006fc400 ?deleteVehicle@LogVehicleList@@QAEJPAVLogVehicle@@0@Z
int32_t LogVehicleList::deleteVehicle(LogVehicle* vehicle, LogVehicle* previous) {
  freeText(vehicle->name);
  freeText(vehicle->icon);
  freeText(vehicle->description);
  if (vehicle->inventory != nullptr) {
    vehicle->inventory->destroy();
    delete vehicle->inventory;
    vehicle->inventory = nullptr;
  }
  if (vehicle->briefingBox != nullptr) {
    delete static_cast<BriefingBox*>(vehicle->briefingBox);
    vehicle->briefingBox = nullptr;
  }
  // FIX (A): docs/fixes.md (LogVehicleHooks)
  void** blocks[2] = {&vehicle->repairBlock, reinterpret_cast<void**>(&vehicle->block)};
  for (void** block : blocks) {
    if (*block != nullptr) {
      if (logVehicleHooks.destroyBlock != nullptr)
        logVehicleHooks.destroyBlock(*block);
      else if (block == blocks[1])
        delete static_cast<InventoryBlock*>(*block);
      else if (logVehicleHooks.newRepairBlock == nullptr)
        delete static_cast<VehicleRepairBlock*>(*block);  // 0x006fc2f0
      *block = nullptr;
    }
  }
  if (vehicle->field0c8 != nullptr) {
    delete static_cast<MechBriefBlock*>(vehicle->field0c8);
    vehicle->field0c8 = nullptr;
  }
  if (previous == nullptr)
    head = vehicle->next;
  else
    previous->next = vehicle->next;
  heapObjectDelete(logisticsHeap, vehicle);
  --count;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006fc520 ?getVehicleInfo@LogVehicleList@@QAEJJAAPAVLogVehicle@@@Z
int32_t LogVehicleList::getVehicleInfo(int32_t index, LogVehicle*& out) {
  out = nullptr;
  if (index < count) {
    LogVehicle* node = nodeAt(head, index);
    if (node != nullptr) {
      out = node;
      return 0;
    }
  }
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006fc560 ?getVehicleCount@LogVehicleList@@QAEJXZ
int32_t LogVehicleList::getVehicleCount() { return count; }

// MCX.EXE 2.99.7.2601 @ 0x006fc570 ?getVehicleSize@LogVehicleList@@QAEJK@Z (never called; preserved)
int32_t LogVehicleList::getVehicleSize(uint32_t index) {
  if (uint32_t(count) <= index) return 0;
  LogVehicle* node = nodeAt(head, int32_t(index));
  if (node == nullptr) return 0;
  return node->inventory->getBinaryData(nullptr) + node->size;
}

// MCX.EXE 2.99.7.2601 @ 0x006fc5b0 ?getBinaryData@LogVehicleList@@QAEJKPAX@Z (never called; preserved)
int32_t LogVehicleList::getBinaryData(uint32_t index, void* buffer) {
  if (index < uint32_t(count)) {
    LogVehicle* node = nodeAt(head, int32_t(index));
    if (node != nullptr) {
      auto* out = static_cast<uint8_t*>(buffer);
      // FIX (A): docs/fixes.md (LogVehicle)
      uint8_t raw[0xd0];
      packVehicle(node, raw);
      const size_t size = size_t(node->size);
      std::memcpy(out, raw, size < 0xd0 ? size : 0xd0);
      if (size > 0xd0) std::memset(out + 0xd0, 0, size - 0xd0);
      char* cursor = reinterpret_cast<char*>(out) + size;
      const size_t nameLength = std::strlen(node->name) + 1;
      std::memcpy(cursor, node->name, nameLength);
      cursor += nameLength;
      const size_t iconLength = std::strlen(node->icon) + 1;
      std::memcpy(cursor, node->icon, iconLength);
      cursor += iconLength;
      node->inventory->getBinaryData(cursor);
      return 0;
    }
  }
  return -1;
}

// MCX.EXE 2.99.7.2601 @ 0x006fc660 ?saveVehicleText@LogVehicleList@@QAEJPADJ@Z
int32_t LogVehicleList::saveVehicleText(const char* name, int32_t index) {
  if (count <= index) return -1;
  MissionLogisticsBridge bridge;
  bridge.logisticsVehicleProfileWriter(name, nodeAt(head, index), 0);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006fc6a0 ?saveVehicleBinary@LogVehicleList@@QAEJPADJ@Z (never called; preserved)
int32_t LogVehicleList::saveVehicleBinary(const char* name, int32_t index) {
  File file;
  char path[256];
  std::snprintf(path, sizeof path, "%s%s.fit", saveTempPath, name);
  file.create(path);
  // FIX (A): docs/fixes.md (LogVehicle)
  auto bufferExtra = [&](int32_t i) {
    LogVehicle* node = nullptr;
    getVehicleInfo(i, node);
    return std::strlen(node->name) + 1 + std::strlen(node->icon) + 1;
  };
  const int32_t vehicles = count;
  file.writeLong(vehicles);
  if (index == -1) {
    for (int32_t i = 0; i < count; ++i) {
      const int32_t size = getVehicleSize(uint32_t(i));
      auto* data = static_cast<uint8_t*>(std::malloc(size_t(size) + bufferExtra(i)));
      getBinaryData(uint32_t(i), data);
      file.write(data, uint32_t(size));
      std::free(data);
    }
    file.close();
    return count;
  }
  if (vehicles <= index) return -1;
  const int32_t size = getVehicleSize(uint32_t(index));
  auto* data = static_cast<uint8_t*>(std::malloc(size_t(size) + bufferExtra(index)));
  getBinaryData(uint32_t(index), data);
  file.write(data, uint32_t(size));
  std::free(data);
  file.close();
  return 1;
}
