// L:\mcx\Camera\Camlist.cpp: the camera list. docs/camera.md, "The camera list".
#include "Camera/camlist.h"

#include <cctype>
#include <cstdio>
#include <cstring>

#include "Camera/camera.h"
#include "Lib/Cident.h"
#include "Lib/Heap.h"
#include "Lib/Inifile.h"
#include "Terrain/terrain.h"
#include "Vfx/canvas.h"

CameraList* cameraList = nullptr;
char cameraPath[80];

namespace {
constexpr int32_t CAMERA_NOT_FOUND = int32_t(0xcabb0001);   // remove: not in the list
constexpr int32_t CAMERA_GONE = int32_t(0xcabb0002);        // a camera's update: it ended (update goes back)
constexpr int32_t CAMERA_NO_BLOCK = int32_t(0xcabb0003);    // init: neither Camera<n> nor ObjectCamera<n>
constexpr int32_t CAMERA_NO_HEAP = int32_t(0xcabb0004);     // init: no memory for the heap
constexpr int32_t CAMERA_TOO_MANY = int32_t(0xcabb0005);    // init: NumCameras over 4

// A name against a camera's (+0xc8, 8 bytes): equal up to the first NUL, or in all 8 bytes.
bool sameName(const char* name, const uint8_t* cameraName) {
  for (int i = 0; i < 8; i++) {
    if (uint8_t(name[i]) != cameraName[i]) return false;
    if (name[i] == 0) return true;
  }
  return true;
}

// _strupr in place. FIX (A): at most the name's 8 bytes (the original runs to a NUL; nothing ever writes the name,
// so it is always the constructor's 8 zero bytes).
void upperName(uint8_t* name) {
  for (int i = 0; i < 8 && name[i] != 0; i++) name[i] = uint8_t(std::toupper(name[i]));
}

Camera* cameraOf(Link* l) { return static_cast<CameraNode*>(l)->camera; }
}  // namespace

void* CameraList::operator new(size_t size) noexcept { return heapObjectNew(systemHeap, size, 0x28); }
void CameraList::operator delete(void* p) { heapObjectDelete(systemHeap, p); }

CameraList::~CameraList() {
  destroy();
  Kill();
}

// The cameras let go, then their heap; the scale table (in that heap) and the pause and asked shapes forgotten, and
// the interface's main window let go (a hook: the interface's, step 5).
void CameraList::destroy() {
  destroying = 1;
  removeAll();
  ::operator delete(field18);
  field18 = nullptr;
  if (heap != nullptr) delete heap;
  heap = nullptr;
  cameraHeap = nullptr;  // the port's copy of +0x1c (Camera::operator new reads it)
  currentClass = -1;
  current = nullptr;
  lastCamera = nullptr;
  scaleTable = nullptr;
  // FIX (A): their registrations for the shape drawing dropped with them (loadShape's, camera.cpp).
  if (pauseShape != nullptr) sprites::forgetTable(pauseShape);
  if (askedShape != nullptr) sprites::forgetTable(askedShape);
  pauseShape = nullptr;
  askedShape = nullptr;
  if (cameraHooks.destroyMainHolder) cameraHooks.destroyMainHolder();
}

namespace {
// The fields the list's inline constructor doesn't write hold its block's bytes (a fresh heap's 0xff fill, or what
// an earlier block left) until something writes them: render, update, or Camera::init's window or object-camera
// keys. The port's camera lives outside its block, so they're copied from it (docs/camera.md, "The camera list").
void leftFromBlock(Camera* c) {
  const uint8_t* b = cameraHeap->at(heapObjectAddress(cameraHeap, c));
  auto f = [b](uint32_t off) {
    float v;
    std::memcpy(&v, b + off, 4);
    return v;
  };
  auto i = [b](uint32_t off) {
    int32_t v;
    std::memcpy(&v, b + off, 4);
    return v;
  };
  c->lastScreen100 = {f(0x34), f(0x38)};
  c->lastScreen50 = {f(0x3c), f(0x40)};
  c->mainWindow = i(0x58);
  c->partNumber = i(0x60);
  c->objectClassId = i(0x64);
  std::memcpy(c->field6c, b + 0x6c, sizeof c->field6c);
  c->scrollFrom = {f(0x90), f(0x94), f(0x98)};
  c->id = i(0xd0);
}
}  // namespace

