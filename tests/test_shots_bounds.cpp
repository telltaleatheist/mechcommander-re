// The shots weapons fire (docs/shots.md): where the original reads or writes through address 0 or past its memory,
// the port's guards (FIX (A), docs/fixes.md). Each runs a case the original would take out of bounds; under the
// address sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Engine/ceglist.h"
#include "Engine/celement.h"
#include "Engine/cepoly.h"
#include "Engine/crater.h"
#include "Engine/elements.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Object/artlry.h"
#include "Object/bullet.h"
#include "Object/laser.h"
#include "Object/objque.h"
#include "Object/objstandin.h"
#include "Object/objtype.h"
#include "Object/prjlase.h"
#include "Object/smokmgr.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "ai/move.h"
#include "Vfx/canvas.h"
#include "check.h"
#include "gui/asystem.h"
#include "sprite/armactor.h"
#include "sprite/sprtmgr.h"
#include "sprite/vfxshape.h"

namespace {

// Something to shoot at, counting the hits.
struct Target : BigGameObject {
  int32_t hits = 0;
  int32_t handleWeaponHit(_WeaponShotInfo*, int32_t) override { return ++hits, 0; }
};

// The hit and miss effect type (7): bullets, each kept to let go at the end.
struct EffectType : BulletType {
  std::vector<GameObject*> made;
  GameObject* createInstance() override {
    GameObject* o = BulletType::createInstance();
    if (o != nullptr) made.push_back(o);
    return o;
  }
};

constexpr int32_t kEffect = 7;
constexpr int32_t kSide = 40;  // the map's vertices a side

// A world with no mission: no sound system, crater manager, map, object list, camera, draw list or terrain. Only
// an objects' heap, a systems' heap and a type manager holding the effect type (nothing read from a file).
struct Bare {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  SoundSystem* savedSound = soundSystem;
  CraterManager* savedCraters = craterManager;
  ScenarioMap* savedMap = GameMap;
  ObjectQueue* savedList = objectList;
  Camera* savedEye = eye;
  ElementBuffer* savedElements = ElementList;
  Terrain* savedLand = land;
  ObjectTypeManager* savedManager = objectTypeManager;
  PacketFile* savedObjectFile = ObjectTypeManager::objectFile;
  UserHeap* savedTypeCache = ObjectTypeManager::objectTypeCache;
  SmokeManager* savedSmokes = smokeManager;
  uint8_t *savedBuffer = laserEffectBuffer, *savedPane = laserPane, *savedWindow = laserWindow;
  float savedFrame = shell.frameLength;
  int32_t savedMine = MineExplosion;
  float savedOne = Terrain::OneOvermetersPerVertex, savedVertices = VerticesMapSideDivTwo;
  float savedMeters = MetersMapSideDivTwo;
  EffectType effect;
  ObjectTypeManager* manager = nullptr;
  // The map, when a test sets it: kSide x kSide vertices of 128 m, nothing on them.
  ScenarioMap map;
  std::vector<MapTile> tiles = std::vector<MapTile>(kSide * kSide, MapTile{0, 0});

