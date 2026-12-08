// The mission results screen (docs/missionres.md) where the original reads or writes through address 0 or past its
// memory: the port's guards (FIX (A), docs/fixes.md), which the differential test keeps clear of. Each runs a case the
// original would take out of bounds; under the address sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "Color/Color.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/mover.h"
#include "Object/team.h"
#include "Terrain/terrain.h"
#include "Terrain/terrmap.h"
#include "network/multplyr.h"
#include "Object/warrior.h"
#include "Object/objque.h"
#include "check.h"
#include "gui/afont.h"
#include "gui/aobject.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/events.h"
#include "main.h"
#include "mission/mission.h"
#include "mission/scenario.h"

namespace {

std::vector<uint8_t> dotFont() {
  constexpr uint32_t count = 256, glyph = 4 + 2, tableEnd = 0x10 + count * 4;
  std::vector<uint8_t> f(tableEnd + count * glyph, 0);
  auto put = [&](uint32_t at, uint32_t v) { std::memcpy(f.data() + at, &v, 4); };
  put(0, 0x2e31);
  put(4, count);
  put(8, 2);
  for (uint32_t k = 0; k < count; ++k) {
    const uint32_t at = tableEnd + k * glyph;
    put(0x10 + k * 4, at);
    put(at, 1);
    f[at + 4] = f[at + 5] = 0x77;
  }
  return f;
}

// The GUI heap, the art file, the application and the screen window, every font a dot font, and every global the screen
// reads set to none.
struct World {
  std::vector<uint8_t> pixels = std::vector<uint8_t>(64 * 48, 0);
  std::vector<uint8_t> fontData = dotFont();
  aFont dots;
  GuiFonts savedFonts = guiFonts;
  aSystem* madeApp = nullptr;
  UserHeap* savedHeap = guiHeap;
  PacketFile* savedArt = artFile;
  aObject* screen = nullptr;
  Scenario* savedScenario = events.scenario;
  Team* savedHome = homeTeam;
  void* savedInterface = events.theInterface;
  void* savedMPlayer = events.MPlayer;
  TacticalMap* savedMap = Terrain::terrainTacticalMap;
  MultiPlayer network;
  MissionStandIn* savedMission = events.mission;
  AssertHooks savedAsserts = assertHooks;
  MissionResultsHooks savedHooks = missionResultsHooks;
  std::string dir;
  MissionStandIn mission;
  alignas(16) uint8_t paletteStorage[sizeof(Palette)] = {};  // (no constructor: it takes memory from the heaps)
  std::vector<uint8_t> haze = std::vector<uint8_t>(0x2000, 0x40);
  Palette* savedPalette = gamePalette;
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;