// The cameras' heap made, then each of the FIT's NumCameras (at most 4): Camera<n>, or ObjectCamera<n> (one that
// follows an object) when there is no Camera<n> (or no memory for one). Each is made with the constructor's
// defaults, read from its block (Camera::init, id n + 1) and added. A camera whose init fails is left made, not
// added.
int32_t CameraList::init(const char* fitName, uint32_t heapSize) {
  heap = new UserHeap;
  cameraHeap = heap;
  if (heap == nullptr) return CAMERA_NO_HEAP;
  int32_t result = heap->init(heapSize, nullptr);
  if (result != 0) return result;
  FullPathFileName name;
  name.init(cameraPath, fitName, ".fit");
  FitIniFile fit;
  result = fit.open(name, READ, 50);
  if (result != 0 || (result = fit.seekBlock("CameraInfo")) != 0) return result;
  if ((result = fit.readIdULong("NumCameras", numCameras)) != 0) return result;
  if (numCameras > 4) return CAMERA_TOO_MANY;
  int32_t n = 0;
  if (int32_t(numCameras) > 0) {
    do {
      char block[28];
      std::snprintf(block, sizeof block, "Camera%d", n);
      Camera* camera = nullptr;
      int32_t hasTarget;
      if (fit.seekBlock(block) == 0 && (camera = new Camera) != nullptr) {
        hasTarget = 0;
      } else {
        std::snprintf(block, sizeof block, "ObjectCamera%d", n);
        if (fit.seekBlock(block) != 0) return CAMERA_NO_BLOCK;
        camera = new Camera;
        hasTarget = 1;
        if (camera == nullptr) return CAMERA_NO_BLOCK;
      }
      // The inline constructor: Camera::init's defaults (the same values), and the fields it leaves as the block's.
      camera->Camera::init();
      leftFromBlock(camera);
      n++;
      if ((result = camera->init(&fit, hasTarget, n)) != 0) return result;
      add(camera);
    } while (n < int32_t(numCameras));
  }
  return 0;
}

// Always 0 (a link that couldn't be made is added as none: AddToTail ignores it).
int32_t CameraList::add(Camera* camera) {
  auto* node = new CameraNode;
  node->camera = camera;
  AddToTail(node);
  return 0;
}

// The camera's link let go (not the camera); nothing while destroying.
int32_t CameraList::remove(Camera* camera) {
  if (destroying != 0) return 0;
  Link* l = nullptr;
  Link* prev = nullptr;
  int32_t more = Traverse(l);
  while (true) {
    if (more == 0) return CAMERA_NOT_FOUND;
    if (cameraOf(l) == camera) break;
    prev = l;
    more = Traverse(l);
  }
  Destroy(l, prev);
  return 0;
}

// By name: the first 7 letters given, uppercased, against each camera's name, which is uppercased in place first.
// The last camera looked at when none matches is not returned: none is.
Camera* CameraList::find(const char* name) {
  Link* l = nullptr;
  int32_t more = Traverse(l);
  while (more != 0) {
    Camera* camera = cameraOf(l);
    upperName(camera->fieldC8);
    char wanted[8];
    std::strncpy(wanted, name, 7);
    wanted[7] = 0;
    for (char& c : wanted) c = char(std::toupper(uint8_t(c)));
    if (sameName(wanted, camera->fieldC8)) return camera;
    more = Traverse(l);
  }
  return nullptr;
}

// By class, and by name (as written, no case changed) when one is given.
Camera* CameraList::find(int32_t cameraClass, const char* name) {
  Link* l = nullptr;
  int32_t more = Traverse(l);
  while (more != 0) {
    Camera* camera = cameraOf(l);
    if (camera->mode == cameraClass && (name == nullptr || sameName(name, camera->fieldC8))) return camera;
    more = Traverse(l);
  }
  return nullptr;
}

// The next camera of the class after `camera`, wrapping around to the ones before it. A camera not in the list:
// every camera of the class from the head (twice over), the first found.
Camera* CameraList::findNext(Camera* camera, int32_t cameraClass) {
  Link* l = nullptr;
  int32_t more = Traverse(l);
  Link* at = l;
  while (more != 0 && cameraOf(at) != camera) {
    more = Traverse(l);
    at = l;
  }
  l = at;
  more = Traverse(l);
  while (more != 0) {
    if (cameraOf(l)->mode == cameraClass) return cameraOf(l);
    more = Traverse(l);
  }
  l = nullptr;
  more = Traverse(l);
  while (more != 0 && l != at) {
    if (cameraOf(l)->mode == cameraClass) return cameraOf(l);
    more = Traverse(l);
  }
  return nullptr;
}

// Every camera let go (the inline destructor: its view window let go, a hook, the interface's) with its link.
void CameraList::removeAll() {
  Link* l = nullptr;
  int32_t more = Traverse(l);
  while (more != 0) {
    Camera* camera = cameraOf(l);
    if (camera != nullptr) {
      if (camera->window != nullptr) {
        if (cameraHooks.destroyWindow) cameraHooks.destroyWindow(camera);
        camera->window = nullptr;
      }
      camera->partNumber = 0;
      camera->objectClassId = -1;
      delete camera;
    }
    Destroy(l, nullptr);
    l = nullptr;
    more = Traverse(l);
  }
  current = nullptr;
}

// Every ready camera activated; the first that activates is shown.
Camera* CameraList::activateAllReady() {
  current = nullptr;
  Link* l = nullptr;
  int32_t more = Traverse(l);
  while (more != 0) {
    Camera* camera = cameraOf(l);
    if (camera->ready != 0 && camera->activate() == 0 && current == nullptr) current = camera;
    more = Traverse(l);
  }
  return current;
}

