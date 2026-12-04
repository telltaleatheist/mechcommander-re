// The original's L:\mcx\Engine\crater.cpp: the craters and footprints. docs/effects.md, "Craters".
#include "Engine/crater.h"

#include <cstring>

#include "Camera/camera.h"
#include "Engine/ceglist.h"
#include "Engine/celement.h"
#include "Engine/bitflag.h"
#include "Engine/elements.h"
#include "Lib/Cident.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Object/team.h"
#include "Terrain/terrain.h"
#include "Vfx/canvas.h"
#include "Vfx/vfx.h"
#include "ai/move.h"
#include "gui/asystem.h"
#include "sprite/sprtmgr.h"

CraterManager* craterManager = nullptr;  // 0x007f09b4

uint8_t* CraterManager::tableByte(int64_t offset) {
  if (shapeHeap == nullptr || shapeHeap->heap == nullptr || offset < 0) return nullptr;
  if (offset < int64_t(shapeHeap->totalSize)) return shapeHeap->heap + offset;
  // FIX (A): past the heap, the rest of its last page (the original's committed memory, which it wrote and read back
  // as its own) is kept here; past that the original's write would fault: dropped, and read as 0.
  if (offset - int64_t(shapeHeap->totalSize) < int64_t(slack.size())) return &slack[size_t(offset - shapeHeap->totalSize)];
  return nullptr;
}

uint32_t CraterManager::tableEntry(int32_t index) {
  if (shapeHeap == nullptr || shapeTable == 0) return 0;
  const int64_t offset = int64_t(shapeTable - shapeHeap->heapAddress) + int64_t(index) * 4;
  uint32_t address = 0;
  for (int32_t k = 0; k < 4; k++) {
    if (const uint8_t* b = tableByte(offset + k)) address |= uint32_t(*b) << (8 * k);
  }
  return address;
}

void CraterManager::setTableEntry(int32_t index, uint32_t address) {
  if (shapeHeap == nullptr || shapeTable == 0) return;
  const int64_t offset = int64_t(shapeTable - shapeHeap->heapAddress) + int64_t(index) * 4;
  for (int32_t k = 0; k < 4; k++) {
    if (uint8_t* b = tableByte(offset + k)) *b = uint8_t(address >> (8 * k));
  }
}

uint8_t* CraterManager::shapeAt(uint32_t address) {
  // FIX (A): an address outside the heap (an entry the original never set, or one written over) draws nothing.
  if (shapeHeap == nullptr || address == 0 || address < shapeHeap->heapAddress ||
      address - shapeHeap->heapAddress >= shapeHeap->heapSize) {
    return nullptr;
  }
  return shapeHeap->at(address);
}

