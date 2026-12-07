// The effects (docs/effects.md): where the original reads or writes through address 0 or past its memory, the
// port's guards (FIX (A), docs/fixes.md). Each runs a case the original would take out of bounds; under the address
// sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "Engine/crater.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Object/debris.h"
#include "Object/gameobj.h"
#include "Object/object.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/smoke.h"
#include "Object/smokmgr.h"
#include "ai/move.h"
#include "check.h"
#include "gui/asystem.h"
#include "main.h"

namespace {

// A crater file in a folder of its own (spritePath set to it): packet i is `sizes[i]` bytes of i.
struct InTestTmp {
  std::filesystem::path saved = std::filesystem::current_path();
  InTestTmp() { std::filesystem::current_path(MCG_TEST_TMP); }
  ~InTestTmp() { std::filesystem::current_path(saved); }
};

struct CraterFile {
  UserHeap sys;
  UserHeap* savedSystem = systemHeap;
  char savedPath[80], savedCD[80];
  ScenarioMap* savedMap = GameMap;
  std::string dir;

  InTestTmp cwd;
  CraterFile(const char* name, const std::vector<int32_t>& sizes) {
    std::memcpy(savedPath, spritePath, sizeof savedPath);
    std::memcpy(savedCD, CDspritePath, sizeof savedCD);
    EXPECT(sys.init(0x100000, "effects bounds") == 0);
    systemHeap = &sys;  // the files' objects
    GameMap = nullptr;
    // (relative to the working folder: spritePath is the original's 80 bytes)
    std::filesystem::create_directories(std::string(MCG_TEST_TMP) + "/effects_bounds");
    dir = std::filesystem::relative(std::string(MCG_TEST_TMP) + "/effects_bounds").string() + "/";
    EXPECT(dir.size() < sizeof spritePath);
    std::snprintf(spritePath, sizeof spritePath, "%s", dir.c_str());
    std::snprintf(CDspritePath, sizeof CDspritePath, "%s", dir.c_str());
    auto* file = new PacketFile;
    EXPECT(file->create((dir + name + ".pak").c_str()) == 0);
    file->reserve(int32_t(sizes.size()));
    for (size_t i = 0; i < sizes.size(); i++) {
      std::vector<uint8_t> data(static_cast<size_t>(sizes[i]), static_cast<uint8_t>(i));
      EXPECT(file->writePacket(int32_t(i), data.data(), sizes[i], STORAGE_RAW) == sizes[i]);
    }
    file->close();
    delete file;
  }
  ~CraterFile() {
    std::memcpy(spritePath, savedPath, sizeof savedPath);
    std::memcpy(CDspritePath, savedCD, sizeof savedCD);
    GameMap = savedMap;
    systemHeap = savedSystem;
    sys.destroy();
  }
};

}  // namespace

// A crater file of 40 packets fills a shape heap of 0xff8 bytes: the table (room for 11) takes all 40, its last
// entries past the heap's end, into the rest of its page (kept, read back as the original's), and the last ones
// past the page (where the original's write would fault): dropped, read as 0.
TEST(effects_crater_table_past_heap) {
  std::vector<int32_t> sizes(40, 2);
  for (int32_t i = 0; i < 4; i++) sizes[size_t(i)] = 4;  // each packet and 100: 0xff8 bytes in all
  CraterFile file("bounds", sizes);
  CraterManager m;
  EXPECT(m.init(10, 0x10000, "bounds") == 0);
  EXPECT(m.numShapes == 40);
  EXPECT(m.halfShapes == 20);
  EXPECT(m.shapeHeapSize == 0xff8u);
  EXPECT(m.slack.size() == 8u);
  const int64_t table = int64_t(m.shapeTable) - int64_t(m.shapeHeap->heapAddress);
  const int64_t pageEnd = 0x1000;
  int32_t inSlack = 0, pastPage = 0;
  for (int32_t i = 0; i < 40; i++) {
    const int64_t at = table + 4 * i;
    if (at >= int64_t(m.shapeHeapSize) && at + 4 <= pageEnd) {
      // In the rest of the page: the shape it was given, read back.
      inSlack++;
      const uint8_t* shape = m.shapeAt(m.tableEntry(i));
      EXPECT(shape != nullptr);
      if (shape != nullptr) EXPECT(shape[0] == uint8_t(i));
    }
    if (at >= pageEnd) {
      pastPage++;
      EXPECT(m.tableEntry(i) == 0u);
      EXPECT(m.getCrater(i) == nullptr);
    }
  }
  EXPECT(inSlack == 2);
  EXPECT(pastPage > 0);
  m.setTableEntry(39, 0x12345678);  // past the page: dropped
  EXPECT(m.tableEntry(39) == 0u);
  m.destroy();
}

