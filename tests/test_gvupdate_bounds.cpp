// The ground vehicles' update, render, on-screen test, status window and vital information (docs/vehicles.md): where
// the original reads or writes through address 0 or past its memory, the port's guards (FIX (A), docs/fixes.md), which
// the differential test keeps clear of. Each runs a case the original would take out of bounds; under the address
// sanitizer, a read or write past our memory fails the run.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "Appear/appear.h"
#include "Camera/camera.h"
#include "Camera/camlist.h"
#include "Engine/ceglist.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/gvehdyn.h"
#include "Object/gvehicl.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "Object/team.h"
#include "Object/train.h"
#include "Object/warrior.h"
#include "Terrain/terrain.h"
#include "check.h"
#include "gui/afont.h"
#include "gui/aobject.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/atimer.h"
#include "gui/awindow.h"
#include "gui/events.h"
#include "main.h"
#include "mission/scenario.h"

namespace {

std::string asserts;  // the Asserts' and Fatals' texts (each answered "ignore")

// The heaps (objectCache and systemHeap), and every global the vehicle's functions reach set to none.
struct World {
  UserHeap cache, sys;
  UserHeap* savedCache = objectCache;
  UserHeap* savedSystem = systemHeap;
  SensorSystemManager* savedSensors = sensorSystemManager;
  PotentialContactManager* savedContacts = potentialContactManager;
  MasterComponent* savedComponents = MasterComponentList;
  int32_t savedNumComponents = NumMasterComponents;
  int32_t savedNumMovers = Mover::numMovers;
  SortList* savedSortList = Mover::sortList;
  ScenarioMap* savedMap = GameMap;
  Terrain* savedLand = land;
  CameraList* savedCameras = cameraList;
  Camera* savedEye = eye;
  ElementBuffer* savedElements = ElementList;
  Team* savedHome = homeTeam;
  Scenario* savedScenario = events.scenario;
  aObject* savedScreen = events.screenWindow;
  uint8_t* savedMarkers = waypointMarkers;
  int32_t savedExtents = drawExtents, savedGrid = events.drawTerrainGrid;
  AssertHooks savedAsserts = assertHooks;
  std::string dir;

  World() {
    asserts.clear();
    dir = std::string(MCG_TEST_TMP) + "/gvupdate_bounds";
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
    assertHooks.showDialog = [](const char*, uint32_t) {
      asserts += std::string(assertState.exceptionText ? assertState.exceptionText : "") + "\n";
      assertState.errorReturn = ERROR_RETURN_IGNORE;
    };
    EXPECT(cache.init(0x40000, "gvupdate objects") == 0);
    EXPECT(sys.init(0x40000, "gvupdate system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    sensorSystemManager = nullptr, potentialContactManager = nullptr;
    MasterComponentList = new MasterComponent[0x40]();
    NumMasterComponents = 0x40;
    Mover::numMovers = 1, Mover::sortList = nullptr;
    GameMap = nullptr, land = nullptr, cameraList = nullptr, eye = nullptr, ElementList = nullptr, homeTeam = nullptr;
    events.scenario = nullptr, events.screenWindow = nullptr, waypointMarkers = nullptr;
    drawExtents = 0, events.drawTerrainGrid = 0;
  }
  ~World() {
    objectCache = savedCache, systemHeap = savedSystem;
    sensorSystemManager = savedSensors, potentialContactManager = savedContacts;
    delete[] MasterComponentList;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    Mover::numMovers = savedNumMovers, Mover::sortList = savedSortList;
    GameMap = savedMap, land = savedLand, cameraList = savedCameras, eye = savedEye, ElementList = savedElements;
    homeTeam = savedHome;
    events.scenario = savedScenario, events.screenWindow = savedScreen, waypointMarkers = savedMarkers;
    drawExtents = savedExtents, events.drawTerrainGrid = savedGrid;
    assertHooks = savedAsserts;
    cache.destroy();
    sys.destroy();
  }
};

GroundVehicle* newVehicle(GroundVehicleType* type) {
  auto* v = ::new GroundVehicle;
  v->objectType = type;
  v->GroundVehicle::init();
  return v;
}
void deleteVehicle(GroundVehicle* v) {
  Mover::numMovers = 1;
  v->control = nullptr;
  v->appearance = nullptr;
  v->pilot = nullptr;
  v->group = nullptr;
  v->potentialContact = nullptr;
  v->team = nullptr;
  v->statusWindow = nullptr;
  v->~GroundVehicle();
  ::operator delete(static_cast<void*>(v));
}
MechWarrior* newPilot(GroundVehicle* v) {
  auto* pilot = ::new MechWarrior;
  pilot->init();
  pilot->vehicle = v;
  v->pilot = pilot;
  return pilot;
}
void deletePilot(MechWarrior* pilot) {
  pilot->~MechWarrior();
  ::operator delete(static_cast<void*>(pilot));
}

}  // namespace

// Every function of this part with nothing the original reads through address 0 for: no pilot, terrain, camera, list
// of elements, home team, appearance, control or dynamics, no window open. The answers are the ones the
// guards give; under the address sanitizer none touches memory it doesn't own.
TEST(gvupdate_bare_vehicle_runs_every_function) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  EXPECT(v->onScreen() == 0 && v->screenPos.x == 0.0f && v->screenPos.y == 0.0f);
  EXPECT(v->GroundVehicle::update() == 1);
  v->GroundVehicle::render();
  EXPECT(v->GroundVehicle::closeStatusWindow() == 0 && v->statusWindow == nullptr);
  v->field8a4 = 1;
  EXPECT(v->GroundVehicle::getVitalInfo(nullptr) == v->Mover::getVitalInfo(nullptr) + 1);
  deleteVehicle(v);
}

// The vehicle with a contact the teams hold but no team of its own (the original reads the team's id through address
// 0): update asks no team of it.
TEST(gvupdate_contact_with_no_team) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  _PotentialContact contact;
  v->potentialContact = &contact;
  v->team = nullptr;
  EXPECT(v->GroundVehicle::update() == 1);
  deleteVehicle(v);
}

