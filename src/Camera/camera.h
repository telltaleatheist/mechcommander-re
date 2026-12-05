#pragma once
// The view's camera (the original's L:\mcx\Camera\Camera.cpp and camera\camera.h): where the view looks from, how
// the map's ground turns into screen positions and back, and its scrolling. Its core only: following a unit, its
// render (the objects and the interface over the terrain, MC1-48) and the camera list (Camera/camlist.h) are in
// docs/camera.md.
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"

class FitIniFile;
struct PANE;
class TerrainWindow;
class UserHeap;
class aObject;

// What init(CamData*) takes in place of a FIT block (0x40 bytes; the mission's saved window layout keeps one).
struct CamData {
  float pixelScalar = 0;        // +0x00
  float projectionAngle = 0;    // +0x04
  int32_t cameraScale = 0;      // +0x08
  float height = 0;             // +0x0c the view's pixels
  float width = 0;              // +0x10
  uint32_t left = 0;            // +0x14 the view window's place
  uint32_t top = 0;             // +0x18
  int32_t field1c = 0;          // +0x1c
  uint8_t backgroundColor = 0;  // +0x20
  int32_t hazeLevel = 0;        // +0x24
  uint8_t ready = 0;            // +0x28
  vector_3d position{};         // +0x2c
  int32_t partNumber = 0;       // +0x38
  int32_t objectClassId = 0;    // +0x3c
};
static_assert(sizeof(CamData) == 0x40 && offsetof(CamData, position) == 0x2c, "CamData's layout");

// A camera (0x100 bytes in the original, from the camera list's heap). The map's ground is drawn turned 45 degrees
// and seen from projectionAngle up; the fields TerrainWindow::render reads directly are marked.
class Camera {
 public:
  float pixelScalar = 0;           // +0x04 the FIT's PixelScalar
  float projectionAngle = 0;       // +0x08 the FIT's ProjectionAngle (30)
  float projSin = 0;               // +0x0c sin and cos of it (render's grid)
  float projCos = 0;               // +0x10
  float width = 0;                 // +0x14 the view's pixels
  float height = 0;                // +0x18
  float halfWidth = 0;             // +0x1c the view's middle (render)
  float halfHeight = 0;            // +0x20
  vector_2d screen100{};           // +0x24 the position projected at full size (render)
  vector_2d screen50{};            // +0x2c and at half (zoomed out)
  vector_2d lastScreen100{};       // +0x34 the same before this frame's move (render)
  vector_2d lastScreen50{};        // +0x3c
  int32_t mode = 0;                // +0x44 -1 made, 0 looking where it is put, 1 following its target
  uint8_t backgroundColor = 0;     // +0x48 the FIT's BackgroundColor
  int32_t hazeLevel = 0;           // +0x4c the FIT's HazeLevel (the ground's haze, TerrainBlock::draw)
  int32_t hazeInc = 0;             // +0x50 the FIT's HazeInc (the haze each corner seen adds)
  int32_t field54 = 0;             // +0x54
  int32_t mainWindow = 0;          // +0x58 the FIT's MainWindow
  void* target = nullptr;          // +0x5c the object it follows (a BaseObject, step 5's)
  int32_t partNumber = 0;          // +0x60 the FIT's partNumber
  int32_t objectClassId = 0;       // +0x64 the FIT's ObjectClassId
  void* fallbackTarget = nullptr;  // +0x68 followed when changeTarget is given none
  uint8_t field6c[0xc] = {};       // +0x6c
  vector_3d lastFacing{};          // +0x78 the target's facing it last followed
  vector_3d field84{};             // +0x84
  vector_3d scrollFrom{};          // +0x90 where a scrolly-cam move started
  int32_t scrollDone = 0;          // +0x9c
  float jumpThreshold = 0;         // +0xa0 the FIT's JumpThreshold (250)
  float camSpeed = 0;              // +0xa4 the FIT's CamSpeed (50)
  float camDistance = 0;           // +0xa8 the FIT's CamDistance (50)
  int32_t changed = 0;             // +0xac the target changed: the terrain window updated on the next update
  int32_t fieldB0 = 0;             // +0xb0 the same, set elsewhere
  float distanceFactor = 0;        // +0xb4 the FIT's DistanceFactor (25)
  TerrainWindow* terrainWindow = nullptr;  // +0xb8 the window of the terrain it shows
  vector_3d position{};            // +0xbc where it looks (render)
  uint8_t fieldC8[8] = {};         // +0xc8
  int32_t id = 0;                  // +0xd0 init's
  uint8_t ready = 0;               // +0xd4 the FIT's Ready
  int32_t active = 0;              // +0xd8
  void* window = nullptr;          // +0xdc its view window (the interface's, a viewWindow)
  int32_t cameraScale = 0;         // +0xe0 the FIT's CameraScale: 100 full size, 1 zoomed out (half) (render)
  int32_t swoopy = 0;              // +0xe4
  int32_t settled = 0;             // +0xe8
  int32_t scrollyCam = 0;          // +0xec the FIT's ScrollyCam
  int32_t scrolling = 0;           // +0xf0
  float speedFactor = 0;           // +0xf4 the FIT's SpeedFactor
  float distanceThreshold = 0;     // +0xf8 the FIT's DistanceThreshold
  float minScrollSpeed = 0;        // +0xfc the FIT's MinScrollSpeed

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p);

  // In the original's vtable order (0x0078069c, after the deleting destructor, which is inline in the camera list's
  // removeAll).
  virtual ~Camera() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006ae550 ?init@Camera@@UAEJPAUCamData@@H@Z (Camera::init)
  virtual int32_t init(CamData* data, int32_t hasTarget);
  virtual int32_t init(FitIniFile* file, int32_t hasTarget, int32_t cameraId);
  virtual void init();
  virtual int32_t update();
  // MCX.EXE 2.99.7.2601 @ 0x006af420 ?render@Camera@@UAEXXZ (Camera::render)
  virtual void render();
  virtual int32_t activate();
  virtual void deactivate();
  virtual int32_t changeTarget(int32_t part, int32_t objectId, int32_t jump);
  virtual int32_t changeTarget(void* object, int32_t jump);

  float getScaleFactor();
  vector_3d getPosition();
  int32_t buildScaleTable();
  void prepareBackground();
  uint32_t inverseProject(vector_2d& screen, vector_3d& world);
  int32_t vertexProject(int32_t block, int32_t vertex, vector_2d& screen);
  void scrollCamera(int32_t dx, int32_t dy);
  void setPosition(vector_3d pos);
};

