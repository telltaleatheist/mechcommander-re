// The ground vehicles' update, render, on-screen test, status window and vital information (docs/vehicles.md): where
// the original reads or writes through address 0 or past its memory, the port's guards (FIX (A), docs/fixes.md), which
// the differential test keeps clear of. Each runs a case the original would take out of bounds; under the address
// sanitizer, a read or write past our memory fails the run.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>

#include "Camera/camera.h"
#include "Camera/camlist.h"
#include "Engine/ceglist.h"
#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/cmponent.h"
#include "Object/contact.h"
#include "Object/gvehdyn.h"
#include "Object/gvehicl.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "Object/team.h"
#include "Object/warrior.h"
#include "Terrain/terrain.h"
#include "check.h"
#include "gui/aobject.h"
#include "gui/asystem.h"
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
  GroundVehicleHooks savedHooks = groundVehicleHooks;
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
    groundVehicleHooks = GroundVehicleHooks{};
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
    groundVehicleHooks = savedHooks;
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
// of elements, home team, appearance, control or dynamics, no hooks for the windows. The answers are the ones the
// guards give; under the address sanitizer none touches memory it doesn't own.
TEST(gvupdate_bare_vehicle_runs_every_function) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  EXPECT(v->onScreen() == 0 && v->screenPos.x == 0.0f && v->screenPos.y == 0.0f);
  EXPECT(v->GroundVehicle::update() == 1);
  v->GroundVehicle::render();
  EXPECT(v->GroundVehicle::openStatusWindow(1, 2, 3, 4) == 0 && v->statusWindow == nullptr);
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

// The status window with no class to make it from, with one but no screen window to add it to, and closed with none
// open (the original calls through address 0 for each).
TEST(gvupdate_status_window_without_its_pieces) {
  World world;
  GroundVehicleType type;
  GroundVehicle* v = newVehicle(&type);
  if (application == nullptr) application = new aSystem;  // (the window's destructor takes its timers off it)
  struct Window : aObject {
    int32_t destroyed = 0, drawn = 0, backColor = -1;
    void destroy() override { ++destroyed; }
    void draw() override { ++drawn; }
    void setBackColor(int32_t color) override { backColor = color; }
  } window;
  static aObject* made;
  static int32_t asked[4], pilotAsked[4];
  static MechWarrior* pilotFor;
  made = &window;
  pilotFor = nullptr;
  asked[0] = pilotAsked[0] = -1;
  groundVehicleHooks.newStatusWindow = [](GroundVehicle*, int32_t x, int32_t y, int32_t w, int32_t h) {
    asked[0] = x, asked[1] = y, asked[2] = w, asked[3] = h;
    return made;
  };
  groundVehicleHooks.openPilotStatusWindow = [](MechWarrior* pilot, int32_t x, int32_t y, int32_t w, int32_t h) {
    pilotFor = pilot;
    pilotAsked[0] = x, pilotAsked[1] = y, pilotAsked[2] = w, pilotAsked[3] = h;
  };
  // no pilot: the pilot's window is not asked; no screen window: the window is not added
  EXPECT(v->GroundVehicle::openStatusWindow(5, 6, 10, 11) == 0 && v->statusWindow == &window);
  EXPECT(asked[0] == 5 && asked[1] == 6 && asked[2] == 10 && asked[3] == 11);
  EXPECT(window.backColor == 0 && window.drawn == 1 && pilotAsked[0] == -1);
  MechWarrior* pilot = newPilot(v);
  EXPECT(v->GroundVehicle::openStatusWindow(5, 6, 10, 11) == 0);
  EXPECT(pilotFor == pilot && pilotAsked[0] == 35 && pilotAsked[1] == 36 && pilotAsked[2] == 10 && pilotAsked[3] == 11);
  EXPECT(v->GroundVehicle::closeStatusWindow() == 0 && v->statusWindow == nullptr && window.destroyed == 1);
  EXPECT(v->GroundVehicle::closeStatusWindow() == 0 && v->statusWindow == nullptr && window.destroyed == 1);
  groundVehicleHooks = GroundVehicleHooks{};  // none to make the window: none held, the pilot's not asked
  EXPECT(v->GroundVehicle::openStatusWindow(1, 2, 3, 4) == 0 && v->statusWindow == nullptr);
  deletePilot(pilot);
  deleteVehicle(v);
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