// The vehicle's other side's blip, the debug extents and the path's lines with no camera, no list of elements and no
// mission's shapes (the original reads each through address 0), and an own-side vehicle with no appearance.
TEST(gvupdate_render_with_no_camera_list_or_shapes) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  MechWarrior* pilot = newPilot(v);
  auto* home = ::new Team;
  homeTeam = home;
  home->alignment = 1;
  home->id = 0;
  _PotentialContact contact;
  contact.contactType[0] = 2;  // the home team sees it on its sensors
  v->potentialContact = &contact;
  v->alignment = -1;
  v->tonnage = 60.0f;
  drawExtents = 1;
  events.drawTerrainGrid = 1;
  v->selected = 1;
  v->GroundVehicle::render();  // (no camera, no list, no scenario: nothing is drawn)
  v->alignment = 1;  // (its own side, seen: no appearance to draw)
  v->windowsVisible = events.turn;
  v->flags = 0;  // (not awake: asked whether it is revealed)
  v->GroundVehicle::render();
  homeTeam = nullptr;
  v->potentialContact = nullptr;
  ::operator delete(static_cast<void*>(home));
  deletePilot(pilot);
  deleteVehicle(v);
}

// A status chunk's cell off the map (or with no map): the original asks the map for it after the chunk's step is
// turned into a place (a Fatal), then goes on with the place the cell gave.
TEST(gvupdate_status_chunk_off_the_map) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  v->statusChunk.data = 1;
  v->statusChunk.field24 = 0;
  v->moveChunk.stepCoords[0][0] = -1, v->moveChunk.stepCoords[0][1] = 100000;
  v->moveChunk.stepCoords[0][2] = 7, v->moveChunk.stepCoords[0][3] = -3;
  EXPECT(v->GroundVehicle::update() == 1 && v->statusChunk.data == 0);
  EXPECT(asserts.find("newMoveChunk stepPos not on map") != std::string::npos);
  deleteVehicle(v);
}

// A VFX font of every character 1 by 2 pixels of color 0x77 (character 0 ends a string).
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

// guiHeap, art.pak (the title bar's buttons' pictures), an application with a timer manager, a 64 by 48 screen port
// and a screen window over it.
struct WindowGui {
  std::vector<uint8_t> pixels = std::vector<uint8_t>(64 * 48, 0);
  aSystem* madeApp = nullptr;
  UserHeap* savedHeap = guiHeap;
  aObject* screen = nullptr;
  PacketFile* savedArt = artFile;

  WindowGui() {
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
  }
  ~WindowGui() {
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
    if (madeApp != nullptr) {
      delete madeApp;
      application = nullptr;
    }
  }
};

