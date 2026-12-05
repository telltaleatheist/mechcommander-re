#pragma once
// The camera's windows (the original's L:\mcx\Camera\Camera.cpp, its window half): the view window each camera
// draws into, and the interface's main window (mainHolder), the holder of the one or two view panes with the
// mission clock in the corner. docs/camera.md.
#include <cstdint>

#include "Lib/cvmath.h"
#include "gui/asystem.h"
#include "gui/awindow.h"
#include "gui/events.h"

class Camera;

// A camera's view window (vtable 0x0078054c, 0x500 bytes). Made as an aTitleWindow (its constructor and its
// deleting destructor's destroy), but its init, destroy, resize and handleEvent go to aObject's: no title bar or
// edges are ever made.
class viewWindow : public aTitleWindow {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x500); }
  viewWindow() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006ae4f0 ??_GviewWindow@@UAEPAXI@Z (viewWindow::`scalar deleting destructor')
  // aTitleWindow's: its destroy, then aObject's destructor.
  ~viewWindow() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x006ad150 ?init@viewWindow@@UAEJJJJJPAD@Z (viewWindow::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad1b0 ?destroy@viewWindow@@UAEXXZ (viewWindow::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad1e0 ?handleEvent@viewWindow@@UAEXPAVaEvent@@@Z (viewWindow::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad4e0 ?resize@viewWindow@@UAEXJJ@Z (viewWindow::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad5f0 ?display@viewWindow@@UAEXXZ (viewWindow::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x006ad800 ?leave@viewWindow@@UAEXXZ (viewWindow::leave)
  void leave() override;
  using aObject::drawBox;
  // MCX.EXE 2.99.7.2601 @ 0x006ad860 ?drawBox@viewWindow@@UAEXEJJJJ@Z (viewWindow::drawBox)
  void drawBox(uint8_t color, int32_t left, int32_t top, int32_t right, int32_t bottom) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ae4e0 ?GetCamera@viewWindow@@UAEPAVCamera@@XZ (viewWindow::GetCamera)
  Camera* GetCamera() override { return camera; }

  // Not virtual.
  // MCX.EXE 2.99.7.2601 @ 0x006ad820 ?setWindowCamera@viewWindow@@QAEXPAVCamera@@@Z (viewWindow::setWindowCamera)
  void setWindowCamera(Camera* cam);

  // The interface's drag box (step 5 sets it): drawn by display while either far corner is not 0. ScrollScreen keeps
  // boxFrom on the same place of the map while the view scrolls.
  vector_2d boxFrom{};             // +0x4c0
  vector_2d boxTo{};               // +0x4c8
  Camera* camera = nullptr;        // +0x4d0
  int32_t inMainHolder = 0;        // +0x4d4 a pane of mainHolder: its events go to the interface first
  aEvent lastEvent{};              // +0x4d8 a copy of the last event handled (init clears only its object, +0x4dc)
};

// The interface's main window (vtable 0x007803e4, 0x4c8 bytes), mainHolder: the screen-sized holder of the view
// panes, with a small clock window at the top right of the active pane counting down the mission's time limit.
class aMainWindow : public aHolderObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c8); }
  aMainWindow() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006ae520 ??_GaMainWindow@@UAEPAXI@Z (aMainWindow::`scalar deleting destructor')
  ~aMainWindow() override = default;
  using aHolderObject::init;
  // MCX.EXE 2.99.7.2601 @ 0x006ad980 ?init@aMainWindow@@UAEJJJJJPAD@Z (aMainWindow::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ada70 ?destroy@aMainWindow@@UAEXXZ (aMainWindow::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x006adab0 ?handleEvent@aMainWindow@@UAEXPAVaEvent@@@Z (aMainWindow::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x006adaf0 ?display@aMainWindow@@UAEXXZ (aMainWindow::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x006add90 ?SetTiled@aMainWindow@@UAEXH@Z (aMainWindow::SetTiled)
  void SetTiled(int32_t on) override;
  // MCX.EXE 2.99.7.2601 @ 0x006add10 ?Retile@aMainWindow@@UAEXXZ (aMainWindow::Retile)
  void Retile() override;
  // MCX.EXE 2.99.7.2601 @ 0x006add70 ?SetVertical@aMainWindow@@UAEXH@Z (aMainWindow::SetVertical)
  void SetVertical(int32_t on) override;
  // MCX.EXE 2.99.7.2601 @ 0x006ade90 ?SetActivePane@aMainWindow@@UAEXPAVaObject@@@Z (aMainWindow::SetActivePane)
  void SetActivePane(aObject* pane) override;

  // Not virtual.
  // MCX.EXE 2.99.7.2601 @ 0x006ad940 ?init@aMainWindow@@QAEJXZ (aMainWindow::init)
  int32_t init();
  // MCX.EXE 2.99.7.2601 @ 0x006ade00 ?ZoomActivePane@aMainWindow@@QAEXXZ (aMainWindow::ZoomActivePane)
  void ZoomActivePane();

  aObject* clock = nullptr;  // +0x4c0 the mission clock's window
  float clockTime = 0;       // +0x4c4 actualTime when the clock was last drawn (init: -1)
};

extern aMainWindow* mainHolder;  // 0x007f0924

// viewWindow::display's last drag box drawn (statics of Camera.cpp's), wiped once when the box goes.
struct ViewBoxDrawn {
  int32_t x0 = 0;     // 0x007f090c
  int32_t y0 = 0;     // 0x007f0910
  int32_t x1 = 0;     // 0x007f0508
  int32_t y1 = 0;     // 0x007f0504
  int32_t drawn = 0;  // 0x007f0938
};
extern ViewBoxDrawn viewBoxDrawn;

// MCX.EXE 2.99.7.2601 @ 0x006ad930 ?ToggleZoom@@YAXXZ (ToggleZoom)
void ToggleZoom();

// The camera hooks the windows fill (cameraHooks' makeWindow, showWindow, windowPane, circlePoint, destroyWindow,
// destroyMainHolder, and ScrollScreen's mainCamera and viewPoint), for the game to install once its interface is
// ported (step 5: nothing calls it yet); the tests keep their own stand-ins.
void useViewWindows();
