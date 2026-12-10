#include "frontend/sdl/app.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <vector>

#include "HonorB.h"
#include "Lib/win32file.h"
#include "Lib/writefolder.h"
#include "build_info.h"
#include "frontend/sdl/audio_sdl.h"
#include "frontend/sdl/display_sdl.h"
#include "gui/asystem.h"
#include "fixes/fixes.h"
#include "gui/debugstart.h"
#include "gui/display.h"
#include "gui/events.h"
#include "main.h"

namespace sdlfe {

namespace {
// FIX (A): docs/fixes.md (AppOptions::frames): the real start's end after --frames frames, for the tests.
int32_t framesToRun = 0;
int32_t framesRun = 0;
aCallback* frameLimit = nullptr;

void countFrame() {
  if (++framesRun >= framesToRun) ::display.postQuit();
}

int32_t userInitLimited() {
  const int32_t result = userInit();
  if (result == 0 && framesToRun > 0) {
    framesRun = 0;
    frameLimit = new aCallback;
    frameLimit->setExec(countFrame);
    application->addCallback(frameLimit);
  }
  return result;
}

void userDestroyLimited() {
  if (frameLimit != nullptr) {
    application->removeCallback(frameLimit);
    freeCallback(frameLimit);
    frameLimit = nullptr;
  }
  userDestroy();
}

// FIX (A): docs/fixes.md (CrashHooks): the report's machine details from SDL.
std::string executablePath;
const char* sdlExePath() { return executablePath.c_str(); }
const char* sdlOperatingSystem() { return SDL_GetPlatform(); }
void sdlMemoryStatus(CrashMemory* memory) {
  const uint64_t bytes = uint64_t(SDL_GetSystemRAM()) * 0x100000;
  memory->totalPhys = uint32_t(bytes > 0x7fffffff ? 0x7fffffff : bytes);
}
}  // namespace

int run_app(const AppOptions& options) {
  // FIX (A): docs/fixes.md (the game's folder, --game).
  std::error_code ec;
  const std::filesystem::path before = std::filesystem::current_path(ec);
  if (!options.gameDir.empty()) {
    std::filesystem::current_path(options.gameDir, ec);
    if (ec) {
      SDL_Log("mcg: no game folder %s", options.gameDir.c_str());
      return 1;
    }
  }
  std::string writeDir = options.writeDir;
  if (writeDir.empty()) {
    if (char* pref = SDL_GetPrefPath(nullptr, mcg::program_name())) {
      writeDir = pref;
      SDL_free(pref);
    }
  }
  if (!writeDir.empty()) std::filesystem::create_directories(writeDir, ec);
  setWriteFolder(writeDir);
  if (!writeDir.empty() && !mcfix::readSettings((std::filesystem::path(writeDir) / "mcg.cfg").string()))
    SDL_Log("mcg: mcg.cfg in the write folder couldn't be read");
  if (options.original) mcfix::options().bugFixes = false;
  if (!loadStringResources(win32::diskPath("MCX.EXE").c_str()))
    SDL_Log("mcg: no MCX.EXE in the game folder: the game's own text is missing");
  useSdlDisplay();
  useSdlAudio();
  const CrashHooks savedCrashHooks = crashHooks;
  if (const char* base = SDL_GetBasePath()) executablePath = std::string(base) + mcg::program_name();
  crashHooks.exePath = sdlExePath;
  crashHooks.operatingSystem = sdlOperatingSystem;
  crashHooks.memoryStatus = sdlMemoryStatus;
  DebugStart debug;
  debug.gif = options.showGif;
  debug.frames = options.frames;
  debug.screenshotFrame = options.screenshotFrame;
  debug.logEvents = options.logEvents;
  debug.window = options.showWindow;
  debug.sound = options.sound;
  debug.sample = options.sample;
  debug.music = options.music;
  debug.movie = options.playMovie;
  debug.movieInWindow = options.movieInWindow;
  debug.map = options.showMap;
  debug.mapGrid = options.mapGrid;
  debug.mapZoomedOut = options.mapZoomedOut;
  debug.units = options.mapUnits;
  const bool debugStart = !options.showGif.empty() || options.screenshotFrame != 0 || options.logEvents ||
                          options.showWindow || options.sound || options.sample >= 0 || options.music >= 0 ||
                          !options.playMovie.empty() || options.movieInWindow || !options.showMap.empty() ||
                          options.mapGrid || options.mapUnits || options.mapZoomedOut;
  if (debugStart) {
    installDebugStart(debug);
  } else {
    // FIX (A): docs/fixes.md (installHonorB).
    installHonorB();
    framesToRun = options.frames;
    if (framesToRun > 0) {
      gameHooks.userInit = userInitLimited;
      gameHooks.userDestroy = userDestroyLimited;
    }
  }
  std::vector<char> line(options.commandLine.begin(), options.commandLine.end());
  line.push_back('\0');
  const int code = WinMain(line.data());
  display = headlessDisplay();
  gameHooks = GameHooks{};
  crashHooks = savedCrashHooks;
  setWriteFolder("");
  if (!options.gameDir.empty()) std::filesystem::current_path(before, ec);
  SDL_Quit();
  return code;
}

}
