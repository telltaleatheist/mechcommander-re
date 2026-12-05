// object\objblck: the objects of each terrain block, read from the map's object file (G:\mcx\Object\ObjBlck.cpp).
// docs/objects.md, "The object blocks".
#include "Object/objblck.h"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Object/bldng.h"
#include "Object/bridge.h"
#include "Object/gate.h"
#include "Object/gameobj.h"
#include "Object/object.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/tbldng.h"
#include "Object/terrobj.h"
#include "Object/tree.h"
#include "Object/contact.h"
#include "Object/turret.h"
#include "Terrain/terrain.h"
#include "sprite/actor.h"
#include "gui/asystem.h"

ObjectBlockHooks objectBlockHooks;
char* vertexList = nullptr;

namespace {
constexpr int32_t PACKET_BUFFER_SIZE = 22000;
// The vertex's place in vertexList (as the original counts it: the block's column and the vertex's row first).
int32_t vertexIndex(int32_t block, int32_t vertex) {
  const int32_t bms = Terrain::blocksMapSide, vbs = Terrain::verticesBlockSide;
  return (((block % bms) * vbs + vertex % vbs) * bms + block / bms) * vbs + vertex / vbs;
}
// The object's part id from its block, vertex and how many stand there before it (counted, at most 7).
// FIX (A): a block or vertex outside the map (none on the disc) would read and write past vertexList: counted as 0.
int32_t takePartId(int32_t block, int32_t vertex) {
  const int32_t index = vertexIndex(block, vertex);
  const int32_t side = Terrain::blocksMapSide * Terrain::verticesBlockSide;
  const bool inside = index >= 0 && index < side * side;
  const int32_t before = inside ? vertexList[index] : 0;
  if (inside) {
    const char counted = char(vertexList[index] + 1);
    vertexList[index] = counted;
    if (counted > 7) vertexList[index] = 7;
  }
  return before + 0x1000 + (block * 400 + vertex) * 8;
}
// A bridge's field (bridge.h) set; another class's (a test's stand-in) through the hook.
void setField(BaseObject* object, int32_t offset, int32_t bits) {
  if (auto* bridge = dynamic_cast<MiscTerrainObject*>(object)) {
    switch (offset) {
      case 0x3c: bridge->vertexNumber = bits; return;
      case 0x40: bridge->blockNumber = bits; return;
      case 0x44: bridge->overlaySet = bits; return;
      case 0x48: std::memcpy(&bridge->damage, &bits, 4); return;
      case 0x4c: bridge->kind = bits; return;
      case 0x54: bridge->destroyed = bits; return;
      default: break;
    }
  }
  if (objectBlockHooks.setClassField) objectBlockHooks.setClassField(object, offset, bits);
}
// The original reads every damageable type's DmgLevel at its +0x30, whatever the class: each one's first own field
// (the port's layouts differ, so it is read as that first field).
struct DamageableType : ObjectType {
  uint32_t dmgLevel;
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
static_assert(offsetof(TerrainObjectType, dmgLevel) == offsetof(DamageableType, dmgLevel));
static_assert(offsetof(BuildingType, dmgLevel) == offsetof(DamageableType, dmgLevel));
static_assert(offsetof(TreeBuildingType, dmgLevel) == offsetof(DamageableType, dmgLevel));
static_assert(offsetof(TurretType, dmgLevel) == offsetof(DamageableType, dmgLevel));
static_assert(offsetof(GateType, dmgLevel) == offsetof(DamageableType, dmgLevel));
static_assert(offsetof(TreeType, dmgLevel) == offsetof(DamageableType, dmgLevel));
static_assert(offsetof(MiscTerrainObjectType, wallDmgLevel) == offsetof(DamageableType, dmgLevel));
#pragma clang diagnostic pop
int32_t dmgLevelOf(const ObjectType* type) { return int32_t(static_cast<const DamageableType*>(type)->dmgLevel); }
void appendTo(ObjectQueueNode* list, GameObject* object) {
  object->queueNext = nullptr;
  if (list->tail == nullptr) {
    list->tail = object;
    list->head = object;
  } else {
    list->tail->queueNext = object;
    list->tail = object;
  }
}
// The list by name, as the original's inlined findList (8 letters compared, a shared 0 ending it).
ObjectQueueNode* findBlockList(const char* format, int32_t block) {
  char name[12];
  std::snprintf(name, sizeof name, format, block);
  ObjectQueueNode* node = objectList->head;
  while (node != nullptr && !(*node == name)) node = node->next;
  return node;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0068d120 ?destroy@ObjectBlockManager@@QAEXXZ (ObjectBlockManager::destroy)
void ObjectBlockManager::destroy() {
  destroyAllObjects();
  if (heap != nullptr) {
    heapObjectAbandon(lists);
    delete heap;
  }
  heap = nullptr;
  if (objectFile != nullptr) {
    objectFile->close();
    delete objectFile;
    objectFile = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0068d180 ?init@ObjectBlockManager@@QAEJPAD@Z (ObjectBlockManager::init)
// The map's "<name>.obj" opened, its heap made (0x18 a packet and 0x5600), every block's objects read (update 1),
// then the bridges of "<name>.bdg" (each 16 bytes: block, vertex, kind, starts damaged) made, type 0x1c0, into
// their block's TBlk list (kind 9) or RBlk list. vertexList (zeroed) counts the objects at each vertex for their
// part ids; it is freed after the bridges, and only when there is a .bdg (else it is kept, as the original does).
// No memory for the bridges: -0x4555ffe8, vertexList kept.
int32_t ObjectBlockManager::init(const char* name) {
  objectFile = new PacketFile;
  if (objectFile == nullptr) return -0x4555ffec;
  FullPathFileName objName;
  objName.init(terrainPath, name, ".obj");
  int32_t result = objectFile->open(objName.fullName, READ, 0x32);
  if (result != 0) return result;
  objectFile->seekPacket(0);
  if (objectFile->getPacketSize() == 0x898) Fatal(0xffffffff, " Tried to use old Style Object Data File ");
  const uint32_t numPackets = uint32_t(objectFile->getNumPackets());
  heapSize = numPackets * 0x18 + 0x5600;
  heap = new UserHeap;
  if (heap == nullptr) return -0x4555ffeb;
  if ((result = heap->init(heapSize, nullptr)) != 0) return result;
  // FIX (A): two list pointers a packet, 4 bytes each in the original: the heap gives that block, the pointers
  // (8 bytes here) live beside it (heapObjectNew, docs/heaps.md).
  lists = static_cast<ObjectQueueNode**>(heapObjectNew(heap, numPackets * 2 * sizeof(ObjectQueueNode*), numPackets << 3));
  if (lists == nullptr) return -0x4555ffe9;
  std::memset(lists, 0, numPackets * 2 * sizeof(ObjectQueueNode*));
  packetBuffer = static_cast<uint8_t*>(heap->malloc(PACKET_BUFFER_SIZE));
  if (packetBuffer == nullptr) return -0x4555ffe8;
  std::memset(packetBuffer, 0xff, 4);
  const uint32_t vertices = uint32_t(Terrain::blocksMapSide * Terrain::verticesBlockSide * Terrain::blocksMapSide *
                                     Terrain::verticesBlockSide);
  vertexList = static_cast<char*>(std::malloc(vertices));
  std::memset(vertexList, 0, vertices);
  if ((result = update(1)) != 0) return result;

  FullPathFileName bdgName;
  bdgName.init(terrainPath, name, ".bdg");
  File bridges;
  if (bridges.open(bdgName.fullName, READ, 0x32) == 0) {
    const int32_t count = bridges.readLong();
    if (count != 0) {
      auto* records = static_cast<int32_t*>(::operator new(size_t(uint32_t(count) << 4), std::nothrow));
      if (records == nullptr) return -0x4555ffe8;
      bridges.read(reinterpret_cast<uint8_t*>(records), count << 4);
      for (int32_t i = 0; i < count; ++i) {
        const int32_t* record = records + 4 * i;
        const int32_t block = record[0], vertex = record[1], kind = record[2], damaged = record[3];
        GameObject* bridge = createObject(0x1c0);
        setField(bridge, 0x3c, vertex);
        setField(bridge, 0x40, block);
        setField(bridge, 0x4c, kind);
        bridge->setPartId(takePartId(block, vertex));
        if (damaged != 0 && kind >= 5 && kind <= 9) {
          // The kind's DmgLevel and one: 5 a bridge, 6 a forest, 7 a wall, 8 a medium wall, 9 a light wall.
          // Its type read from its +0x14 (not through getObjectType).
          const auto* type = static_cast<const MiscTerrainObjectType*>(bridge->objectType);
          const uint32_t levels[5] = {type->bridgeDmgLevel, type->forestDmgLevel, type->wallDmgLevel,
                                      type->mediumWallDmgLevel, type->lightWallDmgLevel};
          const float damage = float(int32_t(levels[kind - 5] + 1));
          int32_t bits;
          std::memcpy(&bits, &damage, 4);
          setField(bridge, 0x54, 1);
          setField(bridge, 0x48, bits);
          setField(bridge, 0x44, 1);
        }
        ObjectQueueNode* list = findBlockList(kind == 9 ? "TBlk%d" : "RBlk%d", block);
        if (list == nullptr) Fatal(0xffffffff, " objectLists are SNAFU ");
        if (bridge != nullptr) appendTo(list, bridge);
      }
      ::operator delete(records);
    }
    bridges.close();
    std::free(vertexList);
    vertexList = nullptr;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0068d720 ?setupObjectQueue@ObjectBlockManager@@IAEJKK@Z
// A block's two lists made (TBlk and RBlk, named by listIndex / 2, added to objectList) and its packet's records
// (packetSize / 11) made into objects, each with its part id, its terrain position and its state; all but the
// excluded types (0x3c, 0xfb, 0x209, 0x20a, 0x262-0x264). Class 0x15 objects go in TBlk, turrets and gates (0x1e,
// 0x1f) in objectList's first list, the rest in RBlk. -0x4555ffe3 when the block's lists are made already.
int32_t ObjectBlockManager::setupObjectQueue(uint32_t listIndex, uint32_t packetSize) {
  if (lists[listIndex] != nullptr || lists[listIndex + 1] != nullptr) return -0x4555ffe3;
  const int32_t block = int32_t(listIndex >> 1);
  char name[12];
  auto* terrainList = new ObjectQueueNode("");
  lists[listIndex] = terrainList;
  auto* otherList = new ObjectQueueNode("");
  lists[listIndex + 1] = otherList;
  std::snprintf(name, sizeof name, "TBlk%d", block);
  terrainList->init(name, block);
  objectList->addList(terrainList);
  std::snprintf(name, sizeof name, "RBlk%d", block);
  otherList->init(name, block);
  objectList->addList(otherList);

  const uint8_t* at = packetBuffer;
  for (uint32_t n = packetSize / 11; n != 0; --n, at += 11) {
    ObjBlockRecord r;
    std::memcpy(&r, at, sizeof r);
    const int16_t t = r.objTypeNum;
    if (t == 0x3c || t == 0xfb || t == 0x209 || t == 0x20a || t == 0x262 || t == 0x263 || t == 0x264) continue;
    GameObject* object = createObject(t);
    if (object == nullptr) Fatal(uint32_t(int32_t(t)), " This object number is BAD ");
    const vector_2d position{float(r.x), float(r.y)};
    const vector_2d place{float(r.vertex), float(r.block)};
    object->setPartId(takePartId(r.block, r.vertex));
    object->setTerrainPosition(position, place);
    const int32_t objectClass = object->objectClass;
    const bool damaged = (r.flags & 0xf) != 0;
    bool terrainObject = false;
    auto setDamaged = [&] { object->setDamage(float(dmgLevelOf(object->getObjectType()))); };
    switch (objectClass) {
      case 0x10:
        if (damaged) setDamaged();
        // Its tile frame from the record's high four bits (10: its own pixel offset kept, not its type's base one).
        if (auto* building = dynamic_cast<Building*>(object))
          building->tile = uint8_t(r.flags >> 4);
        else if (objectBlockHooks.classSetup)
          objectBlockHooks.classSetup(object, objectClass, r.flags);
        object->setTerrainPosition(position, place);
        break;
      case 0x15:
        terrainObject = true;
        break;
      case 0x16:
      case 0x1e:
        if (damaged) setDamaged();
        break;
      case 0x1b:
        if (damaged) {
          setDamaged();
          object->field24 = 0;
          object->status = 2;  // destroyed
          // Fallen already: its sensor off, its appearance in the fallen state.
          if (auto* tree = dynamic_cast<TreeBuilding*>(object)) {
            tree->hit = 1;
            tree->fallen = 1;
            if (tree->sensor != nullptr) tree->sensor->disable();
            if (tree->appearance != nullptr) tree->appearance->setTypeId(5, 0xff);  // FIX (A): no appearance
          } else if (objectBlockHooks.classSetup) {
            objectBlockHooks.classSetup(object, objectClass, r.flags);
          }
        }
        break;
      case 0x1f:
        if (damaged) {
          setDamaged();
          if (auto* gate = dynamic_cast<Gate*>(object))
            gate->destroyGate(1);
          else if (objectBlockHooks.classSetup)
            objectBlockHooks.classSetup(object, objectClass, r.flags);
        }
        break;
      default:
        break;
    }
    if (objectClass == 0x1e || objectClass == 0x1f) {
      if (objectList->head != nullptr) appendTo(objectList->head, object);
      if (objectClass == 0x1e && objectBlockHooks.addToTurretRoster) objectBlockHooks.addToTurretRoster(object);
    } else {
      ObjectQueueNode* list = terrainObject ? lists[listIndex] : lists[listIndex + 1];
      if (list != nullptr) appendTo(list, object);
    }
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0068dbc0 ?update@ObjectBlockManager@@QAEJH@Z (ObjectBlockManager::update)
// With readAll, every packet of the object file read and its block's objects made (setupObjectQueue); the first
// error ends it. The packet buffer is made again if it is gone, and cleared to 0xff.
int32_t ObjectBlockManager::update(int32_t readAll) {
  if (readAll == 0) return 0;
  if (packetBuffer == nullptr) {
    packetBuffer = static_cast<uint8_t*>(heap->malloc(PACKET_BUFFER_SIZE));
    if (packetBuffer == nullptr) return -0x4555ffe8;
  }
  std::memset(packetBuffer, 0xff, PACKET_BUFFER_SIZE);
  if (objectFile == nullptr || objectFile->isOpen() == 0) return 0;
  const int32_t numPackets = objectFile->getNumPackets();
  for (int32_t i = 0; i < numPackets * 2; i += 2) {
    if (objectFile->seekPacket(i / 2) != 0) continue;
    // FIX (A): a packet bigger than the 22000-byte buffer (none on the disc: the biggest .obj is 36177 bytes in all)
    // would be read past it, into the heap's other blocks.
    if (objectFile->getPacketSize() > PACKET_BUFFER_SIZE) Fatal(0xffffffff, " object packet bigger than its buffer ");
    objectFile->readPacket(i / 2, packetBuffer);
    const int32_t result = setupObjectQueue(uint32_t(i), uint32_t(objectFile->getPacketSize()));
    if (result != 0) return result;
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0068dc90 ?updateAllObjects@ObjectBlockManager@@QAEXXZ
// Every block's objects updated (TBlk then RBlk), each found again by counting from its list's start.
void ObjectBlockManager::updateAllObjects() {
  for (int32_t i = 0; i < objectFile->getNumPackets() * 2; i += 2) {
    for (int32_t side = 0; side < 2; ++side) {
      ObjectQueueNode* list = lists[i + side];
      if (list == nullptr) continue;
      int32_t count = 0;
      for (BaseObject* at = list->head; at != nullptr; at = at->queueNext) ++count;
      for (int32_t k = 0; k < count; ++k) {
        BaseObject* at = list->head;
        for (int32_t step = k; at != nullptr && step > 0; --step) at = at->queueNext;
        at->update();
      }
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0068dd90 ?destroyAllObjects@ObjectBlockManager@@QAEXXZ
// Each block's two lists taken off objectList, their objects deleted, and the lists deleted.
void ObjectBlockManager::destroyAllObjects() {
  for (int32_t i = 0; i < objectFile->getNumPackets() * 2; i += 2) {
    for (int32_t side = 0; side < 2; ++side) {
      ObjectQueueNode* list = lists[i + side];
      if (list == nullptr) continue;
      ObjectQueueNode* previous = nullptr;
      for (ObjectQueueNode* node = objectList->head; node != nullptr; previous = node, node = node->next) {
        if (node != list) continue;
        if (node == objectList->head) objectList->head = node->next;
        if (node == objectList->tail) objectList->tail = previous;
        if (previous != nullptr) previous->next = node->next;
        break;
      }
      list->destroy();
      delete list;
      lists[i + side] = nullptr;
    }
  }
}
