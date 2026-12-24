// MC1-452: the script built-ins' links to the game (docs/abl.md, "Built-ins at run time") as the program's start sets
// them. The differential tests set their own, so only these see one the start leaves out.
#include <cstdint>
#include <cstring>
#include <iterator>
#include <new>

#include "Object/warrior.h"
#include "abl/ablgame.h"
#include "abl/ablgen.h"
#include "ai/move.h"
#include "check.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/display.h"
#include "gui/events.h"
#include "mission/scenario.h"

namespace {
template <class T>
struct Zeroed {
  alignas(T) unsigned char bytes[sizeof(T)];
  T* make() {
    std::memset(bytes, 0, sizeof bytes);
    return ::new (static_cast<void*>(bytes)) T;  // never destroyed: the destructors free what init made
  }
};

// The tables as a fresh start finds them, put back when the test ends.
struct FreshLinks {
  AblGameState state = ablGameState;
  AblGameHooks hooks = ablGameHooks;
  FreshLinks() {
    ablGameState = AblGameState{};
    ablGameHooks = AblGameHooks{};
    installGameHooks();
  }
  ~FreshLinks() {
    ablGameState = state;
    ablGameHooks = hooks;
  }
};

using Link = void (*)();
template <class Table, class Fn>
void eachLink(const Table& table, Fn fn) {
  static_assert(sizeof(Table) % sizeof(Link) == 0);
  for (size_t at = 0; at < sizeof(Table); at += sizeof(Link)) {
    Link link;
    std::memcpy(&link, reinterpret_cast<const char*>(&table) + at, sizeof link);
    fn(at, link);
  }
}
template <class Table, class Member>
size_t placeOf(const Table& table, const Member& member) {
  return size_t(reinterpret_cast<const char*>(&member) - reinterpret_cast<const char*>(&table));
}
}  // namespace

// Every member, a new one too, is set: a built-in with none gives its script a made-up answer.
TEST(script_links_are_all_set_at_the_start) {
  const FreshLinks fresh;
  eachLink(ablGameState, [](size_t at, Link link) {
    if (link == nullptr) std::printf("  ablGameState's link %d isn't set\n", int(at / sizeof(Link)));
    EXPECT(link != nullptr);
  });
  const AblGameHooks& h = ablGameHooks;
  const size_t readTheGameWithNone[] = {  // ablxgame.cpp goes to the real object when these are null
      placeOf(h, h.classField),    placeOf(h, h.playABLDigitalMusic), placeOf(h, h.stopABLMusic),
      placeOf(h, h.playABLSFX),    placeOf(h, h.playABLVideo),        placeOf(h, h.playBettySample),
      placeOf(h, h.addTimer),      placeOf(h, h.removeTimer),         placeOf(h, h.terrainElevation),
      placeOf(h, h.markRadiusSeen)};
  eachLink(h, [&](size_t at, Link link) {
    bool known = link != nullptr;
    for (const size_t place : readTheGameWithNone) known = known || place == at;
    if (!known) std::printf("  ablGameHooks' link %d isn't set\n", int(at / sizeof(Link)));
    EXPECT(known);
  });
}

// Each one's answer is the running mission's (0x0062f8d0, 0x0062f8f0, 0x0062fd00, 0x006329e0, 0x00635be0).
TEST(script_links_read_the_running_mission) {
  const FreshLinks fresh;
  const AblGameState& s = ablGameState;
  for (Link link : {Link(s.actualTime), Link(s.timeLimit), Link(s.numWarriors), Link(s.warrior), Link(s.warriorStatus),
                    Link(s.getTimer), Link(s.tickCount), Link(s.timeGetTime), Link(s.relativePositionToPoint),
                    Link(s.chatPrint)})
    if (link == nullptr) {
      EXPECT(link != nullptr);
      return;
    }
  const float clockWas = events.actualTime;
  Scenario* const scenarioWas = events.scenario;
  aSystem* const applicationWas = application;
  const auto ticksWas = ::display.tickCount;

  events.actualTime = 32.5f;
  EXPECT(s.actualTime() == 32.5f);

  events.scenario = nullptr;
  EXPECT(s.timeLimit() == -1);
  EXPECT(s.numWarriors() == 0 && s.warrior(1) == 0);
  static Zeroed<Scenario> scenarioSlot;
  static Zeroed<MechWarrior> pilotSlot;
  Scenario* const scenario = scenarioSlot.make();
  MechWarrior* const pilot = pilotSlot.make();
  MechWarrior* pilots[3] = {nullptr, nullptr, pilot};  // from 1
  scenario->timeLimit = 900;
  scenario->numWarriors = 2;
  scenario->warriors = pilots;
  pilot->field34 = 4;
  events.scenario = scenario;
  EXPECT(s.timeLimit() == 900);
  EXPECT(s.numWarriors() == 2);
  EXPECT(s.warrior(1) == 0 && s.warrior(2) == 1 && s.warrior(3) == 0);
  EXPECT(s.warriorStatus(2) == 4);
  scenario->warriors = nullptr;
  events.scenario = scenarioWas;

  static Zeroed<aSystem> systemSlot;
  static Zeroed<aTimerManager> managerSlot;
  application = systemSlot.make();
  uint32_t start = 0, duration = 0;
  EXPECT(s.getTimer(7, &start, &duration) == 0);
  aTimerManager* const manager = managerSlot.make();
  aTimer timer;
  timer.interval = 20000;
  timer.last = 1000;
  timer.object = application;
  timer.id = 7;
  application->timerManager = manager;
  manager->slot(0) = &timer;
  manager->count = 1;
  EXPECT(s.getTimer(8, &start, &duration) == 0);
  EXPECT(s.getTimer(7, &start, &duration) == 1 && start == 1000 && duration == 20000);
  manager->count = 0;
  application->timerManager = nullptr;
  application = applicationWas;

  ::display.tickCount = [] { return 4321u; };
  EXPECT(s.tickCount() == 4321 && s.timeGetTime() == 4321);
  ::display.tickCount = ticksWas;

  const float from[3] = {100.0f, -50.0f, 0.0f};
  float to[3] = {9.0f, 9.0f, 9.0f};
  s.relativePositionToPoint(to, from, 90.0f, 0.0f, 0);
  const vector_3d same = relativePositionToPoint(vector_3d{100.0f, -50.0f, 0.0f}, 90.0f, 0.0f, 0);
  EXPECT(to[0] == same.x && to[1] == same.y && to[2] == same.z && to[0] == 100.0f);

  char text[] = "no map, nothing to write in";
  s.chatPrint(text);
  events.actualTime = clockWas;
}