// MCX.EXE 2.99.7.2601 @ 0x006b4000 ?init@CraterManager@@QAEJJKPAD@Z (CraterManager::init)
// count craters' room (0x1c bytes each, filled with 0xff: every type -1), and the crater file (data\sprites\, then
// the CD's) read whole into a heap of its own: each packet's size and 100. shapeSize (the mission's
// CraterShapeSize) is never used. The shapes' table, the heap's first block (at its top), has room for 11 but takes
// every packet: the game's feet.pak has 22, so the last 11 go on past it, over the heap's end marker and past the
// heap's end into the rest of its page (docs/effects.md, "Craters").
int32_t CraterManager::init(int32_t count, uint32_t, const char* fileName) {
  const uint32_t heapSize = uint32_t(count) * 0x1cu;
  craterHeap = nullptr;
  shapeHeap = nullptr;
  shapeHeapSize = 0;
  nextCrater = 0;
  craters = nullptr;
  numShapes = 0;
  halfShapes = 0;
  shapeTable = 0;
  craterFile = nullptr;
  numCraters = count;
  craterHeapSize = heapSize;
  craterHeap = new HeapManager;
  if (craterHeap == nullptr) return int32_t(0xcadf0001);
  int32_t result = craterHeap->createHeap(heapSize);
  if (result != 0) return result;
  if ((result = craterHeap->commitHeap(heapSize)) != 0) return result;
  FullPathFileName name;
  name.init(spritePath, fileName, ".pak");
  craterFile = new PacketFile;
  if (craterFile == nullptr) return int32_t(0xcadf0003);
  if (craterFile->open(name.fullName, READ, 50) != 0) {
    FullPathFileName cdName;
    cdName.init(CDspritePath, fileName, ".pak");
    if ((result = craterFile->open(cdName.fullName, READ, 50)) != 0) return result;
  }
  const int32_t packets = craterFile->getNumPackets();
  numShapes = packets;
  halfShapes = packets >> 1;
  shapeHeapSize = 0;
  for (int32_t i = 0; i < packets; i++) {
    craterFile->seekPacket(i);
    shapeHeapSize += uint32_t(craterFile->getPacketSize()) + 100u;
  }
  shapeHeap = new UserHeap;
  if (shapeHeap == nullptr) return int32_t(0xcadf0001);
  if ((result = shapeHeap->init(shapeHeapSize, nullptr)) != 0) return result;
  slack.assign(((shapeHeapSize + 0xfffu) & ~0xfffu) - shapeHeapSize, 0);
  void* table = shapeHeap->malloc(0x2c);
  // FIX (A): no room for the table (a heap too small for it, which no crater file makes: each packet gives 100
  // bytes, and an empty file's heap of 0 isn't committed): the original wrote through address 0.
  if (table != nullptr) {
    shapeTable = shapeHeap->addressOf(table);
    std::memset(table, 0, 0x2c);
  }
  for (int32_t i = 0; i < numShapes; i++) {
    if (craterFile->seekPacket(i) != 0) continue;
    const uint32_t size = uint32_t(craterFile->getPacketSize());
    auto* shape = static_cast<uint8_t*>(shapeHeap->malloc(size));
    setTableEntry(i, shape != nullptr ? shapeHeap->addressOf(shape) : 0);
    if (shape != nullptr) {
      craterFile->readPacket(i, shape);
      sprites::registerTable(shape, size);  // FIX (A): its frames read inside its data (docs/sprites.md)
    }
  }
  craterFile->close();
  craters = reinterpret_cast<CraterData*>(craterHeap->getHeapPtr());
  std::memset(craterHeap->getHeapPtr(), 0xff, craterHeapSize);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006b4280 ?destroy@CraterManager@@QAEXXZ (CraterManager::destroy)
// The file, both heaps; the shapes' table and counts are left as they were.
void CraterManager::destroy() {
  if (craterFile != nullptr) {
    craterFile->close();
    delete craterFile;
  }
  craterFile = nullptr;
  if (shapeHeap != nullptr && shapeHeap->heap != nullptr) {
    sprites::forgetTablesIn(shapeHeap->heap, shapeHeap->totalSize);
  }
  delete shapeHeap;
  shapeHeap = nullptr;
  slack.clear();
  delete craterHeap;
  craterHeap = nullptr;
  shapeHeapSize = 0;
  craterHeapSize = 0;
  craters = nullptr;
  nextCrater = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006b42f0 ?getCrater@CraterManager@@IAEPAEJ@Z (CraterManager::getCrater)
// Shape index, read from the crater file when it isn't in the heap yet (never called: init reads them all, and
// closes the file).
uint8_t* CraterManager::getCrater(int32_t index) {
  if (index == -1) return nullptr;
  // FIX (A): no crater file (the original's seekPacket ran on the null one).
  if (tableEntry(index) == 0 && craterFile != nullptr && craterFile->seekPacket(index) == 0) {
    const uint32_t size = uint32_t(craterFile->getPacketSize());
    auto* shape = static_cast<uint8_t*>(shapeHeap->malloc(size));
    setTableEntry(index, shape != nullptr ? shapeHeap->addressOf(shape) : 0);
    if (shape != nullptr) {
      dynamicFrameTiming = 0;
      craterFile->readPacket(index, shape);
      sprites::registerTable(shape, size);  // FIX (A), as init's
    }
  }
  return shapeAt(tableEntry(index));
}

// MCX.EXE 2.99.7.2601 @ 0x006b4360 ?addCrater@CraterManager@@QAEJJAAVvector_3d@@J@Z (CraterManager::addCrater)
// A crater of type at position (frame its frame), taking the ring's next record, when its tile is on the map, its
// terrain type below 0x2b, its overlay not 0x3e, a corner of its tile seen by the home side, and its tile's picture
// neither 0xd64 nor 0xd65 (water's). Always 0.
int32_t CraterManager::addCrater(int32_t type, vector_3d& position, int32_t frame) {
  // FIX (A): no map (the original's worldToMapTilePos ran on the null one).
  if (GameMap == nullptr) return 0;
  int32_t row, col;
  GameMap->worldToMapTilePos(position, row, col);
  if (row <= -1 || row >= GameMap->height || col <= -1 || col >= GameMap->width) return 0;
  int32_t cellRow, cellCol;
  GameMap->worldToMapPos(position, row, col, cellRow, cellCol);
  const MapTile& tile = GameMap->map[GameMap->width * row + col];
  const uint32_t terrain = tile.word0 & 0x7f;
  const uint32_t overlay = tile.word1 & 0x7f;
  // FIX (A): no home team or seen map (the original read through the null ones): nothing seen.
  ByteFlag* seen = nullptr;
  if (homeTeam != nullptr) seen = homeTeam->alignment != -1 ? Terrain::terrainVisibleBits : Terrain::ClanVisibleBits;
  int32_t visible = 0;
  if (seen != nullptr) {
    if (seen->getFlag(uint32_t(row), uint32_t(col)) != 0) visible = 1;
    if (seen->getFlag(uint32_t(row + 1), uint32_t(col)) != 0) visible = 1;
    if (seen->getFlag(uint32_t(row + 1), uint32_t(col + 1)) != 0) visible = 1;
    if (seen->getFlag(uint32_t(row), uint32_t(col + 1)) != 0) visible = 1;
  }
  if (terrain >= 0x2b || overlay == 0x3e || visible == 0) return 0;
  // FIX (A): no terrain (the original's getTile ran on the null one): its picture isn't checked.
  if (land != nullptr && Terrain::verticesBlockSide != 0) {
    const int32_t side = Terrain::verticesBlockSide;
    const int32_t picture = land->getTile((row / side) * Terrain::blocksMapSide + col / side,
                                          (row % side) * side + col % side);
    if (picture == 0xd64 || picture == 0xd65) return 0;
  }
  // FIX (A): no ring (init failed first).
  if (craters == nullptr) return 0;
  CraterData& crater = craters[nextCrater];
  crater.type = type;
  crater.position = position;
  crater.frame = frame;
  if (++nextCrater == numCraters) nextCrater = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006b4580 ?render@CraterManager@@QAEXXZ (CraterManager::render)
// Each crater whose spot falls inside globalPane (on the view's camera, eye), drawn at full size in a group under
// everything else.
void CraterManager::render() {
  // FIX (A): no element list, pane, ring or camera (the original read through the null ones).
  if (ElementList == nullptr || globalPane == nullptr || craters == nullptr) return;
  ElementList->openGroup(30000000, 0);
  const int32_t width = globalPane->x1 - globalPane->x0;
  const int32_t height = globalPane->y1 - globalPane->y0;
  for (int32_t i = 0; i < numCraters; i++) {
    const CraterData& crater = craters[i];
    if (crater.type == -1) continue;
    if (eye == nullptr) return;
    // FIX (A): with no terrain the original used two uninitialized stack vectors; 0 here.
    vector_3d at = crater.position;
    vector_2d at100{}, at50{};
    if (land != nullptr) land->projectTerrain(at, at100, at50);
    int32_t shape = crater.type;
    float x, y;
    if (eye->cameraScale == 1) {
      shape += halfShapes;
      x = float(double(at50.x) - eye->screen50.x + eye->halfWidth);
      y = float(double(at50.y) - eye->screen50.y + eye->halfHeight);
    } else {
      x = float(double(at100.x) - eye->screen100.x + eye->halfWidth);
      y = float(double(at100.y) - eye->screen100.y + eye->halfHeight);
    }
    if (!(x > 0) || !(y > 0) || !(double(width) > x) || !(double(height) > y)) continue;
    auto* element = new VFXElement(shapeAt(tableEntry(shape)), x, y, crater.frame, 0, nullptr, 1, 0);
    ElementList->add(element);
  }
}
