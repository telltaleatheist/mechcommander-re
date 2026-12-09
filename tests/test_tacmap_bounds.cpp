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
#include "Terrain/terrain.h"
#include "Terrain/terrmap.h"
#include "gui/abutton.h"
#include "gui/aport.h"
#include "main.h"
#include "check.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/events.h"
#include "gui/afont.h"
#include "Camera/viewwin.h"
#include "Camera/camera.h"
#include "ai/move.h"
#include "Terrain/vertex.h"
#include "Object/mover.h"
#include "Color/Color.h"
#include "Object/comndr.h"
#include "Object/warrior.h"
#include "iface/iface.h"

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

// The tab strip's switches (0x73fc50, 0x73fd00, 0x73fdb0) with a pilot on the video window and no current radio message:
// the original reads the message's movie through address 0 (FIX (A), docs/fixes.md: InfoSwitch, MissionSwitch,
// SalvageSwitch). The pilot is let go.
namespace {
struct BoundsMover : Mover {
  void setSelected(int32_t) override {}
};
int32_t displayTypesSet = 0;
}  // namespace
TEST(tacmap_switch_with_a_star_and_no_message) {
  World w;
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  alignas(BoundsMover) static uint8_t moverStorage[sizeof(BoundsMover)];
  alignas(MechWarrior) static uint8_t pilotStorage[sizeof(MechWarrior)];
  auto* mover = ::new (moverStorage) BoundsMover;
  auto* pilot = ::new (pilotStorage) MechWarrior;
  mover->partId = 0x1234;
  pilot->vehicle = mover;
  static InterfaceObject iface;
  iface = InterfaceObject{};
  auto* bar = new aMechBar;
  iface.mechBar = bar;
  events.theInterface = &iface;
  auto* video = new VideoWindow;
  map->videoWindow = video;
  map->slide = 0;
  Terrain::terrainTacticalMap = map;
  soundSystem = ::new (soundStorage) SoundSystem;
  tacticalMapHooks = TacticalMapHooks{};
  tacticalMapHooks.setDisplayType = [](TacticalMap*, int32_t) { ++displayTypesSet; };
  for (void (*sw)() : {InfoSwitch, MissionSwitch, SalvageSwitch}) {
    displayTypesSet = 0;
    video->star = pilot;
    map->field7c4 = 0;
    sw();
    EXPECT(displayTypesSet == 1 && video->star == nullptr);
  }
  tacticalMapHooks = TacticalMapHooks{};
  soundSystem = nullptr;
  Terrain::terrainTacticalMap = nullptr;
  events.theInterface = nullptr;
  map->videoWindow = nullptr;
  delete video;
  delete bar;
  map->~TacticalMap();
}

// BlinkerHandleEvent (0x73eda0) with nothing under the cursor: the original calls through address 0 (FIX (A),
// docs/fixes.md: BlinkerHandleEvent). The button is shown again.
namespace {
struct EmptyScreen : aObject {
  aObject* findObject(int32_t, int32_t) override { return nullptr; }
};
struct ShownButton : aToolButton {
  int32_t shown = -1;
  void ShowGUIWindow(int32_t show) override { shown = show; }
};
}  // namespace
TEST(tacmap_blinker_with_nothing_under_the_cursor) {
  World w;
  EmptyScreen screen;
  aObject* const savedScreen = events.screenWindow;
  events.screenWindow = &screen;
  ShownButton button;
  aEvent event;
  event.clear();
  event.type = 1;
  BlinkerHandleEvent(&button, &event);
  EXPECT(button.shown == -1);
  events.screenWindow = savedScreen;
}

