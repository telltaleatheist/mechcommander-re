#pragma once
// The original's G:\mcx\gui\Awindow.cpp: the title bar and the window it tops (with its edges and resize corner),
// the drop-down menu, the button bars, and a movie on the screen (aSmackerWindow). docs/gui.md, docs/movies.md.
#include <cstdint>

#include "gui/abutton.h"
#include "gui/aobject.h"
#include "gui/asystem.h"

struct Smack;
struct PANE;
class aFont;

// MCX.EXE 2.99.7.2601 @ 0x006188c0 ?handleResizeButtonEvent@@YAXPAVaObject@@PAVaEvent@@@Z (handleResizeButtonEvent)
// A window's resize corner (its right edge's child): dragged, the window sized to the cursor.
void handleResizeButtonEvent(aObject* button, aEvent* event);
// MCX.EXE 2.99.7.2601 @ 0x00618980 ?handleSwoopyButtonEvent@@YAXPAVaObject@@PAVaEvent@@@Z (handleSwoopyButtonEvent)
// The title bar's camera button: clicked, the window's camera's swoopy flag flipped.
void handleSwoopyButtonEvent(aObject* button, aEvent* event);
// The edges' paint routines (each object's own port).
// MCX.EXE 2.99.7.2601 @ 0x00618a10 ?titleBarPaint@@YAXPAVaObject@@@Z (titleBarPaint)
void titleBarPaint(aObject* object);
// MCX.EXE 2.99.7.2601 @ 0x00618a90 ?cameraBottomBarPaint@@YAXPAVaObject@@@Z (cameraBottomBarPaint)
void cameraBottomBarPaint(aObject* object);
// MCX.EXE 2.99.7.2601 @ 0x00618b10 ?cameraLeftBarPaint@@YAXPAVaObject@@@Z (cameraLeftBarPaint)
void cameraLeftBarPaint(aObject* object);
// MCX.EXE 2.99.7.2601 @ 0x00618b80 ?cameraRightBarPaint@@YAXPAVaObject@@@Z (cameraRightBarPaint)
void cameraRightBarPaint(aObject* object);
// MCX.EXE 2.99.7.2601 @ 0x00618bb0 ?bottomBarPaint@@YAXPAVaObject@@@Z (bottomBarPaint)
void bottomBarPaint(aObject* object);
// MCX.EXE 2.99.7.2601 @ 0x00618c40 ?leftBarPaint@@YAXPAVaObject@@@Z (leftBarPaint)
void leftBarPaint(aObject* object);
// MCX.EXE 2.99.7.2601 @ 0x00618cc0 ?rightBarPaint@@YAXPAVaObject@@@Z (rightBarPaint)
void rightBarPaint(aObject* object);

