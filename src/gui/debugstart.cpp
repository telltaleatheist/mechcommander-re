#include "gui/debugstart.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "GameOS/soundrenderer.h"
#include "Lib/File.h"
#include "Lib/Inifile.h"
#include "Lib/ffile.h"
#include "crt/strnicmp.h"
#include "Lib/writefolder.h"
#include "Sound/soundsys.h"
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

void frameTick() {
  ++frameCount;
  // start leaves the cursor hidden (showCursor(0)); the game's first screen shows it, as this does.
  if (frameCount == 1) application->showCursor(-1);
  if (options.screenshotFrame != 0 && frameCount == options.screenshotFrame) shell.takeScreenShot = 1;
  if (options.frames != 0 && frameCount >= options.frames) display.postQuit();
  if (options.eachFrame) options.eachFrame(frameCount);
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
