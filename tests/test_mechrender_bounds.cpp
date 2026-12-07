// The BattleMechs drawn (docs/mechs.md "Drawn"): render, onScreen, the status windows and display's lines where the
// original reads or writes through address 0 or past its memory, the port's guards (FIX (A), docs/fixes.md), which
// the differential test keeps clear of. Each runs a case the original would take out of bounds; under the address
// sanitizer, a read or write past our memory fails the run.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "Camera/camera.h"
#include "Camera/camlist.h"
#include "Engine/ceglist.h"
#include "Lib/Heap.h"
#include "Lib/Packet.h"
#include "Lib/aError.h"
#include "Lib/writefolder.h"
#include "Object/cmponent.h"
#include "Object/comndr.h"
#include "Object/contact.h"
#include "Object/mech.h"
#include "Object/mover.h"
#include "Object/objtype.h"
#include "Object/team.h"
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
#include "sprite/mactor.h"

namespace {

std::string asserts;  // the Asserts' and Fatals' texts (each answered "ignore")

// The heaps, a parts table of 0x40 parts, and every global the mech's drawing reaches set to none.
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
  Commander* savedCommander = HomeCommander;
  Scenario* savedScenario = events.scenario;
  aObject* savedScreen = events.screenWindow;
  uint8_t* savedMarkers = waypointMarkers;
  int32_t savedGrid = events.drawTerrainGrid, savedPaused = events.gamePaused;
  float savedTime = events.scenarioTime;
  AssertHooks savedAsserts = assertHooks;
  std::string dir;

  World() {
    asserts.clear();
    dir = std::string(MCG_TEST_TMP) + "/mechrender_bounds";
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
    EXPECT(cache.init(0x40000, "mechrender objects") == 0);
    EXPECT(sys.init(0x40000, "mechrender system") == 0);
    objectCache = &cache;
    systemHeap = &sys;
    sensorSystemManager = nullptr, potentialContactManager = nullptr;
    MasterComponentList = new MasterComponent[0x40]();
    NumMasterComponents = 0x40;
    Mover::numMovers = 1, Mover::sortList = nullptr;
    GameMap = nullptr, land = nullptr, cameraList = nullptr, eye = nullptr, ElementList = nullptr, homeTeam = nullptr;
    HomeCommander = nullptr;
    events.scenario = nullptr, events.screenWindow = nullptr, waypointMarkers = nullptr;
    events.drawTerrainGrid = 0, events.gamePaused = 0;
  }
  ~World() {
    objectCache = savedCache, systemHeap = savedSystem;
    sensorSystemManager = savedSensors, potentialContactManager = savedContacts;
    delete[] MasterComponentList;
    MasterComponentList = savedComponents, NumMasterComponents = savedNumComponents;
    Mover::numMovers = savedNumMovers, Mover::sortList = savedSortList;
    GameMap = savedMap, land = savedLand, cameraList = savedCameras, eye = savedEye, ElementList = savedElements;
    homeTeam = savedHome, HomeCommander = savedCommander;
    events.scenario = savedScenario, events.screenWindow = savedScreen, waypointMarkers = savedMarkers;
    events.drawTerrainGrid = savedGrid, events.gamePaused = savedPaused, events.scenarioTime = savedTime;
    assertHooks = savedAsserts;
    cache.destroy();
    sys.destroy();
  }
};

template <class M = BattleMech>
M* newMech(BattleMechType* type) {
  auto* m = ::new M;
  m->objectType = type;
  m->BattleMech::init();
  return m;
}
void deleteMech(BattleMech* m) {
  Mover::numMovers = 1;
  m->control = nullptr;
  m->appearance = nullptr;
  m->pilot = nullptr;
  m->group = nullptr;
  m->potentialContact = nullptr;
  m->team = nullptr;
  m->statusWindow = nullptr;
  m->body = nullptr, m->armor = nullptr, m->inventory = nullptr, m->ammoTypeTotals = nullptr;
  m->~BattleMech();
  ::operator delete(static_cast<void*>(m));
}
MechWarrior* newPilot(BattleMech* m) {
  auto* pilot = ::new MechWarrior;
  pilot->init();
  pilot->vehicle = m;
  m->pilot = pilot;
  return pilot;
}
void deletePilot(MechWarrior* pilot) {
  pilot->~MechWarrior();
  ::operator delete(static_cast<void*>(pilot));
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

}  // namespace

