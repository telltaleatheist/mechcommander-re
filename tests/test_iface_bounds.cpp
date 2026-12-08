// The interface's part 1 (docs/iface.md, MC1-190) where the original reads or writes past its data or through
// address 0: the port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of; and a mission's
// StartScenario and EndScenario, which it leaves out. Under the address sanitizer, a read or write past our memory
// fails the run.
#include <cstdint>
#include <cstring>
#include <new>
#include <string>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Object/comndr.h"
#include "Object/gameobj.h"
#include "Object/group.h"
#include "Object/objque.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Terrain/terrmap.h"
#include "check.h"
#include "main.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/events.h"
#include "iface/iface.h"

namespace {

std::string asserts;

// The GUI heap, the application, a screen window, HomeCommander's four groups, and every global put back.
struct World {
  UserHeap* savedHeap = guiHeap;
  aSystem* savedApp = application;
  aSystem* madeApp = nullptr;
  InterfaceObject* savedInterface = events.theInterface;
  aObject* savedScreen = events.screenWindow;
  SoundSystem* savedSound = soundSystem;
  Commander* savedCommander = HomeCommander;
  ObjectQueue* savedList = objectList;
  TacticalMap* savedMap = Terrain::terrainTacticalMap;
  AssertHooks savedAsserts = assertHooks;
  InterfaceHooks savedHooks = interfaceHooks;
  aPort* savedScreenPort = screenPort;
  aPort madePort;
  aObject* screen = nullptr;
  SoundSystem sound;
  Commander commander;
  MoverGroup groups[4];
  InterfaceObject* made = nullptr;

  World() {
    guiHeap = new UserHeap;
    guiHeap->init(0x400000, "GuiHeap");
    if (application == nullptr) application = madeApp = new aSystem;
    application->screenWidth = 640, application->screenHeight = 480;
    application->timerManager = new aTimerManager;
    application->timerManager->Init();
    EXPECT(madePort.init(640, 480) == 0);
    screenPort = &madePort;
    screen = new aObject;
    screen->init(0, 0, 640, 480, nullptr);
    events.screenWindow = screen;
    soundSystem = &sound;
    for (int32_t g = 0; g < 4; g++) {
      groups[g].id = g;
      commander.groups[g] = &groups[g];
    }
    HomeCommander = &commander;
    objectList = nullptr;
    asserts.clear();
    assertHooks.stopMovies = [] {};
    assertHooks.symbolFromAddress = [](uint32_t) { return ""; };
    assertHooks.locationFromAddress = [](uint32_t) { return ""; };
    assertHooks.captureAddress = []() -> uint32_t { return 0; };
    assertHooks.initStackWalk = [] {};
    assertHooks.walkStack = []() -> uint32_t { return 0; };
    assertHooks.processorDetails = [](FixedLengthString&) {};
    assertHooks.machineDetails = [](FixedLengthString&) {};
    assertHooks.gameDetails = [](FixedLengthString&) {};
    assertHooks.hideCursor = [] {};
    assertHooks.showDialog = [](const char*, uint32_t) {
      asserts += std::string(assertState.exceptionText ? assertState.exceptionText : "") + "\n";
      assertState.errorReturn = ERROR_RETURN_IGNORE;
    };
    interfaceHooks = InterfaceHooks{};
    interfaceHooks.mechIconSetId = [](FriendlyMechIcon* icon, int32_t partId) { icon->partId = partId; };
    interfaceHooks.isOurs = [](int16_t) { return int32_t(1); };
    moveCallback = scrollCallback = nullptr;
  }
  // The interface made and its init run (no iface.fit: init stops at the file, the bar made).
  InterfaceObject* iface() {
    made = new InterfaceObject;
    events.theInterface = made;
    EXPECT(made->init() != 0 && made->mechBar != nullptr);
    made->shuffleFrames = 0xf;
    return made;
  }
  ~World() {
    if (made != nullptr) {
      made->destroy();
      delete made;
    }
    screen->numChildren = 0;  // (the interface's children are let go with it)
    screen->destroy();
    delete screen;
    madePort.destroy();
    screenPort = savedScreenPort;
    application->timerManager->destroy();
    aTimerManager::operator delete(application->timerManager);
    application->timerManager = nullptr;
    delete guiHeap;
    guiHeap = savedHeap;
    delete madeApp;
    application = savedApp;
    events.theInterface = savedInterface;
    events.screenWindow = savedScreen;
    soundSystem = savedSound;
    HomeCommander = savedCommander;
    objectList = savedList;
    Terrain::terrainTacticalMap = savedMap;
    assertHooks = savedAsserts;
    interfaceHooks = savedHooks;
  }
};

alignas(16) uint8_t mapStorage[sizeof(TacticalMap)];

}  // namespace

// The game's calls of the interface with none made: nothing runs (the original calls through address 0; FIX (A),
// docs/fixes.md: theInterface). The observer sees each call.
TEST(iface_calls_without_an_interface) {
  World w;
  events.theInterface = nullptr;
  static int32_t seen = 0;
  seen = 0;
  interfaceHooks.called = [](uint32_t, int32_t, int32_t, int32_t, int32_t) { seen++; };
  interfaceStartScenario();
  interfaceEndScenario();
  interfaceAddMech(1, 0, 1, 1);
  interfaceActivateMech(1);
  interfaceRemoveMech(1);
  EXPECT(interfaceMechIcon(1) == nullptr);
  EXPECT(seen == 6);
}

