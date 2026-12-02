// The interface's base where the original runs off its own memory (MC1-40): the port's guards, each case made to
// happen (also under the address sanitizer). The rest is checked against the original: test_gui.py. docs/gui.md.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "Lib/Heap.h"
#include "Lib/writefolder.h"
#include "check.h"
#include "gui/aobject.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/display.h"
#include "gui/events.h"
#include "main.h"

namespace {

uint32_t tick = 0;

// guiHeap, an application with a timer manager, and a 64 by 48 screen port; all gone again on leaving.
struct Gui {
  std::vector<uint8_t> screen = std::vector<uint8_t>(64 * 48, 0);
  aSystem* madeApp = nullptr;
  uint32_t (*savedTick)() = nullptr;

  Gui() {
    guiHeap = new UserHeap;
    guiHeap->init(0x100000, "GuiHeap");
    if (!application) application = madeApp = new aSystem;
    application->screenWidth = 64;
    application->screenHeight = 48;
    screenPort = new aPort;
    screenPort->init(64, 48);
    screenPort->bitmap()->buffer = screen.data();
    application->timerManager = new aTimerManager;
    application->timerManager->Init();
    savedTick = display.tickCount;
    display.tickCount = [] { return tick; };
  }
  ~Gui() {
    display.tickCount = savedTick;
    application->timerManager->destroy();
    aTimerManager::operator delete(application->timerManager);
    application->timerManager = nullptr;
    application->numCallbacks = 0;
    screenPort->bitmap()->buffer = nullptr;
    screenPort->destroy();
    delete screenPort;
    screenPort = nullptr;
    if (madeApp) {
      delete madeApp;
      application = nullptr;
    }
    guiHeap->destroy();
    delete guiHeap;
    guiHeap = nullptr;
  }
};

// An object whose timer event removes all its timers (action 2), or one by id (1), or adds one (3).
class Handler : public aObject {
 public:
  static void* operator new(size_t size) { return ::operator new(size); }
  static void operator delete(void* p) { ::operator delete(p); }
  int32_t action = 0;
  int32_t events = 0;
  void handleEvent(aEvent*) override {
    ++events;
    aTimerManager* m = application->timerManager;
    if (action == 1) m->RemoveTimer(this, 0);
    if (action == 2) m->RemoveTimers(this);
    if (action == 3) m->AddTimer(this, 9, 0, 0, 0, 0);
  }
};

}  // namespace

// addChild: no object (the original reads its parent first) and a 256th child (past the list, once the player
// ignores the assert); child(-1); an iconized object drawn with no icon; SetBit on an object grown past its port.
TEST(gui_object_guards) {
  Gui g;
  const std::string dir = std::string(MCG_TEST_TMP) + "/gui_object_guards";
  std::filesystem::create_directories(dir);
  setWriteFolder(dir);  // the assert's report
  static int asserts = 0;
  asserts = 0;
  const AssertHooks saved = assertHooks;
  assertHooks.showDialog = [](const char*, uint32_t) {
    ++asserts;
    assertState.errorReturn = ERROR_RETURN_IGNORE;
  };
  aObject* root = new aObject;
  root->init(0, 0, 64, 48, nullptr);
  events.screenWindow = root;  // setState redraws the screen's children
  root->addChild(nullptr);
  EXPECT(root->numberOfChildren() == 0);
  std::vector<aObject*> kids;
  for (int i = 0; i < 256; ++i) {
    kids.push_back(new aObject);
    kids.back()->init(i % 60, i % 40, 4, 4, nullptr);
    root->addChild(kids.back());
  }
  assertHooks = saved;
  setWriteFolder("");
  EXPECT(asserts == 1);  // "Too many children!", ignored
  EXPECT(root->numberOfChildren() == 255);
  EXPECT(kids[255]->parent == root && root->child(254) != kids[255]);  // its parent set, as the original's; not listed
  EXPECT(root->child(-1) == nullptr);
  EXPECT(root->child(254) == kids[254]);
  aObject* small = kids[0];
  small->setState(2);
  EXPECT(small->state() == 2 && small->icon() == nullptr);
  small->draw();  // nothing: no icon to draw
  aObject* grown = kids[1];
  grown->init(0, 0, 30, 30, nullptr);
  grown->resize(4, 4);  // the port too
  grown->maximize();    // back to init's size; the port stays 4 by 4
  EXPECT(grown->width() == 30 && grown->port()->width() == 4);
  // Past the port's 16 bytes: nowhere (guiHeap's arena, which the sanitizer doesn't see into: compared here).
  uint8_t* bits = static_cast<uint8_t*>(grown->port()->bits());
  const std::vector<uint8_t> after(bits + 16, bits + 1024);
  grown->SetBit(29, 29, 7);
  EXPECT(std::memcmp(after.data(), bits + 16, after.size()) == 0);
  grown->SetBit(5, 0, 9);    // the row is the object's width (quirk): at 5, in the port's second row
  EXPECT(static_cast<uint8_t*>(grown->port()->bits())[5] == 9);
  for (aObject* k : kids) {
    k->destroy();
    delete k;
  }
  root->numChildren = 0;
  events.screenWindow = nullptr;
  root->destroy();
  delete root;
}

// A negative index; a timer event freeing its own timer and another (the original writes the time into the freed
// block); 100 timers and then a removal left waiting (the original writes the object over the 100th).
TEST(gui_timer_guards) {
  Gui g;
  aTimerManager* m = application->timerManager;
  Handler* a = new Handler;
  Handler* b = new Handler;
  EXPECT(m->GetTimer(int16_t(-1)) == nullptr);
  m->RemoveTimer(int32_t(-1));
  // a's event removes both its timers: its own (now) and the other (after the unlock).
  a->action = 2;
  tick = 1000;
  EXPECT(m->AddTimer(a, 0, 10, 0, 0, 0) == 0);
  EXPECT(m->AddTimer(a, 1, 500, 0, 0, 0) == 0);
  aTimer* first = m->GetTimer(int16_t(0));
  tick = 0x5eed1234;  // what the original would write into the freed block's free-list link (+4)
  TimerCallback();
  EXPECT(a->events == 1);
  EXPECT(m->count == 0);
  uint32_t word;
  std::memcpy(&word, reinterpret_cast<uint8_t*>(first) + 4, 4);
  EXPECT(word != 0x5eed1234);
  EXPECT(guiHeap->malloc(64) != nullptr);  // the heap's free list still whole
  // 99 timers, then b's event adds the 100th (in the first waiting removal's place); a removal left waiting then
  // lets it go.
  tick = 2000;
  a->action = 0;
  b->action = 3;
  for (int i = 0; i < 98; ++i) EXPECT(m->AddTimer(a, int16_t(i), 1u << 30, 0, 0, 0) == 0);
  EXPECT(m->AddTimer(b, 0, 5, 0, 0, 0) == 0);
  EXPECT(m->count == 99);
  tick = 3000;
  TimerCallback();
  EXPECT(b->events == 1);
  EXPECT(m->count == 100);
  EXPECT(m->slot(99) != nullptr && m->slot(99)->object == b && m->slot(99)->id == 9);
  m->LockTimersExcept(nullptr);
  m->RemoveTimer(a, 3);  // left waiting: first, the 100th let go
  EXPECT(m->count == 99 && m->whackCount == 1);
  m->UnlockTimers();
  EXPECT(m->count == 98 && m->whackCount == 0);
  for (int i = 0; i < m->count; ++i) EXPECT(m->slot(i)->object == a || m->slot(i)->object == b);
  m->destroy();
  m->Init();
  delete a;
  delete b;
}
