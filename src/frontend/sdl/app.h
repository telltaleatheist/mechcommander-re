#pragma once
// The SDL3 front end's program: where the game's files and the player's files are, then the original's WinMain on
// the SDL display layer (docs/shell.md).
#include <string>

namespace sdlfe {

struct AppOptions {
  std::string gameDir;      // the game's install folder (MCX.EXE, the .fst files, data\); empty: the current folder
  std::string writeDir;     // the player's write folder (screenshots, the single-copy lock); empty: SDL's pref path
  bool original = false;    // the FIX (bug)s off, whatever the settings file says (fixes/fixes.h)
  std::string commandLine;  // the game's own command line (-mission N, + N, -network X, -load F)
  int frames = 0;           // quit by itself after this many frames (0: run until the window is closed)
  std::string showGif;      // the debug start: show this GIF (the game's name for it) with its colors
  int screenshotFrame = 0;  // the debug start: a screenshot at this frame
  bool logEvents = false;   // the debug start: the game's events into events.log (the write folder)
  bool showWindow = false;  // the debug start: a window with text in each of the game's fonts
  bool sound = false;       // the debug start: the game's sound (sound.snd)
  int sample = -1;          // the debug start, with sound: this sound effect at the first frame
  int music = -1;           // the debug start, with sound: this music tune, looped
  std::string playMovie;    // the debug start: this movie at the first frame (the game's name for it)
  bool movieInWindow = false;  // the debug start: the movie in a window over the screen, not alone
  std::string showMap;      // the debug start: this map with no units, scrolled with the cursor at the edges
  bool mapGrid = false;     // the debug start, with a map: the debug grid (drawTerrainGrid) over it
  bool mapUnits = false;    // the debug start, with a map: units of each appearance kind on it
  bool mapZoomedOut = false;  // the debug start, with a map: at half size (CameraScale 1)
};

// Runs the game; returns the exit code (WinMain's: 0, or -4 when it couldn't start), 1 when the folders are wrong.
int run_app(const AppOptions& options);

}  // namespace sdlfe
