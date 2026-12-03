#pragma once
// The camera list (the original's L:\mcx\Camera\Camlist.cpp and camera\camlist.h): the mission's cameras, read from
// its camera FIT, the one shown, and their activating, updating and drawing. MC1-48. docs/camera.md, "The camera
// list".
#include <cstddef>
#include <cstdint>

#include "Lib/LList.h"

class Camera;
class UserHeap;

// A camera's link in the list (0xc bytes, vtable CameraNode's, from the C library's new).
struct CameraNode : Link {
  Camera* camera = nullptr;  // +0x08
  // MCX.EXE 2.99.7.2601 @ 0x006b09a0 ??_ECameraNode@@UAEPAXI@Z (CameraNode's deleting destructor)
  // Only the link: the camera stays.
  ~CameraNode() override = default;
};

// The list (0x28 bytes, vtable 0x007841dc, from systemHeap), made by Scenario::init with its inline constructor.
// A camera's class is its mode (+0x44).
class CameraList : public LinkedList {
 public:
  int32_t currentClass = -1;      // +0x0c the class of the camera shown (changeCamera's)
  Camera* lastCamera = nullptr;   // +0x10 the camera shown before it (update goes back to it)
  Camera* current = nullptr;      // +0x14 the camera shown
  void* field18 = nullptr;        // +0x18 let go by destroy; nothing sets it
  UserHeap* heap = nullptr;       // +0x1c the cameras' heap (init's): cameraHeap
  uint32_t numCameras = 0;        // +0x20 the FIT's NumCameras, at most 4
  int32_t destroying = 0;         // +0x24 set by destroy: remove does nothing then

  // MCX.EXE 2.99.7.2601 @ 0x006b02f0 ??2CameraList@@SAPAXI@Z (CameraList::operator new, from systemHeap)
  static void* operator new(size_t size) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x006b0310 ??3CameraList@@SAXPAX@Z (CameraList::operator delete)
  static void operator delete(void* p);
  CameraList() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00736820 ??_ECameraList@@UAEPAXI@Z (CameraList's deleting destructor)
  virtual ~CameraList();

  // MCX.EXE 2.99.7.2601 @ 0x006b0330 ?destroy@CameraList@@QAEXXZ (CameraList::destroy)
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x006b03c0 ?init@CameraList@@QAEJPADJ@Z (CameraList::init)
  int32_t init(const char* fitName, uint32_t heapSize);
  // MCX.EXE 2.99.7.2601 @ 0x006b0950 ?add@CameraList@@QAEJPAVCamera@@@Z (CameraList::add)
  int32_t add(Camera* camera);
  // MCX.EXE 2.99.7.2601 @ 0x006b09d0 ?remove@CameraList@@QAEJPAVCamera@@@Z (CameraList::remove)
  int32_t remove(Camera* camera);
  // MCX.EXE 2.99.7.2601 @ 0x006b0a30 ?find@CameraList@@QAEPAVCamera@@PAD@Z (CameraList::find)
  Camera* find(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x006b0b20 ?find@CameraList@@QAEPAVCamera@@W4CameraClass@@PAD@Z (CameraList::find)
  Camera* find(int32_t cameraClass, const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x006b0c10 ?findNext@CameraList@@QAEPAVCamera@@PAV2@W4CameraClass@@@Z
  Camera* findNext(Camera* camera, int32_t cameraClass);
  // MCX.EXE 2.99.7.2601 @ 0x006b0cc0 ?removeAll@CameraList@@QAEXXZ (CameraList::removeAll)
  void removeAll();
  // MCX.EXE 2.99.7.2601 @ 0x006b0d60 ?activateAllReady@CameraList@@QAEPAVCamera@@XZ (CameraList::activateAllReady)
  Camera* activateAllReady();
  // MCX.EXE 2.99.7.2601 @ 0x006b0dd0 ?activate@CameraList@@QAEPAVCamera@@PAD@Z (CameraList::activate)
  Camera* activate(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x006b0ee0 ?activate@CameraList@@QAEPAVCamera@@W4CameraClass@@PAD@Z (CameraList::activate)
  Camera* activate(int32_t cameraClass, const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x006b1000 ?deactivateAll@CameraList@@QAEXXZ (CameraList::deactivateAll)
  void deactivateAll();
  // MCX.EXE 2.99.7.2601 @ 0x006b1050 ?deactivate@CameraList@@QAEXPAD@Z (CameraList::deactivate)
  void deactivate(const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x006b1150 ?changeCamera@CameraList@@QAEJW4CameraClass@@PAD@Z (CameraList::changeCamera)
  int32_t changeCamera(int32_t cameraClass, const char* name);
  // MCX.EXE 2.99.7.2601 @ 0x006b1190 ?changeCamera@CameraList@@QAEJPAVCamera@@@Z (CameraList::changeCamera)
  int32_t changeCamera(Camera* camera);
  // MCX.EXE 2.99.7.2601 @ 0x006b11e0 ?renderView@CameraList@@QAEXPAVaObject@@@Z (CameraList::renderView)
  void renderView(void* window);
  // MCX.EXE 2.99.7.2601 @ 0x006b1260 ?update@CameraList@@QAEJXZ (CameraList::update)
  int32_t update();
  // MCX.EXE 2.99.7.2601 @ 0x006b12f0 ?findCameraFromIDNumber@CameraList@@QAEPAVCamera@@J@Z
  Camera* findCameraFromIDNumber(int32_t id);
  // MCX.EXE 2.99.7.2601 @ 0x006b1340 ?findCameraFromObject@CameraList@@QAEPAVCamera@@PAVBaseObject@@@Z
  Camera* findCameraFromObject(void* object);
  // MCX.EXE 2.99.7.2601 @ 0x006b1390 ?findNextAvailable@CameraList@@QAEPAVCamera@@XZ (CameraList::findNextAvailable)
  Camera* findNextAvailable();
  // MCX.EXE 2.99.7.2601 @ 0x006b13e0 ?findTopCameraWindow@CameraList@@QAEPAVCamera@@XZ
  // Never called; preserved.
  Camera* findTopCameraWindow();
};

extern CameraList* cameraList;  // 0x007f0948
extern char cameraPath[80];     // 0x0079438c system.cfg's cameraPath ("data\cameras\")
