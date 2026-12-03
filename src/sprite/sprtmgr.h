#pragma once
// The sprite manager (the original's L:\mcx\sprite\sprtmgr.cpp): the shape files' packet files and the two heaps the
// appearances' frames and data come from, with the frames let go least recently used first. docs/appearance.md.
#include <cstdint>
#include <unordered_map>

#include "sprite/heaptable.h"

class AppearanceType;
class PacketFile;
class Shape;
class UserHeap;

using PacketFileTable = HeapTable<PacketFile>;

class SpriteManager {
 public:
  UserHeap* shapeHeap = nullptr;   // +0x00 the frames (ShapeHeapSize)
  UserHeap* dataHeap = nullptr;    // +0x04 the appearances' data, the Shapes, the shape files' tables
  int32_t numShapeFiles = 0;       // +0x08 the shape file's packets + 1
  uint32_t shapeHeapSize = 0;      // +0x0c
  // +0x10 the shape file at 90 pixels ("<name>90.pak"; "<name>.pak" in the demo): [0] the file, [n] its packet n
  // opened as a packet file of its own (the frames of one appearance), opened when first asked for.
  PacketFileTable shapeFiles90;
  PacketFileTable shapeFiles;      // +0x14 the same for "<name>.pak", for a packet the 90-pixel file holds empty
  // +0x18 legs, torsos, right arms, left arms (+0x24): [0] the file, [1..24] a mech's packet as a file.
  PacketFileTable mechFiles[4];
  PacketFileTable mechFiles90[4];  // +0x28 their 90-pixel files, when use90PixelSprite
  Shape* lruHead = nullptr;        // +0x38 every Shape read, oldest first
  Shape* lruTail = nullptr;        // +0x3c
  std::unordered_map<uint32_t, Shape*> shapeBlocks;  // the port's: each live Shape by its data-heap block

  int32_t init(uint32_t shapeHeapSize, uint32_t dataHeapSize, const char* shapeFileName);
  int32_t initMechPacketFiles();
  void destroy();

  uint8_t* mallocShapeRAM(uint32_t size);
  void freeShapeRAM(void* p);
  void* mallocDataRAM(uint32_t size);
  void freeDataRAM(void* p);
  static void walkShapeHeap();
  static void walkDataHeap();
  void dumpLRU(uint32_t size);
  void dumpALL();

  Shape* getShapeData(uint32_t packet, uint32_t frame, int32_t turn, AppearanceType* owner, int32_t unused);
  Shape* getMechShapeData(uint32_t fileNum, uint32_t packet, int32_t part, int32_t turn, AppearanceType* owner,
                          int32_t use90);
  void touchMechShapeData(uint32_t fileNum, uint32_t packet, int32_t part);
  int32_t getShapeSize(uint32_t packet, uint32_t frame);
  int32_t getShapePackets(uint32_t packet);

  // The port's: a new Shape, its 0x14 bytes in the data heap (heapObjectNew), and its end.
  Shape* newShape();
  void deleteShape(Shape* shape);
  // FIX (A): a type going away (deleted, or destroyed with the list) is forgotten by every Shape still naming it,
  // the frames its table lost track of (docs/appearance.md, "Orphaned frames").
  void forgetOwner(AppearanceType* owner);
  // The port's: the live Shape in data-heap block `block` (on the LRU list), nullptr for none or 0.
  Shape* shapeAt(uint32_t block) const;
  // A type's destroy writing 0 to the owner of its table's entry `block` (0: none): the live Shape there, else the
  // original's 4 bytes at the block's +0x10 in the data heap (docs/appearance.md, "Tables naming a frame let go").
  void clearOwnerAt(uint32_t block);
  // FIX (bug): a frame let go is cleared from every type's table, not only its owner field's.
  void dropFromTables(const Shape* shape);

 private:
  PacketFile* shapeFile(uint32_t packet);
};

extern SpriteManager* spriteManager;  // 0x007d871c
extern int32_t use90PixelSprite;       // 0x007d8708 the 90-pixel files (the FIT's Use90Pixel, enough memory)
extern int32_t gRestartRender;         // 0x007d8714 the frames were all let go mid-frame: draw it again
extern int32_t dumpedRecent;           // 0x007d8718 dumpLRU or dumpALL ran since the last frame read
extern int32_t dynamicFrameTiming;     // 0x00794734 cleared when a frame is read during the frame