// The title bar's camera button (vtable 0x0077b6a8, 0x4c8 bytes): a button that leaves everything to its event
// routine.
class aTitleButton : public aButton {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006196d0 ??_GaTitleButton@@UAEPAXI@Z (aTitleButton::`vector deleting destructor')
  ~aTitleButton() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x00619690 ?handleEvent@aTitleButton@@EAEXPAVaEvent@@@Z (aTitleButton::handleEvent)
  void handleEvent(aEvent* event) override { aObject::handleEvent(event); }
};

// A window's title bar (vtable 0x0077b574, 0x540 bytes): its title in black, a close button at the right, two zoom
// buttons and a camera button (hidden). Dragged, it moves its window, kept partly on the screen.
class aTitleBar : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x540); }
  // MCX.EXE 2.99.7.2601 @ 0x00619380 ??0aTitleBar@@QAE@XZ (aTitleBar::aTitleBar)
  aTitleBar() = default;
  // MCX.EXE 2.99.7.2601 @ 0x006193c0 ??_GaTitleBar@@UAEPAXI@Z (aTitleBar::`vector deleting destructor')
  ~aTitleBar() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x006193f0 ?init@aTitleBar@@UAEJJJJJPAD@Z (aTitleBar::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x00619700 ?destroy@aTitleBar@@UAEXXZ (aTitleBar::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00619eb0 ?resize@aTitleBar@@UAEXJJ@Z (aTitleBar::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x00619cb0 ?draw@aTitleBar@@UAEXXZ (aTitleBar::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00619830 ?handleEvent@aTitleBar@@UAEXPAVaEvent@@@Z (aTitleBar::handleEvent)
  void handleEvent(aEvent* event) override;

  // Not virtual.
  // MCX.EXE 2.99.7.2601 @ 0x006197a0 ?SetZoomCallbacks@aTitleBar@@QAEXXZ (aTitleBar::SetZoomCallbacks)
  void SetZoomCallbacks();
  // MCX.EXE 2.99.7.2601 @ 0x006197f0 ?setTitle@aTitleBar@@QAEXPAD@Z (aTitleBar::setTitle)
  void setTitle(const char* text);
  // MCX.EXE 2.99.7.2601 @ 0x00619de0 ?showCloseButton@aTitleBar@@QAEXH@Z (aTitleBar::showCloseButton)
  void showCloseButton(int32_t show);
  // MCX.EXE 2.99.7.2601 @ 0x00619e30 ?showZoomButton@aTitleBar@@QAEXH@Z (aTitleBar::showZoomButton)
  void showZoomButton(int32_t show);
  // MCX.EXE 2.99.7.2601 @ 0x00619e50 ?showZoomButtons@aTitleBar@@QAEXH@Z (aTitleBar::showZoomButtons)
  void showZoomButtons(int32_t show);
  // MCX.EXE 2.99.7.2601 @ 0x00619e90 ?showSwoopyButton@aTitleBar@@QAEXH@Z (aTitleBar::showSwoopyButton)
  void showSwoopyButton(int32_t show);
  // MCX.EXE 2.99.7.2601 @ 0x00619f20 ?ResizeOK@aTitleBar@@QAEHJ@Z (aTitleBar::ResizeOK)
  int32_t ResizeOK(int32_t w);

  aFont* font = nullptr;               // +0x4ac blackFont
  char title[0x80] = {};               // +0x4b0
  aCloseButton* closeButton = nullptr;   // +0x530 posts 0xd (close) to the window
  aButton* zoomButton1 = nullptr;        // +0x534 posts 0x1a
  aButton* zoomButton2 = nullptr;        // +0x538 posts 0x1b
  aTitleButton* swoopyButton = nullptr;  // +0x53c
};

// A window with a title bar over it, edges at its left, bottom and right, and a resize corner (vtable 0x0077b440,
// 0x4c0 bytes). Its own rectangle is the inside; the bar and edges are its children outside it.
class aTitleWindow : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c0); }
  // MCX.EXE 2.99.7.2601 @ 0x00618d60 ??0aTitleWindow@@QAE@XZ (aTitleWindow::aTitleWindow)
  aTitleWindow() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00618da0 ??_GaTitleWindow@@UAEPAXI@Z (aTitleWindow::`vector deleting destructor')
  ~aTitleWindow() override { aTitleWindow::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x00618dd0 ?init@aTitleWindow@@UAEJJJJJPAD@Z (aTitleWindow::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x006190b0 ?destroy@aTitleWindow@@UAEXXZ (aTitleWindow::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x00619210 ?resize@aTitleWindow@@UAEXJJ@Z (aTitleWindow::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x00619180 ?draw@aTitleWindow@@UAEXXZ (aTitleWindow::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x00619360 ?setTitle@aTitleWindow@@QAEXPAD@Z (aTitleWindow::setTitle)
  void setTitle(const char* text);

  aObject* leftBar = nullptr;       // +0x4ac
  aObject* bottomBar = nullptr;     // +0x4b0
  aObject* rightBar = nullptr;      // +0x4b4
  aObject* resizeButton = nullptr;  // +0x4b8 the right edge's child
  aTitleBar* titleBar = nullptr;    // +0x4bc
};

// A drop-down menu (vtable 0x0077b938, 0x5b0 bytes): up to 25 items of 39 characters in whiteFont, each with a
// callback, a number and a key letter; "::::" is a separator. Let go over an item: its callback, and hidden.
class aMenu : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x5b0); }
  // MCX.EXE 2.99.7.2601 @ 0x00619fb0 ??0aMenu@@QAE@XZ (aMenu::aMenu)
  aMenu() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0061a010 ??_GaMenu@@UAEPAXI@Z (aMenu::`vector deleting destructor')
  ~aMenu() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0061a040 ?init@aMenu@@UAEJJJJJPAD@Z (aMenu::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0061a130 ?destroy@aMenu@@UAEXXZ (aMenu::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0061a2a0 ?draw@aMenu@@UAEXXZ (aMenu::draw)
  void draw() override;
  // MCX.EXE 2.99.7.2601 @ 0x0061a1c0 ?handleEvent@aMenu@@UAEXPAVaEvent@@@Z (aMenu::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x00619ff0 ?ShowGUIWindow@aMenu@@UAEXH@Z (aMenu::ShowGUIWindow)
  void ShowGUIWindow(int32_t show) override {
    showing = show;
    if (show != 0) shownOnce = 1;
  }

  // Not virtual.
  // MCX.EXE 2.99.7.2601 @ 0x0061a580 ?ResizeMenu@aMenu@@QAEXXZ (aMenu::ResizeMenu)
  void ResizeMenu();
  // MCX.EXE 2.99.7.2601 @ 0x0061a660 ?AddItem@aMenu@@QAEJPAD@Z (aMenu::AddItem)
  int32_t AddItem(char* text);
  // MCX.EXE 2.99.7.2601 @ 0x0061a730 ?RemoveItem@aMenu@@QAEHPAD@Z (aMenu::RemoveItem)
  int32_t RemoveItem(const char* text);
  // MCX.EXE 2.99.7.2601 @ 0x0061a780 ?RemoveItem@aMenu@@QAEHF@Z (aMenu::RemoveItem)
  int32_t RemoveItem(int16_t index);
  // MCX.EXE 2.99.7.2601 @ 0x0061a860 ?AddSeparator@aMenu@@QAEJXZ (aMenu::AddSeparator)
  int32_t AddSeparator();
  // MCX.EXE 2.99.7.2601 @ 0x0061a8c0 ?SetCallback@aMenu@@QAEXFP6AXXZ@Z (aMenu::SetCallback)
  void SetCallback(int16_t index, void (*routine)());
  // MCX.EXE 2.99.7.2601 @ 0x0061a8f0 ?SetMessage@aMenu@@QAEXFPAVaObject@@J@Z (aMenu::SetMessage)
  void SetMessage(int16_t index, aObject* target, int32_t type);
  // MCX.EXE 2.99.7.2601 @ 0x0061a920 ?ChangeItemString@aMenu@@QAEJFPAD@Z (aMenu::ChangeItemString)
  int32_t ChangeItemString(int16_t index, char* text);
  // MCX.EXE 2.99.7.2601 @ 0x0061a9a0 ?KeepOnScreen@aMenu@@QAEXXZ (aMenu::KeepOnScreen)
  void KeepOnScreen();
  // MCX.EXE 2.99.7.2601 @ 0x0061aa80 ?SetItemData@aMenu@@QAEXFJ@Z (aMenu::SetItemData)
  void SetItemData(int16_t index, int32_t data);
  // MCX.EXE 2.99.7.2601 @ 0x0061aaa0 ?GetItemData@aMenu@@QAEJF@Z (aMenu::GetItemData)
  int32_t GetItemData(int16_t index);
  // MCX.EXE 2.99.7.2601 @ 0x0061aad0 ?SetItemLetter@aMenu@@QAEXFD@Z (aMenu::SetItemLetter)
  void SetItemLetter(int16_t index, char letter);
  // MCX.EXE 2.99.7.2601 @ 0x0061ab00 ?GetItemLetter@aMenu@@QAEDF@Z (aMenu::GetItemLetter)
  char GetItemLetter(int16_t index);

  int32_t rightAlign = 0;            // +0x4ac items written against the right edge
  int32_t count = 0;                 // +0x4b0
  int32_t selected = -1;             // +0x4b4 the item under the cursor
  char* items = nullptr;             // +0x4b8 25 by 40 (guiHeap)
  char letters[25] = {};             // +0x4bc
  int32_t hasLetters = 0;            // +0x4d8 a letter column drawn at the right
  int32_t itemData[25] = {};         // +0x4dc
  aFont* font = nullptr;             // +0x540 whiteFont
  int32_t itemHeight = 0;            // +0x544 the font's height and 8
  aCallback* callbacks[25] = {};     // +0x548 (guiHeap)
  int32_t shownOnce = 0;             // +0x5ac set by ShowGUIWindow, never cleared or read
};

// A titled window of tool buttons in rows (vtable 0x0077ba78, 0x538 bytes), 8 to a row, each 32 by 32. It owns the
// buttons added to it. Never made by the game (preserved).
class aToolBar : public aTitleWindow {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x538); }
  // MCX.EXE 2.99.7.2601 @ 0x0061ab20 ??0aToolBar@@QAE@XZ (aToolBar::aToolBar)
  aToolBar() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0061ab70 ??_GaToolBar@@UAEPAXI@Z (aToolBar::`vector deleting destructor'): the title
  // window's.
  ~aToolBar() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0061aba0 ?init@aToolBar@@UAEJJJJJPAD@Z (aToolBar::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0061ac00 ?destroy@aToolBar@@UAEXXZ (aToolBar::destroy)
  void destroy() override;

  // Not virtual.
  // MCX.EXE 2.99.7.2601 @ 0x0061ac70 ?AddButton@aToolBar@@QAEJPAVaToolButton@@@Z (aToolBar::AddButton)
  int32_t AddButton(aToolButton* button);
  // MCX.EXE 2.99.7.2601 @ 0x0061acc0 ?RemoveButton@aToolBar@@QAEJJ@Z (aToolBar::RemoveButton)
  int32_t RemoveButton(int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x0061ad50 ?GetButton@aToolBar@@QAEPAVaToolButton@@J@Z (aToolBar::GetButton)
  aToolButton* GetButton(int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x0061ad70 ?IsPushed@aToolBar@@QAEHJ@Z (aToolBar::IsPushed)
  int32_t IsPushed(int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x0061ada0 ?SetHorizontal@aToolBar@@QAEXH@Z (aToolBar::SetHorizontal)
  void SetHorizontal(int32_t on);
  // MCX.EXE 2.99.7.2601 @ 0x0061adc0 ?SetMaxLength@aToolBar@@QAEXF@Z (aToolBar::SetMaxLength)
  void SetMaxLength(int16_t length);
  // MCX.EXE 2.99.7.2601 @ 0x0061ade0 ?PlaceButtons@aToolBar@@QAEXXZ (aToolBar::PlaceButtons)
  void PlaceButtons();
  // MCX.EXE 2.99.7.2601 @ 0x0061aee0 ?SetButtonSize@aToolBar@@QAEXJJ@Z (aToolBar::SetButtonSize)
  void SetButtonSize(int32_t w, int32_t h) {
    buttonW = w;
    buttonH = h;
  }

  int32_t count = 0;                  // +0x4c0
  int16_t maxLength = 0;              // +0x4c4 buttons to a row (init: 8)
  aToolButton* buttons[25] = {};      // +0x4c8
  int32_t horizontal = 1;             // +0x52c rows, not columns
  int32_t buttonW = 0x20;             // +0x530
  int32_t buttonH = 0x20;             // +0x534
};

// The same, untitled and of plain buttons (vtable 0x0077bbac, 0x524 bytes), with an insert. Never made by the game
// (preserved).
class aWindowBar : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x524); }
  // MCX.EXE 2.99.7.2601 @ 0x0061af00 ??0aWindowBar@@QAE@XZ (aWindowBar::aWindowBar)
  aWindowBar() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0061af50 ??_GaWindowBar@@UAEPAXI@Z (aWindowBar::`vector deleting destructor')
  ~aWindowBar() override = default;
  // MCX.EXE 2.99.7.2601 @ 0x0061af80 ?init@aWindowBar@@UAEJJJJJPAD@Z (aWindowBar::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0061afd0 ?destroy@aWindowBar@@UAEXXZ (aWindowBar::destroy)
  void destroy() override;

  // Not virtual.
  // MCX.EXE 2.99.7.2601 @ 0x0061b040 ?InsertButton@aWindowBar@@QAEJPAVaButton@@J@Z (aWindowBar::InsertButton)
  int32_t InsertButton(aButton* button, int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x0061b0b0 ?AddButton@aWindowBar@@QAEJPAVaButton@@@Z (aWindowBar::AddButton)
  int32_t AddButton(aButton* button);
  // MCX.EXE 2.99.7.2601 @ 0x0061b100 ?RemoveButton@aWindowBar@@QAEJJ@Z (aWindowBar::RemoveButton)
  int32_t RemoveButton(int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x0061b190 ?GetButton@aWindowBar@@QAEPAVaButton@@J@Z (aWindowBar::GetButton)
  aButton* GetButton(int32_t index) { return index > 0x18 || index < 0 ? nullptr : buttons[index]; }  // FIX (A): < 0
  // MCX.EXE 2.99.7.2601 @ 0x0061b1b0 ?SetHorizontal@aWindowBar@@QAEXH@Z (aWindowBar::SetHorizontal)
  void SetHorizontal(int32_t on);
  // MCX.EXE 2.99.7.2601 @ 0x0061b1d0 ?SetMaxLength@aWindowBar@@QAEXF@Z (aWindowBar::SetMaxLength)
  void SetMaxLength(int16_t length);
  // MCX.EXE 2.99.7.2601 @ 0x0061b1f0 ?PlaceButtons@aWindowBar@@QAEXXZ (aWindowBar::PlaceButtons)
  void PlaceButtons();
  // MCX.EXE 2.99.7.2601 @ 0x0061b2f0 ?SetButtonSize@aWindowBar@@QAEXJJ@Z (aWindowBar::SetButtonSize)
  void SetButtonSize(int32_t w, int32_t h) {
    buttonW = w;
    buttonH = h;
  }

  int32_t count = 0;              // +0x4ac
  int16_t maxLength = 0;          // +0x4b0 (init: 8)
  aButton* buttons[25] = {};      // +0x4b4
  int32_t horizontal = 1;         // +0x518
  int32_t buttonW = 0x20;         // +0x51c
  int32_t buttonH = 0x20;         // +0x520
};

// A movie on the screen (the original's aSmackerWindow, 0x4c0 bytes): an aObject that draws a Smacker movie a frame
// at a time, as fast as the movie's rate lets it, and ends itself after the last. docs/movies.md.
class aSmackerWindow : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c0); }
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

// The start-up animation (vtable 0x0077be18, 0x4c8 bytes; never made: preserved): a full-screen script, a step each
// display, of art.pak's shapes 0x2d to 0x2f, lines, the line font's text and sounds, then static. docs/gui.md, "The
// start-up animation".
class aStartupWindow : public aObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4c8); }
  // MCX.EXE 2.99.7.2601 @ 0x0061b940 ??0aStartupWindow@@QAE@XZ (aStartupWindow::aStartupWindow)
  aStartupWindow();
  // MCX.EXE 2.99.7.2601 @ 0x0061ba70 ??_EaStartupWindow@@UAEPAXI@Z (aStartupWindow::`vector deleting destructor'):
  // aObject's destructor only.
  ~aStartupWindow() override = default;

  // The vtable: aObject's, with these over it.
  // MCX.EXE 2.99.7.2601 @ 0x0061baa0 ?destroy@aStartupWindow@@UAEXXZ (aStartupWindow::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0061ba40 ?resize@aStartupWindow@@UAEXJJ@Z (aStartupWindow::resize): nothing.
  void resize(int32_t, int32_t) override {}
  // MCX.EXE 2.99.7.2601 @ 0x0061ba50 ?setState@aStartupWindow@@UAEXJ@Z (aStartupWindow::setState): the script's
  // step.
  void setState(int32_t newState) override {
    field4bc = 0;
    step = newState;
  }
  // MCX.EXE 2.99.7.2601 @ 0x0061d490 ?draw@aStartupWindow@@UAEXXZ (aStartupWindow::draw): aObject's.
  void draw() override { aObject::draw(); }
  // MCX.EXE 2.99.7.2601 @ 0x0061bc10 ?display@aStartupWindow@@UAEXXZ (aStartupWindow::display)
  void display() override;

  // Not virtual.
  // MCX.EXE 2.99.7.2601 @ 0x0061d4a0 ?setup@aStartupWindow@@QAEJXZ (aStartupWindow::setup)
  int32_t setup();
  // MCX.EXE 2.99.7.2601 @ 0x0061bb00 ?doStatic@aStartupWindow@@QAEXXZ (aStartupWindow::doStatic)
  void doStatic();
  // MCX.EXE 2.99.7.2601 @ 0x0061bbf0 ?endStatic@aStartupWindow@@QAEXXZ (aStartupWindow::endStatic)
  void endStatic();

  // The fields, after aObject's. The original's constructor left +0x4b0 and +0x4b4 as its block held them (destroy
  // frees them, setup or none); the port's objects start at 0 (heapObjectNew).
  uint8_t* bunkerShapes = nullptr;  // +0x4ac art.pak's packet 0x2d (malloc's), drawn in the middle
  uint8_t* uplinkShapes = nullptr;  // +0x4b0 packet 0x2e
  uint8_t* staticShapes = nullptr;  // +0x4b4 packet 0x2f: shapes 0 and 1 over the static
  int32_t step = 0;                 // +0x4b8 the display about to be shown, from 0
  int32_t field4bc = 0;             // +0x4bc set to 0 (setState, setup), never read
  int32_t pen = 0;                  // +0x4c0 the text's width so far, where the next letters go
  int32_t satellite = 0;            // +0x4c4 setup's 0 to 11: the point in satPos the link goes to
};

// MCX.EXE 2.99.7.2601 @ 0x007ab230 ?satPos@@3PAVlong_vector_2d@@A: the twelve satellites' points (x, y), set by
// aStartupWindow's constructor.
extern int32_t satPos[12][2];
// MCX.EXE 2.99.7.2601 @ 0x007ab29c ?noiseSample@@3JA: what the start-up's static sound (0x21) gave.
extern int32_t noiseSample;

// The camera's window: a holder whose panes are the views, with a title bar above it (no close button), a two-pixel
// bar down each side and along the bottom, and the resize corner (art 0x29) at the bottom right. Vtable 0x0077bf4c,
// 0x4d4 bytes.
class aEmptyTitleWindow : public aHolderObject {
 public:
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4d4); }
  // MCX.EXE 2.99.7.2601 @ 0x0061d670 ??0aEmptyTitleWindow@@QAE@XZ (aEmptyTitleWindow::aEmptyTitleWindow)
  aEmptyTitleWindow() = default;
  // MCX.EXE 2.99.7.2601 @ 0x0061d800 ??_EaEmptyTitleWindow@@UAEPAXI@Z (aEmptyTitleWindow::`vector_deleting_destructor')
  ~aEmptyTitleWindow() override { aEmptyTitleWindow::destroy(); }
  // MCX.EXE 2.99.7.2601 @ 0x0061d830 ?init@aEmptyTitleWindow@@UAEJJJJJPAD@Z (aEmptyTitleWindow::init)
  int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr) override;
  // MCX.EXE 2.99.7.2601 @ 0x0061db30 ?destroy@aEmptyTitleWindow@@UAEXXZ (aEmptyTitleWindow::destroy)
  void destroy() override;
  // MCX.EXE 2.99.7.2601 @ 0x0061dc00 ?resize@aEmptyTitleWindow@@UAEXJJ@Z (aEmptyTitleWindow::resize)
  void resize(int32_t w, int32_t h) override;
  // MCX.EXE 2.99.7.2601 @ 0x0061dd70 ?handleEvent@aEmptyTitleWindow@@UAEXPAVaEvent@@@Z (aEmptyTitleWindow::handleEvent)
  void handleEvent(aEvent* event) override;
  // MCX.EXE 2.99.7.2601 @ 0x0061deb0 ?setBackColor@aEmptyTitleWindow@@UAEXJ@Z (aEmptyTitleWindow::setBackColor)
  // The title bar's.
  void setBackColor(int32_t color) override;
  // MCX.EXE 2.99.7.2601 @ 0x0061de90 ?setTitle@aEmptyTitleWindow@@QAEXPAD@Z (aEmptyTitleWindow::setTitle)
  void setTitle(const char* text);

  aObject* leftBar = nullptr;     // +0x4c0
  aObject* bottomBar = nullptr;   // +0x4c4
  aObject* rightBar = nullptr;    // +0x4c8
  aObject* resizeArea = nullptr;  // +0x4cc
  aTitleBar* titleBar = nullptr;  // +0x4d0
};