// AddMech (0x6d0450) off the bar past the reserve's 24 slots: the original writes on into the interface's next
// fields (FIX (A), docs/fixes.md: InterfaceObject::AddMech); the count still goes up, GetMechIconFromID reads only
// the 24.
TEST(iface_reserve_past_24) {
  World w;
  InterfaceObject* in = w.iface();
  for (int32_t i = 0; i < 26; i++) EXPECT(in->AddMech(100 + i, 0, 1, 0) == 0);
  EXPECT(in->numReserve == 26 && in->reserve[23]->partId == 123);
  EXPECT(in->GetMechIconFromID(123) == in->reserve[23]);
  EXPECT(in->GetMechIconFromID(125) == nullptr);
  in->numReserve = 24;
}

// PlaceButtons (0x6caba0) with buttons whose lance is below 0: the original moves lances[lance], for -12..-1 the
// bar's buttons[12 + lance] (kept), below that past the bar (FIX (A), docs/fixes.md: aMechBar::PlaceButtons).
TEST(iface_place_negative_lance) {
  World w;
  InterfaceObject* in = w.iface();
  EXPECT(in->AddMech(7, -12, 1, 1) == 0 && in->AddMech(8, -100000, 1, 1) == 0);
  EXPECT(in->mechBar->InitLances() == 0);  // (PlaceButtons(0); no art: the pictures' asserts, ignored)
  EXPECT(in->mechBar->buttons[0]->y() == 2 && in->mechBar->buttons[1]->y() == 0xf);
}

// RemoveMech (0x6d05f0) for a button marked +0x528 whose lance has no lance icon: the original asserts and then reads
// through address 0 (FIX (A), docs/fixes.md: InterfaceObject::RemoveMech).
TEST(iface_remove_with_no_lance_icon) {
  World w;
  InterfaceObject* in = w.iface();
  EXPECT(in->AddMech(9, 3, 1, 1) == 0);
  in->mechBar->buttons[0]->field528 = 1;
  in->RemoveMech(9);
  EXPECT(asserts.find("NULL lanceIcon") != std::string::npos);
}

// LanceIcon::init (0x6caf90) with no group for the lance: the original calls getId through address 0 (FIX (A),
// docs/fixes.md: LanceIcon). No art: the pictures' asserts, ignored.
TEST(iface_lance_without_a_group) {
  World w;
  w.commander.groups[2] = nullptr;
  auto* lance = new LanceIcon;
  lance->init(int16_t(2));
  EXPECT(lance->group == nullptr && lance->id == -1);
  lance->destroy();
  delete lance;
}

// LanceIcon::display (0x6cb2c0) for a lance whose id is past the eight colors: the original reads lanceColorArray on
// into the next data (FIX (A), docs/fixes.md: LanceIcon). Its pictures are blank ports.
TEST(iface_lance_color_past_eight) {
  World w;
  InterfaceObject* in = w.iface();
  auto* lance = new LanceIcon;
  EXPECT(lance->aObject::init(0, 2, 0x25, 0xd, nullptr) == 0);
  for (aPort** p : {&lance->gold, &lance->firstCap, &lance->shortLine, &lance->longLine, &lance->secondCap}) {
    *p = new aPort;
    EXPECT((*p)->init(4, 4) == 0);
  }
  lance->id = 9;
  lance->showing = 1;
  in->mechBar->addChild(lance);
  lance->display();
  lance->id = -3;
  lance->display();
  in->mechBar->removeChild(lance);
  lance->destroy();
  delete lance;
}

// A mission's start and end on the interface (StartScenario 0x6d01c0, EndScenario 0x6d0320) with buttons on the bar
// and in reserve, a tactical map made and not initialized, the parser's functions unset: what each makes is let go.
TEST(iface_start_and_end_scenario) {
  World w;
  InterfaceObject* in = w.iface();
  static unsigned char parser[0x50];
  interfaceHooks.newParser = [] { return reinterpret_cast<Parser*>(parser); };
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  Terrain::terrainTacticalMap = map;
  EXPECT(in->AddMech(3, 0, 1, 1) == 0 && in->AddMech(4, 1, 0, 1) == 0 && in->AddMech(5, 1, 1, 0) == 0);
  static int32_t ids = 0;
  ids = 0;
  map->videoWindow = nullptr;
  EXPECT(in->StartScenario() == 0);
  EXPECT(in->parser != nullptr && scrollCallback != nullptr && in->mechBar->lances[3] != nullptr);
  EXPECT(in->order == 0 && in->field10c == -1);
  in->EndScenario();
  EXPECT(in->parser == nullptr && scrollCallback == nullptr && in->mechBar->numButtons == 0);
  EXPECT(in->numReserve == 0 && in->reserve[0] == nullptr && in->mechBar->lances[0] == nullptr);
  map->~TacticalMap();
}
