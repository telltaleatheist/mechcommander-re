#pragma once
// The interface's window base (the original's aObject, G:\mcx\gui\Asystem.cpp, 0x4ac bytes): every screen, button
// and label in the game is one. A rectangle on the screen with its own port (its pixels), up to 255 children drawn
// over it in order, a state (normal, maximized, iconized) and a slide off and back onto the screen. docs/gui.md.
#include <cstddef>
#include <cstdint>

struct PANE;
struct aEvent;
class aPort;
class aAnimation;
class Camera;

struct GuiRect {  // tagRECT
  int32_t left, top, right, bottom;
};

struct GuiPoint {  // tagPOINT
  int32_t x, y;
};

class aObject {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0060e4e0 ??2aObject@@SAPAXI@Z (aObject::operator new): from guiHeap. FIX (A): a block
  // of the original's size there, the object beside it (heapObjectNew, docs/heaps.md); each class names its size.
  static void* newBlock(size_t size, uint32_t originalSize) noexcept;
  static void* operator new(size_t size) noexcept { return newBlock(size, 0x4ac); }
  // MCX.EXE 2.99.7.2601 @ 0x0060e500 ??3aObject@@SAXPAX@Z (aObject::operator delete)
  static void operator delete(void* p);

  // MCX.EXE 2.99.7.2601 @ 0x0060e440 ??0aObject@@QAE@XZ (aObject::aObject)
  aObject() = default;
  // The vtable (0x0077add4, 77 slots), in its order.
  // MCX.EXE 2.99.7.2601 @ 0x0060e4a0 ??_GaObject@@UAEPAXI@Z (aObject::`vector deleting destructor')
  // MCX.EXE 2.99.7.2601 @ 0x0060e4d0 ??1aObject@@UAE@XZ (aObject::~aObject): aObject's own destroy.
  virtual ~aObject();
  // MCX.EXE 2.99.7.2601 @ 0x0060e520 ?init@aObject@@UAEJJJJJPAD@Z (aObject::init)
  virtual int32_t init(int32_t x, int32_t y, int32_t w, int32_t h, const char* name = nullptr);
  // MCX.EXE 2.99.7.2601 @ 0x0060e6b0 ?destroy@aObject@@UAEXXZ (aObject::destroy)
  virtual void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x0060f4c0 ?width@aObject@@UAEJXZ (aObject::width)
  virtual int32_t width() { return widthValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f4d0 ?height@aObject@@UAEJXZ (aObject::height)
  virtual int32_t height() { return heightValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f510 ?x@aObject@@UAEJXZ (aObject::x)
  virtual int32_t x() { return xValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f520 ?y@aObject@@UAEJXZ (aObject::y)
  virtual int32_t y() { return yValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f5a0 ?moveTo@aObject@@UAEXJJH@Z (aObject::moveTo)
  virtual void moveTo(int32_t newX, int32_t newY, int32_t keepPlace);
  // MCX.EXE 2.99.7.2601 @ 0x0060f650 ?resize@aObject@@UAEXJJ@Z (aObject::resize)
  virtual void resize(int32_t w, int32_t h);
  // MCX.EXE 2.99.7.2601 @ 0x0060f590 ?frame@aObject@@UAEPAU_pane@@XZ (aObject::frame)
  virtual PANE* frame() { return frameValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f1f0 ?addChild@aObject@@UAEXPAV1@@Z (aObject::addChild)
  virtual void addChild(aObject* child);
  // MCX.EXE 2.99.7.2601 @ 0x0060f2a0 ?removeChild@aObject@@UAEXPAV1@@Z (aObject::removeChild)
  virtual void removeChild(aObject* child);
  // MCX.EXE 2.99.7.2601 @ 0x0060ea50 ?setParent@aObject@@UAEXPAV1@@Z (aObject::setParent)
  virtual void setParent(aObject* p) { parent = p; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f1e0 ?numberOfChildren@aObject@@UAEJXZ (aObject::numberOfChildren)
  virtual int32_t numberOfChildren() { return numChildren; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f530 ?globalX@aObject@@UAEJXZ (aObject::globalX)
  virtual int32_t globalX();
  // MCX.EXE 2.99.7.2601 @ 0x0060f560 ?globalY@aObject@@UAEJXZ (aObject::globalY)
  virtual int32_t globalY();
  // MCX.EXE 2.99.7.2601 @ 0x0060f6f0 ?draw@aObject@@UAEXXZ (aObject::draw)
  virtual void draw();
  // MCX.EXE 2.99.7.2601 @ 0x0060e9c0 ?findObject@aObject@@UAEPAV1@JJ@Z (aObject::findObject)
  virtual aObject* findObject(int32_t atX, int32_t atY);
  // MCX.EXE 2.99.7.2601 @ 0x0060e8e0 ?pointInside@aObject@@UAEHJJ@Z (aObject::pointInside)
  virtual int32_t pointInside(int32_t atX, int32_t atY);
  // MCX.EXE 2.99.7.2601 @ 0x0060e950 ?rectIntersect@aObject@@UAEHUtagRECT@@@Z (aObject::rectIntersect)
  virtual int32_t rectIntersect(GuiRect r);
  // MCX.EXE 2.99.7.2601 @ 0x0060e910 ?rectIntersect@aObject@@UAEHJJJJ@Z (aObject::rectIntersect)
  virtual int32_t rectIntersect(int32_t left, int32_t top, int32_t right, int32_t bottom);
  // MCX.EXE 2.99.7.2601 @ 0x0060f950 ?handleEvent@aObject@@UAEXPAVaEvent@@@Z (aObject::handleEvent)
  virtual void handleEvent(aEvent* event);
  // MCX.EXE 2.99.7.2601 @ 0x0060fba0 ?setBackground@aObject@@UAEJJ@Z (aObject::setBackground)
  virtual int32_t setBackground(int32_t artPacket);
  // MCX.EXE 2.99.7.2601 @ 0x0060fb20 ?setBackground@aObject@@UAEJPAD@Z (aObject::setBackground)
  virtual int32_t setBackground(const char* fileName);
  // MCX.EXE 2.99.7.2601 @ 0x0060fda0 ?setAnimation@aObject@@UAEJPAD@Z (aObject::setAnimation)
  virtual int32_t setAnimation(const char* shapeName);
  // MCX.EXE 2.99.7.2601 @ 0x0060eab0 ?startAnimation@aObject@@UAEXXZ (aObject::startAnimation)
  virtual void startAnimation() { animating = -1; }
  // MCX.EXE 2.99.7.2601 @ 0x0060eac0 ?stopAnimation@aObject@@UAEXXZ (aObject::stopAnimation)
  virtual void stopAnimation() { animating = 0; }
  // MCX.EXE 2.99.7.2601 @ 0x0060fec0 ?background@aObject@@UAEPAVaPort@@XZ (aObject::background)
  virtual aPort* background() { return backgroundPort; }
  // MCX.EXE 2.99.7.2601 @ 0x0060fea0 ?animation@aObject@@UAEPAVaAnimation@@XZ (aObject::animation)
  virtual aAnimation* animation() { return animationValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060feb0 ?icon@aObject@@UAEPAVaAnimation@@XZ (aObject::icon)
  virtual aAnimation* icon() { return iconValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060ea60 ?setDepth@aObject@@UAEXJ@Z (aObject::setDepth)
  virtual void setDepth(int32_t d);
  // MCX.EXE 2.99.7.2601 @ 0x0060ea40 ?children@aObject@@UAEPAV1@XZ (aObject::children)
  virtual aObject* children() { return nullptr; }
  // MCX.EXE 2.99.7.2601 @ 0x0060ef20 ?bringToFront@aObject@@UAEXH@Z (aObject::bringToFront)
  virtual void bringToFront(int32_t noGridSnap);
  // MCX.EXE 2.99.7.2601 @ 0x0060f460 ?foremostChild@aObject@@UAEPAV1@J@Z (aObject::foremostChild)
  virtual aObject* foremostChild(int32_t atDepth);
  // MCX.EXE 2.99.7.2601 @ 0x0060eaa0 ?depth@aObject@@UAEJXZ (aObject::depth)
  virtual int32_t depth() { return depthValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f4a0 ?child@aObject@@UAEPAV1@J@Z (aObject::child)
  virtual aObject* child(int32_t which);
  // MCX.EXE 2.99.7.2601 @ 0x0060f440 ?dragStartX@aObject@@UAEJXZ (aObject::dragStartX)
  virtual int32_t dragStartX() { return dragX; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f450 ?dragStartY@aObject@@UAEJXZ (aObject::dragStartY)
  virtual int32_t dragStartY() { return dragY; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f3f0 ?dragging@aObject@@UAEHXZ (aObject::dragging)
  virtual int32_t dragging() { return draggingValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f400 ?startDrag@aObject@@UAEXJJ@Z (aObject::startDrag)
  virtual void startDrag(int32_t atX, int32_t atY);
  // MCX.EXE 2.99.7.2601 @ 0x0060f430 ?stopDrag@aObject@@UAEXXZ (aObject::stopDrag)
  virtual void stopDrag() { draggingValue = 0; }
  // MCX.EXE 2.99.7.2601 @ 0x0060e8c0 ?enter@aObject@@UAEXXZ (aObject::enter)
  virtual void enter() {}
  // MCX.EXE 2.99.7.2601 @ 0x0060e8d0 ?leave@aObject@@UAEXXZ (aObject::leave)
  virtual void leave() {}
  // MCX.EXE 2.99.7.2601 @ 0x0060eb00 ?backColor@aObject@@UAEJXZ (aObject::backColor)
  virtual int32_t backColor() { return backColorValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060eaf0 ?setBackColor@aObject@@UAEXJ@Z (aObject::setBackColor)
  virtual void setBackColor(int32_t color) { backColorValue = color; }
  // MCX.EXE 2.99.7.2601 @ 0x0060fe10 ?setIcon@aObject@@UAEJPAD@Z (aObject::setIcon)
  virtual int32_t setIcon(const char* shapeName);
  // MCX.EXE 2.99.7.2601 @ 0x0060fc60 ?setState@aObject@@UAEXJ@Z (aObject::setState)
  virtual void setState(int32_t newState);
  // MCX.EXE 2.99.7.2601 @ 0x0060fc40 ?iconize@aObject@@UAEXXZ (aObject::iconize)
  virtual void iconize() { setState(2); }
  // MCX.EXE 2.99.7.2601 @ 0x0060fc30 ?normalize@aObject@@UAEXXZ (aObject::normalize)
  virtual void normalize() { setState(0); }
  // MCX.EXE 2.99.7.2601 @ 0x0060fc20 ?maximize@aObject@@UAEXXZ (aObject::maximize)
  virtual void maximize() { setState(1); }
  // MCX.EXE 2.99.7.2601 @ 0x0060f790 ?display@aObject@@UAEXXZ (aObject::display)
  virtual void display();
  // MCX.EXE 2.99.7.2601 @ 0x0060e990 ?setPaintRoutine@aObject@@UAEXP6AXPAV1@@Z@Z (aObject::setPaintRoutine)
  virtual void setPaintRoutine(void (*routine)(aObject*)) { paintRoutine = routine; }
  // MCX.EXE 2.99.7.2601 @ 0x0060e9a0 ?setEventRoutine@aObject@@UAEXP6AXPAV1@PAVaEvent@@@Z@Z (aObject::setEventRoutine)
  virtual void setEventRoutine(void (*routine)(aObject*, aEvent*)) { eventRoutine = routine; }
  // MCX.EXE 2.99.7.2601 @ 0x0060e9b0 ?paint@aObject@@UAEXXZ (aObject::paint)
  virtual void paint() {
    if (paintRoutine) paintRoutine(this);
  }
  // MCX.EXE 2.99.7.2601 @ 0x0060f4e0 ?ptr@aObject@@UAEPAXXZ (aObject::ptr)
  virtual void* ptr();
  // MCX.EXE 2.99.7.2601 @ 0x0060ead0 ?startModal@aObject@@UAEXXZ (aObject::startModal)
  virtual void startModal();
  // MCX.EXE 2.99.7.2601 @ 0x0060eae0 ?stopModal@aObject@@UAEXXZ (aObject::stopModal)
  virtual void stopModal();
  // MCX.EXE 2.99.7.2601 @ 0x0060fc50 ?state@aObject@@UAEJXZ (aObject::state)
  virtual int32_t state() { return stateValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060f500 ?port@aObject@@UAEPAVaPort@@XZ (aObject::port)
  virtual aPort* port() { return portValue; }
  // MCX.EXE 2.99.7.2601 @ 0x0060e880 ?setDisplayPort@aObject@@UAEXPAVaPort@@@Z (aObject::setDisplayPort)
  virtual void setDisplayPort(aPort* displayPort);
  // MCX.EXE 2.99.7.2601 @ 0x0060ebf0 ?drawFramed@aObject@@UAEXHH@Z (aObject::drawFramed)
  virtual void drawFramed(int32_t sunken, int32_t fill);
  // MCX.EXE 2.99.7.2601 @ 0x0060a750 ?drawBox@aObject@@UAEXEUtagRECT@@@Z (aObject::drawBox)
  virtual void drawBox(uint8_t color, GuiRect r) { drawBox(color, r.left, r.top, r.right, r.bottom); }
  // MCX.EXE 2.99.7.2601 @ 0x0060eb10 ?drawBox@aObject@@UAEXEJJJJ@Z (aObject::drawBox)
  virtual void drawBox(uint8_t color, int32_t left, int32_t top, int32_t right, int32_t bottom);
  // MCX.EXE 2.99.7.2601 @ 0x0060a780 ?ShowGUIWindow@aObject@@UAEXH@Z (aObject::ShowGUIWindow)
  virtual void ShowGUIWindow(int32_t show) { showing = show; }
  // MCX.EXE 2.99.7.2601 @ 0x0060a790 ?GetCamera@aObject@@UAEPAVCamera@@XZ (aObject::GetCamera)
  virtual Camera* GetCamera() { return nullptr; }
  // MCX.EXE 2.99.7.2601 @ 0x0060a7a0 ?IsShowing@aObject@@UAEHXZ (aObject::IsShowing)
  virtual int32_t IsShowing() { return showing; }
  // MCX.EXE 2.99.7.2601 @ 0x0060ff30 ?HideMe@aObject@@UAEXH@Z (aObject::HideMe)
  virtual void HideMe(int32_t hide);
  // MCX.EXE 2.99.7.2601 @ 0x0060a7b0 ?IsHidden@aObject@@UAEHXZ (aObject::IsHidden)
  virtual int32_t IsHidden() { return hidden; }
  // MCX.EXE 2.99.7.2601 @ 0x0060a7c0 ?SetHideDirection@aObject@@UAEXW4DIRECTION@@@Z (aObject::SetHideDirection)
  virtual void SetHideDirection(int32_t direction) { hideDirection = uint8_t(direction); }
  // MCX.EXE 2.99.7.2601 @ 0x0060a7d0 ?SetTransparent@aObject@@UAEXH@Z (aObject::SetTransparent)
  virtual void SetTransparent(int32_t on) { transparent = on; }
  // MCX.EXE 2.99.7.2601 @ 0x0060a7e0 ?left@aObject@@UAEJXZ (aObject::left)
  virtual int32_t left() { return x(); }
  // MCX.EXE 2.99.7.2601 @ 0x0060a7f0 ?top@aObject@@UAEJXZ (aObject::top)
  virtual int32_t top() { return y(); }
  // MCX.EXE 2.99.7.2601 @ 0x0060a800 ?right@aObject@@UAEJXZ (aObject::right)
  virtual int32_t right() { return x() + width(); }
  // MCX.EXE 2.99.7.2601 @ 0x0060a820 ?bottom@aObject@@UAEJXZ (aObject::bottom)
  virtual int32_t bottom() { return y() + height(); }
  // MCX.EXE 2.99.7.2601 @ 0x0060a840 ?checkSmackerPalette@aObject@@UAEXXZ (aObject::checkSmackerPalette)
  virtual void checkSmackerPalette() {}
  // MCX.EXE 2.99.7.2601 @ 0x0060a850 ?getDropTargetCount@aObject@@UAEJXZ (aObject::getDropTargetCount)
  virtual int32_t getDropTargetCount() { return dropTargetCount; }
  // MCX.EXE 2.99.7.2601 @ 0x0060a860 ?getDropTarget@aObject@@UAEPAUtagRECT@@J@Z (aObject::getDropTarget)
  virtual GuiRect* getDropTarget(int32_t which);

  // Not virtual.
  // MCX.EXE 2.99.7.2601 @ 0x0060eec0 ?FillBox@aObject@@QAEXFFFFE@Z (aObject::FillBox)
  void FillBox(int16_t left, int16_t top, int16_t right, int16_t bottom, uint8_t color);
  // MCX.EXE 2.99.7.2601 @ 0x0060fed0 ?SetBit@aObject@@QAEXJJE@Z (aObject::SetBit)
  void SetBit(int32_t atX, int32_t atY, uint8_t color);

  // The fields, at the original's offsets.
  int32_t gridSnap = 0;           // +0x04 kept on a 40-pixel grid (resize; bringToFront moves those it covers)
  PANE* frameValue = nullptr;     // +0x08 its place on the screen: a pane on screenPort's window (::operator new)
  int32_t widthValue = 0;         // +0x0c
  int32_t heightValue = 0;        // +0x10
  int32_t xValue = 0;             // +0x14 in its parent
  int32_t yValue = 0;             // +0x18
  int32_t depthValue = 0;         // +0x1c its children are kept in order of it
  int32_t maxW = 0, maxH = 0, maxX = 0, maxY = 0;          // +0x20 state 1's size and place
  int32_t normalW = 0, normalH = 0, normalX = 0, normalY = 0;  // +0x30 state 0's
  int32_t iconW = 0, iconH = 0, iconX = 0, iconY = 0;      // +0x40 state 2's (setIcon: the icon's size)
  int32_t stateValue = 0;         // +0x50 0 normal, 1 maximized, 2 iconized
  int32_t showing = 0;            // +0x54 non-zero: drawn and found (init: -1)
  int16_t field58 = 0;            // +0x58 init: -1; aSystem::start sets screenWindow's to 1; read by the game
  int32_t hidden = 0;             // +0x5c slid off (HideMe)
  int32_t slide = 0;              // +0x60 the pixels still to slide by, each display
  uint8_t hideDirection = 0;      // +0x64 0 left, 1 up, 2 right, 3 down (init: 3)
  int32_t savedX = 0;             // +0x68 where it slides back to (HideMe: on the screen; moveTo: in its parent)
  int32_t savedY = 0;             // +0x6c
  int32_t transparent = 0;        // +0x70 its port drawn with color 0 left out
  aObject* childList[255] = {};   // +0x74 in drawing order, the last on top
  int32_t numChildren = 0;        // +0x470
  aObject* parent = nullptr;      // +0x474
  aPort* backgroundPort = nullptr;     // +0x478 drawn into its port first (draw)
  aAnimation* iconValue = nullptr;     // +0x47c shown when iconized
  aAnimation* animationValue = nullptr;  // +0x480
  int32_t dragX = 0;              // +0x484
  int32_t dragY = 0;              // +0x488
  int32_t draggingValue = 0;      // +0x48c
  int32_t animating = 0;          // +0x490
  int32_t backColorValue = 0;     // +0x494 0xff: none (init)
  aPort* portValue = nullptr;     // +0x498 its pixels
  void (*paintRoutine)(aObject*) = nullptr;            // +0x49c
  void (*eventRoutine)(aObject*, aEvent*) = nullptr;   // +0x4a0
  int32_t dropTargetCount = 0;    // +0x4a4
  GuiRect* dropTargets = nullptr; // +0x4a8
};

// aObject::handleEvent's drag of an iconized object: where the cursor was.
struct ObjectDrag {
  int32_t lastX = 0;  // 0x007aa988
  int32_t lastY = 0;  // 0x007aa98c
};
extern ObjectDrag objectDrag;

// IsBadReadPtr(object, 4) == 0 (aPostMessage, removeChild). FIX (A): no such test on our side; any object the
// game holds is one, so only no object fails it.
inline bool readable(const void* object) { return object != nullptr; }
