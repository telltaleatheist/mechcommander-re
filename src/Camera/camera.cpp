// L:\mcx\Camera\Camera.cpp: the camera's core (where it looks, the ground's projection and its inverse, scrolling).
// docs/camera.md.
#include "Camera/camera.h"

#include <cmath>
#include <cstdio>

#include "Camera/camlist.h"
#include "Camera/viewwin.h"
#include "Color/Color.h"
#include "Engine/ceglist.h"
#include "Engine/celement.h"
#include "Engine/font.h"
#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Lib/aError.h"
#include "Object/gameobj.h"
#include "Object/mover.h"
#include "Object/objque.h"
#include "Object/team.h"
#include "Terrain/terrain.h"
#include "Terrain/vertex.h"
#include "Vfx/canvas.h"
#include "Vfx/sprites.h"
#include "Vfx/vfx.h"
#include "Vfx/vfx3d.h"
#include "crt/ftol.h"
#include "gui/afont.h"
#include "gui/asystem.h"
#include "gui/awindow.h"
#include "gui/aport.h"
#include "gui/events.h"
#include "sprite/mactor.h"
#include "sprite/sprtmgr.h"

CameraHooks cameraHooks;

Camera* eye = nullptr;
uint8_t* scaleTable = nullptr;
int32_t leaveSwoopyOff = 0x111d30;  // as the exe's data has it until a FIT sets it
int32_t scaleEntry[7] = {9, 4, 3, 2, 1, -2, -4};
UserHeap* cameraHeap = nullptr;
int32_t drawCameraCircle = 0;
uint8_t* pauseShape = nullptr;
uint8_t* askedShape = nullptr;
float currentScaleFactor = 0;
int32_t lastZoom = 0;

