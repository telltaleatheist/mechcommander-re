// The interface's base where the original runs off its own memory (MC1-40): the port's guards, each case made to
// happen (also under the address sanitizer). The rest is checked against the original: test_gui.py. docs/gui.md.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "Lib/Heap.h"
#include "Lib/writefolder.h"
#include "abl/abldbug.h"
#include "check.h"
#include "gui/abutton.h"
#include "gui/afont.h"
#include "gui/aobject.h"
#include "gui/aport.h"
#include "gui/ascroll.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/awindow.h"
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
  // The timer's block in guiHeap (the port's timer lives beside it, docs/heaps.md): where the original's was. The
  // guard's own catch is the sanitizer's: unguarded, the port writes into its freed timer, not into the block.
  const uint8_t* firstBlock = static_cast<const uint8_t*>(
      guiHeap->at(heapObjectAddress(guiHeap, m->GetTimer(int16_t(0)))));
  tick = 0x5eed1234;  // what the original would write into the freed block's free-list link (+4)
  TimerCallback();
  EXPECT(a->events == 1);
  EXPECT(m->count == 0);
  uint32_t word;
  std::memcpy(&word, firstBlock + 4, 4);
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

// The ABL debugger's output pane (ScrollingTextWindow, MC1-55; never made in the game): a line every 10 pixels, each
// print moving the lines up one and writing at the foot, 2 pixels in, in the system font; resize wipes it. A font of
// 128 characters, each 3 by 4 pixels of its number + 1.
TEST(abl_debugger_text_window_scrolls_a_line_each_print) {
  Gui g;
  constexpr uint32_t kCount = 128, kTable = 0x10 + kCount * 4, kGlyph = 4 + 3 * 4;
  std::vector<uint8_t> data(kTable + kCount * kGlyph, 0);
  auto put = [&](uint32_t at, uint32_t v) { std::memcpy(&data[at], &v, 4); };
  put(0, 0x2e31);
  put(4, kCount);
  put(8, 4);
  for (uint32_t k = 0; k < kCount; ++k) {
    put(0x10 + 4 * k, kTable + k * kGlyph);
    put(kTable + k * kGlyph, 3);
    std::memset(&data[kTable + k * kGlyph + 4], int(k + 1), 12);
  }
  aFont font;
  font.data = data.data();
  for (int i = 0; i < 256; ++i) font.colors[i] = uint8_t(i);
  aFont* savedFont = guiFonts.systemFont;
  guiFonts.systemFont = &font;
  {
    ScrollingTextWindow w;
    w.init();
    EXPECT(w.cols == 0 && w.rows == 0);
    EXPECT(w.init(0, 0, 40, 30, "debug") == 0);
    EXPECT(w.cols == 4 && w.rows == 3);
    auto pixel = [&](int32_t x, int32_t y) {
      WINDOW* b = w.port()->bitmap();
      return b->buffer[y * (b->x_max + 1) + x];
    };
    EXPECT(pixel(0, 0) == 0xff && pixel(39, 29) == 0xff);  // wiped to init's back color (none: 0xff)
    w.setBackColor(0x16);
    char a[] = "A", b[] = "B";
    w.print(a);
    EXPECT(pixel(2, 20) == 'A' + 1 && pixel(4, 23) == 'A' + 1);
    EXPECT(pixel(1, 20) == 0x16 && pixel(2, 24) == 0x16 && pixel(39, 29) == 0x16);  // the foot filled
    EXPECT(pixel(2, 19) == 0xff);
    w.print(b);
    EXPECT(pixel(2, 10) == 'A' + 1 && pixel(2, 20) == 'B' + 1);
    EXPECT(pixel(2, 9) == 0xff && pixel(2, 0) == 0xff);
    w.resize(50, 40);
    EXPECT(w.cols == 5 && w.rows == 4);
    EXPECT(pixel(2, 10) == 0x16 && pixel(2, 20) == 0x16);
    w.print(a);
    EXPECT(pixel(2, 30) == 'A' + 1);
  }
  guiFonts.systemFont = savedFont;
}

