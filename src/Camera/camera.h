#pragma once
// The view's camera (the original's L:\mcx\Camera\Camera.cpp and camera\camera.h): where the view looks from, how
// the map's ground turns into screen positions and back, and its scrolling. Its core only: following a unit, its
// render (the objects and the interface over the terrain) and the camera list are MC1-44's. docs/camera.md.
#include <cstddef>
#include <cstdint>

#include "Lib/cvmath.h"

class FitIniFile;
class TerrainWindow;
class UserHeap;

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

  // In the original's vtable order (0x0078069c): init(CamData*, int) and render are MC1-44's.
  virtual int32_t init(FitIniFile* file, int32_t hasTarget, int32_t cameraId);
  virtual void init();
  virtual int32_t update();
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
  // init's view window, from the FIT's WindowLeft/Top/Right/Bottom (a viewWindow, and its holder). 0 or an error.
  int32_t (*makeWindow)(Camera* camera, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) = nullptr;
  // activate's showing of the camera's window.
  void (*showWindow)(Camera* camera) = nullptr;
};
extern CameraHooks cameraHooks;

extern Camera* eye;               // 0x007f0918 the view's camera
extern uint8_t* scaleTable;       // 0x007f091c 7 tables of 256: j / (scaleEntry[i] + 1)
extern int32_t leaveSwoopyOff;    // 0x007f0928 the FIT's SwoopyCamOff
extern int32_t scaleEntry[7];     // 0x00793edc
// The camera list's heap (cameraList +0x1c, 0x007f0948): the list is MC1-44's.
extern UserHeap* cameraHeap;