namespace {
constexpr double DEGREES_TO_RADIANS = 0.0174532925199;  // the exe's (Camera.cpp's) constant
constexpr double RADIANS_TO_DEGREES = 57.2957795132;
constexpr double SIXTY_DEGREES = 1.047197551194;

// The x87's fcom equal test (C3): also true when either is a NaN.
bool x87Equal(double a, double b) { return a == b || std::isnan(a) || std::isnan(b); }

// render's paused screen: the whole screen darkened (its haze table -7, one polygon over the screen port), then the
// shape (art's pause.shp or asked.shp, read into the object cache the first time) drawn.
void darkenScreen() {
  const uint8_t* table = gamePalette->getHazePalette(-7);
  SCRNVERTEX corners[4] = {};
  corners[1].vx = uint32_t(application->width() - 1);
  corners[2].vx = uint32_t(application->width() - 1);
  corners[2].vy = uint32_t(application->height() - 1);
  corners[3].vy = uint32_t(application->height() - 1);
  VFX_translate_polygon(screenPort->frame(), 4, corners, table);
}
uint8_t* loadShape(uint8_t*& shape, const char* name, const char* error) {
  if (shape == nullptr) {
    FullPathFileName path;
    path.init(artPath, name, ".shp");
    File file;
    const int32_t result = file.open(path, READ, 50);
    Assert(result == 0, uint32_t(result), error);
    const uint32_t size = file.fileSize();
    shape = static_cast<uint8_t*>(objectCache->malloc(size));
    file.read(shape, int32_t(size));
    file.close();
    // FIX (A): the shape drawing reads a table only inside a registered range (Vfx/canvas.h, docs/sprites.md).
    sprites::registerTable(shape, size);
  }
  return shape;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0063df30 ?getScaleFactor@Camera@@QAEMXZ (Camera::getScaleFactor, emitted in Mactor.obj)
float Camera::getScaleFactor() { return cameraScale != 1 ? 1.0f : 0.5f; }

// MCX.EXE 2.99.7.2601 @ 0x006ad4b0 ?getPosition@Camera@@QAE?AVvector_3d@@XZ (Camera::getPosition)
vector_3d Camera::getPosition() { return position; }

// MCX.EXE 2.99.7.2601 @ 0x006adeb0 ??2Camera@@SAPAXI@Z (Camera::operator_new)
void* Camera::operator new(size_t size) noexcept { return heapObjectNew(cameraHeap, size, 0x100); }

// MCX.EXE 2.99.7.2601 @ 0x006aded0 ??3Camera@@SAXPAX@Z (Camera::operator_delete)
void Camera::operator delete(void* p) { heapObjectDelete(cameraHeap, p); }

// MCX.EXE 2.99.7.2601 @ 0x006adef0 ?buildScaleTable@Camera@@QAEJXZ (Camera::buildScaleTable)
// Seven tables of 256 bytes, each j / (entry + 1), from the camera list's heap. Its loop runs to the end of
// scaleEntry by address, as written. Read by nothing ported yet (a sprite's scaled draw, MC1-44).
int32_t Camera::buildScaleTable() {
  auto* table = static_cast<uint8_t*>(cameraHeap->malloc(0x700));
  scaleTable = table;
  if (table == nullptr) return 0x12120001;
  for (int32_t entry : scaleEntry)
    for (int32_t j = 0; j < 0x100; j++) *table++ = uint8_t(j / (entry + 1));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006adf50 ?init@Camera@@UAEJPAVFitIniFile@@HJ@Z (Camera::init)
// The camera's FIT block: its look, its view window (a window of its own, or the screen's pane when the FIT has
// none) and, for a camera that follows (`hasTarget`), the following's settings, each with a default. A missing
// MinScrollSpeed sets DistanceThreshold to 90, not itself (docs/camera.md).
int32_t Camera::init(FitIniFile* file, int32_t hasTarget, int32_t cameraId) {
  int32_t result;
  if (scaleTable == nullptr && (result = buildScaleTable()) != 0) return result;
  if ((result = file->readIdFloat("PixelScalar", pixelScalar)) != 0) return result;
  if ((result = file->readIdFloat("ProjectionAngle", projectionAngle)) != 0) return result;
  if ((result = file->readIdFloat("PositionX", position.x)) != 0) return result;
  if ((result = file->readIdFloat("PositionY", position.y)) != 0) return result;
  if ((result = file->readIdFloat("PositionZ", position.z)) != 0) return result;
  if ((result = file->readIdUChar("BackgroundColor", backgroundColor)) != 0) return result;
  if ((result = file->readIdUChar("Ready", ready)) != 0) return result;
  if ((result = file->readIdLong("HazeLevel", hazeLevel)) != 0) return result;
  if ((result = file->readIdLong("HazeInc", hazeInc)) != 0) return result;
  if ((result = file->readIdLong("CameraScale", cameraScale)) != 0) return result;
  uint32_t left, top, right, bottom;
  if (file->readIdULong("WindowLeft", left) == 0) {
    if ((result = file->readIdULong("WindowTop", top)) != 0) return result;
    if ((result = file->readIdULong("WindowRight", right)) != 0) return result;
    if ((result = file->readIdULong("WindowBottom", bottom)) != 0) return result;
    int32_t main;
    mainWindow = file->readIdLong("MainWindow", main) == 0 ? main : 0;
    if (cameraHooks.makeWindow && (result = cameraHooks.makeWindow(this, left, top, right, bottom, cameraId)) != 0)
      return result;
    id = cameraId;
    width = float(double(right - left));
    height = float(double(bottom - top));
    projSin = float(std::sin(double(projectionAngle) * DEGREES_TO_RADIANS));
    projCos = float(std::cos(double(projectionAngle) * DEGREES_TO_RADIANS));
    halfWidth = float(double(right - left) * 0.5);
    halfHeight = float(double(height) * 0.5);
  } else {
    window = nullptr;
    const float w = float(int32_t(globalPane->x1 - globalPane->x0));
    const float h = float(int32_t(globalPane->y1 - globalPane->y0));
    width = w;
    height = h;
    projSin = float(std::sin(double(projectionAngle) * DEGREES_TO_RADIANS));
    projCos = float(std::cos(double(projectionAngle) * DEGREES_TO_RADIANS));
    halfWidth = float(double(w) * 0.5);
    halfHeight = float(double(h) * 0.5);
  }
  if (hasTarget == 0) {
    mode = 0;
    settled = 0;
    return 0;
  }
  if ((result = file->readIdLong("ObjectClassId", objectClassId)) != 0) return result;
  if ((result = file->readIdLong("partNumber", partNumber)) != 0) return result;
  if (file->readIdLong("SwoopyCamOff", leaveSwoopyOff) != 0) leaveSwoopyOff = 0;
  if (file->readIdLong("ScrollyCam", scrollyCam) != 0) scrollyCam = 0;
  if (file->readIdFloat("DistanceThreshold", distanceThreshold) != 0) distanceThreshold = 10.0f;
  if (file->readIdFloat("MinScrollSpeed", minScrollSpeed) != 0) distanceThreshold = 90.0f;  // as written
  if (file->readIdFloat("SpeedFactor", speedFactor) != 0) speedFactor = 50.0f;
  if (file->readIdFloat("CamDistance", camDistance) != 0) camDistance = 50.0f;
  if (file->readIdFloat("DistanceFactor", distanceFactor) != 0) distanceFactor = 25.0f;
  if (file->readIdFloat("CamSpeed", camSpeed) != 0) camSpeed = 50.0f;
  if (file->readIdFloat("JumpThreshold", jumpThreshold) != 0) jumpThreshold = 250.0f;
  mode = 1;
  settled = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ae7c0 ?prepareBackground@Camera@@QAEXXZ (Camera::prepareBackground)
// Empty.
void Camera::prepareBackground() {}

// MCX.EXE 2.99.7.2601 @ 0x006ae7d0 ?inverseProject@Camera@@QAEKAAVvector_2d@@AAVvector_3d@@@Z (Camera::inverseProject)
// The map position under a screen point: the window's vertex nearest it, a square with that vertex as a corner
// that holds the point (its corners' directions from the point all within 180 degrees of the next), then the
// point's distance and angle from the square's top left vertex turned back through the 60-degree diamond the ground
// is drawn as. Its height is that vertex's. With no such square, the nearest vertex at angle 0 and 10,000,000
// pixels: far off the map. Always 0. docs/camera.md, "Screen to map".
uint32_t Camera::inverseProject(vector_2d& screen, vector_3d& world) {
  TerrainWindow* w = terrainWindow;
  VertexManager* vm = Terrain::vertexManager;
  const int32_t sx = int16_t(crt_ftol(std::floor(double(screen.x))));
  const int32_t sy = int16_t(crt_ftol(std::floor(double(screen.y))));
  uint32_t nearest = 0;
  int32_t index = 0;
  int32_t best = 0x40000000;  // the bits of 2.0f, compared as an integer
  for (int32_t i = 0; i < w->numVertices; i++) {
    const Vertex& v = w->vertices[i];
    const int32_t dx = sx - v.px, dy = sy - v.py;
    const int32_t d = int32_t(uint32_t(dy) * uint32_t(dy) + uint32_t(dx) * uint32_t(dx));  // imul: wraps
    if (d < best) {
      best = d;
      nearest = vm->addressOf(&v);
      index = i;
    }
  }
  float angle = 0.0f;
  float dist = 1e7f;
  TerrainBlock* found = nullptr;
  auto* tiles = static_cast<TerrainBlock*>(w->tiles);
  for (int32_t t = 0; t < w->numTiles; t++) {
    TerrainBlock& b = tiles[t];
    if (b.vertices[0] != nearest && b.vertices[1] != nearest && b.vertices[2] != nearest &&
        b.vertices[3] != nearest)
      continue;
    float a[4];
    for (int32_t k = 0; k < 4; k++) {
      const Vertex* v = b.vertex(k);
      float dx = float(double(screen.x) - double(v->px));
      float dy = float(double(screen.y) - double(v->py));
      float dz = 0.0f;
      const double m = std::sqrt((double(dx) * dx + double(dz) * dz) + double(dy) * dy);
      if (m != 0.0) {
        dx = float(dx / m);
        dy = float(dy / m);
        dz = float(dz / m);
      }
      const double deg = std::acos(double(dx)) * RADIANS_TO_DEGREES;
      a[k] = float(deg);
      if (!(dy >= 0.0f)) a[k] = float(360.0 - deg);  // x87 C0: less, or unordered
    }
    double d1 = double(a[1]) - double(a[0]);  // kept unrounded
    if (d1 < 0.0) d1 += 360.0;
    float d2 = float(double(a[2]) - double(a[1]));
    if (d2 < 0.0f) d2 = float(double(d2) + 360.0);
    float d3 = float(double(a[3]) - double(a[2]));
    if (d3 < 0.0f) d3 = float(double(d3) + 360.0);
    float d4 = float(double(a[0]) - double(a[3]));
    if (d4 < 0.0f) d4 = float(double(d4) + 360.0);
    // Each <= 180, unordered passing as x87's compare does.
    auto within = [](double d) { return !(d > 180.0); };
    if (!within(d1) || !within(d2) || !within(d3) || !within(d4)) continue;
    found = &b;
    const Vertex* v0 = b.vertex(0);
    double dx = double(screen.x) - double(v0->px);
    double dy = double(screen.y) - double(v0->py);
    index = int32_t((intptr_t(v0) - intptr_t(w->vertices)) / intptr_t(sizeof(Vertex)));
    if (cameraScale == 1) {
      dx += dx;
      dy += dy;
    }
    angle = dy != 0.0 ? float(std::atan(dx / dy) * RADIANS_TO_DEGREES) : 90.0f;
    dist = float(std::sqrt(dy * dy + dx * dx));
    break;
  }
  const double mpv = Terrain::metersPerVertex;
  const double r = (60.0 - double(angle)) * DEGREES_TO_RADIANS;
  const int32_t col = index % Terrain::visibleVerticesPerSide;
  const int32_t row = index / Terrain::visibleVerticesPerSide;
  const float along = float(std::sin(r) * dist / std::sin(SIXTY_DEGREES));
  world.x = float(((std::cos(r) * dist + std::cos(SIXTY_DEGREES) * along) + double(col) * mpv) + double(w->topLeft.x));
  world.y = float((double(w->topLeft.y) - double(row) * mpv) - double(along));
  if (found == nullptr) {
    world.z = 0.0f;
    return 0;
  }
  world.z = float(double(found->vertex(0)->precomp()->elevation) * double(Terrain::metersPerElevLevel));
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006aeb80 ?update@Camera@@UAEJXZ (Camera::update)
// A frame's move: following its target (a hook until BaseObject, MC1-44), then setPosition, the terrain window
// updated when the target changed or the game is paused, and the position projected for the terrain's drawing.
// -1 for a camera not yet set (mode -1).
int32_t Camera::update() {
  vector_3d pos = position;
  if (mode != 0) {
    if (mode != 1) return -1;
    if (target != nullptr && cameraHooks.followTarget && cameraHooks.followTarget(this, pos) != 0) return 0;
  }
  lastScreen100 = screen100;
  lastScreen50 = screen50;
  setPosition(pos);
  if (terrainWindow != nullptr && (changed != 0 || fieldB0 != 0 || events.gamePaused != 0)) terrainWindow->update(1);
  if (land != nullptr) land->projectTerrain(position, screen100, screen50);
  changed = 0;
  fieldB0 = 0;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006af420 ?render@Camera@@UAEXXZ (Camera::render)
// A frame of the view, as the eye (the camera list's renderView): drawn in its view window's pane (a hook, the
// interface's), its sizes and the projection's sin and cos redone when the pane's size changed, every sprite frame
// let go when the zoom changed, then the terrain, the grid, the craters and the objects (hooks: step 5) added to the
// draw list, again if the sprites were let go meanwhile, sorted and drawn. Over them: the camera circle (a debug
// view), and the paused game's darkened screen and shape. docs/camera.md, "Drawing a frame".
void Camera::render() {
  MaxObjectsDrawn = 0;
  PANE* savedPane = globalPane;
  WINDOW* savedWindow = globalWindow;
  if (window != nullptr && cameraHooks.windowPane) {
    globalPane = cameraHooks.windowPane(this);
    globalWindow = cameraHooks.windowPane(this)->window;
  }
  prepareBackground();
  const float paneWidth = float(int32_t(globalPane->x1 - globalPane->x0));
  if (!x87Equal(paneWidth, width) || !x87Equal(float(int32_t(globalPane->y1 - globalPane->y0)), height)) {
    width = paneWidth;
    height = float(int32_t(globalPane->y1 - globalPane->y0));
    const double angle = double(projectionAngle) * DEGREES_TO_RADIANS;
    projSin = float(std::sin(angle));
    projCos = float(std::cos(angle));
    halfWidth = float(double(width) * 0.5);
    halfHeight = float(double(height) * 0.5);
  }
  const int32_t zoom = cameraScale != 1;
  if (zoom != lastZoom) spriteManager->dumpALL();
  lastZoom = zoom;
  ElementPool::reset();
  ElementList->reset();
  terrainWindow->render(hazeLevel, 1);
  if (events.drawTerrainGrid != 0) land->drawLines();
  if (cameraHooks.renderCraters) cameraHooks.renderCraters();
  if (cameraHooks.renderObjects) cameraHooks.renderObjects();
  if (gRestartRender != 0) {
    gRestartRender = 0;
    ElementPool::reset();
    ElementList->reset();
    if (cameraHooks.renderCraters) cameraHooks.renderCraters();
    if (cameraHooks.renderObjects) cameraHooks.renderObjects();
  }
  ElementList->sort();
  ElementList->draw();
  if (drawCameraCircle != 0) {
    // The window's point turned to a map position and drawn back as a dot (color 0xfe): the ground's projection
    // from the camera's position, without its height's (only the difference's).
    vector_2d point{0, 0};
    int32_t px, py;
    if (cameraHooks.circlePoint && cameraHooks.circlePoint(this, px, py) != 0) {
      point.x = float(px);
      point.y = float(py);
    }
    vector_3d world{};
    inverseProject(point, world);
    const double scale = cameraScale == 1 ? 0.5 : 1.0;
    const double dx = double(float(world.x - position.x)) * scale;
    const double dy = double(float(world.y - position.y)) * scale;
    const double dz = double(float(world.z - position.z)) * scale;
    const float sx = float(dy * projCos + dx * projCos + halfWidth);
    const float sy = float(dx * projSin + halfHeight - dy * projSin - dz);
    AG_ellipse_fill(globalPane, int16_t(crt_ftol(std::floor(double(sx)))), int16_t(crt_ftol(std::floor(double(sy)))),
                    3, 3, 0xfe);
  }
  if (events.gamePaused != 0) {
    darkenScreen();
    loadShape(pauseShape, "pause", " Could not find Pause Shape ");
    AG_shape_draw(globalPane, pauseShape, 0, crt_ftol(halfWidth), 0x3c);
  }
  if (events.gameAsked != 0) {
    darkenScreen();
    loadShape(askedShape, "asked", " Could not find Asked Shape ");
    AG_shape_draw(globalPane, askedShape, 0, crt_ftol(halfWidth), crt_ftol(halfHeight));
  }
  if (window != nullptr) {
    globalPane = savedPane;
    globalWindow = savedWindow;
  }
  currentScaleFactor = cameraScale == 1 ? 0.5f : 1.0f;
}

// MCX.EXE 2.99.7.2601 @ 0x006afa70 ?activate@Camera@@UAEJXZ (Camera::activate)
// Ready cameras become active (an active one stops here); its window shown (a hook: the interface's); a terrain
// window made for it the first time and updated; a following camera finds its target again.
int32_t Camera::activate() {
  if (ready != 0) {
    if (active != 0) return 0;
    active = 1;
  }
  if (cameraHooks.showWindow) cameraHooks.showWindow(this);
  if (land != nullptr && terrainWindow == nullptr) {
    terrainWindow = land->newWindow(this);
    if (terrainWindow == nullptr) return -1;
    terrainWindow->update(0);
  }
  if (active != 0 && mode == 1) changeTarget(partNumber, objectClassId, 1);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006afb20 ?deactivate@Camera@@UAEXXZ (Camera::deactivate)
void Camera::deactivate() {
  active = 0;
  target = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006afb30 ?changeTarget@Camera@@UAEJPAVBaseObject@@H@Z (Camera::changeTarget)
// Follows `object` (or the fallback, or nothing); `jump` puts the camera on it at once, else update moves it there.
int32_t Camera::changeTarget(void* object, int32_t jump) {
  target = object;
  if (object == nullptr) object = fallbackTarget;
  mode = object != nullptr ? 1 : 0;
  changed = 1;
  Terrain::forceRedraw = 1;
  if (jump == 0) {
    update();
  } else if (object != nullptr && cameraHooks.objectPosition) {
    position = cameraHooks.objectPosition(object);
  }
  if (terrainWindow != nullptr) terrainWindow->update(1);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006afbc0 ?changeTarget@Camera@@UAEJJJH@Z (Camera::changeTarget)
// The same for the object with that part number (on a mission) or id (-1: the target kept).
int32_t Camera::changeTarget(int32_t part, int32_t objectId, int32_t jump) {
  if (part == 0) {
    if (objectId != -1) target = cameraHooks.findObject ? cameraHooks.findObject(0, objectId) : nullptr;
  } else if (events.scenario != nullptr) {
    target = cameraHooks.findObject ? cameraHooks.findObject(part, 0) : nullptr;
  }
  void* object = target;
  mode = object != nullptr ? 1 : 0;
  changed = 1;
  Terrain::forceRedraw = 1;
  if (jump == 0) {
    update();
  } else if (object != nullptr && cameraHooks.objectPosition) {
    position = cameraHooks.objectPosition(object);
  }
  if (terrainWindow != nullptr) terrainWindow->update(1);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006afc80 ?vertexProject@Camera@@QAEHJJAAVvector_2d@@@Z (Camera::vertexProject)
// Where a map vertex was last drawn (its block and place clamped to the map): 0 and (10000, 10000) when it wasn't.
int32_t Camera::vertexProject(int32_t block, int32_t vertex, vector_2d& screen) {
  if (block < 0) block = 0;
  if (block >= Terrain::totalBlocks) block = Terrain::totalBlocks - 1;
  if (vertex < 0) vertex = 0;
  if (vertex >= Terrain::totalVertices) vertex = Terrain::totalVertices - 1;
  const int32_t i = Terrain::blockOffsets[block] + vertex;
  if (Terrain::screenPosX[i] == 0x11111111) {
    screen.x = 10000.0f;
    screen.y = 10000.0f;
    return 0;
  }
  screen.x = float(Terrain::screenPosX[i]);
  screen.y = float(Terrain::screenPosY[i]);
  return 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006afd10 ?scrollCamera@Camera@@QAEXJJ@Z (Camera::scrollCamera)
// Moves the view `dx` right and `dy` down the screen: on the map, turned 45 degrees. A following camera lets go of
// its target first (changeTarget(nullptr, 0), which updates it).
void Camera::scrollCamera(int32_t dx, int32_t dy) {
  const vector_3d from = position;
  if (target != nullptr) changeTarget(nullptr, 0);
  const float right = float(double(dx) + double(from.x));
  setPosition({float(double(right) + double(dy)), float((double(dx) + double(from.y)) - double(float(dy))), from.z});
}

// MCX.EXE 2.99.7.2601 @ 0x006afd90 ?setPosition@Camera@@QAEXVvector_3d@@@Z (Camera::setPosition)
// Puts the camera at `pos`, kept inside the map's diamond: the map's half side less a margin that shrinks as the
// view nears an edge's middle (where it shows past the map), more zoomed out. Inside, its height is the ground's.
// docs/camera.md, "Keeping to the map".
void Camera::setPosition(vector_3d pos) {
  position = pos;
  const double half = double(Terrain::verticesBlockSide * Terrain::blocksMapSide) * double(Terrain::metersPerVertex) * 0.5;
  const float negHalf = float(-half);
  const double x = pos.x, y = pos.y, z = pos.z;
  auto sq = [](double v) { return v * v; };
  const float d1 = float(std::sqrt((sq(z) + sq(y)) + sq(double(float(x - half)))));
  const float d2 = float(std::sqrt((sq(z) + sq(y - half)) + sq(x)));
  const float d3 = float(std::sqrt((sq(z) + sq(y)) + sq(double(float(x - double(negHalf))))));
  const float d4 = float(std::sqrt((sq(z) + sq(y + half)) + sq(x)));
  double inset;
  if (cameraScale != 1) {
    double v = 375.0;
    for (float d : {d1, d2, d3, d4})
      if (!(d >= 1675.0f)) {  // x87 C0: less, or unordered
        v = double(d) - 1300.0;
        break;
      }
    inset = v > 0.0 ? 1300.0 - v * double(2.4666667f) : 1300.0;
  } else {
    double v = 550.0;
    for (float d : {d1, d2, d3, d4})
      if (!(d >= 1850.0f)) {
        v = double(d) - 1300.0;
        break;
      }
    inset = float(v > 0.0 ? 1300.0 - v * double(1.3636364f) : 1300.0);
  }
  const double edge = half - inset;
  const double yMinusX = y - x;
  const float sum = float(x + y);
  const float negEdge = float(-edge);
  const bool a = edge < yMinusX;
  const bool b = !(yMinusX >= double(negEdge));  // x87 C0: less, or unordered
  const bool c = edge < double(sum);
  const bool d = !(double(sum) >= double(negEdge));
  if (a) {
    if (d) {
      position.x = negEdge;
      position.y = 0.0f;
    } else if (c) {
      position.y = float(edge);
      position.x = 0.0f;
    } else {
      const double u = (double(sum) - edge) * 0.5;
      position.x = float(u);
      position.y = float(u + edge);
    }
  } else if (b) {
    if (d) {
      position.y = negEdge;
      position.x = 0.0f;
    } else if (c) {
      position.x = float(edge);
      position.y = 0.0f;
    } else {
      const double u = (double(sum) + edge) * 0.5;
      position.x = float(u);
      position.y = float(u - edge);
    }
  } else if (c) {
    const double u = ((x - y) + edge) * 0.5;
    position.x = float(u);
    position.y = float(edge - u);
  } else if (d) {
    const double u = ((x - y) - edge) * 0.5;
    position.x = float(u);
    position.y = float(-u - edge);
  } else if (land != nullptr) {
    position.z = land->getTerrainElevation(position);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006b0840 ?init@Camera@@UAEXXZ (Camera::init, emitted in Camlist.obj)
// The constructor's defaults.
void Camera::init() {
  pixelScalar = 1.0f;
  width = 400.0f;
  height = 400.0f;
  position = {};
  projectionAngle = 30.0f;
  screen100 = {};
  camSpeed = 50.0f;
  camDistance = 50.0f;
  screen50 = {};
  lastFacing = {};
  active = 0;
  ready = 0;
  mode = -1;
  field54 = 0;
  hazeLevel = 4;
  hazeInc = -2;
  window = nullptr;
  cameraScale = 100;
  target = nullptr;
  fallbackTarget = nullptr;
  field84 = {};
  changed = 1;
  distanceFactor = 25.0f;
  terrainWindow = nullptr;
  swoopy = 0;
  settled = 0;
  scrollyCam = 0;
  scrolling = 0;
  speedFactor = 10.0f;
  distanceThreshold = 10.0f;
  minScrollSpeed = 90.0f;
  fieldB0 = 0;
  scrollDone = 0;
  jumpThreshold = 250.0f;
}

// MCX.EXE 2.99.7.2601 @ 0x006b01c0 ?init@TerrainCamera@@UAEXXZ (TerrainCamera::init)
// Camera's defaults, written out again. Never called; preserved.
void TerrainCamera::init() { Camera::init(); }

// MCX.EXE 2.99.7.2601 @ 0x006b02d0 ?init@TerrainCamera@@UAEJPAVFitIniFile@@@Z (TerrainCamera::init)
// Never called; preserved.
int32_t TerrainCamera::init(FitIniFile* file) { return Camera::init(file, 0, 0); }

// ---- Camera::init from a CamData, and the camera's windows (MC1-97): the view window, the interface's main window
// (mainHolder) and ToggleZoom, and the hooks they fill. docs/camera.md, "The windows".

// MCX.EXE 2.99.7.2601 @ 0x006ae550 ?init@Camera@@UAEJPAUCamData@@H@Z (Camera::init)
// init(FIT)'s work from a saved layout: the look copied, a view window of its own (never a pane of mainHolder), and
// a terrain window. One that follows takes the last of the home side's mechs this machine runs as its part.
int32_t Camera::init(CamData* data, int32_t hasTarget) {
  int32_t result;
  if (scaleTable == nullptr && (result = buildScaleTable()) != 0) return result;
  pixelScalar = data->pixelScalar;
  position.y = data->position.y;
  ready = data->ready;
  projectionAngle = data->projectionAngle;
  position.x = data->position.x;
  backgroundColor = data->backgroundColor;
  position.z = data->position.z;
  hazeLevel = data->hazeLevel;
  cameraScale = data->cameraScale;
  const int32_t bottom = crt_ftol(double(data->top) + double(data->height));
  const int32_t right = crt_ftol(double(data->left) + double(data->width));
  auto* view = new viewWindow;
  window = view;
  // FIX (A): the original calls init on a window it failed to make; here the error init(FIT) gives then.
  if (view == nullptr) return -0x303fffe;
  const uint32_t w = uint32_t(right - int32_t(data->left));
  const uint32_t h = uint32_t(bottom - int32_t(data->top));
  if ((result = view->init(int32_t(data->left), int32_t(data->top), int32_t(w), int32_t(h), nullptr)) != 0)
    return result;
  view->setWindowCamera(this);
  // 150 pixels here, 250 in viewWindow::resize (docs/camera.md).
  if (leaveSwoopyOff == 0) swoopy = view->width() < 150 || view->height() < 150 ? 0 : 1;
  width = float(double(w));
  height = float(double(h));
  projSin = float(std::sin(double(projectionAngle) * DEGREES_TO_RADIANS));
  projCos = float(std::cos(double(projectionAngle) * DEGREES_TO_RADIANS));
  halfWidth = float(double(w) * 0.5);
  halfHeight = float(double(height) * 0.5);
  // FIX (A): no terrain (the original's newWindow reads through null): no terrain window.
  terrainWindow = land != nullptr ? land->newWindow(this) : nullptr;
  if (terrainWindow != nullptr) {
    if (hasTarget == 0) {
      mode = 0;
    } else {
      partNumber = data->partNumber;
      objectClassId = data->objectClassId;
      mode = 1;
      // FIX (A): no home team or mech list (the original reads through null): nothing taken.
      ObjectQueueNode* list = nullptr;
      if (homeTeam != nullptr) list = homeTeam->alignment == 1 ? innerSphereMechList : clanMechList;
      for (BaseObject* obj = list != nullptr ? list->head : nullptr; obj != nullptr; obj = obj->queueNext) {
        const int32_t kind = obj->objectClass;
        if ((kind == 2 || kind == 3 || kind == 4 || kind == 8) && static_cast<Mover*>(obj)->localMoverId != -1)
          partNumber = obj->partId;
      }
    }
    settled = 0;
  }
  return 0;
}

aMainWindow* mainHolder = nullptr;
ViewBoxDrawn viewBoxDrawn;

// MCX.EXE 2.99.7.2601 @ 0x006ad150 ?init@viewWindow@@UAEJJJJJPAD@Z (viewWindow::init)
// aObject's init (not aTitleWindow's: no bars), then its own fields cleared.
int32_t viewWindow::init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name) {
  const int32_t result = aObject::init(x, y, w, h, name);
  if (result != 0) return result;
  boxFrom.y = 0;
  boxFrom.x = 0;
  inMainHolder = 0;
  field58 = 5;
  camera = nullptr;
  boxTo.y = 0;
  boxTo.x = 0;
  lastEvent.object = nullptr;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ad1b0 ?destroy@viewWindow@@UAEXXZ (viewWindow::destroy)
// Its camera taken off the camera list (the camera itself kept), then aObject's destroy.
void viewWindow::destroy() {
  // FIX (A): no camera list (the original's remove reads through null).
  if (GetCamera() != nullptr && cameraList != nullptr) cameraList->remove(GetCamera());
  aObject::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006ad1e0 ?handleEvent@viewWindow@@UAEXPAVaEvent@@@Z (viewWindow::handleEvent)
// Closing it deactivates its camera; the zoom key toggles full size and zoomed out (zoomed out only, when paused,
// in a network game or on a 45-degree-only machine); a pane of mainHolder hands its events to the interface. A
// click in a view that isn't the active pane swaps the two cameras' targets (or places).
void viewWindow::handleEvent(aEvent* event) {
  lastEvent = *event;
  const int32_t type = event->type;
  switch (type) {
    case 0xd:
      if (GetCamera() != nullptr) GetCamera()->deactivate();
      events.screenWindow->removeChild(this);
      return;
    case 0x12:
      globalPane = screenPort->frame();
      globalWindow = screenPort->frame()->window;
      break;
    case 0x1a:
      if (GetCamera() != nullptr) {
        Camera* cam = GetCamera();
        if (only45Pixel == 0 && events.gamePaused == 0 && events.gameAsked == 0 && events.MPlayer == nullptr) {
          cam->fieldB0 = 1;
          Terrain::forceRedraw = 1;
          cam->cameraScale = cam->cameraScale != 100 ? 100 : 1;
        } else {
          cam->cameraScale = 1;
          cam->fieldB0 = 1;
          Terrain::forceRedraw = 1;
        }
      }
      break;
    case 0x1c:
      if (GetCamera() != nullptr) GetCamera()->changeTarget(nullptr, 0);
      break;
    default:
      break;
  }
  if (inMainHolder != 0 && events.theInterface != nullptr && type != 9 && type != 8) {
    if (eventHooks.interfaceEvent) eventHooks.interfaceEvent(event);
    aObject::handleEvent(event);
    return;
  }
  // FIX (A): no mainHolder (the original reads through null; a view's click always has one in the game).
  if (type == 1 && mainHolder != nullptr && mainHolder->GetActivePane() != nullptr) {
    Camera* active = mainHolder->GetActivePane()->GetCamera();
    Camera* mine = GetCamera();
    if (active != nullptr && mine != nullptr) {
      void* saved = active->target;
      vector_3d savedPosition{};
      if (saved == nullptr) savedPosition = active->position;
      if (mine->target == nullptr) {
        active->changeTarget(nullptr, 0);
        active->setPosition(mine->getPosition());
      } else {
        active->changeTarget(mine->target, 0);
      }
      if (saved != nullptr) {
        mine->changeTarget(saved, 0);
        aObject::handleEvent(event);
        return;
      }
      mine->changeTarget(nullptr, 0);
      mine->setPosition(savedPosition);
    }
  }
  aObject::handleEvent(event);
}

// MCX.EXE 2.99.7.2601 @ 0x006ad4e0 ?resize@viewWindow@@UAEXJJ@Z (viewWindow::resize)
// On the 40-pixel grid when it snaps; its camera takes the new size (swoopy only from 250 pixels each way).
void viewWindow::resize(int32_t w, int32_t h) {
  if (gridSnap != 0) {
    w -= w % 40;
    if (w == 0) w = 40;
    h -= h % 40;
    if (h == 0) h = 40;
  }
  aObject::resize(w, h);
  if (GetCamera() == nullptr) return;
  if (leaveSwoopyOff == 0) GetCamera()->swoopy = width() < 250 || height() < 250 ? 0 : 1;
  Camera* cam = camera;
  Terrain::forceRedraw = 1;
  cam->width = float(w);
  const double angle = double(cam->projectionAngle) * DEGREES_TO_RADIANS;
  cam->height = float(h);
  cam->projSin = float(std::sin(angle));
  cam->projCos = float(std::cos(angle));
  cam->halfWidth = float(double(cam->width) * 0.5);
  cam->halfHeight = float(double(cam->height) * 0.5);
}

// MCX.EXE 2.99.7.2601 @ 0x006ad5f0 ?display@viewWindow@@UAEXXZ (viewWindow::display)
// The mission drawn into it (until scenarioEndTurn), the network statistics on the first camera's view, its
// children, the drag box (wiped once when it goes), and its frame.
void viewWindow::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  if (events.scenario != nullptr &&
      (events.scenarioEndTurn == -1 || events.turn < events.scenarioEndTurn)) {
    if (cameraHooks.scenarioRender) cameraHooks.scenarioRender(this);
    // FIX (A): a view with no camera (the original reads its id through null).
    Camera* cam = GetCamera();
    void* session = events.MPlayer != nullptr && cameraHooks.session ? cameraHooks.session() : nullptr;
    if (cam != nullptr && cam->id == 1 && session != nullptr && events.displayProfileData == 2 &&
        cameraHooks.sessionStats) {
      char text[256];
      if (cameraHooks.sessionStats(session, text) == 0) {
        lineFont->scaled = 0;
        lineFont->scale = 1.0f;
        lineFont->print(0xb4, 0x48, text, 0xfe, globalPane);
      }
    }
  }
  if (stateValue != 2) {
    const int32_t count = numChildren;
    for (int32_t i = 0; i < count; i++) childList[i]->display();
  }
  if (x87Equal(double(boxTo.x), 0.0) && x87Equal(double(boxTo.y), 0.0)) {
    if (viewBoxDrawn.drawn != 0) {
      viewBoxDrawn.drawn = 0;
      const ViewBoxDrawn& b = viewBoxDrawn;
      AG_StatusBar(globalPane, b.x0, b.y0, b.x1, b.y1, 0x10a, b.x1 - b.x0);
    }
  } else {
    const int32_t y1 = crt_ftol(double(boxTo.y));
    const int32_t x1 = crt_ftol(double(boxTo.x));
    const int32_t y0 = crt_ftol(double(boxFrom.y));
    const int32_t x0 = crt_ftol(double(boxFrom.x));
    const int32_t fill = crt_ftol(double(boxTo.x) - double(boxFrom.x));
    AG_StatusBar(globalPane, x0, y0, x1, y1, 0x109, fill);
    viewBoxDrawn.x0 = x0;
    viewBoxDrawn.y0 = y0;
    viewBoxDrawn.drawn = 1;
    viewBoxDrawn.y1 = y1;
    viewBoxDrawn.x1 = x1;
  }
  drawBox(0x10, -1, -1, -1, -1);
}

// MCX.EXE 2.99.7.2601 @ 0x006ad800 ?leave@viewWindow@@UAEXXZ (viewWindow::leave)
void viewWindow::leave() {
  if (cameraHooks.hideTags) cameraHooks.hideTags();
  application->SetCurrentCursor(0);
}

// MCX.EXE 2.99.7.2601 @ 0x006ad820 ?setWindowCamera@viewWindow@@QAEXPAVCamera@@@Z (viewWindow::setWindowCamera)
// Camera 1's view gets back color 0xef, camera 2's 0xf8 (others keep theirs).
void viewWindow::setWindowCamera(Camera* cam) {
  camera = cam;
  if (cam == nullptr) return;
  if (cam->id == 1)
    setBackColor(0xef);
  else if (cam->id == 2)
    setBackColor(0xf8);
}

// MCX.EXE 2.99.7.2601 @ 0x006ad860 ?drawBox@viewWindow@@UAEXEJJJJ@Z (viewWindow::drawBox)
// Four lines on its pane; -1 for a side: its edge.
void viewWindow::drawBox(uint8_t color, int32_t left, int32_t top, int32_t right, int32_t bottom) {
  if (left == -1) left = 0;
  if (top == -1) top = 0;
  if (right == -1) right = width() - 1;
  if (bottom == -1) bottom = height() - 1;
  VFX_line_draw(frame(), left, top, right, top, 0, color);
  VFX_line_draw(frame(), left, top, left, bottom, 0, color);
  VFX_line_draw(frame(), left, bottom, right, bottom, 0, color);
  VFX_line_draw(frame(), right, top, right, bottom, 0, color);
}

// MCX.EXE 2.99.7.2601 @ 0x006ad930 ?ToggleZoom@@YAXXZ (ToggleZoom)
void ToggleZoom() {
  // FIX (A): no mainHolder (the original reads through null).
  if (mainHolder != nullptr) mainHolder->ZoomActivePane();
}

// MCX.EXE 2.99.7.2601 @ 0x006ad940 ?init@aMainWindow@@QAEJXZ (aMainWindow::init)
// The whole screen; the clock drawn on the first display.
int32_t aMainWindow::init() {
  clockTime = -1.0f;
  const int32_t h = application->height();
  const int32_t w = application->width();
  return init(0, 0, w, h, nullptr);
}

// MCX.EXE 2.99.7.2601 @ 0x006ad980 ?init@aMainWindow@@UAEJJJJJPAD@Z (aMainWindow::init)
// The holder, and its clock: 40 pixels wide, lineFont's height at 1.5 plus 4 high (24 without whiteFont), back
// color 0x10, put at the active pane's top right; the holder behind everything (depth -50).
int32_t aMainWindow::init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name) {
  const int32_t result = aHolderObject::init(x, y, w, h, name);
  if (result != 0) return result;
  clock = new aObject;
  if (clock == nullptr) Fatal(0, "Not enough memory to allocate clock.", nullptr);
  Font* font = lineFont;
  font->scale = 1.5f;
  font->scaled = 1;
  int32_t high;
  // whiteFont tested, lineFont measured, as written.
  if (guiFonts.whiteFont == nullptr) {
    high = 0x18;
  } else {
    uint8_t letter = font->height;
    if (font->scaled != 0) letter = uint8_t(crt_ftol(std::floor(double(letter) * double(font->scale))));
    high = letter + 4;
  }
  clock->init(0, 0, 0x28, high, nullptr);
  clock->setBackColor(0x10);
  Retile();
  setDepth(-50);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006ada70 ?destroy@aMainWindow@@UAEXXZ (aMainWindow::destroy)
void aMainWindow::destroy() {
  if (clock != nullptr) {
    clock->destroy();
    delete clock;
    clock = nullptr;
  }
  aHolderObject::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006adab0 ?handleEvent@aMainWindow@@UAEXPAVaEvent@@@Z (aMainWindow::handleEvent)
// The screen's size changed (0x12): resized to it.
void aMainWindow::handleEvent(aEvent* event) {
  if (event->type == 0x12) {
    const int32_t h = application->height();
    const int32_t w = application->width();
    resize(w, h);
  }
  aObject::handleEvent(event);
}

// MCX.EXE 2.99.7.2601 @ 0x006adaf0 ?display@aMainWindow@@UAEXXZ (aMainWindow::display)
// The panes, then, in a mission with a time limit, the clock redrawn whenever actualTime moved: the minutes and
// seconds left in white, "00:00" in red once the time is up.
void aMainWindow::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  aHolderObject::display();
  // FIX (A): no scenario (the original reads its time limit through null).
  if (events.scenario == nullptr || events.scenario->timeLimit == 0) return;
  if (x87Equal(double(clockTime), double(events.actualTime))) return;
  clockTime = events.actualTime;
  aObject* c = clock;
  VFX_pane_wipe(c->port()->frame(), c->backColor());
  c->drawBox(0x1f, -1, -1, -1, -1);
  Font* font = lineFont;
  uint32_t letter = font->height;
  font->scaled = 1;
  font->scale = 1.5f;
  if (font->scaled != 0)
    letter = uint32_t(int32_t(int16_t(crt_ftol(std::floor(double(int32_t(letter)) * double(font->scale))))));
  const int32_t high = c->height();
  const double left = double(events.scenario->timeLimit) - double(events.actualTime);
  char text[32];  // FIX (A): the original's 8 bytes on the stack, overrun from 10,000 minutes on
  int32_t color;
  int32_t room;
  PANE* pane;
  if (!(left >= 0.0)) {
    std::snprintf(text, sizeof text, "00:00");
    room = c->width() - font->printWidth(text, 0);
    pane = c->port()->frame();
    color = 0xef;
  } else {
    const int16_t minutes = int16_t(crt_ftol(std::floor(left * double(0.016666668f))));
    const int16_t seconds = int16_t(crt_ftol(std::floor(std::fmod(left, 60.0))));
    std::snprintf(text, sizeof text, "%02i:%02i", int32_t(minutes), int32_t(seconds));
    room = lineFont->printWidth(text, 0);
    room = c->width() - room;
    pane = c->port()->frame();
    color = 0x1f;
  }
  lineFont->print(room / 2 + 1, (high - int32_t(letter & 0xff)) / 2 + 2, text, color, pane);
}

// MCX.EXE 2.99.7.2601 @ 0x006add10 ?Retile@aMainWindow@@UAEXXZ (aMainWindow::Retile)
// The panes laid out, then the clock put 2 pixels in from the active pane's right edge, 2 down.
void aMainWindow::Retile() {
  aHolderObject::Retile();
  aObject* pane = GetActivePane();
  if (pane != nullptr) clock->moveTo((-2 - clock->width()) + pane->right(), 2, 0);
}

// MCX.EXE 2.99.7.2601 @ 0x006add70 ?SetVertical@aMainWindow@@UAEXH@Z (aMainWindow::SetVertical)
void aMainWindow::SetVertical(int32_t on) {
  vertical = on;
  Retile();
}

// MCX.EXE 2.99.7.2601 @ 0x006add90 ?SetTiled@aMainWindow@@UAEXH@Z (aMainWindow::SetTiled)
// Tiling shows the other pane, so its camera is activated first; untiling deactivates it after.
void aMainWindow::SetTiled(int32_t on) {
  // FIX (A): a pane with no camera (the original calls through null), here and below.
  if (on != 0 && GetInactivePane() != nullptr) {
    if (Camera* cam = GetInactivePane()->GetCamera()) cam->activate();
  }
  aHolderObject::SetTiled(on);
  if (on == 0 && GetInactivePane() != nullptr) {
    if (Camera* cam = GetInactivePane()->GetCamera()) cam->deactivate();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006ade00 ?ZoomActivePane@aMainWindow@@QAEXXZ (aMainWindow::ZoomActivePane)
// The active pane's camera toggled as the view window's zoom key does.
void aMainWindow::ZoomActivePane() {
  if (activePane < 0) return;
  // FIX (A): a pane number past the two, or an empty pane (the original reads past the panes or through null).
  if (activePane > 1 || panes[activePane] == nullptr) return;
  Camera* cam = panes[activePane]->GetCamera();
  if (cam == nullptr) return;
  if (only45Pixel == 0 && events.gamePaused == 0 && events.gameAsked == 0 && events.MPlayer == nullptr) {
    cam->cameraScale = cam->cameraScale != 100 ? 100 : 1;
    cam->fieldB0 = 1;
    Terrain::forceRedraw = 1;
    return;
  }
  cam->cameraScale = 1;
  cam->fieldB0 = 1;
  Terrain::forceRedraw = 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006ade90 ?SetActivePane@aMainWindow@@UAEXPAVaObject@@@Z (aMainWindow::SetActivePane)
// The holder's, then the active pane asked for and not used.
void aMainWindow::SetActivePane(aObject* pane) {
  aHolderObject::SetActivePane(pane);
  GetActivePane();
}

// The hooks the windows fill (useViewWindows).
namespace {
// Camera::init(FIT)'s view window (0x006adf50, from its window part): a viewWindow, in a window of its own (an
// aEmptyTitleWindow with its zoom and close buttons and the resize corner) or, for the FIT's MainWindow, a pane of
// mainHolder (made the first time), added only for a ready camera.
int32_t makeViewWindow(Camera* camera, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom,
                       int32_t cameraId) {
  auto* view = new viewWindow;
  camera->window = view;
  if (view == nullptr) return -0x303fffe;
  const int32_t x = int32_t(left), y = int32_t(top), w = int32_t(right - left), h = int32_t(bottom - top);
  aEmptyTitleWindow* own = nullptr;
  if (camera->mainWindow == 0) {
    own = new aEmptyTitleWindow;
    if (own == nullptr) return -0x303fffe;
    const int32_t result = own->init(x, y, w, h, nullptr);
    if (result != 0) return result;
    if (own->titleBar != nullptr) own->titleBar->showZoomButton(1);
    if (own->resizeArea != nullptr) own->resizeArea->ShowGUIWindow(1);
    if (own->titleBar != nullptr) own->titleBar->showCloseButton(1);
  } else if (mainHolder == nullptr) {
    auto* holder = new aMainWindow;
    mainHolder = holder;
    if (holder == nullptr) return -0x303fffe;
    const int32_t result = holder->init();
    if (result != 0) return result;
  }
  const int32_t result = view->init(x, y, w, h, nullptr);
  if (result != 0) return result;
  view->field58 = 4;
  if (camera->mainWindow == 0) {
    own->AddPane(view);
    view->moveTo(0, 0, 0);
  } else {
    if (camera->ready != 0) mainHolder->AddPane(view);
    view->inMainHolder = 1;
    view->field58 = 4;
  }
  camera->id = cameraId;
  view->setWindowCamera(camera);
  return 0;
}

viewWindow* viewOf(Camera* camera) { return static_cast<viewWindow*>(static_cast<aObject*>(camera->window)); }
}  // namespace

void useViewWindows() {
  cameraHooks.makeWindow = makeViewWindow;
  // activate's (0x006afa70): the window's holder put back on the screen, then the window drawn.
  cameraHooks.showWindow = [](Camera* camera) {
    viewWindow* view = viewOf(camera);
    // FIX (A): no window (the original draws through null).
    if (view == nullptr) return;
    if (view->parent != nullptr) events.screenWindow->addChild(view->parent);
    view->draw();
  };
  cameraHooks.windowPane = [](Camera* camera) { return viewOf(camera)->frame(); };
  // render's (0x006af420): the last event's point in the object it went to.
  cameraHooks.circlePoint = [](Camera* camera, int32_t& x, int32_t& y) {
    viewWindow* view = viewOf(camera);
    aObject* object = view->lastEvent.object;
    if (object == nullptr) return int32_t(0);
    y = view->lastEvent.y - object->globalY();
    x = view->lastEvent.x - object->globalX();
    return int32_t(1);
  };
  // The camera list's (0x006b0cc0, 0x006b0a80).
  cameraHooks.destroyWindow = [](Camera* camera) {
    viewWindow* view = viewOf(camera);
    view->destroy();
    delete view;
  };
  cameraHooks.destroyMainHolder = [] {
    if (mainHolder == nullptr) return;
    mainHolder->destroy();
    delete mainHolder;
    mainHolder = nullptr;
  };
  // ScrollScreen's (0x00611cd0).
  scrollHooks.mainCamera = []() -> Camera* {
    if (mainHolder == nullptr || mainHolder->GetActivePane() == nullptr) return nullptr;
    return mainHolder->GetActivePane()->GetCamera();
  };
  scrollHooks.viewPoint = [](Camera* camera) -> vector_2d* {
    return camera->window != nullptr ? &viewOf(camera)->boxFrom : nullptr;
  };
}