// The windows a vehicle and its pilot open: made where and as big as asked (the pilot's 0x1e further in), named for
// their owner, set to color 0, drawn and added to the screen window; closed, both let go. Heap full, or no screen
// window: the original calls init on 0 or the screen window's addChild through 0, guarded.
TEST(gvupdate_status_windows_open_and_close) {
  World world;
  WindowGui gui;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  char interfaceName[] = "Bushwacker", callsign[] = "Ace", pilotName[] = "Jo";
  v->ifaceName = interfaceName;
  v->alignment = -1;
  EXPECT(v->GroundVehicle::openStatusWindow(5, 6, 40, 30) == 0);
  auto* window = dynamic_cast<GroundVehicleStatusWindow*>(v->statusWindow);
  EXPECT(window != nullptr && window->getVehicle() == v && window->vehicle == v);
  EXPECT(window->x() == 5 && window->y() == 19 && window->width() == 40 && window->height() == 30);
  EXPECT(window->backColor() == 0 && window->parent == gui.screen && gui.screen->numChildren == 1);
  EXPECT(std::strcmp(window->titleBar->title, "Clan Bushwacker ((null))") == 0);
  EXPECT(v->GroundVehicle::closeStatusWindow() == 0 && v->statusWindow == nullptr && window->numChildren == 0);

  MechWarrior* pilot = newPilot(v);
  pilot->callsign = callsign;
  pilot->name = pilotName;
  EXPECT(v->GroundVehicle::openStatusWindow(5, 6, 40, 30) == 0);
  window = dynamic_cast<GroundVehicleStatusWindow*>(v->statusWindow);
  auto* pilotWindow = dynamic_cast<WarriorStatusWindow*>(pilot->statusWindow);
  EXPECT(window != nullptr && pilotWindow != nullptr && pilotWindow->getWarrior() == pilot && pilotWindow->warrior == pilot);
  EXPECT(std::strcmp(window->titleBar->title, "Clan Bushwacker (Ace)") == 0);
  EXPECT(std::strcmp(pilotWindow->titleBar->title, "Ace - Jo") == 0);
  EXPECT(pilotWindow->x() == 35 && pilotWindow->y() == 49 && pilotWindow->width() == 40 && pilotWindow->height() == 30);
  EXPECT(pilotWindow->backColor() == 0);
  EXPECT(pilotWindow->parent == gui.screen);
  EXPECT(gui.screen->numChildren == 2);
  EXPECT(v->GroundVehicle::closeStatusWindow() == 0 && v->statusWindow == nullptr && pilot->statusWindow == nullptr);
  EXPECT(window->numChildren == 0 && pilotWindow->numChildren == 0);
  EXPECT(v->GroundVehicle::closeStatusWindow() == 0 && v->statusWindow == nullptr);

  events.screenWindow = nullptr;
  EXPECT(v->GroundVehicle::openStatusWindow(1, 2, 40, 30) == 0);
  window = dynamic_cast<GroundVehicleStatusWindow*>(v->statusWindow);
  pilotWindow = dynamic_cast<WarriorStatusWindow*>(pilot->statusWindow);
  EXPECT(window != nullptr && pilotWindow != nullptr && window->parent == nullptr && pilotWindow->parent == nullptr);
  EXPECT(v->GroundVehicle::closeStatusWindow() == 0);
  events.screenWindow = gui.screen;

  UserHeap full;
  EXPECT(full.init(0x300, "full") == 0);
  UserHeap* const roomy = guiHeap;
  guiHeap = &full;
  EXPECT(v->GroundVehicle::openStatusWindow(1, 2, 40, 30) == 0);
  EXPECT(v->statusWindow == nullptr && pilot->statusWindow == nullptr);
  guiHeap = roomy;
  full.destroy();
  deletePilot(pilot);
  deleteVehicle(v);
}

