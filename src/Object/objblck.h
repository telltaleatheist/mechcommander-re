#pragma once
// object\objblck: the objects of each terrain block, read from the map's object file (the original's
// G:\mcx\Object\ObjBlck.cpp). docs/objects.md, "The object blocks".
#include <cstdint>

class BaseObject;
class GameObject;
class PacketFile;
class UserHeap;
struct ObjectQueueNode;

// The parts of the classes the block manager sets up that later stories port: hooks until then.
struct ObjectBlockHooks {
  // A bridge's field set on an object that isn't a MiscTerrainObject (a test's stand-in): +0x3c vertex, +0x40
  // block, +0x4c kind, and when it starts damaged +0x44 and +0x54 to 1 and +0x48 its damage as a float.
  void (*setClassField)(BaseObject* object, int32_t offset, int32_t bits) = nullptr;
  // The class's own setup of an object that starts in a state (the record's low four bits, set), for an object that
  // isn't a Building or TreeBuilding (a test's stand-in; those two are set up here): class 0x10
  // keeps the high four bits at +0xd4 (always); 0x1b is made dead (+0xdc, +0xe0 1, after the port sets field24 0 and status 2; its sensor
  // (+0x10c) disabled, its appearance (+0x88) given state 5, 0xff); 0x1f's gate destroyed (a Gate's destroyGate(1) is called directly; the hook is a stand-in's).
  void (*classSetup)(GameObject* object, int32_t objectClass, uint8_t flags) = nullptr;
  // MultiPlayer::addToTurretRoster for a turret (class 0x1e), in a network game only (MPlayer set).
  void (*addToTurretRoster)(GameObject* turret) = nullptr;
};
extern ObjectBlockHooks objectBlockHooks;

// One record of a block's packet (11 bytes): the object's type, its position, its vertex and block, its state.
#pragma pack(push, 1)
struct ObjBlockRecord {
  int16_t objTypeNum;  // +0x00
  int16_t x;           // +0x02 its position (world units)
  int16_t y;           // +0x04
  uint16_t vertex;     // +0x06 its vertex in the block
  uint16_t block;      // +0x08
  uint8_t flags;       // +0x0a low four bits: it starts damaged; high four: a terrain object's +0xd4
};
#pragma pack(pop)
static_assert(sizeof(ObjBlockRecord) == 11, "ObjBlockRecord is 11 bytes");

// Terrain::terrainObjectManager (0x18 bytes): the map's object file ("<map>.obj"), a packet a block, each block's
// objects in two lists ("TBlk<n>" its terrain objects, "RBlk<n>" the rest) on objectList.
class ObjectBlockManager {
 public:
  uint32_t heapSize = 0;              // +0x00 0x18 a packet + 0x5600
  UserHeap* heap = nullptr;           // +0x04
  ObjectQueueNode** lists = nullptr;  // +0x08 two a packet: TBlk, RBlk (in heap)
  int32_t field0c = 0;                // +0x0c
  uint8_t* packetBuffer = nullptr;    // +0x10 22000 bytes (in heap)
  PacketFile* objectFile = nullptr;   // +0x14

  // MCX.EXE 2.99.7.2601 @ 0x0068d120 ?destroy@ObjectBlockManager@@QAEXXZ (ObjectBlockManager::destroy)
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x0068d180 ?init@ObjectBlockManager@@QAEJPAD@Z (ObjectBlockManager::init)
  int32_t init(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x0068dbc0 ?update@ObjectBlockManager@@QAEJH@Z (ObjectBlockManager::update)
  int32_t update(int32_t readAll);
  // MCX.EXE 2.99.7.2601 @ 0x0068dc90 ?updateAllObjects@ObjectBlockManager@@QAEXXZ
  void updateAllObjects();
  // MCX.EXE 2.99.7.2601 @ 0x0068dd90 ?destroyAllObjects@ObjectBlockManager@@QAEXXZ
  void destroyAllObjects();

 protected:
  // MCX.EXE 2.99.7.2601 @ 0x0068d720 ?setupObjectQueue@ObjectBlockManager@@IAEJKK@Z
  int32_t setupObjectQueue(uint32_t listIndex, uint32_t packetSize);
};

// How many objects stand at each vertex of the map (at most 7), for their part ids: made by init, freed after the
// bridges (kept when the map has no .bdg).
extern char* vertexList;  // 0x007e3708