// The camera of that name activated when it isn't active, and shown when none is; returned even when its activate
// failed.
Camera* CameraList::activate(const char* name) {
  Link* l = nullptr;
  int32_t more = Traverse(l);
  while (more != 0) {
    Camera* camera = cameraOf(l);
    if (sameName(name, camera->fieldC8)) {
      if (camera->active == 0 && camera->activate() == 0 && current == nullptr) current = camera;
      return camera;
    }
    more = Traverse(l);
  }
  return nullptr;
}

// The same by class (and name when given); none when its activate fails.
Camera* CameraList::activate(int32_t cameraClass, const char* name) {
  Link* l = nullptr;
  int32_t more = Traverse(l);
  while (true) {
    if (more == 0) return nullptr;
    Camera* camera = cameraOf(l);
    if (camera->mode == cameraClass && (name == nullptr || sameName(name, camera->fieldC8))) break;
    more = Traverse(l);
  }
  Camera* camera = cameraOf(l);
  if (camera->active == 0) {
    if (camera->activate() != 0) return nullptr;
    if (current == nullptr) current = camera;
  }
  return camera;
}

void CameraList::deactivateAll() {
  Link* l = nullptr;
  int32_t more = Traverse(l);
  while (more != 0) {
    if (cameraOf(l)->active != 0) cameraOf(l)->deactivate();
    more = Traverse(l);
  }
  current = nullptr;
}

// Every active camera of that name deactivated; none is shown when it was.
void CameraList::deactivate(const char* name) {
  Link* l = nullptr;
  int32_t more = Traverse(l);
  while (more != 0) {
    Camera* camera = cameraOf(l);
    if (sameName(name, camera->fieldC8) && camera->active != 0) {
      camera->deactivate();
      if (camera == current) current = nullptr;
    }
    more = Traverse(l);
  }
}

// The first camera of the class (and name) shown, unless that class is shown already.
int32_t CameraList::changeCamera(int32_t cameraClass, const char* name) {
  if (currentClass != cameraClass) {
    Camera* camera = find(cameraClass, name);
    if (camera != nullptr) return changeCamera(camera);
  }
  return 0;
}

// The camera shown deactivated and `camera` activated; shown when that succeeds (the old one kept to go back to).
int32_t CameraList::changeCamera(Camera* camera) {
  int32_t result = 0;
  Camera* old = current;
  if (old != camera && camera != nullptr) {
    if (old != nullptr) old->deactivate();
    result = camera->activate();
    if (result == 0) {
      lastCamera = old;
      current = camera;
      currentClass = camera->mode;
    }
  }
  return result;
}

// The frame's view: the terrain's block lists cleared, then each active camera of that view window drawn as the
// eye.
void CameraList::renderView(void* window) {
  clearMoverList();
  clearList();
  Link* l = nullptr;
  int32_t more = Traverse(l);
  Camera* saved = eye;
  while (more != 0) {
    eye = cameraOf(l);
    if (eye->active != 0 && eye->window == window) eye->render();
    eye = saved;
    more = Traverse(l);
  }
  eye = saved;
}

// Each active camera's update. One that ended (CAMERA_GONE) is deactivated; when it was shown, the one before it is
// shown again if it activates. The last active camera's answer.
int32_t CameraList::update() {
  int32_t result = 0;
  Link* l = nullptr;
  int32_t more = Traverse(l);
  if (more == 0) return 0;
  do {
    Camera* camera = cameraOf(l);
    if (camera->active != 0 && (result = camera->update()) == CAMERA_GONE) {
      camera->deactivate();
      if (camera == current && lastCamera != nullptr && (result = lastCamera->activate()) == 0) {
        current = lastCamera;
        lastCamera = nullptr;
      }
    }
    more = Traverse(l);
  } while (more != 0);
  return result;
}

Camera* CameraList::findCameraFromIDNumber(int32_t id) {
  Link* l = nullptr;
  for (int32_t more = Traverse(l); more != 0; more = Traverse(l))
    if (cameraOf(l)->id == id) return cameraOf(l);
  return nullptr;
}

// The camera following that object.
Camera* CameraList::findCameraFromObject(void* object) {
  if (object == nullptr) return nullptr;
  Link* l = nullptr;
  for (int32_t more = Traverse(l); more != 0; more = Traverse(l))
    if (cameraOf(l)->target == object) return cameraOf(l);
  return nullptr;
}

// The first camera not active.
Camera* CameraList::findNextAvailable() {
  Link* l = nullptr;
  for (int32_t more = Traverse(l); more != 0; more = Traverse(l))
    if (cameraOf(l)->active == 0) return cameraOf(l);
  return nullptr;
}

// Meant to find the ready, active camera whose window is on top (the window's vtable +0x88). As written, the window
// compared with is read from address 0xdc (the top camera so far, always none, its +0xdc): the original faults on
// the first ready, active camera. FIX (A): none is returned there instead. Otherwise the answer is reset for each
// camera, so it could only have been the last one's.
Camera* CameraList::findTopCameraWindow() {
  Link* l = nullptr;
  int32_t more = Traverse(l);
  if (more == 0) return nullptr;
  Camera* top;
  do {
    top = nullptr;
    Camera* camera = cameraOf(l);
    if (camera->ready != 0 && camera->active != 0) return nullptr;
    more = Traverse(l);
  } while (more != 0);
  return top;
}