// The vehicle's window by call: init keeps the vehicle, a close message (0xd) closes it through the vehicle and any
// other does not, resize goes to the title window's, display wipes the port to the back color and sets the title, as
// draw does, and with no vehicle neither sets one. The side is -1 Clan, 0 Neutral, 1 Inner Sphere (past those the
// original reads the stack past its table, FIX (A): Neutral); no pilot or no name print "(null)", as the original's
// sprintf.
TEST(gvupdate_status_window_calls) {
  World world;
  WindowGui gui;
  GroundVehicleType type;
  struct Closing : GroundVehicle {
    int32_t closed = 0;
    int32_t closeStatusWindow() override { return ++closed, 0; }
  };
  auto* v = ::new Closing;
  v->objectType = &type;
  v->GroundVehicle::init();
  char interfaceName[] = "Bushwacker", callsign[] = "Ace";
  v->ifaceName = interfaceName;
  auto* window = new GroundVehicleStatusWindow;
  window->init(2, 3, 40, 30, v);
  gui.screen->addChild(window);
  EXPECT(window->getVehicle() == v);
  window->resize(60, 50);
  EXPECT(window->width() == 60 && window->height() == 50);

  window->setBackColor(5);
  window->display();
  EXPECT(std::strcmp(window->titleBar->title, "Neutral Bushwacker ((null))") == 0);
  const auto* corner = static_cast<const uint8_t*>(window->port()->bits());
  EXPECT(corner[0] == 5 && corner[60 * 50 - 1] == 5);
  MechWarrior* pilot = newPilot(v);
  pilot->callsign = callsign;
  const struct { int32_t side; const char* title; } sides[] = {
      {-1, "Clan Bushwacker (Ace)"}, {0, "Neutral Bushwacker (Ace)"}, {1, "Inner Sphere Bushwacker (Ace)"},
      {2, "Neutral Bushwacker (Ace)"}, {-2, "Neutral Bushwacker (Ace)"}};
  for (const auto& row : sides) {
    v->alignment = row.side;
    window->setTitle("x");
    window->draw();
    EXPECT(std::strcmp(window->titleBar->title, row.title) == 0);
    window->setTitle("x");
    window->display();
    EXPECT(std::strcmp(window->titleBar->title, row.title) == 0);
  }
  v->ifaceName = nullptr;
  window->draw();
  EXPECT(std::strcmp(window->titleBar->title, "Neutral (null) (Ace)") == 0);
  window->vehicle = nullptr;
  window->setTitle("x");
  window->draw();
  window->display();
  EXPECT(std::strcmp(window->titleBar->title, "x") == 0);
  window->vehicle = v;
  aEvent e;
  e.clear();
  e.type = EVENT_LEFT_DOWN;
  window->handleEvent(&e);
  EXPECT(v->closed == 0 && window->numChildren > 0);
  e.type = 0xd;
  window->handleEvent(&e);
  EXPECT(v->closed == 1 && window->numChildren == 0);
  delete window;
  deletePilot(pilot);
  deleteVehicle(v);
}

// The pilot's window by call: init keeps the pilot, any message goes on to aObject's handler, resize is the title
// window's, and draw and display set the title "callsign - name" ("(null)" for a missing one, as the original's
// sprintf); display wipes the port to the back color, writes "Wounds:" at (0x7d, 0x14) and the wounds at (0xbc, 0x14),
// in the system font, one decimal.
TEST(gvupdate_warrior_window_calls) {
  World world;
  WindowGui gui;
  std::vector<uint8_t> fontData = dotFont();
  aFont dots;
  dots.data = fontData.data();
  for (int i = 0; i < 256; ++i) dots.colors[i] = uint8_t(i);
  aFont* const savedFont = guiFonts.systemFont;
  guiFonts.systemFont = &dots;
  auto* pilot = ::new MechWarrior;
  pilot->init();
  char callsign[] = "Ace", pilotName[] = "Jo";
  pilot->callsign = callsign;
  pilot->name = pilotName;
  pilot->wounds = 12.5f;
  auto* window = new WarriorStatusWindow;
  window->init(0, 0, 300, 40, pilot);
  gui.screen->addChild(window);
  EXPECT(window->getWarrior() == pilot);
  window->resize(280, 60);
  EXPECT(window->width() == 280 && window->height() == 60);
  window->resize(300, 40);
  window->setBackColor(5);
  window->draw();
  EXPECT(std::strcmp(window->titleBar->title, "Ace - Jo") == 0);
  window->setTitle("x");
  std::memset(window->port()->bits(), 0, 300 * 40);
  window->display();
  EXPECT(std::strcmp(window->titleBar->title, "Ace - Jo") == 0);
  const auto* bits = static_cast<const uint8_t*>(window->port()->bits());
  const auto count = [&](int32_t row, int32_t from, int32_t to) {
    int32_t n = 0;
    for (int32_t x = from; x < to; ++x) n += bits[row * 300 + x] == 0x77;
    return n;
  };
  EXPECT(bits[0] == 5 && bits[300 * 40 - 1] == 5);
  EXPECT(count(0x14, 0, 0x7d) == 0 && count(0x14, 0x7d, 0xbc) == 7 && count(0x14, 0xbc, 300) == 4);
  EXPECT(count(0x13, 0, 300) == 0);
  pilot->callsign = nullptr;
  pilot->name = nullptr;
  window->draw();
  EXPECT(std::strcmp(window->titleBar->title, "(null) - (null)") == 0);
  window->warrior = nullptr;
  window->setTitle("x");
  window->draw();
  window->display();
  EXPECT(std::strcmp(window->titleBar->title, "x") == 0);
  aEvent e;
  e.clear();
  e.type = 0xd;
  EXPECT(window->numChildren > 0);
  window->handleEvent(&e);
  EXPECT(window->numChildren == 0);
  delete window;
  guiFonts.systemFont = savedFont;
  pilot->~MechWarrior();
  ::operator delete(static_cast<void*>(pilot));
}

