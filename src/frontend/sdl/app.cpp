#include "frontend/sdl/app.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <vector>

#include "Lib/win32file.h"
#include "Lib/writefolder.h"
#include "build_info.h"
#include "frontend/sdl/audio_sdl.h"
#include "frontend/sdl/display_sdl.h"
#include "gui/asystem.h"
#include "fixes/fixes.h"
#include "gui/debugstart.h"
#include "main.h"

namespace sdlfe {

int run_app(const AppOptions& options) {
  // The game runs in its own folder (its paths are relative, as when Windows started it there). FIX (A).
  std::error_code ec;
  const std::filesystem::path before = std::filesystem::current_path(ec);
  if (!options.gameDir.empty()) {
    std::filesystem::current_path(options.gameDir, ec);
    if (ec) {
      SDL_Log("mcg: no game folder %s", options.gameDir.c_str());
      return 1;
    }
  }
  // The player's write folder: given, or SDL's folder for this program's own files.
  std::string writeDir = options.writeDir;
  if (writeDir.empty()) {
    if (char* pref = SDL_GetPrefPath(nullptr, mcg::program_name())) {
      writeDir = pref;
      SDL_free(pref);
    }
  }
  if (!writeDir.empty()) std::filesystem::create_directories(writeDir, ec);
  setWriteFolder(writeDir);
  // The rebuild's settings (mcg.cfg in the write folder), then the command line over them.
  if (!writeDir.empty() && !mcfix::readSettings((std::filesystem::path(writeDir) / "mcg.cfg").string()))
    SDL_Log("mcg: mcg.cfg in the write folder couldn't be read");
  if (options.original) mcfix::options().bugFixes = false;
  if (!loadStringResources(win32::diskPath("MCX.EXE").c_str()))
    SDL_Log("mcg: no MCX.EXE in the game folder: the game's own text is missing");
  useSdlDisplay();
  useSdlAudio();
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
  installDebugStart(debug);
  std::vector<char> line(options.commandLine.begin(), options.commandLine.end());
  line.push_back('\0');
  const int code = WinMain(line.data());
  display = headlessDisplay();
  gameHooks = GameHooks{};
  setWriteFolder("");
  if (!options.gameDir.empty()) std::filesystem::current_path(before, ec);
  SDL_Quit();
  return code;
}

}  // namespace sdlfe
