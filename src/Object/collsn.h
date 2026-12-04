#pragma once
// object\collsn: the collision system (the original's L:\mcx\Object\Collsn.cpp). Each frame it sorts the world's
// objects into a grid of squares and tells each pair that share or touch a square whether they meet; the alert
// list beside it is written and never read. docs/collision.md.
//
// The classes keep the original's fields at their original offsets in their comments. CollisionSystem is made in
// systemHeap, CollisionGrid in the system's own collisionHeap (heapObjectNew, docs/heaps.md); the tables the
// original filled with pointers (the grid's squares and nodes, the records) are the port's own arrays beside blocks
// of the original's size in their heaps, whose words the port writes as the original's (FIX (A)).
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"

class FitIniFile;
class GameObject;
class UserHeap;

// The parts of the world collision reaches that later stories port: hooks until then.
struct CollisionHooks {
  // Mover::getStopInfo (0x0065b810, a mover's vtable +0x208): its two numbers. The original's is empty, so the
  // alert check compares against two stack floats nothing set; unset, the port's stay 0 (docs/collision.md).
  void (*getStopInfo)(GameObject* mover, float& stopTime, float& stopDistance) = nullptr;
};
extern CollisionHooks collisionHooks;

// An alert: two units on their way into each other (0x10 bytes).
struct CollisionAlertRecord {
  GameObject* object1 = nullptr;  // +0x00
  GameObject* object2 = nullptr;  // +0x04
  float distance = 0;             // +0x08 their predicted distance apart, squared, across the ground
  float time = 0;                 // +0x0c the seconds until then
};

// The alerts (0x0c bytes, the C library's): nothing reads them (findAlert is never called).
class GlobalCollisionAlert {
 public:
  CollisionAlertRecord* alerts = nullptr;  // +0x00 maxAlerts of them (systemHeap)
  uint32_t maxAlerts = 0;                  // +0x04
  uint32_t numAlerts = 0;                  // +0x08 (the original's constructor leaves it; init sets it)

  // MCX.EXE 2.99.7.2601 @ 0x00656ad0 ?init@GlobalCollisionAlert@@QAEJK@Z (GlobalCollisionAlert::init)
  int32_t init(uint32_t maxCollisionAlerts);
  // MCX.EXE 2.99.7.2601 @ 0x00656b10 ?destroy@GlobalCollisionAlert@@QAEXXZ (GlobalCollisionAlert::destroy)
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x00656b30 ?addRecord@GlobalCollisionAlert@@QAEJPAVGameObject@@0MM@Z (GlobalCollisionAlert::addRecord)
  int32_t addRecord(GameObject* object1, GameObject* object2, float distance, float time);
  // MCX.EXE 2.99.7.2601 @ 0x00656b90 ?findAlert@GlobalCollisionAlert@@QAEPAUCollisionAlertRecord@@PAVGameObject@@PAU2@@Z (GlobalCollisionAlert::findAlert)
  CollisionAlertRecord* findAlert(GameObject* object, CollisionAlertRecord* startRecord = nullptr);
  // MCX.EXE 2.99.7.2601 @ 0x00656c00 ?purgeRecords@GlobalCollisionAlert@@QAEXXZ (GlobalCollisionAlert::purgeRecords)
  void purgeRecords();
};

// An object in a square of the grid, or in the list of those too big for one (8 bytes).
struct CollisionGridNode {
  GameObject* object = nullptr;     // +0x00
  CollisionGridNode* next = nullptr;  // +0x04
};

// The grid (0x48 bytes, collisionHeap): xSize by ySize squares, gridRadius world units on a side, centered on the
// world's 0,0 (half a square more each way: gridXOffset). gridOrigin is kept, never read.
class CollisionGrid {
 public:
  uint32_t xSize = 0;                     // +0x00 squares across
  uint32_t ySize = 0;                     // +0x04 squares down (xGridSize too: the original never reads yGridSize)
  uint32_t gridRadius = 0;                // +0x08 a square's side, in world units
  uint32_t maxObjects = 0;                // +0x0c nodes
  CollisionGridNode* giantObjects = nullptr;  // +0x10 the objects wider than a square
  CollisionGridNode** grid = nullptr;     // +0x14 each square's first node (collisionHeap, 4 bytes a square)
  CollisionGridNode* nodes = nullptr;     // +0x18 (collisionHeap, 8 bytes a node)
  uint32_t nextAvailableNode = 0;         // +0x1c
  vector_3d gridOrigin{};                 // +0x20 kept, never read
  int32_t gridIsGo = 0;                   // +0x2c its tables made
  uint32_t gridSize = 0;                  // +0x30 the squares' bytes
  uint32_t nodeSize = 0;                  // +0x34 the nodes' bytes
  float gridXOffset = 0;                  // +0x38 added to x and y to count from the grid's corner
  float gridYOffset = 0;                  // +0x3c
  float gridXCheck = 0;                   // +0x40 the grid's width and height
  float gridYCheck = 0;                   // +0x44