// The widgets' crashes the original has, guarded (FIX (A), docs/fixes.md): a button let go with no parent, a
// separator's callback or message, negative indexes into a menu and the button bars, a bar laid out 0 to a row, a
// scroll bar 18 high dragged (a division by zero: a crash on x86, 0 on arm64), a title bar with no window.
TEST(gui_widget_guards) {
  Gui g;
  static int ran = 0;
  ran = 0;
  aFont blank;  // no file: 0 high
  aFont* const savedFont = guiFonts.whiteFont;
  guiFonts.whiteFont = &blank;
  aEvent e;
  e.clear();

  // A loose button: pressed, then let go over it. Let go and no callback, its parent's place not read.
  aButton* button = new aButton;
  EXPECT(button->init(0, 0, 10, 10, nullptr) == 0);
  button->callback()->setExec([] { ++ran; });
  e.type = EVENT_LEFT_DOWN;
  e.x = e.y = 4;
  button->handleEvent(&e);
  EXPECT(application->grabbedObject() == button);
  e.type = EVENT_LEFT_UP;
  button->handleEvent(&e);
  EXPECT(application->grabbedObject() == nullptr && ran == 0);
  aCloseButton* close = new aCloseButton;
  EXPECT(close->init(0, 0, 10, 10, nullptr) == 0);
  close->callback()->setExec([] { ++ran; });
  e.type = EVENT_LEFT_DOWN;
  close->handleEvent(&e);
  e.type = EVENT_LEFT_UP;
  close->handleEvent(&e);
  EXPECT(application->grabbedObject() == nullptr && ran == 0);

  // A menu: an item, a separator. The separator's callback and message, and every index call at -1.
  aMenu* menu = new aMenu;
  EXPECT(menu->init(0, 0, 40, 40, nullptr) == 0);
  char item[] = "Item";
  EXPECT(menu->AddItem(item) == 0);
  EXPECT(menu->AddSeparator() == 2);
  menu->SetCallback(1, [] { ++ran; });
  menu->SetMessage(1, menu, 0x20);
  menu->SetCallback(-1, [] { ++ran; });
  menu->SetMessage(-1, menu, 0x20);
  menu->SetItemData(-1, 7);
  menu->SetItemLetter(-1, 'x');
  char other[] = "Other";
  EXPECT(menu->ChangeItemString(-1, other) == -0x1111fffd);
  EXPECT(menu->GetItemData(-1) == -0x1111fffd);
  EXPECT(menu->GetItemLetter(-1) == '\x03');
  EXPECT(menu->RemoveItem(int16_t(-1)) == 0);
  EXPECT(menu->count == 2 && menu->GetItemData(0) == 0 && menu->GetItemData(1) == -1);
  // Before the lists: the letters' flag (itemData[-1] there), the item text (letters[-1] is its pointer's last
  // byte), the item height (callbacks[-1], called through as a callback).
  EXPECT(menu->hasLetters == 0 && menu->itemHeight == 8);
  EXPECT(std::strcmp(menu->items, "Item") == 0);
  EXPECT(ran == 0);

  // A window bar: two buttons, -1 everywhere, then 0 to a row (nothing laid out).
  aWindowBar* bar = new aWindowBar;
  EXPECT(bar->init(0, 0, 10, 10, nullptr) == 0);
  aButton* b1 = new aButton;
  aButton* b2 = new aButton;
  b1->init(0, 0, 32, 32, nullptr);
  b2->init(0, 0, 32, 32, nullptr);
  EXPECT(bar->AddButton(b1) == 0 && bar->AddButton(b2) == 0);
  EXPECT(bar->GetButton(-1) == nullptr);
  EXPECT(bar->RemoveButton(-1) == -0x1111fffd);
  EXPECT(bar->InsertButton(b1, -1) == -0x1111ffff);
  EXPECT(bar->GetButton(0) == b1 && bar->GetButton(1) == b2);
  bar->SetMaxLength(1);  // one to a row: the second under the first
  const int32_t barW = bar->width(), barH = bar->height(), b2x = b2->x(), b2y = b2->y();
  EXPECT(b2x == 0 && b2y == 32);
  bar->SetMaxLength(0);  // unguarded on arm64 (no trap): laid out along one row, the second beside the first
  EXPECT(bar->width() == barW && bar->height() == barH && b2->x() == b2x && b2->y() == b2y);

  // A scroll bar 18 high (made by hand: init needs art.pak) with its tab dragged.
  aScrollBar* scroll = new aScrollBar;
  EXPECT(scroll->aObject::init(0, 0, 18, 18, nullptr) == 0);
  aObject* tab = new aObject;
  EXPECT(tab->init(1, 1, 16, 16, nullptr) == 0);
  scroll->addChild(tab);
  scroll->tab = tab;
  scroll->scrollPos = 5;
  e.type = EVENT_LEFT_DOWN;
  e.x = e.y = 9;
  ScrollTabHandler(tab, &e);
  e.type = EVENT_MOUSE_MOVE;
  e.y = 12;
  ScrollTabHandler(tab, &e);
  EXPECT(scroll->scrollPos == 5);
  e.type = EVENT_LEFT_UP;
  ScrollTabHandler(tab, &e);

  // A title bar with no window: pressed, moved and let go, nothing.
  aTitleBar* titleBar = new aTitleBar;
  for (int32_t type : {EVENT_LEFT_DOWN, EVENT_MOUSE_MOVE, EVENT_LEFT_UP}) {
    e.type = type;
    titleBar->handleEvent(&e);
  }
  EXPECT(application->grabbedObject() == nullptr);

  delete titleBar;
  scroll->tab = nullptr;
  scroll->removeChild(tab);
  tab->destroy();
  delete tab;
  scroll->aObject::destroy();
  delete scroll;
  bar->destroy();  // its buttons too
  delete bar;
  menu->destroy();
  delete menu;
  for (aButton* b : {static_cast<aButton*>(close), button}) {
    b->destroy();
    delete b;
  }
  guiFonts.whiteFont = savedFont;
}