// ArtilleryButton::draw (0x73f5f0) of a kind it does not know (0x205): the original writes the stack's leftover bytes;
// the port writes nothing, and the button's disabled word stays (FIX (A), docs/fixes.md: ArtilleryButton::draw). The
// fonts are a dot font (a glyph of 2 by 2 for each character), so any text shows on the canvas.
namespace {
std::vector<uint8_t> boundsDotFont() {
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
}  // namespace
TEST(tacmap_artillery_draw_with_an_unknown_kind) {
  World w;
  static uint8_t pixels[32 * 12];
  static WINDOW window;
  static PANE pane;
  window = WINDOW{};
  window.buffer = pixels, window.x_max = 31, window.y_max = 11;
  pane = PANE{&window, 0, 0, 31, 11};
  aPort port;
  port.frameValue = &pane;
  ArtilleryButton button;
  button.portValue = &port;
  button.disabled = 0;
  std::vector<uint8_t> data = boundsDotFont();
  aFont dots;
  dots.data = data.data();
  for (int32_t i = 0; i < 256; ++i) dots.colors[i] = uint8_t(i);
  aFont* const saved[3] = {guiFonts.greyFont, guiFonts.whiteFont, guiFonts.blueFont};
  guiFonts.greyFont = guiFonts.whiteFont = guiFonts.blueFont = &dots;
  HomeCommander = nullptr;
  button.pushed = 0x205;
  std::memset(pixels, 0xaa, sizeof pixels);
  button.ArtilleryButton::draw();
  EXPECT(button.disabled == 0);
  int32_t drawn = 0;
  for (uint8_t v : pixels) drawn += v != 0;
  EXPECT(drawn == 0);  // (the button's own wipe, and no text)
  static Commander commander;
  HomeCommander = &commander;
  commander.numSmallStrikes = 7;
  button.pushed = 0xf9;
  std::memset(pixels, 0xaa, sizeof pixels);
  button.ArtilleryButton::draw();
  drawn = 0;
  for (uint8_t v : pixels) drawn += v != 0;
  EXPECT(drawn > 0 && button.disabled == 0);  // (a kind it knows draws its count)
  HomeCommander = nullptr;
  guiFonts.greyFont = saved[0], guiFonts.whiteFont = saved[1], guiFonts.blueFont = saved[2];
  port.frameValue = nullptr;
  button.portValue = nullptr;
}

// ArtilleryButton::handleEvent (0x73f790), the second click on the mech bar with the main holder having no panes: the
// original calls the active pane's pointInside through address 0 (FIX (A), docs/fixes.md: ArtilleryButton::handleEvent).
// The click goes nowhere (no inactive pane either) and the button is let go.
namespace {
struct BarScreen : aObject {
  aObject* answer = nullptr;
  aObject* findObject(int32_t, int32_t) override { return answer; }
};
struct PanelessHolder : aMainWindow {
  aObject* GetActivePane() override { return nullptr; }
  aObject* GetInactivePane() override { return nullptr; }
};
struct QuietArtillery : ArtilleryButton {
  void draw() override {}
};
}  // namespace
TEST(tacmap_artillery_click_with_no_panes) {
  World w;
  TacticalMap* map = ::new (mapStorage) TacticalMap;
  map->field7c4 = 1;
  Terrain::terrainTacticalMap = map;
  static InterfaceObject iface;
  iface = InterfaceObject{};
  auto* bar = new aMechBar;
  iface.mechBar = bar;
  events.theInterface = &iface;
  BarScreen screen;
  screen.answer = bar;
  aObject* const savedScreen = events.screenWindow;
  events.screenWindow = &screen;
  alignas(PanelessHolder) static uint8_t holderStorage[sizeof(PanelessHolder)];
  aMainWindow* const savedHolder = mainHolder;
  mainHolder = ::new (holderStorage) PanelessHolder;
  QuietArtillery button;
  button.grabbed = -1;
  button.pushed = 0x100;
  aEvent event;
  event.clear();
  event.type = 4;
  button.handleEvent(&event);
  EXPECT(button.grabbed == 0);
  mainHolder = savedHolder;
  events.screenWindow = savedScreen;
  events.theInterface = nullptr;
  Terrain::terrainTacticalMap = nullptr;
  delete bar;
  map->~TacticalMap();
}

// init (0x7406c0) with none of its pictures to read (MC1-207): each aPort::init(name) fails and its Assert is reported,
// as the original's; the port then goes on with the ports it has. The original reads the terrain picture's window
// through address 0 (FIX (A), docs/fixes.md: TacticalMap::init).
#include "Engine/bitflag.h"
#include "Object/team.h"
#include "mission/scenario.h"
#include "Vfx/vfx.h"
#include "Engine/font.h"
namespace {
std::vector<std::string> initTexts;
struct InitWorld {
  AssertHooks savedAsserts = assertHooks;
  char savedArtPath[80];
  char savedTerrainPath[80];
  UserHeap* savedSystem = systemHeap;
  aPort* savedScreenPort = screenPort;
  aObject* savedScreenWindow = events.screenWindow;
  Team* savedHome = homeTeam;
  TacticalMap* savedMap = Terrain::terrainTacticalMap;
  ByteFlag* savedSeen = Terrain::terrainVisibleBits;
  ByteFlag* savedClan = Terrain::ClanVisibleBits;
  void* savedPlayers = events.MPlayer;
  char* savedName = Terrain::terrainName;
  int32_t savedSide = Terrain::verticesBlockSide, savedBlocks = Terrain::blocksMapSide;
  std::vector<uint8_t> pixels = std::vector<uint8_t>(64 * 64);
  std::vector<uint8_t> bits = std::vector<uint8_t>(64 * 64);
  HeapManager bitsHeap;
  ByteFlag flag;
  Team team;
  char name[8] = "none";
  InitWorld(const std::string& dir) {
    std::memcpy(savedArtPath, artPath, sizeof artPath);
    std::memcpy(savedTerrainPath, terrainPath, sizeof terrainPath);
    std::snprintf(artPath, sizeof artPath, "%s/", dir.c_str());
    std::snprintf(terrainPath, sizeof terrainPath, "%s/", dir.c_str());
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
      initTexts.emplace_back(text ? text : "");
      assertState.errorReturn = ERROR_RETURN_IGNORE;
    };
    initTexts.clear();
    systemHeap = new UserHeap;
    systemHeap->init(0x100000, "SystemHeap");
    screenPort = new aPort;
    screenPort->init(640, 480);
    screenPort->bitmap()->buffer = pixels.data();
    events.screenWindow = new aObject;
    events.screenWindow->init(0, 0, 640, 480, nullptr);
    bitsHeap.heap = bits.data();
    bitsHeap.memReserved = 1;
    bitsHeap.totalSize = bitsHeap.committedSize = uint32_t(bits.size());
    flag.flagHeap = &bitsHeap;
    Terrain::terrainVisibleBits = Terrain::ClanVisibleBits = &flag;
    team.alignment = 1;
    homeTeam = &team;
    events.MPlayer = nullptr;
    Terrain::terrainName = name;
    Terrain::verticesBlockSide = 4;
    Terrain::blocksMapSide = 4;
  }
  ~InitWorld() {
    bitsHeap.heap = nullptr;
    bitsHeap.memReserved = 0;
    assertHooks = savedAsserts;
    std::memcpy(artPath, savedArtPath, sizeof artPath);
    std::memcpy(terrainPath, savedTerrainPath, sizeof terrainPath);
    delete events.screenWindow;
    events.screenWindow = savedScreenWindow;
    delete screenPort;
    screenPort = savedScreenPort;
    delete systemHeap;
    systemHeap = savedSystem;
    homeTeam = savedHome;
    Terrain::terrainTacticalMap = savedMap;
    Terrain::terrainVisibleBits = savedSeen;
    Terrain::ClanVisibleBits = savedClan;
    events.MPlayer = savedPlayers;
    Terrain::terrainName = savedName;
    Terrain::verticesBlockSide = savedSide;
    Terrain::blocksMapSide = savedBlocks;
  }
};
}  // namespace
TEST(tacmap_init_with_no_art) {
  World w;
  const std::string dir = std::string(MCG_TEST_TMP) + "/tacmap_init_empty";
  std::filesystem::create_directories(dir);
  setWriteFolder(dir);
  InitWorld world(dir);
  tacticalMapHooks = TacticalMapHooks{};
  tacticalMapHooks.draw = [](TacticalMap*) {};
  tacticalMapHooks.setDisplayType = [](TacticalMap*, int32_t) {};
  auto* map = new TacticalMap;
  Terrain::terrainTacticalMap = map;
  map->init(0, 0);
  bool started = false;
  for (const std::string& text : initTexts)
    if (text.find("could not start tacticalMap") != std::string::npos) started = true;
  EXPECT(started);
  tacticalMapHooks = TacticalMapHooks{};
}