  Bare() {
    EXPECT(cache.init(0x40000, "shots objects") == 0);
    EXPECT(sys.init(0x40000, "shots system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    soundSystem = nullptr, craterManager = nullptr, GameMap = nullptr, objectList = nullptr;
    eye = nullptr, ElementList = nullptr, land = nullptr, smokeManager = nullptr;
    ObjectTypeManager::objectFile = nullptr, ObjectTypeManager::objectTypeCache = nullptr;
    laserEffectBuffer = laserPane = laserWindow = nullptr;
    shell.frameLength = 0.05f;
    MineExplosion = -1;
    effect.objTypeNum = kEffect;
    effect.lightObjectId = uint32_t(-1);
    effect.keepMe = 1;  // (on the stack: never let go)
    manager = new ObjectTypeManager;
    manager->add(&effect);
    objectTypeManager = manager;
    map.map = tiles.data(), map.height = kSide, map.width = kSide;
    Terrain::OneOvermetersPerVertex = 1.0f / 128.0f;
    VerticesMapSideDivTwo = float(kSide / 2);
    MetersMapSideDivTwo = float(kSide / 2) * 128.0f;
  }
  ~Bare() {
    for (GameObject* o : effect.made) delete o;
    objectCache = nullptr;  // (the manager's destroy deletes it)
    delete manager;
    map.map = nullptr;
    objectCache = savedCache, systemHeap = savedSystem, soundSystem = savedSound, craterManager = savedCraters;
    GameMap = savedMap, objectList = savedList, eye = savedEye, ElementList = savedElements, land = savedLand;
    objectTypeManager = savedManager, ObjectTypeManager::objectFile = savedObjectFile;
    ObjectTypeManager::objectTypeCache = savedTypeCache, smokeManager = savedSmokes;
    laserEffectBuffer = savedBuffer, laserPane = savedPane, laserWindow = savedWindow;
    shell.frameLength = savedFrame;
    MineExplosion = savedMine;
    Terrain::OneOvermetersPerVertex = savedOne, VerticesMapSideDivTwo = savedVertices;
    MetersMapSideDivTwo = savedMeters;
    cache.destroy();
    sys.destroy();
  }
  MapTile& tileAt(int32_t row, int32_t col) { return tiles[size_t(row * kSide + col)]; }
};

// A camera and a draw list, for the renders.
struct Screen {
  Camera camera;
  ElementBuffer list;
  Screen() {
    EXPECT(ElementPool::init(0x10000) == 0);
    EXPECT(list.init(64, 0, 8) == 0);
    camera.halfWidth = 320, camera.halfHeight = 240, camera.projSin = 0.5f, camera.projCos = 0.866f;
    camera.id = 1;
    eye = &camera;
    ElementList = &list;
  }
  ~Screen() {
    eye = nullptr;
    ElementList = nullptr;
    list.free();
    ElementPool::free();
  }
};

void put32(std::vector<uint8_t>& v, size_t at, uint32_t x) {
  if (v.size() < at + 4) v.resize(at + 4);
  std::memcpy(v.data() + at, &x, 4);
}

// A PPC's shape file: one shape, one row at `row` of `pixels` (up to 254) of color 7 from x 0.
std::vector<uint8_t> boltShape(int32_t row, uint32_t pixels = 254) {
  std::vector<uint8_t> v = {'1', '.', '1', '0'};
  put32(v, 4, 1);
  put32(v, 8, 16);
  put32(v, 12, 0);
  put32(v, 16, 0), put32(v, 20, 0);
  put32(v, 24, 0), put32(v, 28, uint32_t(row)), put32(v, 32, pixels - 1), put32(v, 36, uint32_t(row));
  for (uint32_t left = pixels; left != 0;) {
    const uint32_t n = left > 127 ? 127 : left;
    v.push_back(uint8_t(n << 1)), v.push_back(7);
    left -= n;
  }
  v.push_back(0);
  return v;
}

int32_t updateUntilDone(GameObject* o) {
  int32_t n = 0;
  while (n < 50 && o->update() != 0) ++n;
  return n + 1;
}

}  // namespace

// A bullet fired by nothing at nothing, in a world with no sound system, list, map or craters: it flies to 0, 0, 0
// and arrives, its miss effect made and kept off any list; drawn in front. With a smoke type that makes no Smoke too.
TEST(shots_bullet_bare_world) {
  Bare world;
  BulletType type;
  type.soundEffectId = 5, type.hitEffect = uint32_t(-1), type.missEffect = kEffect, type.velocity = 50;
  for (bool smoking : {false, true}) {
    auto* b = new (0x124u) Bullet;
    b->objectType = &type;
    if (smoking) b->smoke = new (0x84u) Target;
    EXPECT(updateUntilDone(b) == 2);
    EXPECT(b->depth == -150);
    EXPECT(world.effect.made.size() == (smoking ? 2u : 1u));
    delete b;
  }
}

// A bullet landing on the ground: no crater manager, then no map, then a spot off the map; on the map a mine there
// goes off (its tile marked).
TEST(shots_bullet_ground_hits) {
  Bare world;
  BulletType type;
  type.hitEffect = uint32_t(-1), type.missEffect = kEffect, type.velocity = 50;
  world.tileAt(kSide / 2, kSide / 2).word1 = 0x1000;  // under 0, 0
  for (int32_t k = 0; k < 3; ++k) {
    GameMap = k == 0 ? nullptr : &world.map;
    auto* b = new (0x124u) Bullet;
    b->objectType = &type;
    b->connect(nullptr, k == 2 ? vector_3d{1.0e6f, -1.0e6f, 0} : vector_3d{1, -1, 0}, 0);
    EXPECT(updateUntilDone(b) <= 3);
    delete b;
    EXPECT(world.tileAt(kSide / 2, kSide / 2).word1 == (k == 0 ? 0x1000u : 0x7800u));
  }
  EXPECT(world.effect.made.size() == 3u);
}

// A bullet told to hit with more than its 5 shots hits with the 5.
TEST(shots_bullet_more_than_five_shots) {
  Bare world;
  BulletType type;
  type.velocity = 50;
  auto* target = new (0x84u) Target;
  auto* b = new (0x124u) Bullet;
  b->objectType = &type;
  b->target = target;
  b->numShots = 1000;
  EXPECT(updateUntilDone(b) == 2);
  EXPECT(target->hits == 5);
  delete b;
  delete target;
}

// A PPC with no sound system, fired at the ground in a world with no list or craters, and drawn with no camera or
// draw list: its miss effect made, nothing drawn.
TEST(shots_laser_bare_world) {
  Bare world;
  std::vector<uint8_t> shape = boltShape(5);
  LaserType type;
  type.effectShape = shape.data(), type.numPPCFrames = 3, type.hitPPC = 1, type.lengthPPC = 0.01f;
  type.hitEffect = uint32_t(-1), type.missEffect = kEffect, type.rPPC = 20, type.bPPC = 20;
  auto* shooter = new (0x84u) Target;
  auto* laser = new (0xd4u) Laser;
  laser->objectType = &type;
  laser->owner.object = shooter;  // (no watcher list: set by hand, cleared before the delete)
  laser->setTargetPosition({100, 0, 0});
  EXPECT(laser->update() == 1);
  EXPECT(laser->update() == 1);
  EXPECT(laser->frame == 1);
  laser->render();
  EXPECT(laser->effectMade == 1);
  EXPECT(world.effect.made.size() == 1u);
  EXPECT(laserEffectBuffer == nullptr);  // returned before the draw
  delete laser->targetPosition;
  laser->targetPosition = nullptr;
  laser->render();  // and with no target position
  laser->owner.object = nullptr;
  delete laser;
  delete shooter;
}

// A beam type read with no types' heap for its stages: none read, out of memory.
TEST(shots_laser_type_without_heap) {
  Bare world;
  const std::string dir = std::string(MCG_TEST_TMP) + "/shots_bounds";
  std::filesystem::create_directories(dir);
  const std::string path = dir + "/beam.fit";
  std::ofstream(path, std::ios::binary) << "FITini\r\n[LaserData]\r\nuc PixelWidth = 3\r\nuc NumStages = 2\r\n"
                                           "ul DmgLevel = 1\r\nul SoundEffectId = 5\r\nul LaserHitEffect = 1\r\n"
                                           "ul LaserMissEffect = 1\r\nFITend\r\n";
  File file;
  EXPECT(file.open(path.c_str(), READ, 50) == 0);
  LaserType type;
  EXPECT(type.init(&file, file.fileSize()) == int32_t(0xdcdc0001));
  EXPECT(type.numStages == 2);
  EXPECT(type.stageDuration == nullptr && type.stageCool == nullptr && type.stageHot == nullptr);
  file.close();
}

namespace {

// A PPC at its first frame drawn from 0, 0, 0 to 100, 0, 0 (its window rPPC + 2 by bPPC + 2): the elements added.
int32_t drawBolt(LaserType& type) {
  auto* shooter = new (0x84u) Target;
  auto* laser = new (0xd4u) Laser;
  laser->objectType = &type;
  laser->owner.object = shooter;
  laser->justCreated = 0;
  laser->setTargetPosition({100, 0, 0});
  ElementPool::reset();
  ElementList->reset();
  laser->render();
  const int32_t count = ElementList->count;
  laser->owner.object = nullptr;
  delete laser;
  delete shooter;
  return count;
}

}  // namespace

// The laser buffer with no system heap, a heap with no room for it, then room for the buffer and not its pane:
// nothing drawn each time.
TEST(shots_laser_buffer_without_room) {
  Bare world;
  Screen screen;
  std::vector<uint8_t> shape = boltShape(5);
  LaserType type;
  type.effectShape = shape.data(), type.hitPPC = 99, type.rPPC = 20, type.bPPC = 20;
  systemHeap = nullptr;
  EXPECT(drawBolt(type) == 0);
  EXPECT(laserEffectBuffer == nullptr);
  for (uint32_t size : {0x1000u, 0x1000cu + 0x18u}) {  // too small; the buffer's block and the end marker only
    UserHeap small;
    EXPECT(small.init(size, "shots small") == 0);
    systemHeap = &small;
    EXPECT(drawBolt(type) == 0);
    EXPECT((laserEffectBuffer != nullptr) == (size > 0x1000u));
    EXPECT((laserPane == nullptr) == (size > 0x1000u));
    EXPECT(drawBolt(type) == 0);  // the buffer kept (still no pane), or tried again
    laserEffectBuffer = laserPane = laserWindow = nullptr;
    systemHeap = &world.sys;
    small.destroy();
  }
  type.effectShape = nullptr;
}

namespace {

struct InTestTmp {
  std::filesystem::path saved = std::filesystem::current_path();
  InTestTmp() { std::filesystem::current_path(MCG_TEST_TMP); }
  ~InTestTmp() { std::filesystem::current_path(saved); }
};

// A PPC type read from its FIT file and shape file (in a folder of its own, spritePath set to it): its window
// LPPC..RPPC by TPPC..BPPC is side + 2 square. The shape is read into the types' heap.
int32_t readPPC(LaserType& type, int32_t side, const std::vector<uint8_t>& shape) {
  const std::string dir = std::string(MCG_TEST_TMP) + "/shots_bounds";
  std::filesystem::create_directories(dir);
  // (relative to the working folder: spritePath is the original's 80 bytes)
  const std::string rel = std::filesystem::relative(dir).string() + "/";
  EXPECT(rel.size() < sizeof spritePath);
  std::snprintf(spritePath, sizeof spritePath, "%s", rel.c_str());
  std::ofstream(dir + "/ppc.shp", std::ios::binary).write(reinterpret_cast<const char*>(shape.data()),
                                                        std::streamsize(shape.size()));
  const std::string s = std::to_string(side);
  std::ofstream(dir + "/ppc.fit", std::ios::binary)
      << "FITini\r\n[LaserData]\r\nuc PixelWidth = 3\r\nuc NumStages = 1\r\nul DmgLevel = 1\r\n"
         "ul SoundEffectId = 5\r\nul LaserHitEffect = 0\r\nul LaserMissEffect = 0\r\n"
         "st LaserEffectShape = \"ppc\"\r\n\r\n[PPCData]\r\nul numPPCFrames = 1\r\nul tPPC = 0\r\nul lPPC = 0\r\n"
         "ul bPPC = " << s << "\r\nul rPPC = " << s << "\r\nul hitPPC = 99\r\nf lengthPPC = 0.1\r\n"
         "f animPPC = 0.1\r\n\r\n[FLaser0]\r\nf StageDuration = 0.1\r\nuc StageCool = 1\r\nuc StageHot = 2\r\n\r\n"
         "[ELaser0]\r\nf StageDuration = 0.1\r\nuc StageCool = 1\r\nuc StageHot = 2\r\n\r\n[ObjectType]\r\n"
         "l Type = 6\r\nl Appearance = 0\r\nl ExplosionObject = -1\r\nl DestroyedObject = -1\r\n"
         "f ExtentRadius = 0\r\nFITend\r\n";
  File file;
  EXPECT(file.open((dir + "/ppc.fit").c_str(), READ, 50) == 0);
  const int32_t result = type.init(&file, file.fileSize());
  file.close();
  return result;
}

}  // namespace

// A PPC whose window is larger than the buffer's 0x10000 bytes isn't drawn (its picture would be drawn past the
// buffer, the heap's last block); one that fits is, its shape read inside its data as the file gave it.
TEST(shots_laser_window_past_buffer) {
  InTestTmp cwd;
  Bare world;
  Screen screen;
  char savedPath[80];
  std::memcpy(savedPath, spritePath, sizeof savedPath);
  UserHeap types;
  EXPECT(types.init(0x20000, "shots types") == 0);
  ObjectTypeManager::objectTypeCache = &types;
  for (int32_t side : {99, 255}) {
    UserHeap heap;  // the buffer at its top
    EXPECT(heap.init(0x20000, "shots buffer") == 0);
    systemHeap = &heap;
    {
      LaserType type;
      // (a shape wider than its pane isn't drawn at all: the fitting one's is 64 pixels)
      EXPECT(readPPC(type, side, side == 99 ? boltShape(50, 64) : boltShape(255)) == 0);
      EXPECT(type.effectShape != nullptr && type.rPPC == uint32_t(side));
      EXPECT(drawBolt(type) == (side == 99 ? 1 : 0));
      EXPECT(laserEffectBuffer != nullptr);
      if (side == 99) {
        const int32_t width = side + 2, at = 50 * width;
        EXPECT(laserEffectBuffer[at] == 7 && laserEffectBuffer[at + 63] == 7);
        EXPECT(laserEffectBuffer[at + 64] != 7 && laserEffectBuffer[at - 1] != 7);
      }
    }
    laserEffectBuffer = laserPane = laserWindow = nullptr;
    systemHeap = &world.sys;
    heap.destroy();
  }
  ObjectTypeManager::objectTypeCache = nullptr;
  sprites::forgetTablesIn(types.heap, types.totalSize);
  types.destroy();
  std::memcpy(spritePath, savedPath, sizeof savedPath);
}

// A projectile laser fired by nothing at nothing with a smoke type that makes no Smoke, in a world with no sound
// system or list; then at a spot off the map. Drawn with no camera (nothing), then with no owner (the e colors).
TEST(shots_bolt_bare_world) {
  Bare world;
  ProjectileLaserType type;
  type.soundEffectId = 5, type.hitEffect = uint32_t(-1), type.missEffect = kEffect, type.velocity = 50;
  type.projectileLength = 10, type.bulgeLength = 4, type.bulgeWidth = 2, type.closeDistance = 1;
  type.fColor[0] = 0x11, type.eColor[0] = 0x22;
  auto* bolt = new (0x130u) ProjectileLaser;
  bolt->objectType = &type;
  bolt->smoke = new (0x84u) Target;
  EXPECT(updateUntilDone(bolt) == 1);
  EXPECT(world.effect.made.size() == 1u);
  EXPECT(bolt->depth == -150);
  bolt->render();
  {
    Screen screen;
    bolt->render();
    EXPECT(screen.list.count == 2);
    auto* quad = static_cast<PolygonElement*>(screen.list.elements[0]);
    EXPECT(quad->data.vertices[0].vc == 0x22u << 16);
  }
  delete bolt;
  GameMap = &world.map;
  bolt = new (0x130u) ProjectileLaser;
  bolt->objectType = &type;
  bolt->connect(nullptr, {1.0e6f, -1.0e6f, 0}, nullptr, 0);
  EXPECT(updateUntilDone(bolt) == 1);
  EXPECT(world.effect.made.size() == 2u);
  delete bolt;
}

// An arm (a shot's appearance) whose owner has no type (a bare init() leaves one) is drawn as one with no owner.
TEST(shots_arm_owner_without_type) {
  Bare world;
  Screen screen;
  UserHeap types, shapeHeap, dataHeap;
  EXPECT(types.init(0x10000, "types") == 0);
  EXPECT(shapeHeap.init(0x10000, "shapes") == 0);
  EXPECT(dataHeap.init(0x10000, "data") == 0);
  AppearanceTypeList::appearanceHeap = &types;
  SpriteManager sm;
  sm.shapeHeap = &shapeHeap;
  sm.dataHeap = &dataHeap;
  spriteManager = &sm;
  AppearanceTypeList list;
  appearanceTypeList = &list;
  auto* arm = new ArmAppearanceType;
  list.head = list.tail = arm;
  arm->shapes.make(sm.dataHeap, 4);
  std::memset(arm->shapes.words, 0, 4);
  arm->numShapes = 1;
  ArmActorData data{0, {}, 1, 0, 1.0f, 0};
  arm->data = &data;
  Shape* s = sm.newShape();
  auto* block = sm.mallocShapeRAM(40);
  std::vector<uint8_t> table = boltShape(0);
  std::memcpy(block, table.data(), 40);
  s->init(block, arm, 40);
  sm.lruHead = sm.lruTail = s;
  s->next = nullptr;
  arm->shapes.set(0, s);

  ObjectStandIn standIn;
  auto* app = new ArmAppearance;
  app->type = arm;
  app->object = &standIn;
  auto* shot = new (0x124u) Bullet;
  BulletType shotType;
  shotType.objTypeNum = 42;
  for (bool typed : {false, true}) {
    shot->objectType = typed ? &shotType : nullptr;
    app->owner = shot;
    ElementPool::reset();
    screen.list.reset();
    EXPECT(app->render(0) == 0);
    EXPECT(screen.list.count == 1);
    auto* e = static_cast<VFXElement*>(screen.list.elements[0]);
    EXPECT(std::strcmp(e->type, typed ? "42" : "unknown") == 0);
  }
  delete shot;
  delete app;
  sm.dumpALL();
  delete arm;
  sm.shapeHeap = sm.dataHeap = nullptr;
  sm.shapeBlocks.clear();
  spriteManager = nullptr;
  appearanceTypeList = nullptr;
  AppearanceTypeList::appearanceHeap = nullptr;
  types.destroy();
  shapeHeap.destroy();
  dataHeap.destroy();
}
