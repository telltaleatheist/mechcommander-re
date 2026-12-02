#include "gui/debugstart.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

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

namespace {
DebugStart options;
int32_t frameCount = 0;
aCallback* frameCallback = nullptr;
std::FILE* eventLog = nullptr;
Camera* mapCamera = nullptr;  // the map view's (options.map), below
void mapFrame();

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
TeamStandIn mapTeams[2];
GlobalMapStandIn mapDoors;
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
  mapTeams[0].id = 0;
  mapTeams[1].id = -1;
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
  return 0;
}

// A frame of the map: scrolled when the cursor is at an edge, updated, and the terrain drawn into the screen.
void mapFrame() {
  const int32_t x = mouse.AG_mouseX, y = mouse.AG_mouseY;
  const int32_t right = application->width() - 1, bottom = application->height() - 1;
  const int32_t dx = x <= SCROLL_EDGE ? -SCROLL_STEP : x >= right - SCROLL_EDGE ? SCROLL_STEP : 0;
  const int32_t dy = y <= SCROLL_EDGE ? -SCROLL_STEP : y >= bottom - SCROLL_EDGE ? SCROLL_STEP : 0;
  if (dx != 0 || dy != 0) mapCamera->scrollCamera(dx, dy);
  events.turn = frameCount + 1;
  mapCamera->update();
  PANE* saved = globalPane;
  globalPane = debugScreen->port()->frame();
  ElementPool::reset();
  ElementList->reset();
  land->render(mapCamera->hazeLevel, 1, mapCamera);
  if (events.drawTerrainGrid != 0) land->drawLines();
  ElementList->sort();
  ElementList->draw();
  globalPane = saved;
}

void unloadMap() {
  if (options.map.empty()) return;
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