// The same with a network game (the chat window, the blinkers and the salvage picture).
TEST(tacmap_init_with_no_art_in_a_network_game) {
  World w;
  const std::string dir = std::string(MCG_TEST_TMP) + "/tacmap_init_empty";
  std::filesystem::create_directories(dir);
  setWriteFolder(dir);
  InitWorld world(dir);
  static int32_t players = 0;
  events.MPlayer = &players;
  tacticalMapHooks = TacticalMapHooks{};
  tacticalMapHooks.draw = [](TacticalMap*) {};
  tacticalMapHooks.setDisplayType = [](TacticalMap*, int32_t) {};
  auto* map = new TacticalMap;
  Terrain::terrainTacticalMap = map;
  map->init(0, 0);
  bool chat = false;
  for (const std::string& text : initTexts)
    if (text.find("Error reading salvage MFD background") != std::string::npos) chat = true;
  EXPECT(chat);
  tacticalMapHooks = TacticalMapHooks{};
}

// MC1-208: SetDisplayType and handleEvent on a map whose init found no art (every picture's frame is null), in a single
// and a network game: each display type and each kind of event at and around every rectangle, as the differential test
// (test_tachandle.py) gives them, with the real functions (no seam). The main view's camera and the interface are
// stood in for.
namespace {
struct BoundsCamera : Camera {
  int32_t changes = 0;
  int32_t changeTarget(void*, int32_t) override { return ++changes; }
};
struct BoundsPane : aObject {
  Camera* cam = nullptr;
  Camera* GetCamera() override { return cam; }
};
struct BoundsHolder : aMainWindow {
  aObject* active = nullptr;
  aObject* GetActivePane() override { return active; }
};

void driveMap(TacticalMap* map) {
  for (int32_t type : {0, 1, 2, 3, 4, -1, 3, 2, 1, 0}) map->SetDisplayType(type);
  const int32_t kinds[] = {EVENT_LEFT_DOWN, EVENT_LEFT_UP, EVENT_TIMER, 0x1a, 0x1b, EVENT_MOUSE_MOVE};
  const int32_t words[] = {1, 4, 5, 0, 7};
  for (int32_t type : {0, 1, 2, 3}) {
    map->SetDisplayType(type);
    for (int32_t kind : kinds)
      for (int32_t word : words)
        for (int32_t blink : {0, -1}) {
          map->field80c = blink;
          map->field7c0 = blink;
          for (int32_t at = 0; at < 14; ++at) {
            aEvent event;
            event.type = kind;
            event.wParam = uint32_t(word);
            const int32_t px = at < 7 ? 0x7d + at * 3 : at * 12;
            const int32_t py = at < 7 ? 0x22 + at * 0x20 : at * 18;
            event.x = px + map->globalX();
            event.y = py + map->globalY();
            map->handleEvent(&event);
          }
        }
  }
  application->release();
}
}  // namespace

