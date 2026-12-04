#pragma once
// The mission's terrain (the original's L:\mcx\Terrain\Terrain.cpp): the map read from the game's files, its
// blocks, tiles and the maps of what each side has seen, and the lookups the rest of the game asks of it.
// docs/terrain.md; its drawing, docs/terrain.md "Drawing".
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"

class BitFlag;
class ByteFlag;
class Camera;
class MapBlockManager;
class TacticalMap;
class TerrainTileManager;
class TerrainTiles;
class UserHeap;
class VertexManager;
struct TerrainBlock;
struct Vertex;
struct PANE;
struct WINDOW;

// One view of the terrain (0x34 bytes): a camera, and the vertices and tiles it draws.
class TerrainWindow {
 public:
  Camera* camera = nullptr;      // +0x04
  int32_t cameraActive = 0;      // +0x08 the camera's +0xd8 when made
  vector_3d position{};          // +0x0c the camera's position at the last update
  Vertex* vertices = nullptr;    // +0x18 its stretch of VertexManager's heap
  TerrainBlock* tiles = nullptr; // +0x1c its stretch of TerrainTileManager's
  int32_t numVertices = 0;       // +0x20
  int32_t numTiles = 0;          // +0x24
  int32_t windowNumber = -1;     // +0x28
  vector_2d topLeft{};           // +0x2c

  // MCX.EXE 2.99.7.2601 @ 0x0073bd30 ??_ETerrainWindow@@UAEPAXI@Z (TerrainWindow::`vector_deleting_destructor')
  virtual ~TerrainWindow() { destroy(); }
  virtual void render(int32_t hazeLevel, uint8_t pass);

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);

  int32_t init(Camera* camera, int32_t number);
  void destroy();
  int32_t cameraIsActive();
  float getTerrainElevation(vector_3d& pos);
  int32_t getVertexScreenPos(int32_t block, int32_t vertex, vector_2d& screen);
  void markSeen(vector_3d& pos, vector_3d& facing, float arc, float range, uint8_t who);
  int32_t cameraShowsPosition(vector_3d& pos);
  int32_t update(int32_t force);
  void renderHaze(int32_t hazeLevel, uint8_t pass);
  void drawLines();
  void drawTopView();
  void drawVertices();
};

// The terrain (a BaseObject in the original; BaseObject is step 5's, so its fields are here as the original lays
// them out). One a mission, `land`.
class Terrain {
 public:
  int32_t field04 = 0;             // +0x04 BaseObject's (1)
  int32_t field08 = 0;             // +0x08 BaseObject's
  int32_t field0c = 0;             // +0x0c BaseObject's (-1)
  int32_t field10 = 0;             // +0x10
  TerrainWindow* windows = nullptr;  // +0x14 numberOfWindows of them
  int32_t numberOfWindows = 0;     // +0x18 the FIT's NumberOfWindows
  uint32_t terrainHeapSize = 0;    // +0x1c the FIT's TerrainHeapSize, then the heap's size
  int32_t field20 = 0;             // +0x20
  float viewSin = 0;               // +0x24 sin 30 degrees
  float viewCos = 0;               // +0x28 cos 30 degrees
  int32_t field2c = 0;             // +0x2c

  void init();  // the constructor's part
  int32_t init(const char* name);
  void destroy();
  TerrainWindow* getTerrainWindow(int32_t window);
  TerrainWindow* newWindow(Camera* camera);
  void killWindow(Camera* camera);
  int32_t update();
  void projectTerrain(vector_3d& pos, vector_2d& screen100, vector_2d& screen50);
  void render(int32_t hazeLevel, uint8_t pass, Camera* camera);
  void renderHaze(int32_t hazeLevel, uint8_t pass);
  void drawTopView();
  void drawVertices();
  void drawLines();
  void setOverlayTile(int32_t block, int32_t vertex, int32_t tile);
  int32_t getOverlayTile(int32_t block, int32_t vertex);
  void setTile(int32_t block, int32_t vertex, int32_t tile);
  int32_t getTile(int32_t block, int32_t vertex);
  float getTerrainElevation(vector_3d& pos);
  float getTerrainAngle(vector_3d& pos, vector_3d* normal);
  vector_3d getTerrainNormal(vector_3d& pos);
  void updateAllObjects();
  void markSeen(vector_3d& pos, vector_3d& facing, float arc, float range, uint8_t who);
  void markRadiusSeen(vector_3d& pos, vector_3d& facing, float arc, float range, uint8_t who);
  void flipBuffers();
  void copyBuffers(int32_t x, int32_t y);

