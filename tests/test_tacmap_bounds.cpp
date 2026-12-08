// The tactical map (docs/tacmap.md, MC1-182 part 1) where the original reads or writes through address 0: the port's
// guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Under the address sanitizer, a read or
// write past our memory fails the run.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include <new>

#include "Lib/Heap.h"
#include "Object/gvehicl.h"
#include "Object/objque.h"
#include "Sound/soundsys.h"
#include "Lib/writefolder.h"
#include "Terrain/terrmap.h"
#include "gui/abutton.h"
#include "gui/aport.h"
#include "main.h"
#include "check.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/events.h"

namespace {

// The GUI heap and the application, and every global the map reads put back.
struct World {
  UserHeap* savedHeap = guiHeap;
  aSystem* savedApp = application;
  aSystem* madeApp = nullptr;
  InterfaceObject* savedInterface = events.theInterface;
  SoundSystem* savedSound = soundSystem;
  World() {
    guiHeap = new UserHeap;
    guiHeap->init(0x100000, "GuiHeap");
    if (application == nullptr) application = madeApp = new aSystem;
    application->timerManager = new aTimerManager;
    application->timerManager->Init();
    events.theInterface = nullptr;
    soundSystem = nullptr;
  }
  ~World() {
    application->timerManager->destroy();
    aTimerManager::operator delete(application->timerManager);
    application->timerManager = nullptr;
    delete guiHeap;
    guiHeap = savedHeap;
    delete madeApp;
    application = savedApp;
    events.theInterface = savedInterface;
    soundSystem = savedSound;
  }
};

alignas(16) uint8_t mapStorage[sizeof(TacticalMap)];
alignas(16) uint8_t soundStorage[sizeof(SoundSystem)];

}  // namespace

// destroy (0x742120) with every pointer null, theInterface and MPlayer none: the original writes theInterface +0x9c
// unchecked (FIX (A), docs/fixes.md: TacticalMap::destroy).
TEST(tacmap_destroy_with_nothing_made) {
  World w;
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  map->destroy();
  EXPECT(map->numSalvage == 0);
  map->~TacticalMap();
}

// HideMe (0x745d50) hiding while the video window has a star and the radio has no current message: the original reads
// the message's fields through address 0 (FIX (A), docs/fixes.md: TacticalMap::HideMe).
TEST(tacmap_hide_with_a_movie_and_no_message) {
  World w;
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  auto* video = new VideoWindow;
  video->star = reinterpret_cast<MechWarrior*>(&w);  // any pointer: the star is never touched without a message
  map->videoWindow = video;
  soundSystem = ::new (soundStorage) SoundSystem;
  map->slide = 0;
  map->HideMe(-1);
  EXPECT(video->star == reinterpret_cast<MechWarrior*>(&w));
  map->videoWindow = nullptr;
  delete video;
  soundSystem = nullptr;
  map->~TacticalMap();
}

// AddSalvageString (0x745830) and RefreshSalvage (0x745cd0) with no salvage window: the original calls through address 0
// (FIX (A), docs/fixes.md: TacticalMap::AddSalvageString). The object is never read.
TEST(tacmap_salvage_without_a_window) {
  World w;
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  map->text = nullptr;
  map->numSalvage = 0;
  map->AddSalvageString(nullptr);
  map->RefreshSalvage();
  EXPECT(map->numSalvage == 0 && map->text == nullptr);
  map->~TacticalMap();
}

// updateOrderPalette (0x747410) with no interface: the original reads its picked order unchecked (FIX (A),
// docs/fixes.md: TacticalMap::updateOrderPalette).
TEST(tacmap_order_palette_without_an_interface) {
  World w;
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  events.theInterface = nullptr;
  map->updateOrderPalette();
  map->~TacticalMap();
}

// SetID (0x7465e0) with no object list: nothing is found, the map shows nothing (FIX (A), docs/fixes.md:
// TacticalMap::SetID).
TEST(tacmap_set_id_without_an_object_list) {
  World w;
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  ObjectQueue* const saved = objectList;
  objectList = nullptr;
  map->field7c4 = 0;
  map->shown = reinterpret_cast<BaseObject*>(map);
  map->SetID(0x1005);  // (below 0x1000 the list is not read)
  EXPECT(map->shown == nullptr);
  objectList = saved;
  map->~TacticalMap();
}

// SetID (0x7465e0) on a ground vehicle whose damage shape (vr106.shp) is not there: Fatal's "Unable to open damage
// display shape file" is raised, the pictures that are missing are reported, and nothing is read past what is open.
namespace {
std::vector<std::string> fatalTexts;
struct QuietButton : aToolButton {  // (a button made but not placed: where it is moved is not the question)
  void moveTo(int32_t, int32_t, int32_t) override {}
  void ShowGUIWindow(int32_t) override {}
};
struct IdVehicle : GroundVehicle {
  ObjectType* type = nullptr;
  ObjectType* getObjectType() override { return type; }
};
}  // namespace
TEST(tacmap_set_id_without_its_damage_shape) {
  World w;
  const std::string dir = std::string(MCG_TEST_TMP) + "/tacmap_bounds_empty";
  std::filesystem::create_directories(dir);
  setWriteFolder(dir);
  AssertHooks savedAsserts = assertHooks;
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
  assertHooks.showDialog = [](const char* text, uint32_t) {
    fatalTexts.emplace_back(text ? text : "");
    assertState.errorReturn = ERROR_RETURN_IGNORE;
  };
  fatalTexts.clear();
  char savedArtPath[80];
  std::memcpy(savedArtPath, artPath, sizeof artPath);
  std::snprintf(artPath, sizeof artPath, "%s/", dir.c_str());
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  map->portValue = new aPort;
  EXPECT(map->portValue->init(8, 8) == 0);
  map->port568 = new aPort;
  EXPECT(map->port568->init(8, 8) == 0);
  for (int k = 0; k < 3; ++k) map->objects7a0[k] = new QuietButton;
  map->field7c4 = 1;
  tacticalMapHooks = TacticalMapHooks{};
  tacticalMapHooks.draw = [](TacticalMap*) {};
  static ObjectType type;
  type.iconNumber = 0;
  alignas(IdVehicle) static uint8_t vehicleStorage[sizeof(IdVehicle)];
  alignas(ObjectQueue) static uint8_t queueStorage[sizeof(ObjectQueue)];
  auto* vehicle = ::new (vehicleStorage) IdVehicle;
  vehicle->objectClass = 3;
  vehicle->type = &type;
  vehicle->seats = 0;
  MoverRoster[0x300 - 0x200] = vehicle;
  ObjectQueue* const savedQueue = objectList;
  objectList = reinterpret_cast<ObjectQueue*>(queueStorage);
  map->SetID(0x300);
  bool opened = false;
  for (const std::string& text : fatalTexts)
    if (text.find("Unable to open damage display shape file") != std::string::npos) opened = true;
  EXPECT(opened);
  EXPECT(map->shown == vehicle);
  MoverRoster[0x300 - 0x200] = nullptr;
  objectList = savedQueue;
  std::memcpy(artPath, savedArtPath, sizeof artPath);
  assertHooks = savedAsserts;
}
