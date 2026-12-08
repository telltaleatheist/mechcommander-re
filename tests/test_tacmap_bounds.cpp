// The tactical map (docs/tacmap.md, MC1-182 part 1) where the original reads or writes through address 0: the port's
// guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Under the address sanitizer, a read or
// write past our memory fails the run.
#include <cstdint>
#include <new>

#include "Lib/Heap.h"
#include "Sound/soundsys.h"
#include "Terrain/terrmap.h"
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
  void* savedInterface = events.theInterface;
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

// HideMe (0x745d50) hiding while the video window has a movie and the radio has no current message: the original reads
// the message's fields through address 0 (FIX (A), docs/fixes.md: TacticalMap::HideMe).
TEST(tacmap_hide_with_a_movie_and_no_message) {
  World w;
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  auto* video = new VideoWindow;
  video->movie = &w;  // any pointer: the movie is never touched without a message
  map->videoWindow = video;
  soundSystem = ::new (soundStorage) SoundSystem;
  map->slide = 0;
  map->HideMe(-1);
  EXPECT(video->movie == &w);
  map->videoWindow = nullptr;
  delete video;
  soundSystem = nullptr;
  map->~TacticalMap();
}