  static int32_t verticesBlockSide;          // 0x00809f0c the FIT's VerticesBlockSide (20)
  static int32_t blocksMapSide;              // 0x00809f10 the FIT's BlocksMapSide (6, 9 or 12)
  static int32_t blocksToCache;              // 0x00809f14
  static int32_t totalBlocks;                // 0x00809f18
  static int32_t totalVertices;              // 0x00809f1c a block's
  static int32_t visibleVerticesPerSide;     // 0x00809f20 the FIT's VisibleVerticesPerSide
  static int32_t visibleBlocksPerSide;       // 0x00809f24
  static float metersPerElevLevel;           // 0x00809f28 the FIT's MetersPerElevLevel
  static float metersPerVertex;              // 0x00809f2c the FIT's MetersPerVertex
  static float OneOvermetersPerVertex;       // 0x00809f30
  static float OneOververticesBlockSide;     // 0x00809f34
  static int32_t verticesMapSide;            // 0x00809f38 half the map's vertices a side
  static float metersPerVertexDivMAPCELL_DIM;  // 0x00809f3c a movement cell's side
  static float metersMapSide;                // 0x00809f40
  static float metersBlockSide;              // 0x00809f44
  static UserHeap* terrainHeap;              // 0x00809f48
  static PANE* terrainPane;                  // 0x00809f4c
  static WINDOW* terrainWindow;              // 0x00809f50
  static char* terrainName;                  // 0x00809f54
  static int32_t* screenPosX;                // 0x00809f58 a long a vertex, 0x11111111 to start
  static int32_t* screenPosY;                // 0x00809f5c
  static int32_t* blockOffsets;              // 0x00809f60 each block's first vertex
  static int32_t currentPass;                // 0x00809f08
  static int32_t forceRedraw;                // 0x007a33f8
  static MapBlockManager* mapBlockManager;   // 0x00809ee0
  static void* terrainObjectManager;         // 0x00809ee4 an ObjectBlockManager (step 5's)
  static TerrainTiles* terrainTiles;         // 0x00809ee8
  static VertexManager* vertexManager;       // 0x00809eec
  static TerrainTileManager* terrainTileManager;  // 0x00809ef0
  static TacticalMap* terrainTacticalMap;    // 0x00809ef4
  static ByteFlag* terrainVisibleBits;       // 0x00809ef8 what the Inner Sphere sees now
  static BitFlag* ISSeenBits;                // 0x00809efc what it has seen
  static ByteFlag* ClanVisibleBits;          // 0x00809f00
  static BitFlag* ClanSeenBits;              // 0x00809f04
  static vector_3d mapTopLeft3d100;          // 0x008099a8 the map's top left corner, its height the first vertex's
  static vector_3d mapTopLeft3d50;           // 0x008099c0 half of it
  static vector_2d mapTopLeft2d100;          // 0x00809488 the corner turned 30 degrees
  static vector_2d mapTopLeft2d50;           // 0x008099b8
};

// The game world's parts the drawing reads (step 5's Team and GlobalMap), at their original offsets.
struct TeamStandIn {
  int32_t number = 0;  // +0x04 0 the Inner Sphere's, 1 the Clans', 2 the allies' (ABL's 500, 501, 502)
  int32_t id = 0;      // +0x08 -1 for the Clans' team (the home side then sees through the Clans' maps)
};
struct GlobalMapStandIn {
  int32_t numDoors = 0;      // +0x20
  uint8_t* doors = nullptr;  // +0x38 numDoors records of 0x3b bytes (the debug grid's boxes)
};
extern TeamStandIn* homeTeam;           // 0x007e4944
extern TeamStandIn* innerSphereTeam;    // 0x007e4940
extern GlobalMapStandIn* GlobalMoveMap; // 0x00807fdc

extern Terrain* land;                  // 0x00809f64
// The drawing's switches (debug ones, none set by the game but forceAlways, the mission FIT's ForceAlways).
extern int32_t drawTerrainTiles;       // 0x007a33f0 1
extern int32_t drawTerrainOverlays;    // 0x007a33f4 1
extern int32_t useOldProject;          // 0x0080941c
extern int32_t useNonIntegerAdditive;  // 0x00809420
extern int32_t projectAll;             // 0x00809f74
extern uint8_t forceAlways;            // 0x00809f6c every tile drawn every frame
extern int32_t numTerrainFaces;        // 0x0080a40c the squares drawn this frame
extern vector_2d prevPosition;         // 0x00809490
extern uint32_t blockMemSize;          // 0x00809f70 the lists' bytes (0x510)
extern int32_t usedBlockList[0x144];   // 0x00809498
extern int32_t moverBlockList[0x144];  // 0x008099cc
extern int32_t visualRangeTable[256];  // 0x008087c0 how far a unit sees from each height (the mission's FIT)

// The game world's parts Terrain::init and destroy call (step 5: ObjectBlockManager, TacticalMap and the
// interface): hooks until then. Unset, each does nothing and succeeds (docs/terrain.md, "Hooks").
struct TerrainHooks {
  // ObjectBlockManager::init (0x0068d180) with the terrain's name: the objects on the map. 0 or an error.
  int32_t (*objectBlocksInit)(const char* name) = nullptr;
  // ObjectBlockManager::destroy (0x0068d120).
  void (*objectBlocksDestroy)() = nullptr;
  // ObjectBlockManager::updateAllObjects.
  void (*objectBlocksUpdateAll)() = nullptr;
  // The tactical map made (TacticalMap's constructor 0x007404d0 and init(0, 0) 0x007406c0), handed to the
  // interface (theInterface +0x9c), added to the screen's window and drawn; *map set before init. 0 or init's
  // error.
  int32_t (*tacticalMapInit)(TacticalMap** map) = nullptr;
  // The tactical map destroyed and deleted (its vtable's +0x8, then its deleting destructor).
  void (*tacticalMapDestroy)(TacticalMap* map) = nullptr;
};
extern TerrainHooks terrainHooks;

void RevealAll();
void addBlockToList(int32_t block);
void addMoverToList(int32_t block);
void clearList();
void clearMoverList();