// Every function of this part with nothing the original reads through address 0 for: no pilot, terrain, camera, list
// of elements, home team or commander, appearance, no window open. The terrain grid on with no pilot asks for the
// move path ("NULL move path", answered ignore) and draws nothing.
TEST(mechrender_bare_mech_runs_every_function) {
  World world;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  EXPECT(m->BattleMech::onScreen() == 0 && m->screenPos.x == 0.0f && m->screenPos.y == 0.0f);
  m->BattleMech::render();
  events.gamePaused = 1;
  m->checkMapEdge = 1;
  events.drawTerrainGrid = 1;
  m->BattleMech::render();
  EXPECT(asserts.find("NULL move path") != std::string::npos);
  EXPECT(m->BattleMech::closeStatusWindow() == 0 && m->statusWindow == nullptr);
  EXPECT(m->BattleMech::getVitalInfo(nullptr) == m->Mover::getVitalInfo(nullptr) + 6);
  deleteMech(m);
}

// The mech's other side's blip and the path's lines with no camera, no list of elements and no mission's shapes, an
// own-side mech seen with no appearance, and the home commander's way points with none (the original reads each
// through address 0).
TEST(mechrender_render_with_no_camera_list_or_shapes) {
  World world;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  MechWarrior* pilot = newPilot(m);
  auto* home = ::new Team;
  homeTeam = home;
  home->alignment = 1;
  home->id = 0;
  _PotentialContact contact;
  contact.contactType[0] = 2;  // the home team sees it on its sensors
  m->potentialContact = &contact;
  m->alignment = -1;
  m->tonnage = 60.0f;
  events.drawTerrainGrid = 1;
  m->selected = 1;
  m->BattleMech::render();
  contact.contactType[0] = 1;  // (seen: no appearance to draw)
  m->windowsVisible = events.turn;
  m->BattleMech::render();
  m->alignment = 1;  // (its own side, not awake, revealed or not)
  m->flags = 0;
  m->BattleMech::render();
  m->flags = 1;
  m->jumping = 1;
  m->BattleMech::render();
  homeTeam = nullptr;
  m->potentialContact = nullptr;
  ::operator delete(static_cast<void*>(home));
  deletePilot(pilot);
  deleteMech(m);
}

// The windows a mech and its pilot open: made where and as big as asked (the pilot's 0x1e further in), named for
// their owner, set to color 0, drawn and added to the screen window; closed, both let go. Heap full, or no screen
// window: the original calls init on 0 or the screen window's addChild through 0, guarded.
TEST(mechrender_status_windows_open_and_close) {
  World world;
  WindowGui gui;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  char interfaceName[] = "Atlas", callsign[] = "Ace", pilotName[] = "Jo";
  m->ifaceName = interfaceName;
  m->alignment = -1;
  EXPECT(m->BattleMech::openStatusWindow(5, 6, 40, 30) == 0);
  auto* window = dynamic_cast<MechStatusWindow*>(m->statusWindow);
  EXPECT(window != nullptr && window->getMech() == m && window->mech == m);
  EXPECT(window->x() == 5 && window->y() == 19 && window->width() == 40 && window->height() == 30);
  EXPECT(window->backColor() == 0 && window->parent == gui.screen && gui.screen->numChildren == 1);
  EXPECT(std::strcmp(window->titleBar->title, "Clan Atlas ((null))") == 0);
  EXPECT(m->BattleMech::closeStatusWindow() == 0 && m->statusWindow == nullptr && window->numChildren == 0);

  MechWarrior* pilot = newPilot(m);
  pilot->callsign = callsign;
  pilot->name = pilotName;
  EXPECT(m->BattleMech::openStatusWindow(5, 6, 40, 30) == 0);
  window = dynamic_cast<MechStatusWindow*>(m->statusWindow);
  auto* pilotWindow = dynamic_cast<WarriorStatusWindow*>(pilot->statusWindow);
  EXPECT(window != nullptr && pilotWindow != nullptr && pilotWindow->getWarrior() == pilot);
  EXPECT(std::strcmp(window->titleBar->title, "Clan Atlas (Ace)") == 0);
  EXPECT(pilotWindow->x() == 35 && pilotWindow->y() == 49 && pilotWindow->width() == 40 && pilotWindow->height() == 30);
  EXPECT(pilotWindow->parent == gui.screen && gui.screen->numChildren == 2);
  EXPECT(m->BattleMech::closeStatusWindow() == 0 && m->statusWindow == nullptr && pilot->statusWindow == nullptr);
  EXPECT(window->numChildren == 0 && pilotWindow->numChildren == 0);
  EXPECT(m->BattleMech::closeStatusWindow() == 0 && m->statusWindow == nullptr);

  events.screenWindow = nullptr;
  EXPECT(m->BattleMech::openStatusWindow(1, 2, 40, 30) == 0);
  window = dynamic_cast<MechStatusWindow*>(m->statusWindow);
  pilotWindow = dynamic_cast<WarriorStatusWindow*>(pilot->statusWindow);
  EXPECT(window != nullptr && pilotWindow != nullptr && window->parent == nullptr && pilotWindow->parent == nullptr);
  EXPECT(m->BattleMech::closeStatusWindow() == 0);
  events.screenWindow = gui.screen;

  UserHeap full;
  EXPECT(full.init(0x300, "full") == 0);
  UserHeap* const roomy = guiHeap;
  guiHeap = &full;
  EXPECT(m->BattleMech::openStatusWindow(1, 2, 40, 30) == 0);
  EXPECT(m->statusWindow == nullptr && pilot->statusWindow == nullptr);
  guiHeap = roomy;
  full.destroy();
  deletePilot(pilot);
  deleteMech(m);
}

