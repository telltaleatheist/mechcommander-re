#pragma once
// A movie on the screen (the original's aSmackerWindow, G:\mcx\gui\Awindow.cpp, 0x4c0 bytes): an aObject that draws
// a Smacker movie a frame at a time, as fast as the movie's rate lets it, and ends itself after the last.
// docs/movies.md.
#include <cstdint>

#include "gui/aobject.h"

struct Smack;
struct PANE;

class aSmackerWindow : public aObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0061b310 ??0aSmackerWindow@@QAE@XZ (aSmackerWindow::aSmackerWindow)
  aSmackerWindow() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0061b350 ??_GaSmackerWindow@@UAEPAXI@Z (aSmackerWindow::`vector deleting destructor')
  ~aSmackerWindow() override = default;

  // The vtable (0x0077bce0): aObject's, with these over it and one slot more.
  // MCX.EXE 2.99.7.2601 @ 0x0061b550 ?destroy@aSmackerWindow@@UAEXXZ (aSmackerWindow::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0061b340 ?resize@aSmackerWindow@@UAEXJJ@Z (aSmackerWindow::resize): nothing.
  void resize(int32_t, int32_t) override {}
  // MCX.EXE 2.99.7.2601 @ 0x0061b8c0 ?draw@aSmackerWindow@@UAEXXZ (aSmackerWindow::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x0061b910 ?findObject@aSmackerWindow@@UAEPAVaObject@@JJ@Z (aSmackerWindow::findObject):
  // never under the cursor.
  aObject* findObject(int32_t, int32_t) override { return nullptr; }
  // MCX.EXE 2.99.7.2601 @ 0x0061b690 ?display@aSmackerWindow@@UAEXXZ (aSmackerWindow::display)
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x0061b610 ?checkSmackerPalette@aSmackerWindow@@UAEXXZ (aSmackerWindow::checkSmackerPalette)
  void checkSmackerPalette() override;
  // MCX.EXE 2.99.7.2601 @ 0x0061b5e0 ?endSmackerMovie@aSmackerWindow@@UAEXXZ (aSmackerWindow::endSmackerMovie)
  // (vtable +0x134, its own slot)
  virtual void endSmackerMovie();

  // Not virtual.
  // MCX.EXE 2.99.7.2601 @ 0x0061b380 ?init@aSmackerWindow@@QAEJPAUtagRECT@@PAUtagPOINT@@@Z (aSmackerWindow::init)
  int32_t init(const GuiRect* r, const GuiPoint* at);
  using aObject::init;
  // MCX.EXE 2.99.7.2601 @ 0x0061b3c0 ?startSmackerMovie@aSmackerWindow@@QAEJPAUSmackTag@@H@Z
  // (aSmackerWindow::startSmackerMovie)
  int32_t startSmackerMovie(Smack* movie, int32_t fullScreen);
  // MCX.EXE 2.99.7.2601 @ 0x0061b8d0 ?doAdvance@aSmackerWindow@@QAEHXZ (aSmackerWindow::doAdvance)
  int32_t doAdvance();

  // The fields, after aObject's.
  Smack* smack = nullptr;        // +0x4ac the movie (SmackOpen's)
  int32_t firstFrame = 1;        // +0x4b0 the next display wipes first
  PANE* moviePane = nullptr;     // +0x4b4 in a window: where it is drawn, a pane over a window of its own
  int32_t fullScreen = 0;        // +0x4b8 the movie the screen shows alone (aSystem::startSmackerMovie's last)
  int32_t surfaceType = 0;       // +0x4bc full screen: SmackDDSurfaceType's
};

// What the shell does to end a movie it holds (inline in WndProc, aSystem::run, UpdateDisplay): its end (vtable
// +0x134), its destroy (+8) and its delete; the holder cleared.
void endMovie(aSmackerWindow*& movie);

// MCX.EXE 2.99.7.2601 @ 0x007ab144 ?smackWindowPointer@@3PAVaObject@@A: the window aSystem::startSmackerMovie used
// last (written, never read).
extern aObject* smackWindowPointer;
