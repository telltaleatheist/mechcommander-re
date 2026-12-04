#include "gui/debugstart.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "Appear/apprtype.h"
#include "Camera/camera.h"
#include "Color/Color.h"
#include "Engine/celement.h"
#include "Engine/ceglist.h"
#include "GameOS/soundrenderer.h"
#include "Lib/Cident.h"
#include "Lib/File.h"
#include "Lib/Inifile.h"
#include "Lib/ffile.h"
#include "crt/strnicmp.h"
#include "Lib/writefolder.h"
#include "Object/team.h"
#include "Sound/soundsys.h"
#include "Terrain/terrain.h"
#include "Terrain/terrtxm.h"
#include "ai/move.h"
#include "gui/afont.h"
#include "gui/aobject.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/awindow.h"
#include "gui/events.h"
#include "gui/mouse.h"
#include "Object/objstandin.h"
#include "sprite/actor.h"
#include "sprite/armactor.h"
#include "sprite/bactor.h"
#include "sprite/gvactor.h"
#include "sprite/lactor.h"
#include "sprite/mactor.h"
#include "sprite/puactor.h"
#include "sprite/sprtmgr.h"

namespace {
DebugStart options;
int32_t frameCount = 0;
aCallback* frameCallback = nullptr;
std::FILE* eventLog = nullptr;
Camera* mapCamera = nullptr;  // the map view's (options.map), below
void mapFrame();
int32_t loadSprites();
int32_t loadUnits();

void frameTick() {
  ++frameCount;
  // start leaves the cursor hidden (showCursor(0)); the game's first screen shows it, as this does.
  if (frameCount == 1) application->showCursor(-1);
  if (options.screenshotFrame != 0 && frameCount == options.screenshotFrame) shell.takeScreenShot = 1;
  if (options.frames != 0 && frameCount >= options.frames) display.postQuit();
  if (options.eachFrame) options.eachFrame(frameCount);
  if (mapCamera) mapFrame();
  if (frameCount == 1 && !options.movie.empty())
    application->startSmackerMovie(options.movie.c_str(), 0xfe000, nullptr, options.movieInWindow ? 0 : 1);
  if (soundSystem) {
    if (frameCount == 1 && options.sample >= 0) soundSystem->playDigitalSample(uint32_t(options.sample), 1, nullptr, 0, 0);
    if (frameCount == 1 && options.music >= 0) soundSystem->playDigitalMusic(options.music, true);
    soundSystem->update();
  }
}

// The debug start's screen: one object over the whole screen, its port the picture, every event under it logged.
class DebugScreen : public aObject {
 public:
  void handleEvent(aEvent* e) override {
    if (eventLog) {
      std::fprintf(eventLog, "%d type %d key %d x %d y %d left %d right %d alt %d ctrl %d shift %d scan %d wParam %u\n",
                   frameCount, e->type, e->key, e->x, e->y, e->left, e->right, e->alt, e->ctrl, e->shift, e->scanCode,
                   e->wParam);
      std::fflush(eventLog);
    }
    aObject::handleEvent(e);
  }
};
DebugScreen* debugScreen = nullptr;
aObject* debugWindow = nullptr;

// ---- The map view (options.map)
// What the terrain's drawing reads of the game world, stood in for: a scenario showing everything, the Inner Sphere
// side as the player's.
ScenarioStandIn mapScenario;
Team mapTeams[2];
GlobalMap mapDoors;
ElementBuffer* mapList = nullptr;
constexpr int32_t SCROLL_EDGE = 8;    // the cursor this near an edge scrolls
constexpr int32_t SCROLL_STEP = 24;   // pixels a frame

// The game's palette (system.cfg's paletteName, "palette": its tables and colors), shown.
int32_t loadGamePalette() {
  std::snprintf(palettePath, sizeof palettePath, "%s", "data\\palette\\");
  auto* p = new Palette;
  p->init();
  gamePalette = p;
  int32_t r = p->init("palette");
  if (r != 0) return r;
  FullPathFileName fitName;
  fitName.init(palettePath, "palette", ".fit");
  FitIniFile fit;
  if ((r = fit.open(fitName, READ, 50)) != 0) return r;
  r = fit.seekBlock("Palette");
  if (r == 0) r = fit.readIdString("PaletteFileName", p->paletteFileName, 8);
  fit.close();
  if (r == 0) r = p->loadPalette();
  if (r == 0 && p->rgb) application->activatePalette(p->rgb, 0, 0x100);
  return r;
}

int32_t loadMap() {
  // system.cfg's [systemPaths] (systemInit's, step 6).
  std::snprintf(terrainPath, sizeof terrainPath, "%s", "data\\terrain\\");
  std::snprintf(tilePath, sizeof tilePath, "%s", "data\\tiles\\");
  std::snprintf(tile90Path, sizeof tile90Path, "%s", "data\\tiles\\");
  int32_t r = loadGamePalette();
  if (r != 0) return r;
  mapScenario.alwaysRevealed = 1;
  mapScenario.godMode = 1;
  events.scenario = &mapScenario;
  mapTeams[0].alignment = 0;
  mapTeams[1].alignment = -1;
  homeTeam = &mapTeams[0];
  innerSphereTeam = &mapTeams[0];
  GlobalMoveMap = &mapDoors;  // no doors
  events.drawTerrainGrid = options.mapGrid ? 1 : 0;
  land = new Terrain;
  land->init();
  if ((r = land->init(options.map.c_str())) != 0) return r;
  FullPathFileName datName;
  datName.init(terrainPath, options.map.c_str(), ".dat");
  File dat;
  if ((r = dat.open(datName)) != 0) return r;
  GameMap = new ScenarioMap;
  r = GameMap->init(&dat);
  dat.close();
  if (r != 0) return r;
  // The draw list: the pool and the list (sizes of our own: the terrain's part needs few).
  if ((r = ElementPool::init(0x200000)) != 0) return r;
  mapList = new ElementBuffer;
  if ((r = mapList->init(40000, 0, 8)) != 0) return r;
  ElementList = mapList;
  // The camera (CameraNN.fit's numbers for the game's own: 30 degrees), at the map's middle.
  static Camera camera;
  camera = Camera{};
  camera.init();
  const float angle = 30.0f;
  camera.projectionAngle = angle;
  camera.projSin = float(std::sin(double(angle) * 0.0174532925199));
  camera.projCos = float(std::cos(double(angle) * 0.0174532925199));
  const PANE* pane = debugScreen->port()->frame();
  camera.width = float(pane->x1 - pane->x0 + 1);
  camera.height = float(pane->y1 - pane->y0 + 1);
  camera.halfWidth = camera.width * 0.5f;
  camera.halfHeight = camera.height * 0.5f;
  camera.mode = 0;
  camera.hazeLevel = 0;
  camera.hazeInc = 0;
  camera.active = 1;
  camera.cameraScale = options.mapZoomedOut ? 1 : 100;
  mapCamera = &camera;
  eye = mapCamera;
  camera.terrainWindow = land->newWindow(mapCamera);
  if (camera.terrainWindow == nullptr) return -1;
  camera.setPosition({0.0f, 0.0f, 0.0f});
  camera.changed = 1;
  if ((r = loadSprites()) != 0) return r;
  if (options.units && (r = loadUnits()) != 0) return r;
  return 0;
}

// A frame of the map: scrolled when the cursor is at an edge, updated, and the terrain drawn into the screen.
// ---- The units on the map (options.units): one or more of each appearance kind, in rows around the map's middle,
// each standing in for the game object it would draw (step 5), turning and stepping through its states.
class DebugUnit : public ObjectStandIn {
 public:
  float facing = 0;  // degrees
  ObjectTypeStandIn ownType;  // an arm names its owner's type number (render)
  DebugUnit() { typeStandIn = &ownType; }
  // GameObject::getScreenPos's answer: where the eye projects the position (Camera::render's circle's projection).
  vector_2d getScreenPos(int32_t) override {
    const Camera* c = mapCamera;
    const double scale = c->cameraScale == 1 ? 0.5 : 1.0;
    const double dx = double(float(position.x - c->position.x)) * scale;
    const double dy = double(float(position.y - c->position.y)) * scale;
    const double dz = double(float(position.z - c->position.z)) * scale;
    return {float(dy * c->projCos + dx * c->projCos + c->halfWidth),
            float(dx * c->projSin + c->halfHeight - dy * c->projSin - dz)};
  }
  frame_of_ref getFrame() override {
    const double r = double(facing) * 0.0174532925199;
    return {{float(std::cos(r)), float(std::sin(r)), 0.0f}, {float(-std::sin(r)), float(std::cos(r)), 0.0f}, UnitZ};
  }
  // A mech's half turn (getting up from a fall) sets the frame: kept as the facing.
  void setFrame(const frame_of_ref& f) override {
    facing = float(std::atan2(double(f.i.y), double(f.i.x)) * 57.2957795132);
  }
};
struct MapUnit {
  DebugUnit object;
  MovePath path;  // a mech's: steps left while it walks or runs (checkStop stands a mech with none)
  AppearanceType* type = nullptr;
  Appearance* appearance = nullptr;
  int32_t step = 0;
};
std::vector<MapUnit*> mapUnits;
// Two of each kind the objects name (OBJECT2.PAK's first ones): effects and trees (VFX), vehicles (GV), bullets and
// missiles (Arm), buildings, elementals, gates and pop-up turrets (PU), mechs.
const uint32_t kUnitIds[] = {0x2000004, 0x20000b4, 0x5000031, 0x5000174, 0x6000018, 0x6000032, 0x7000019,
                             0x700001c, 0x8000170, 0x8000261, 0x90001d6, 0x90001d4, 0x1000001, 0x1000014};
// A mech's goals in turn (the states setGestureGoal takes): stand, walk, run, stand, fall back and get up, fall
// forward and get up, park.
const int32_t kMechGoals[] = {1, 2, 4, 1, 7, 1, 8, 1, 0};

// The sprite manager and the appearance types (userInit's, step 6), made with every map: Camera::render lets go of
// every frame through the manager when the zoom changes.
int32_t loadSprites() {
  std::snprintf(spritePath, sizeof spritePath, "%s", "data\\sprites\\");
  spriteManager = new SpriteManager;
  int32_t r = spriteManager->init(0xe00000, 0x200000, "shapes");  // the game's 14 MB shape heap
  if (r != 0) return r;
  appearanceTypeList = new AppearanceTypeList;
  return appearanceTypeList->init("sprites", 0x100000);
}

int32_t loadUnits() {
  // Scenario::init's (0x007318a5): gamesys.fit's SingleStep, which it hasn't, so 0: the mechs step by time.
  singleStepMode = 0;
  const int32_t count = int32_t(sizeof kUnitIds / sizeof kUnitIds[0]);
  for (int32_t i = 0; i < count; ++i) {
    auto* u = new MapUnit;
    u->object.facing = float(i * 30);
    u->type = appearanceTypeList->getAppearance(kUnitIds[i], 0);
    if (u->type != nullptr) {
      switch (kUnitIds[i] >> 24) {
        case 2: u->appearance = new VFXAppearance; break;
        case 5: u->appearance = new GVAppearance; break;
        case 6: u->appearance = new ArmAppearance; break;
        case 7: u->appearance = new VFXBuildingAppearance; break;
        case 8: u->appearance = new ElementalActor; break;
        case 9: u->appearance = new PUAppearance; break;
        case 1: {
          auto* m = new MechActor;  // as BattleMech::init: the mech set, then init with the type
          m->mech = &u->object;
          u->appearance = m;
          break;
        }
      }
    }
    if (u->appearance != nullptr) {
      u->appearance->init(u->type, &u->object);
      if (auto* arm = dynamic_cast<ArmAppearance*>(u->appearance)) arm->owner = &u->object;
      if (auto* e = dynamic_cast<ElementalActor*>(u->appearance)) e->setGesture(0);
      if (auto* m = dynamic_cast<MechActor*>(u->appearance)) m->setGesture(2);
    }
    mapUnits.push_back(u);
  }
  return 0;
}

// In rows of four around where the camera looks, once its first update has kept it on the map.
void placeUnits() {
  for (size_t i = 0; i < mapUnits.size(); ++i) {
    vector_3d& p = mapUnits[i]->object.position;
    p = {float(mapCamera->position.x + (double(i % 4) - 1.5) * 160.0),
         float(mapCamera->position.y + (double(i / 4) - 1.0) * 160.0), 0.0f};
    p.z = land->getTerrainElevation(p);
  }
}

// Every 3 seconds (90 frames) a unit turns a step and takes its next state: the states its type has (VFX, GV, PU:
// stateExists; State3 left out, the trees' crash, docs/appearance.md), a building a step of damage, an elemental
// its next gesture, a mech its next goal (the gun raised on every other walk).
void stepUnit(MapUnit* u) {
  u->step += 1;
  u->object.facing += 45.0f;
  Appearance* a = u->appearance;
  if (auto* b = dynamic_cast<VFXBuildingAppearance*>(a)) {
    b->setDamageLvl(uint32_t((u->step % 4) * 3));
  } else if (auto* v = dynamic_cast<VFXAppearance*>(a)) {
    const int32_t states[] = {0, 1};
    const int32_t s = states[u->step % 2];
    if (v->stateExists(s)) v->setTypeId(s, 0);
  } else if (auto* g = dynamic_cast<GVAppearance*>(a)) {
    for (int32_t k = 1; k <= 8; ++k) {
      const int32_t s = (u->step + k) % 8;
      if (s != 3 && g->stateExists(s)) {
        g->setTypeId(s);
        break;
      }
    }
  } else if (auto* p = dynamic_cast<PUAppearance*>(a)) {
    p->setCombatMode(u->step % 2);
  } else if (auto* e = dynamic_cast<ElementalActor*>(a)) {
    e->setGestureGoal(u->step % 3);
  } else if (auto* m = dynamic_cast<MechActor*>(a)) {
    const int32_t n = int32_t(sizeof kMechGoals / sizeof kMechGoals[0]);
    const int32_t goal = kMechGoals[u->step % n];
    u->path.numSteps = goal >= 2 && goal <= 5 ? 10 : 0;  // as the mech's mover would: moving, or not
    m->setMovePath(&u->path);
    m->setGestureGoal(goal);
    m->setCombatMode((u->step / n) % 2);
  }
}

// Camera::render's objects (ObjectQueue::render, step 5's): each unit updated and drawn as its object would.
void renderUnits() {
  for (MapUnit* u : mapUnits) {
    if (u->appearance == nullptr) continue;
    u->appearance->update();
    u->appearance->render(0);
  }
}

void unloadUnits() {
  for (MapUnit* u : mapUnits) {
    delete u->appearance;
    if (u->type) appearanceTypeList->removeAppearance(u->type);
    delete u;
  }
  mapUnits.clear();
  MechActor::destroyShadows();
  if (appearanceTypeList) {
    appearanceTypeList->destroy();
    delete appearanceTypeList;
    appearanceTypeList = nullptr;
  }
  if (spriteManager) {
    spriteManager->destroy();
    delete spriteManager;
    spriteManager = nullptr;
  }
}

void mapFrame() {
  const int32_t x = mouse.AG_mouseX, y = mouse.AG_mouseY;
  const int32_t right = application->width() - 1, bottom = application->height() - 1;
  const int32_t dx = x <= SCROLL_EDGE ? -SCROLL_STEP : x >= right - SCROLL_EDGE ? SCROLL_STEP : 0;
  const int32_t dy = y <= SCROLL_EDGE ? -SCROLL_STEP : y >= bottom - SCROLL_EDGE ? SCROLL_STEP : 0;
  if (dx != 0 || dy != 0) mapCamera->scrollCamera(dx, dy);
  events.turn = frameCount + 1;
  mapCamera->update();
  if (frameCount == 1) placeUnits();
  PANE* saved = globalPane;
  globalPane = debugScreen->port()->frame();
  cameraHooks.renderObjects = options.units ? renderUnits : nullptr;
  if (frameCount % 90 == 0)
    for (MapUnit* u : mapUnits)
      if (u->appearance) stepUnit(u);
  mapCamera->render();
  globalPane = saved;
}

void unloadMap() {
  if (options.map.empty()) return;
  unloadUnits();
  cameraHooks.renderObjects = nullptr;
  eye = nullptr;
  mapCamera = nullptr;
  ElementList = nullptr;
  delete mapList;
  mapList = nullptr;
  ElementPool::free();
  if (GameMap) {
    GameMap->destroy();
    delete GameMap;
    GameMap = nullptr;
  }
  if (land) {
    land->destroy();
    delete land;
    land = nullptr;
  }
  if (gamePalette) {
    gamePalette->destroy();
    delete gamePalette;
    gamePalette = nullptr;
  }
  events.scenario = nullptr;
  homeTeam = innerSphereTeam = nullptr;
  GlobalMoveMap = nullptr;
  events.drawTerrainGrid = 0;
}

// The window's text: each of the ten colors in its small font, then a line in each size.
void paintWindow(aObject* w) {
  w->drawFramed(0, -1);
  PANE* pane = w->port()->frame();
  static const char* const kColors[10] = {"black", "red",   "yellow", "green",       "blue",
                                          "grey",  "white", "dim",    "yellow drop", "blue drop"};
  int32_t y = 8;
  for (int32_t c = 0; c < 10; ++c) {
    char text[64];
    std::snprintf(text, sizeof text, "%s: The quick brown fox", kColors[c]);
    aFont* f = guiFonts.fonts[c][0];
    aFont::writeString(f, pane, 10, y, reinterpret_cast<uint8_t*>(text));
    if (f) y += f->height() + 2;
  }
  static const char* const kSizes[3] = {"Small", "Medium", "Large"};
  for (int32_t size = 0; size < 3; ++size) {
    char text[64];
    std::snprintf(text, sizeof text, "%s: MechCommander Gold", kSizes[size]);
    aFont* f = guiFonts.fonts[6][size];
    aFont::writeString(f, pane, 10, y, reinterpret_cast<uint8_t*>(text));
    if (f) y += f->height() + 2;
  }
}

// systemInit's parts the shell needs: the FastFiles, then the two heaps' sizes from system.cfg (start makes the heaps
// after it; the game's guiHeap is 4 MB, not the exe's default 1 MB).
void systemInit() {
  openFastFiles();
  readHeapSizes();
  readSoundSwitches();
}

int32_t userInit() {
  frameCount = 0;
  debugScreen = new DebugScreen;
  debugScreen->init(0, 0, application->width(), application->height(), nullptr);
  VFX_pane_wipe(debugScreen->port()->frame(), 0);
  if (!options.gif.empty()) {
    File file;  // through the game's File: loose, or in a FastFile
    if (file.open(options.gif.c_str(), READ, 50) != 0) return -1;
    const int32_t size = int32_t(file.fileSize());
    if (size <= 0) return -1;
    std::vector<uint8_t> gif(static_cast<size_t>(size));
    file.read(gif.data(), uint32_t(size));
    file.close();
    std::vector<uint8_t> work(0x502e);
    VFX_GIF_draw(debugScreen->port()->frame(), gif.data(), work.data(), uint32_t(size));
    uint8_t colors[0x300];
    VFX_GIF_palette(gif.data(), colors, uint32_t(size));
    application->activatePalette(colors, 0, 0x100);
  }
  if (!options.map.empty() && loadMap() != 0) return -1;
  events.screenWindow->addChild(debugScreen);
  if (options.window) {
    debugWindow = new aObject;
    debugWindow->init(120, 90, 400, 300, nullptr);
    debugWindow->setBackColor(0x16);
    debugWindow->setPaintRoutine(paintWindow);
    debugScreen->addChild(debugWindow);
    debugWindow->draw();
  }
  // userInit's SoundSystem (0x0075a5c4..): made once, from sound.snd.
  if (options.sound && !soundSystem) {
    globalSoundUninstalled = 0;  // the port's: a second start in one process (the tests) installs it again
    soundSystem = new SoundSystem;
    soundSystem->init("sound");
  }
  if (options.logEvents) eventLog = std::fopen(inWriteFolder("events.log").c_str(), "w");
  frameCallback = new aCallback;
  frameCallback->setExec(frameTick);
  application->addCallback(frameCallback);
  return 0;
}

void userDestroy() {
  application->removeCallback(frameCallback);
  freeCallback(frameCallback);
  frameCallback = nullptr;
  if (eventLog) std::fclose(eventLog);
  eventLog = nullptr;
  // The movies it started: one in a window (no one ends it), or the screen's still playing at the quit.
  if (options.movieInWindow && smackWindowPointer) {
    auto* movie = static_cast<aSmackerWindow*>(smackWindowPointer);
    movie->destroy();
    delete movie;
  }
  smackWindowPointer = nullptr;
  if (application->smackerWindow) endMovie(application->smackerWindow);
  if (debugWindow) {
    debugWindow->destroy();
    delete debugWindow;
    debugWindow = nullptr;
  }
  if (debugScreen) {
    debugScreen->destroy();
    delete debugScreen;
    debugScreen = nullptr;
  }
  unloadMap();
  // userDestroy's (0x0075a8d9..).
  delete soundSystem;
  soundSystem = nullptr;
  FastFileFini();
  numFastFiles = maxFastFiles = 0;  // the port's: a second start in one process (the tests) counts them again
}
}  // namespace