  World() {
    dir = std::string(MCG_TEST_TMP) + "/missionres_bounds";
    std::filesystem::create_directories(dir);
    setWriteFolder(dir);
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
    assertHooks.showDialog = [](const char*, uint32_t) { assertState.errorReturn = ERROR_RETURN_IGNORE; };
    missionResultsHooks = MissionResultsHooks{};
    EXPECT(cache.init(0x40000, "missionres objects") == 0);
    EXPECT(sys.init(0x40000, "missionres system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    guiHeap = new UserHeap;
    guiHeap->init(0x100000, "GuiHeap");
    artFile = new PacketFile;
    EXPECT(artFile->open((std::string(MCG_GAME_DIR) + "/install/data/art/ART.PAK").c_str()) == 0);
    if (application == nullptr) application = madeApp = new aSystem;
    application->screenWidth = 64;
    application->screenHeight = 48;
    screenPort = new aPort;
    screenPort->init(64, 48);
    screenPort->bitmap()->buffer = pixels.data();
    application->timerManager = new aTimerManager;
    application->timerManager->Init();
    screen = new aObject;
    EXPECT(screen->init(0, 0, 64, 48, nullptr) == 0);
    events.screenWindow = screen;
    dots.data = fontData.data();
    for (int i = 0; i < 256; ++i) dots.colors[i] = uint8_t(i);
    aFont** f = &guiFonts.systemFont;
    for (int k = 0; k < 27; ++k) f[k] = &dots;
    events.scenario = nullptr, homeTeam = nullptr, events.theInterface = nullptr, events.MPlayer = nullptr;
    Terrain::terrainTacticalMap = nullptr;
    events.mission = &mission;
    Palette* palette = reinterpret_cast<Palette*>(paletteStorage);
    palette->numBitmapHazeLevels = 6, palette->hazePaletteOffset = 0x300, palette->fadeTables = haze.data();
    gamePalette = palette;
  }
  ~World() {
    events.mission = savedMission;
    gamePalette = savedPalette;
    events.scenario = savedScenario, homeTeam = savedHome, events.theInterface = savedInterface;
    events.MPlayer = savedMPlayer;
    Terrain::terrainTacticalMap = savedMap;
    guiFonts = savedFonts;
    missionResultsHooks = savedHooks;
    assertHooks = savedAsserts;
    events.screenWindow = nullptr;
    application->timerManager->destroy();
    aTimerManager::operator delete(application->timerManager);
    application->timerManager = nullptr;
    application->numCallbacks = 0;
    screenPort->bitmap()->buffer = nullptr;
    screenPort->destroy();
    delete screenPort;
    screenPort = nullptr;
    artFile->close();
    delete artFile;
    artFile = savedArt;
    guiHeap->destroy();
    delete guiHeap;
    guiHeap = savedHeap;
    objectCache = savedCache, systemHeap = savedSystem;
    cache.destroy();
    sys.destroy();
    if (madeApp != nullptr) {
      delete madeApp;
      application = nullptr;
    }
  }
};

MissionResultsScreen* newScreen(World& w) {
  auto* s = new MissionResultsScreen;
  EXPECT(s->aObject::init(0x28, 0xf, 0x230, 0x1bc, nullptr) == 0);
  w.screen->addChild(s);
  w.mission.resultsScreen = s;
  s->skip = 1;
  return s;
}
void freeScreen(World& w, MissionResultsScreen* s) {
  s->ended = 1;
  s->text = nullptr;
  s->donePort = s->failedPort = s->port4c4 = nullptr;
  s->moveOn = nullptr;
  s->pilotSwitch = nullptr;
  w.screen->removeChild(s);
  s->destroy();
  delete s;
  w.mission.resultsScreen = nullptr;
}
// Every stage's draw, run until the stage counter is past the end (or a bound), as display would.
void runDraws(MissionResultsScreen* s) {
  for (int k = 0; k < 200 && s->stage < 8; ++k) {
    s->nextTick = 0;
    s->display();
  }
}

}  // namespace

// No scenario, no home team, no interface, no pilot table, no ports: every draw (the original reads through each).
TEST(missionres_nothing_set) {
  World w;
  for (int mp = 0; mp < 2; ++mp) {
    for (int solo = 0; solo < 2; ++solo) {
      for (int result = 0; result < 7; ++result) {
        events.MPlayer = mp ? &w.network : nullptr;
        Solo = solo;
        events.scenarioResult = uint32_t(result);
        auto* s = newScreen(w);
        s->pilots = nullptr, s->pilotCount = 3, s->skip = result & 1;
        runDraws(s);
        s->stage = 3, s->index = 0, s->drawObjectives();
        s->stage = 4, s->index = 0, s->drawPilots();
        s->stage = 4, s->index = 2, s->drawMPPilots(1);
        s->drawMPObjectives();
        s->drawRPs();
        s->drawStats();
        freeScreen(w, s);
      }
    }
  }
  events.MPlayer = nullptr;
  Solo = 0;
}

// An objective table of a count the scenario doesn't hold (index past the end), names with no end, every status and
// type, and a resource count that wants a long line.
TEST(missionres_objectives_long_and_counted_wrong) {
  World w;
  Scenario scenario;
  ScenarioObjective table[4];
  std::memset(table, 'A', sizeof table);
  for (int k = 0; k < 4; ++k) {
    table[k].type = uint32_t(1 + k % 3);
    table[k].status = uint32_t(k);
    table[k].resource = 2000000000;
    table[k].timer = 0.0f;
  }
  scenario.numObjectives = 9;  // five more than the table
  scenario.objectives = table;
  events.scenario = &scenario;
  for (int mp = 0; mp < 2; ++mp) {
    events.MPlayer = mp ? &w.network : nullptr;
    for (int result = 0; result < 7; ++result) {
      events.scenarioResult = uint32_t(result);
      auto* s = newScreen(w);
      s->donePort = new aPort;
      s->failedPort = new aPort;
      s->donePort->init(8, 8);
      s->failedPort->init(8, 8);
      for (int stage = 0; stage < 6; ++stage) {
        s->stage = stage, s->index = 0, s->objectiveHeader = 0, s->cursorY = 0x92;
        for (int k = 0; k < 12; ++k) s->drawObjectives();
        s->drawMPObjectives();
      }
      s->donePort->destroy(), s->failedPort->destroy();
      delete s->donePort, delete s->failedPort;
      s->donePort = s->failedPort = nullptr;
      freeScreen(w, s);
    }
  }
  events.MPlayer = nullptr;
  events.scenario = nullptr;
}

// A pilot table that counts more pilots than it holds, a pilot with no callsign, and a callsign with no end.
TEST(missionres_pilots_counted_wrong_and_long) {
  World w;
  auto* s = newScreen(w);
  std::vector<PilotRecord> records(3);
  std::memset(records.data(), 0, records.size() * sizeof(PilotRecord));
  auto* pilot = ::new MechWarrior;
  pilot->init();
  std::string longName(0x400, 'W');
  pilot->callsign = longName.data();
  pilot->rank = 9;  // past the ranks
  records[1].warrior = pilot;
  s->pilots = records.data();
  s->pilotCount = 3;
  for (int mp = 0; mp < 2; ++mp) {
    events.MPlayer = mp ? &w.network : nullptr;
    for (int k = 0; k < 4; ++k) {
      s->stage = 4, s->index = k, s->drawPilots();
      s->drawMPPilots(k & 1);
    }
  }
  events.MPlayer = nullptr;
  s->pilots = nullptr;
  s->pilotCount = 0;
  pilot->callsign = nullptr;
  freeScreen(w, s);
}

// The screen let go with its sound system, interface and mission all gone, and its keys and clicks with no text.
TEST(missionres_events_and_destroy_with_nothing) {
  World w;
  auto* s = newScreen(w);
  aEvent event{};
  event.type = EVENT_CHAR, event.key = 0x1b;
  s->handleEvent(&event);
  EXPECT(s->skip == 1);
  event.type = EVENT_TIMER, event.wParam = 4;
  s->handleEvent(&event);
  event.wParam = 10;
  events.mission = nullptr;
  s->handleEvent(&event);
  EXPECT(s->ended == 0);
  events.mission = &w.mission;
  freeScreen(w, s);
}

namespace {
// The pictures init and activate read by name: small TGAs (an 18-byte header, the palette, the pixels), in a folder that
// is the current one for as long as this lives, with artPath empty.
struct ArtFiles {
  std::filesystem::path saved = std::filesystem::current_path();
  explicit ArtFiles(const std::string& dir) {
    std::filesystem::create_directories(dir + "/art");
    std::filesystem::current_path(dir + "/art");
    for (const char* name : {"mr_bkgd.tga", "mrm_bkgd.tga", "mr_ms00.tga", "mr_ms01.tga", "mr_ms02.tga", "mr_mf00.tga",
                             "mr_mf01.tga", "mr_mf02.tga", "mrm_ms00.tga", "mrm_bkgd00.tga", "mrm_bkgd01.tga",
                             "guimr08.tga", "guimr07.tga", "mfddbg04.tga", "mfddbg05.tga"}) {
      const uint16_t w = 40, h = 20;
      std::vector<uint8_t> data(18 + 768 + size_t(w) * h, 0x21);
      std::fill(data.begin(), data.begin() + 18, uint8_t(0));
      data[1] = data[2] = 1, data[16] = 8;
      std::memcpy(&data[0xc], &w, 2);
      std::memcpy(&data[0xe], &h, 2);
      FILE* f = std::fopen(name, "wb");
      EXPECT(f != nullptr);
      if (f) {
        std::fwrite(data.data(), 1, data.size(), f);
        std::fclose(f);
      }
    }
    std::memset(artPath, 0, sizeof artPath);
  }
  ~ArtFiles() { std::filesystem::current_path(saved); }
};

struct Pilot {
  Mover mover;
  MechWarrior* warrior = nullptr;
  std::string callsign = "Ace";
  Pilot(Team* team, int alignment, int localId) {
    mover.objectClass = 2;
    mover.localMoverId = localId;
    mover.flags = 1;
    warrior = ::new MechWarrior;
    warrior->init();
    warrior->vehicle = &mover;
    warrior->team = team;
    warrior->alignment = int8_t(alignment);
    warrior->callsign = callsign.data();
  }
  ~Pilot() { warrior->callsign = nullptr, warrior->vehicle = nullptr, warrior->team = nullptr; }
};
}  // namespace

// The second pass over the warriors takes the home team's by team; the first counted them by alignment and mover id. A
// warrior on the home team of the other alignment, or with no mover id, is a record past the table the original
// allocated (its count is the first pass's): taken no more than counted.
TEST(missionres_activate_second_pass_takes_no_more_than_counted) {
  World w;
  ArtFiles art(w.dir);
  Team home;
  home.alignment = 1;
  homeTeam = &home;
  Pilot counted(&home, 1, 3), other(&home, -1, 4), nobody(&home, 1, -1);
  MechWarrior* table[4] = {nullptr, counted.warrior, other.warrior, nobody.warrior};
  Scenario scenario;
  scenario.numWarriors = 3;
  scenario.warriors = table;
  events.scenario = &scenario;
  events.scenarioResult = 5;
  Solo = 0;
  auto* s = new MissionResultsScreen;
  EXPECT(s->init() == 0);
  EXPECT(s->activate() == 0);
  EXPECT(s->pilotCount == 1);
  EXPECT(s->pilots != nullptr && s->pilots[0].warrior == counted.warrior);
  w.screen->removeChild(s);
  s->ended = 1;
  s->destroy();
  delete s;
  homeTeam = nullptr;
}

// No pilot is counted: a solo screen takes none, and the network screen's top pilot (the first record of a table of
// none, which the original reads) is left out.
TEST(missionres_activate_with_no_pilots_and_no_callsign) {
  World w;
  ArtFiles art(w.dir);
  Team home;
  home.alignment = 1;
  homeTeam = &home;
  events.scenario = nullptr;
  for (int network = 0; network < 2; ++network) {
    events.MPlayer = network ? &w.network : nullptr;
    events.scenarioResult = 3;
    auto* s = new MissionResultsScreen;
    EXPECT(s->init() == 0);
    EXPECT(s->activate() == 0);
    EXPECT(s->pilotCount == 0);
    w.screen->removeChild(s);
    s->ended = 1;
    s->destroy();
    delete s;
  }
  events.MPlayer = nullptr;
  Pilot nameless(&home, 1, 1);
  nameless.warrior->callsign = nullptr;  // the original reads the callsign's first three letters
  MechWarrior* table[2] = {nullptr, nameless.warrior};
  Scenario scenario;
  scenario.numWarriors = 1;
  scenario.warriors = table;
  events.scenario = &scenario;
  events.scenarioResult = 5;
  auto* s = new MissionResultsScreen;
  EXPECT(s->init() == 0);
  EXPECT(s->activate() == 0);
  EXPECT(s->pilotCount == 1);
  w.screen->removeChild(s);
  s->ended = 1;
  s->destroy();
  delete s;
  homeTeam = nullptr;
}