// The mech's window by call: init keeps the mech, a close message (0xd) closes it through the mech and any other does
// not, resize goes to the title window's, display wipes the port to the back color and sets the title, as draw does,
// and with no mech neither sets one. A side past -1..1 (the original reads its frame past the table) is Neutral.
TEST(mechrender_status_window_calls) {
  World world;
  WindowGui gui;
  BattleMechType type;
  struct Closing : BattleMech {
    int32_t closed = 0;
    int32_t closeStatusWindow() override { return ++closed, 0; }
  };
  auto* m = newMech<Closing>(&type);
  char interfaceName[] = "Atlas", callsign[] = "Ace";
  m->ifaceName = interfaceName;
  auto* window = new MechStatusWindow;
  window->init(2, 3, 40, 30, m);
  gui.screen->addChild(window);
  EXPECT(window->getMech() == m);
  window->resize(60, 50);
  EXPECT(window->width() == 60 && window->height() == 50);
  window->setBackColor(5);
  window->display();
  EXPECT(std::strcmp(window->titleBar->title, "Neutral Atlas ((null))") == 0);
  const auto* corner = static_cast<const uint8_t*>(window->port()->bits());
  EXPECT(corner[0] == 5 && corner[60 * 50 - 1] == 5);
  MechWarrior* pilot = newPilot(m);
  pilot->callsign = callsign;
  const struct { int32_t side; const char* title; } sides[] = {
      {-1, "Clan Atlas (Ace)"}, {0, "Neutral Atlas (Ace)"}, {1, "Inner Sphere Atlas (Ace)"},
      {2, "Neutral Atlas (Ace)"}, {-2, "Neutral Atlas (Ace)"}};
  for (const auto& row : sides) {
    m->alignment = row.side;
    window->setTitle("x");
    window->draw();
    EXPECT(std::strcmp(window->titleBar->title, row.title) == 0);
    window->setTitle("x");
    window->display();
    EXPECT(std::strcmp(window->titleBar->title, row.title) == 0);
  }
  window->mech = nullptr;
  window->setTitle("x");
  window->draw();
  window->display();
  EXPECT(std::strcmp(window->titleBar->title, "x") == 0);
  window->mech = m;
  aEvent e;
  e.clear();
  e.type = EVENT_LEFT_DOWN;
  window->handleEvent(&e);
  EXPECT(m->closed == 0 && window->numChildren > 0);
  e.type = 0xd;
  window->handleEvent(&e);
  EXPECT(m->closed == 1 && window->numChildren == 0);
  delete window;
  deletePilot(pilot);
  deleteMech(m);
}

