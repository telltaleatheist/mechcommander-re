#include "gui/debugstart.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "Lib/File.h"
#include "Lib/ffile.h"
#include "crt/strnicmp.h"
#include "Lib/writefolder.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/mouse.h"

namespace {
DebugStart options;
int32_t frame = 0;
aCallback* frameCallback = nullptr;
char screenTag;  // the stand-in screen object's address
std::FILE* eventLog = nullptr;

aObject* screen() { return reinterpret_cast<aObject*>(&screenTag); }

void frameTick() {
  ++frame;
  // start leaves the cursor hidden (showCursor(0)); the game's first screen shows it, as this does.
  if (frame == 1) application->showCursor(-1);
  if (options.screenshotFrame != 0 && frame == options.screenshotFrame) shell.takeScreenShot = 1;
  if (options.frames != 0 && frame >= options.frames) display.postQuit();
  if (options.eachFrame) options.eachFrame(frame);
}

// The stand-in screen's calls (ObjectCalls): it is the only object, under every point, its own and only modal.
void logEvent(aObject*, aEvent* e) {
  if (!eventLog) return;
  std::fprintf(eventLog, "%d type %d key %d x %d y %d left %d right %d alt %d ctrl %d shift %d scan %d wParam %u\n",
               frame, e->type, e->key, e->x, e->y, e->left, e->right, e->alt, e->ctrl, e->shift, e->scanCode,
               e->wParam);
  std::fflush(eventLog);
}

void installScreen() {
  events.screenWindow = screen();
  objectCalls.findObject = [](aObject*, int32_t, int32_t) { return screen(); };
  objectCalls.handleEvent = logEvent;
  objectCalls.enter = [](aObject*) {};
  objectCalls.leave = [](aObject*) {};
  objectCalls.parent = [](aObject*) { return static_cast<aObject*>(nullptr); };
  objectCalls.readable = [](aObject* o) { return o == screen(); };
}

void systemInit() { openFastFiles(); }

int32_t userInit() {
  frame = 0;
  if (!options.gif.empty()) {
    File file;  // through the game's File: loose, or in a FastFile
    if (file.open(options.gif.c_str(), READ, 50) != 0) return -1;
    const int32_t size = int32_t(file.fileSize());
    if (size <= 0) return -1;
    std::vector<uint8_t> gif(static_cast<size_t>(size));
    file.read(gif.data(), uint32_t(size));
    file.close();
    std::vector<uint8_t> work(0x502e);
    aLockScreen();
    VFX_pane_wipe(screenFrame(), 0);
    VFX_GIF_draw(screenFrame(), gif.data(), work.data(), uint32_t(size));
    aUnlockScreen();
    uint8_t colors[0x300];
    VFX_GIF_palette(gif.data(), colors, uint32_t(size));
    application->activatePalette(colors, 0, 0x100);
  }
  installScreen();
  // The game draws its whole screen each frame, over the cursor of the last; the picture here stays, so the cursor's
  // trail is taken away instead, with the original's EraseMouseInBuffer (which the game itself never calls).
  gameHooks.drawScreen = EraseMouseInBuffer;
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
  events.screenWindow = nullptr;
  objectCalls = ObjectCalls{};
  gameHooks.drawScreen = nullptr;
  FastFileFini();
  numFastFiles = maxFastFiles = 0;  // the port's: a second start in one process (the tests) counts them again
}
}  // namespace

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

aObject* debugScreenWindow() { return screen(); }