  // MCX.EXE 2.99.7.2601 @ 0x00656c30 ??2CollisionGrid@@SAPAXI@Z (CollisionGrid::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00656c60 ??3CollisionGrid@@SAXPAX@Z (CollisionGrid::operator delete)
  static void operator delete(void* p) noexcept;

  // MCX.EXE 2.99.7.2601 @ 0x00656c80 ?init@CollisionGrid@@QAEJAAVvector_3d@@@Z (CollisionGrid::init)
  int32_t init(vector_3d& newOrigin);
  // MCX.EXE 2.99.7.2601 @ 0x00656dd0 ?destroy@CollisionGrid@@QAEXXZ (CollisionGrid::destroy)
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x00656e30 ?add@CollisionGrid@@QAEJKPAVGameObject@@@Z (CollisionGrid::add)
  int32_t add(uint32_t gridIndex, GameObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x00656e90 ?add@CollisionGrid@@QAEJPAVGameObject@@@Z (CollisionGrid::add)
  int32_t add(GameObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x00656fc0 ?createGrid@CollisionGrid@@QAEXXZ (CollisionGrid::createGrid)
  void createGrid();
  // MCX.EXE 2.99.7.2601 @ 0x006570f0 ?checkGrid@CollisionGrid@@QAEXPAVGameObject@@PAUCollisionGridNode@@@Z (CollisionGrid::checkGrid)
  void checkGrid(GameObject* object, CollisionGridNode* area);

  // The port's: the node's and square's words in collisionHeap, as the original's.
  void storeNode(uint32_t index);
  void storeSquare(uint32_t index);
};

// A collision waiting to be handled (0x10 bytes). Nothing ever adds one: the pending list stays empty.
struct CollisionRecord {
  GameObject* object1 = nullptr;    // +0x00
  GameObject* object2 = nullptr;    // +0x04
  float time = 0;                   // +0x08
  CollisionRecord* next = nullptr;  // +0x0c
};

// The system (0x24 bytes, systemHeap; Scenario::init makes it and clears +0x00 and +0x0c).
class CollisionSystem {
 public:
  CollisionGrid* collisionGrid = nullptr;     // +0x00
  CollisionRecord* collisionList = nullptr;   // +0x04 maxCollisions records (collisionHeap), never used
  int32_t field08 = 0;                        // +0x08 init sets 0
  CollisionRecord* mainList = nullptr;        // +0x0c processCollisions walks it; never set
  int32_t field10 = 0;                        // +0x10 checkObjects sets 0
  int32_t field14 = 0;                        // +0x14 init sets 0
  int32_t field18 = 0;                        // +0x18
  uint32_t maxPending = 0;                    // +0x1c read from MaxPending, never used
  int32_t field20 = 0;                        // +0x20

  static UserHeap* collisionHeap;   // 0x007dd060 0xffff bytes, whatever CollisionHeapSize says
  static uint32_t xGridSize;        // 0x007dd064
  static uint32_t yGridSize;        // 0x007dd068 read, never used
  static uint32_t gridRadius;       // 0x007dd06c
  static uint32_t maxObjects;       // 0x007dd070 0x4b0, whatever MaxObjects says
  static uint32_t maxCollisions;    // 0x007dd074
  static uint32_t numCollisions;    // 0x007dd078 checkObjects sets 0; nothing counts
  static float alertTime;           // 0x007dd07c read, never used
  static float warningDist;         // 0x007dd080 the alerts' range, squared

  // MCX.EXE 2.99.7.2601 @ 0x00657190 ??2CollisionSystem@@SAPAXI@Z (CollisionSystem::operator new)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006571c0 ??3CollisionSystem@@SAXPAX@Z (CollisionSystem::operator delete)
  static void operator delete(void* p) noexcept;

  // MCX.EXE 2.99.7.2601 @ 0x006571e0 ?init@CollisionSystem@@QAEJPAVFitIniFile@@@Z (CollisionSystem::init)
  int32_t init(FitIniFile* scenarioFile);
  // MCX.EXE 2.99.7.2601 @ 0x00657430 ?checkObjects@CollisionSystem@@QAEXXZ (CollisionSystem::checkObjects)
  void checkObjects();
  // MCX.EXE 2.99.7.2601 @ 0x00657530 ?checkAlarums@CollisionSystem@@QAEXXZ (CollisionSystem::checkAlarums)
  void checkAlarums();
  // MCX.EXE 2.99.7.2601 @ 0x00657680 ?detectCollision@CollisionSystem@@QAEXPAVGameObject@@0@Z (CollisionSystem::detectCollision)
  void detectCollision(GameObject* obj1, GameObject* obj2);
  // MCX.EXE 2.99.7.2601 @ 0x006577e0 ?detectStaticCollision@CollisionSystem@@QAEXPAVGameObject@@0@Z (CollisionSystem::detectStaticCollision)
  // (static here, as with checkExtents: the original's reads nothing of its system, so a strike's or explosion's
  // landing checks its pairs with collisionSystem 0 too)
  static void detectStaticCollision(GameObject* obj1, GameObject* obj2);
  // MCX.EXE 2.99.7.2601 @ 0x00657910 ?checkCollisionAlerts@CollisionSystem@@QAEMPAVGameObject@@0H@Z (CollisionSystem::checkCollisionAlerts)
  float checkCollisionAlerts(GameObject* obj1, GameObject* obj2, int32_t addAlert);
  // MCX.EXE 2.99.7.2601 @ 0x00657d50 ?checkExtents@CollisionSystem@@QAEXPAVGameObject@@0M@Z (CollisionSystem::checkExtents)
  static void checkExtents(GameObject* obj1, GameObject* obj2, float time);
  // MCX.EXE 2.99.7.2601 @ 0x00657e00 ?processCollisions@CollisionSystem@@QAEXXZ (CollisionSystem::processCollisions)
  void processCollisions();
  // MCX.EXE 2.99.7.2601 @ 0x00657f10 ?removeCollisions@CollisionSystem@@QAEXPAVGameObject@@PAUCollisionRecord@@@Z (CollisionSystem::removeCollisions)
  void removeCollisions(GameObject* object, CollisionRecord* record);
  // MCX.EXE 2.99.7.2601 @ 0x00657f40 ?findNextPending@CollisionSystem@@IAEPAUCollisionRecord@@XZ (CollisionSystem::findNextPending)
  CollisionRecord* findNextPending();
  // MCX.EXE 2.99.7.2601 @ 0x00657f50 ?addPendingCollision@CollisionSystem@@QAEJPAVGameObject@@0M@Z (CollisionSystem::addPendingCollision)
  int32_t addPendingCollision(GameObject* obj1, GameObject* obj2, float time);
  // MCX.EXE 2.99.7.2601 @ 0x00657f60 ?timeToImpact@CollisionSystem@@QAEMPAVGameObject@@0@Z (CollisionSystem::timeToImpact)
  float timeToImpact(GameObject* obj1, GameObject* obj2);
  // MCX.EXE 2.99.7.2601 @ 0x00658290 ?destroy@CollisionSystem@@QAEXXZ (CollisionSystem::destroy)
  void destroy();

  // The port's: a record's words in collisionHeap, as the original's (one of collisionList's).
  void storeRecord(const CollisionRecord* record);
};

extern CollisionSystem* collisionSystem;            // 0x007dd05c
extern GlobalCollisionAlert* globalCollisionAlert;  // 0x007dd084

// The error codes.
constexpr int32_t COLLISION_NO_GRID_RAM = -0x33110000;       // 0xccef0000 the squares
constexpr int32_t COLLISION_NO_NODE_RAM = -0x3310ffff;       // 0xccef0001 the nodes
constexpr int32_t COLLISION_OUT_OF_NODES = -0x3310fffe;      // 0xccef0002
constexpr int32_t COLLISION_OFF_GRID = -0x3310fffd;          // 0xccef0003 a square past the grid
constexpr int32_t COLLISION_NO_HEAP = -0x3310fffa;           // 0xccef0006
constexpr int32_t COLLISION_NO_RECORD_RAM = -0x3310fff9;     // 0xccef0007
constexpr int32_t COLLISION_NO_GRID = -0x3310fff7;           // 0xccef0009
constexpr int32_t COLLISION_NO_ALERT_RAM = -0x3310fff6;      // 0xccef000a
constexpr int32_t COLLISION_ALERTS_FULL = -0x3310fff5;       // 0xccef000b