// display's lines where the original reads past its memory: a status past the frame's strings and a part's location
// of 0xff (the original reads its caller's stack: a null word), a location past the mover's body and armor lists, a
// %s on a number that is not 0 (the structure's high word, the most structure, readiness' low word: nothing), a weapon
// of the last ammo type (the totals' entry past the last: none), a part past the master list (no name), no inventory.
TEST(mechrender_display_lines_past_their_tables) {
  World world;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  std::strcpy(MasterComponentList[3].name, "Laser");
  MasterComponentList[3].size = 2;
  std::strcpy(MasterComponentList[4].name, "Hip");
  MasterComponentList[4].size = 1;
  MoverBodyLocation body[2] = {};
  body[0].curStructure = 0.0f, body[0].maxStructure = 0;  // the high word 0 and the most 0: "(null)(null)"
  body[1].curStructure = 12.5f, body[1].maxStructure = 9;  // numbers: nothing
  MoverArmorLocation armor[3] = {};
  armor[0].cur = 0.0f, armor[0].max = 7;
  m->body = body, m->numBodyLocations = 2;
  m->armor = armor, m->numArmorLocations = 3;
  int32_t totals[6] = {11, 22, 33, 44, 55, 66};
  m->ammoTypeTotals = totals, m->numAmmoTypes = 2;
  MoverInventoryItem items[4] = {};
  items[0].masterId = 4, items[0].health = 1, items[0].field14 = 6;
  items[1].masterId = 3, items[1].health = 2, items[1].ammoType = 0, items[1].field14 = 0xff;
  items[2].masterId = 3, items[2].ammoType = 1, items[2].field14 = 1, items[2].readyTime = 1000.1f;
  items[3].masterId = 0xfe, items[3].ammoType = -1, items[3].broken = 1, items[3].field14 = 8;
  m->inventory = items, m->numOther = 1, m->numWeapons = 3;
  events.scenarioTime = 0.0001f;  // (1000.1 - 0.0001 as a double: its low word not 0)
  m->status = 200;
  m->curCV = 5, m->maxCV = 9;
  const std::vector<MechStatusLine> lines = mechStatusLines(m);
  auto text = [&](int32_t x, int32_t y) -> std::string {
    for (const MechStatusLine& line : lines)
      if (line.x == x && line.y == y) return line.text;
    return "missing";
  };
  EXPECT(text(100, 10) == "(null)");
  EXPECT(text(100, 0x14) == "5/9");
  EXPECT(text(100, 0x50) == "A(0/0), IS(7/0), (null)(null)");
  EXPECT(text(100, 0x5a) == "A(0/0), IS(0/0), ");
  EXPECT(text(100, 0x64) == "A(0/0), IS(0/0), (null)(null)");  // (past the body's two and the armor's three)
  EXPECT(text(100, 0xa0) == "A(0/0)");
  EXPECT(text(0x16, 0xdc) == "Laser: [(null)] ID(3), H(2/2), AMMO(44), RDY(0.00)(null)");
  EXPECT(text(0x16, 0xe6) == "Laser: [CTORSO] ID(3), H(0/2), AMMO(0), RDY(0.00)");
  EXPECT(text(0x16, 0xf0) == ": [No Damage] ID(254), H(0/0), AMMO(11), RDY(0.00)(null)");
  EXPECT(text(0xc, (3 * 5 + 0x6e) * 2) == "Misc:");
  EXPECT(text(0x16, (3 * 5 + 0x73) * 2) == "Hip: [LLEG] ID(4), H(1/1) ");
  m->inventory = nullptr;
  EXPECT(mechStatusLines(m).size() == lines.size() - 4);
  m->status = 2;
  m->body = nullptr, m->armor = nullptr;
  EXPECT(mechStatusLines(m)[1].text == "Destroyed");
  deleteMech(m);
}

// drawTargetDamage for a mech with no team: the original reads the team's number through address 0 (0x640428). The
// port's draws nothing and asks no target's expected damage.
TEST(mechrender_target_damage_with_no_team) {
  World world;
  BattleMechType type;
  BattleMech* m = newMech(&type);
  BattleMech* other = newMech(&type);
  m->maxTargetDamage = 7.0f;
  alignas(ObjectQueueNode) static uint8_t nodeRoom[sizeof(ObjectQueueNode)];
  static ObjectQueueNode* const node = ::new (nodeRoom) ObjectQueueNode("mechs");
  node->head = node->tail = other;
  other->queueNext = nullptr;
  ObjectQueueNode* const savedClan = clanMechList;
  ObjectQueueNode* const savedInner = innerSphereMechList;
  clanMechList = innerSphereMechList = node;
  alignas(MechActor) static uint8_t actorRoom[sizeof(MechActor)];  // (its destroy needs a type: never run)
  auto* actor = ::new (actorRoom) MechActor;
  actor->object = reinterpret_cast<ObjectStandIn*>(static_cast<BaseObject*>(m));
  EXPECT(m->getTeam() == nullptr);
  actor->MechActor::drawTargetDamage();
  EXPECT(m->maxTargetDamage == 7.0f);
  actor->object = nullptr;
  clanMechList = savedClan, innerSphereMechList = savedInner;
  node->head = node->tail = nullptr;
  deleteMech(other);
  deleteMech(m);
}