// A vehicle laying mines with no pilot, then with a pilot but no place (position record) or no map: the original
// reads each through address 0.
TEST(gvupdate_mine_laying_with_no_place_or_map) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  v->layingMines = 1;
  EXPECT(v->GroundVehicle::update() == 1);
  MechWarrior* pilot = newPilot(v);
  pilot->curTacOrder.fieldf0 = 1;
  v->objPosition = nullptr;
  EXPECT(v->GroundVehicle::update() == 1);
  deletePilot(pilot);
  deleteVehicle(v);
}

// getTacOrderQueue with orders queued and no queue block (the original reads the block through address 0).
TEST(gvupdate_tac_order_queue_with_no_block) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  MechWarrior* pilot = newPilot(v);
  pilot->queuedOrders = nullptr;
  pilot->fieldd80[0] = 3;
  pilot->fieldd74 = 1;
  QueuedTacOrder out[PILOT_QUEUE_LEN + 1] = {};
  EXPECT(pilot->getTacOrderQueue(out) == 4);
  EXPECT(pilot->getTacOrderQueue(nullptr) == 4);
  pilot->fieldd74 = 0;
  EXPECT(pilot->getTacOrderQueue(out) == 3);
  deletePilot(pilot);
  deleteVehicle(v);
}

// getProbeEffect with no inventory, no master list, and an item past the list (the original reads the item through
// address 0, or the list past its end).
TEST(gvupdate_probe_effect_past_the_master_list) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  v->field139 = 0xff;
  EXPECT(v->getProbeEffect() == 0.0f);
  v->field139 = 0;
  MoverInventoryItem* saved = v->inventory;
  v->inventory = nullptr;
  EXPECT(v->getProbeEffect() == 0.0f);
  MoverInventoryItem item[1] = {};
  item[0].masterId = uint8_t(NumMasterComponents + 5);
  v->inventory = item;
  EXPECT(v->getProbeEffect() == 0.0f);
  MasterComponent* list = MasterComponentList;
  MasterComponentList = nullptr;
  item[0].masterId = 0;
  EXPECT(v->getProbeEffect() == 0.0f);
  MasterComponentList = list;
  item[0].masterId = 5;
  list[5].sensor.range = 37.0f;
  EXPECT(v->getProbeEffect() == 37.0f);
  v->inventory = saved;
  deleteVehicle(v);
}

// The vehicle appearances' reads of the object (GVAppearance::render 0x63baf3, drawBars 0x63c249 to 0x63c306,
// PUAppearance::drawBars): a real GroundVehicle's turret rotation (+0x8ac), refit flag (+0x8c8), refit plate's most
// (+0x10c's +0x24) and weapons' effectiveness (+0x148, +0x144), and a TrainCar's type's damage (+0x44), not the
// stand-in's fields at those offsets.
TEST(gvupdate_appearance_reads_the_vehicles_fields) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  auto* const obj = reinterpret_cast<ObjectStandIn*>(static_cast<BaseObject*>(v));
  v->turretRotation = 12.5f, v->canRefit = 1;
  auto* plates = static_cast<MoverArmorLocation*>(v->armor);
  for (int32_t k = 0; k < 5; ++k) plates[k].cur = 5.0f, plates[k].max = 10;
  plates[4].max = 77;
  v->weaponEffectiveness = 3.0f, v->maxWeaponEffectiveness = 9.0f;
  EXPECT(turretRotationOf(obj) == 12.5f && canRefitOf(obj) == 1 && refitFullOf(obj) == 77);
  EXPECT(weaponEffectivenessOf(obj) == 3.0f && maxWeaponEffectivenessOf(obj) == 9.0f);
  EXPECT(totalEffectivenessOf(obj) == v->GroundVehicle::getTotalEffectiveness() && totalEffectivenessOf(obj) > 0.0f);
  deleteVehicle(v);
  TrainCarType carType;
  carType.damage = 33;
  auto* car = ::new TrainCar;
  car->objectType = &carType;
  EXPECT(trainCarFullOf(reinterpret_cast<ObjectStandIn*>(static_cast<BaseObject*>(car))) == 33);
  car->objectType = nullptr;
  car->~TrainCar();
  ::operator delete(static_cast<void*>(car));
}
