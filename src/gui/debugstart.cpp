#include "gui/debugstart.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "Lib/File.h"
#include "Lib/ffile.h"
#include "crt/strnicmp.h"
#include "gui/asystem.h"

namespace {
DebugStart options;
int32_t frame = 0;
// The frame callback's slot (aCallback comes with MC1-40): any address the shell can hold.
char frameCallbackTag;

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
  gameHooks.runCallback = [](aCallback*) {
    ++frame;
    if (options.screenshotFrame != 0 && frame == options.screenshotFrame) shell.takeScreenShot = 1;
    if (options.frames != 0 && frame >= options.frames) display.postQuit();
  };
  application->addCallback(reinterpret_cast<aCallback*>(&frameCallbackTag));
  return 0;
}

void userDestroy() {
  application->removeCallback(reinterpret_cast<aCallback*>(&frameCallbackTag));
  gameHooks.runCallback = nullptr;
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