// An empty crater file: its shape heap of 0 bytes isn't committed (0xbadd0001, as the original's), and the
// manager stays as init left it, with its file open and no table or ring: nothing is read through them.
TEST(effects_crater_empty_file) {
  CraterFile file("empty", {});
  CraterManager m;
  EXPECT(m.init(10, 0x10000, "empty") == int32_t(0xbadd0001));
  EXPECT(m.numShapes == 0);
  EXPECT(m.shapeTable == 0u);
  EXPECT(m.craters == nullptr);
  EXPECT(m.tableEntry(0) == 0u);
  EXPECT(m.getCrater(-1) == nullptr);
  m.render();
  m.destroy();
}

// A table entry outside the shape heap (one written over, or never set) gives no shape; with no map a crater
// isn't added; with no ring, element list or camera nothing is drawn (the original read through the null ones).
TEST(effects_crater_stray_entry_and_no_world) {
  CraterFile file("stray", std::vector<int32_t>(4, 16));
  CraterManager m;
  EXPECT(m.init(10, 0x10000, "stray") == 0);
  EXPECT(m.getCrater(1) != nullptr);
  m.setTableEntry(1, m.shapeHeap->heapAddress + m.shapeHeap->heapSize);  // just past the heap
  EXPECT(m.getCrater(1) == nullptr);
  m.setTableEntry(1, 0xfffffff0u);
  EXPECT(m.shapeAt(m.tableEntry(1)) == nullptr);
  vector_3d at{0, 0, 0};
  EXPECT(m.addCrater(0, at, 0) == 0);  // no map
  m.render();                          // no element list
  EXPECT(m.update() == 1);
  m.destroy();
  CraterManager none;  // init never run: no file, heap or ring
  EXPECT(none.getCrater(2) == nullptr);
  EXPECT(none.addCrater(0, at, 0) == 0);
  none.render();
}

// A smoke manager whose init failed before its puffs' heap: no puffs to give, as from a full heap.
TEST(effects_smoke_manager_without_heap) {
  SmokeManager m;
  m.spheresLeft = 100;
  int32_t count = 10;
  EXPECT(m.getSpheres(count) == nullptr);
  EXPECT(m.spheresLeft == 90);
  m.freeSpheres(nullptr, 10);
  EXPECT(m.spheresLeft == 90);
}

// With no smoke manager (a world with no mission's), a smoke gets no puffs and gives none back; a debris piece
// whose init failed has no appearance to color. The original called through the null ones.
TEST(effects_smoke_and_debris_without_their_parts) {
  UserHeap cache, smokes;
  UserHeap* savedCache = objectCache;
  SmokeManager* savedManager = smokeManager;
  EXPECT(cache.init(0x10000, "effects objects") == 0);
  EXPECT(smokes.init(0x10000, "effects smokes") == 0);
  objectCache = &cache;
  SmokeManager manager;  // its objects' heap only: the smoke's block
  manager.objectHeap = &smokes;
  smokeManager = &manager;
  auto* smoke = new (0xb4u) Smoke;
  EXPECT(smoke != nullptr);
  smokeManager = nullptr;
  SmokeSphere puffs[5] = {};
  smoke->spheres = puffs;
  smoke->numSpheres = 5;
  smoke->destroy();  // no manager to give them back to
  EXPECT(smoke->spheres == nullptr);
  smokeManager = &manager;
  delete smoke;
  manager.objectHeap = nullptr;
  auto* debris = new (0xd0u) Debris;
  EXPECT(debris->appearance == nullptr);
  debris->setPaintScheme(3);
  delete debris;
  smokeManager = savedManager;
  objectCache = savedCache;
  cache.destroy();
  smokes.destroy();
}

// With no type manager (only in tests: startObjects makes it before any object), createObject makes nothing, so a
// destroyed object leaves no explosion or wreck, and its type's handleDestruction no explosion. The original reads
// through the null manager.
TEST(effects_explosion_and_wreck_without_type_manager) {
  ObjectTypeManager* savedTypes = objectTypeManager;
  ObjectQueue* savedList = objectList;
  objectTypeManager = nullptr;
  ObjectQueue queue;
  ObjectQueueNode first(DEFAULT_LIST_ID);
  queue.addList(&first);
  objectList = &queue;
  EXPECT(createObject(5) == nullptr);
  EXPECT(createObject(-1) == nullptr);
  ObjectType type;
  type.explosionObject = 5;
  type.destroyedObject = 3;
  BigGameObject object;
  object.objectType = &type;
  EXPECT(object.kill() == int32_t(0xbeaddead));
  EXPECT(type.handleDestruction(&object, nullptr) == 1);
  EXPECT(first.head == nullptr);
  object.objectType = nullptr;
  objectList = savedList;
  objectTypeManager = savedTypes;
}