// The terrain's own camera (never made: both its inits are preserved).
class TerrainCamera : public Camera {
 public:
  using Camera::init;
  void init() override;
  int32_t init(FitIniFile* file);
};

// The game world's parts the camera reaches (step 5 and MC1-44: BaseObject, the object list, the interface's view
// windows). Unset, each does nothing: no target is ever found, and a camera has no window.
struct CameraHooks {
  // An object's position (BaseObject's vtable +0x6c).
  vector_3d (*objectPosition)(void* object) = nullptr;
  // The object list's lookups: findObjectFromPart (part != 0) or findObjectId. nullptr for none.
  void* (*findObject)(int32_t part, int32_t objectId) = nullptr;
  // update following its target (mode 1 with one, 0x006aebc0 to 0x006af339): `pos` moved toward it. 1 when update
  // ends there (the target is gone: changeTarget(nullptr, 0) is called), else 0.
  int32_t (*followTarget)(Camera* camera, vector_3d& pos) = nullptr;
  // init's view window, from the FIT's WindowLeft/Top/Right/Bottom (a viewWindow, and its holder), the camera's id
  // set before the window takes it. 0 or an error.
  int32_t (*makeWindow)(Camera* camera, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom,
                        int32_t cameraId) = nullptr;
  // activate's showing of the camera's window.
  void (*showWindow)(Camera* camera) = nullptr;
  // MC1-48. render's pane: the camera's view window's (its vtable +0x24); unset, the pane drawn on is kept.
  PANE* (*windowPane)(Camera* camera) = nullptr;
  // render's drawing of the craters and the objects (CraterManager::render, ObjectQueue::render: step 5).
  void (*renderCraters)() = nullptr;
  void (*renderObjects)() = nullptr;
  // render's camera circle: the screen point of the view window's +0x4dc object (its +0x4ec and +0x4f0 less the
  // object's vtable +0x38 and +0x3c). 0 when the window has none (the point is then 0, 0).
  int32_t (*circlePoint)(Camera* camera, int32_t& x, int32_t& y) = nullptr;
  // The camera list's: a camera's view window let go (its vtable +0x8, then deleted); the interface's main window
  // (mainHolder) let go.
  void (*destroyWindow)(Camera* camera) = nullptr;
  void (*destroyMainHolder)() = nullptr;
  // The view window's (MC1-97): Scenario::render(scenario, window), the mission drawn into a view; MPlayer's
  // session manager (its +4), null when the network game has none (unset: none); the statistics line,
  // SessionManager::GetStats(session, text): it receives that session (never null) and a 256-byte buffer, and
  // answers 0 when it wrote the text, else none to show; InterfaceObject::HideTags(theInterface), the units' name
  // tags taken down when the cursor leaves a view.
  void (*scenarioRender)(aObject* window) = nullptr;
  void* (*session)() = nullptr;
  int32_t (*sessionStats)(void* session, char* text) = nullptr;
  void (*hideTags)() = nullptr;
};
extern CameraHooks cameraHooks;

extern Camera* eye;               // 0x007f0918 the view's camera
extern uint8_t* scaleTable;       // 0x007f091c 7 tables of 256: j / (scaleEntry[i] + 1)
extern int32_t leaveSwoopyOff;    // 0x007f0928 the FIT's SwoopyCamOff
extern int32_t scaleEntry[7];     // 0x00793edc
// The camera list's heap (cameraList +0x1c, 0x007f0948): a copy kept by CameraList::init and destroy.
extern UserHeap* cameraHeap;
extern int32_t drawCameraCircle;    // 0x007f092c a dot where the view window's object points (a debug view)
extern uint8_t* pauseShape;         // 0x007f0930 pause.shp, loaded the first time the game is drawn paused
extern uint8_t* askedShape;         // 0x007f0934 asked.shp, the same for a network game's asked pause
extern float currentScaleFactor;    // 0x007f093c render's: 0.5 zoomed out, else 1
extern int32_t lastZoom;            // 0x007f0940 render's: the last frame's zoom (1 full size, 0 zoomed out)