// MC1-209: display and drawObjects on a map whose init found no art, with nothing the unit loops read set (no scenario,
// no teams, no lists, no contact manager, no terrain windows), then with a scenario and a team but no lists, in every
// display type, hidden and sliding, with the clock past the time limit, as test_tacdisplay.py's worlds without units.
TEST(tacmap_display_and_draw_objects_with_nothing_set) {
  World w;
  const std::string dir = std::string(MCG_TEST_TMP) + "/tacmap_display_empty";
  std::filesystem::create_directories(dir);
  setWriteFolder(dir);
  static InterfaceObject iface;
  static BoundsCamera camera;
  BoundsPane pane;
  BoundsHolder holder;
  static ScenarioMap scenarioMap;
  static MapBlockManager blocks;
  static Terrain terrain;
  pane.cam = &camera;
  holder.active = &pane;
  std::vector<uint8_t> dotData = boundsDotFont();
  aFont dots;
  dots.data = dotData.data();
  for (int32_t i = 0; i < 256; ++i) dots.colors[i] = uint8_t(i);
  aFont* savedFonts[10][3];
  std::memcpy(savedFonts, guiFonts.fonts, sizeof savedFonts);
  for (auto& row : guiFonts.fonts)
    for (aFont*& font : row) font = &dots;
  aMainWindow* const savedHolder = mainHolder;
  ScenarioMap* const savedScenarioMap = GameMap;
  MapBlockManager* const savedBlocks = Terrain::mapBlockManager;
  Terrain* const savedLand = land;
  InitWorld world(dir);
  events.MPlayer = nullptr;
  events.theInterface = &iface;
  soundSystem = ::new (soundStorage) SoundSystem;
  mainHolder = &holder;
  GameMap = &scenarioMap;
  Terrain::mapBlockManager = &blocks;
  land = &terrain;
  tacticalMapHooks = TacticalMapHooks{};
  tacticalMapHooks.draw = [](TacticalMap*) {};
  auto* map = new TacticalMap;
  Terrain::terrainTacticalMap = map;
  map->init(0, 0);
  map->ShowGUIWindow(-1);
  static std::vector<uint8_t> screen(640 * 480);
  static WINDOW screenWindow{screen.data(), 639, 479, nullptr, nullptr};
  static PANE screenPane{&screenWindow, 0, 0, 639, 479};
  map->frameValue = &screenPane;
  map->numChildren = 0;  // (init found no art: the pictures' frames are not any pane's)
  static Font numbers;
  numbers.height = 8;
  Font* const savedLineFont = lineFont;
  lineFont = &numbers;
  static Team team;
  static ScenarioObjective goals[8];
  static uint8_t scenarioBytes[sizeof(Scenario)];
  for (int32_t stage = 0; stage < 2; ++stage) {
    if (stage == 1) {
      events.scenario = reinterpret_cast<Scenario*>(scenarioBytes);
      events.scenario->objectives = goals;
      events.scenario->timeLimit = 30;
      events.actualTime = 700.0f;
      team.field14 = 0;
      team.field18 = 8;
      homeTeam = innerSphereTeam = clanTeam = &team;
      for (ScenarioObjective& goal : goals) {
        goal.status = 0;
        goal.x = goal.y = goal.z = 0.0f;
        goal.radius = 12.0f;
      }
    }
    for (int32_t type : {0, 1, 2, 3, 0}) {
      map->SetDisplayType(type);
      for (int32_t hidden : {0, -1})
        for (int32_t slide : {0, -20, 20}) {
          map->hidden = hidden;
          map->slide = slide;
          map->field7f8 = -1;
          map->field810 = -1;
          tacFrameLength = 1.0f;
          map->display();
          map->drawObjects();
        }
    }
  }
  events.scenario = nullptr;
  homeTeam = innerSphereTeam = clanTeam = nullptr;
  lineFont = savedLineFont;
  tacticalMapHooks = TacticalMapHooks{};
  application->release();
  std::memcpy(guiFonts.fonts, savedFonts, sizeof savedFonts);
  mainHolder = savedHolder;
  GameMap = savedScenarioMap;
  Terrain::mapBlockManager = savedBlocks;
  land = savedLand;
}