void readHeapSizes() {
  FitIniFile cfg;
  if (cfg.open("system.cfg", READ, 50) != 0) return;
  if (cfg.seekBlock("systemHeap") == 0) {
    cfg.readIdULong("systemHeapSize", systemHeapSize);
    cfg.readIdULong("guiHeapSize", guiHeapSize);
  }
  cfg.close();
}

void readSoundSwitches() {
  FitIniFile cfg;
  if (cfg.open("system.cfg", READ, 50) != 0) return;
  useSound = cfg.seekBlock("UseSound") == 0 ? 1 : 0;
  if (cfg.seekBlock("UseMusic") == 0) {
    useMusic = useSound != 0 ? 1 : 0;
  } else {
    useSound = 0;
    useMusic = 0;
  }
  cfg.close();
}

void openFastFiles() {
  std::vector<std::string> names;
  std::error_code ec;
  for (const auto& e : std::filesystem::directory_iterator(".", ec)) {
    const std::string n = e.path().filename().string();
    if (n.size() > 4 && crt_strnicmp(n.c_str() + n.size() - 4, ".fst", 4) == 0) names.push_back(n);
  }
  std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
    return crt_strnicmp(a.c_str(), b.c_str(), std::max(a.size(), b.size()) + 1) < 0;
  });
  maxFastFiles = int32_t(names.size());
  if (maxFastFiles == 0) return;
  fastFiles = static_cast<FastFile**>(std::calloc(size_t(maxFastFiles), sizeof(FastFile*)));
  for (const auto& n : names) FastFileInit(n.c_str());
}

void installDebugStart(const DebugStart& o) {
  options = o;
  gameHooks.systemInit = systemInit;
  gameHooks.userInit = userInit;
  gameHooks.userDestroy = userDestroy;
}

aObject* debugScreenWindow() { return debugScreen; }

Camera* debugMapCamera() { return mapCamera; }

int32_t debugMechPose(int32_t which, int32_t* gesture, int32_t* frame) {
  for (MapUnit* u : mapUnits) {
    auto* m = dynamic_cast<MechActor*>(u->appearance);
    if (m == nullptr || which-- != 0) continue;
    *gesture = m->gesture;
    *frame = m->frames[0];
    return 1;
  }
  return 0;
}