TEST(tacmap_display_types_and_events_with_no_art) {
  World w;
  const std::string dir = std::string(MCG_TEST_TMP) + "/tacmap_handle_empty";
  std::filesystem::create_directories(dir);
  setWriteFolder(dir);
  static InterfaceObject iface;
  iface.scrollStart = 10;
  static BoundsCamera camera;
  BoundsPane pane;
  BoundsHolder holder;
  static ScenarioMap scenarioMap;
  static MapBlockManager blocks;
  static Terrain terrain;
  pane.cam = &camera;
  holder.active = &pane;
  std::vector<uint8_t> dotData = boundsDotFont();
  aFont dots;
  dots.data = dotData.data();
  for (int32_t i = 0; i < 256; ++i) dots.colors[i] = uint8_t(i);
  aFont* savedFonts[10][3];
  std::memcpy(savedFonts, guiFonts.fonts, sizeof savedFonts);
  for (auto& row : guiFonts.fonts)
    for (aFont*& font : row) font = &dots;
  aMainWindow* const savedHolder = mainHolder;
  ScenarioMap* const savedScenarioMap = GameMap;
  MapBlockManager* const savedBlocks = Terrain::mapBlockManager;
  Terrain* const savedLand = land;
  for (int32_t network : {0, 1}) {
    InitWorld world(dir);
    static int32_t players = 0;
    events.MPlayer = network != 0 ? &players : nullptr;
    events.theInterface = &iface;
    soundSystem = ::new (soundStorage) SoundSystem;
    mainHolder = &holder;
    GameMap = &scenarioMap;
    Terrain::mapBlockManager = &blocks;
    land = &terrain;
    tacticalMapHooks = TacticalMapHooks{};
    tacticalMapHooks.draw = [](TacticalMap*) {};
    auto* map = new TacticalMap;
    Terrain::terrainTacticalMap = map;
    map->init(0, 0);
    map->ShowGUIWindow(-1);
    driveMap(map);
    EXPECT(camera.changes >= 0);
    tacticalMapHooks = TacticalMapHooks{};
  }
  std::memcpy(guiFonts.fonts, savedFonts, sizeof savedFonts);
  mainHolder = savedHolder;
  GameMap = savedScenarioMap;
  Terrain::mapBlockManager = savedBlocks;
  land = savedLand;
}

TEST(tacmap_draw_the_unit_panel_with_nothing_set) {
  World w;
  const std::string dir = std::string(MCG_TEST_TMP) + "/tacmap_panel_empty";
  std::filesystem::create_directories(dir);
  setWriteFolder(dir);
  static InterfaceObject iface;
  static Commander commander;
  static Palette palette;
  static std::vector<uint8_t> fades(0x8000);
  palette.numBitmapHazeLevels = 4;
  palette.fadeTables = fades.data();
  Palette* const savedPalette = gamePalette;
  gamePalette = &palette;
  Commander* const savedCommander = HomeCommander;
  iface.scrollStart = 10;
  static BoundsCamera camera;
  BoundsPane pane;
  BoundsHolder holder;
  static ScenarioMap scenarioMap;
  static MapBlockManager blocks;
  static Terrain terrain;
  pane.cam = &camera;
  holder.active = &pane;
  std::vector<uint8_t> dotData = boundsDotFont();
  aFont dots;
  dots.data = dotData.data();
  for (int32_t i = 0; i < 256; ++i) dots.colors[i] = uint8_t(i);
  aFont* savedFonts[10][3];
  std::memcpy(savedFonts, guiFonts.fonts, sizeof savedFonts);
  for (auto& row : guiFonts.fonts)
    for (aFont*& font : row) font = &dots;
  aMainWindow* const savedHolder = mainHolder;
  ScenarioMap* const savedScenarioMap = GameMap;
  MapBlockManager* const savedBlocks = Terrain::mapBlockManager;
  Terrain* const savedLand = land;
  for (int32_t network : {0, 1}) {
    InitWorld world(dir);
    static int32_t players = 0;
    events.MPlayer = network != 0 ? &players : nullptr;
    events.theInterface = &iface;
    soundSystem = ::new (soundStorage) SoundSystem;
    mainHolder = &holder;
    GameMap = &scenarioMap;
    Terrain::mapBlockManager = &blocks;
    land = &terrain;
    tacticalMapHooks = TacticalMapHooks{};
    HomeCommander = &commander;
    auto* map = new TacticalMap;
    Terrain::terrainTacticalMap = map;
    map->init(0, 0);
    map->ShowGUIWindow(-1);
    Team* const savedTeam = homeTeam;
    Scenario* const savedScenario = events.scenario;
    homeTeam = nullptr;
    events.scenario = nullptr;
    for (int32_t type : {0, 1, 2, 3}) {
      for (int32_t mode : {0, 1, 2}) {
        map->field7c4 = type;
        map->dataDisplayMode = int8_t(mode);
        for (int32_t redraw : {0, 1}) {
          map->field804 = redraw;
          map->shown = nullptr;
          events.turn = 5;
          map->draw();
          map->GetColors();
          map->DrawParts();
          map->DrawBar();
          map->drawWeapons();
          static Mover unit;
          map->shown = &unit;
          for (int32_t kind : {2, 3, 4, 8}) {
            unit.objectClass = kind;
            if (kind == 3) continue;
            map->draw();
          }
        }
      }
    }
    homeTeam = savedTeam;
    events.scenario = savedScenario;
    EXPECT(camera.changes >= 0);
    tacticalMapHooks = TacticalMapHooks{};
  }
  std::memcpy(guiFonts.fonts, savedFonts, sizeof savedFonts);
  mainHolder = savedHolder;
  GameMap = savedScenarioMap;
  Terrain::mapBlockManager = savedBlocks;
  land = savedLand;
  HomeCommander = savedCommander;
  gamePalette = savedPalette;
}
