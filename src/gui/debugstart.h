#pragma once
// The port's own start (not the original's), until the game's systemInit, userInit and userDestroy are ported (step
// 6 and step 5): it opens the FastFiles as systemInit does, can show one of the game's GIF pictures with its colors, take
// a screenshot, log the events the game's objects would get, and quit after so many frames. docs/shell.md, "The
// debug start".
#include <cstdint>
#include <string>

class aObject;

struct DebugStart {
  std::string gif;             // a GIF to show, by the game's name for it (data\\palette\\palettex.gif), "" none
  int32_t frames = 0;          // quit after this many frames, 0 never
  int32_t screenshotFrame = 0; // take a screenshot (scrn0001.tga in the write folder) at this frame, 0 none
  bool logEvents = false;      // each event the game's objects would get, a line in events.log (the write folder)
  bool window = false;         // a framed window over the picture, with text in each of the game's fonts
  void (*eachFrame)(int32_t frame) = nullptr;  // called each frame before the game's input is read (the tests')
  // The sound (userInit's SoundSystem, from sound.snd), updated each frame; with it, at the first frame, a sound bite
  // (SOUND.PAK's packet, at the eye) and a tune (sound.snd's DMSn, looped), -1 none.
  bool sound = false;
  int32_t sample = -1;
  int32_t music = -1;
  // A movie at the first frame (the game's name for it: data\\movies\\opvid1.smk) through
  // aSystem::startSmackerMovie: as Mission::run plays the opening, the screen showing it alone (the frames don't
  // count while it plays); or in a window over the picture (startSmackerMovie's last argument 0).
  std::string movie;
  bool movieInWindow = false;
  // A map shown with no units (the game's name for it: m0101, data\\terrain\\m0101.fit and .dat): the game's palette,
  // the map and its scenario map loaded, a camera at its middle looking down at 30 degrees, each frame the terrain's
  // part of Camera::render. The cursor at an edge of the screen scrolls the view (scrollCamera), as in the game;
  // with mapGrid, the debug grid too (drawTerrainGrid). Everything shown and seen (GodMode). docs/camera.md.
  std::string map;
  bool mapGrid = false;
  bool mapZoomedOut = false;  // CameraScale 1: the map at half size
  // With a map, units on it (MC1-48, MC1-52): two of each appearance kind (effects, trees, vehicles, missiles,
  // buildings, elementals, gates and turrets, mechs) around its middle, drawn through Camera::render, each turning and stepping through
  // its states every 3 seconds. docs/appearance.md, "The debug start".
  bool units = false;
};

// The debug start's screen while it runs (screenWindow's one child, the whole screen): every event that reaches an
// object under it reaches it. The events it got, as events.log has them.
aObject* debugScreenWindow();

// The map view's camera, while a map is shown (nullptr otherwise): the tests look at where it is.
class Camera;
Camera* debugMapCamera();

// With units on the map, the mech numbered which (0 or 1)'s gesture and its legs' frame, 1; 0 when there is none.
int32_t debugMechPose(int32_t which, int32_t* gesture, int32_t* frame);

// Sets gameHooks to the debug start's systemInit, userInit and userDestroy.
void installDebugStart(const DebugStart& options);

// systemInit's FastFile part (0x007590d0): every *.fst in the current folder, counted, then each opened. FIX (A):
// _findfirst's order on Windows is by name, ignoring case; the port sorts the names so.
void openFastFiles();

// systemInit's sound switches (0x0075918d..0x0075924e): useSound when system.cfg has [UseSound], useMusic when it
// has [UseMusic] too. Quirk (kept): without [UseMusic] there is no sound either.
void readSoundSwitches();

// systemInit's heap sizes (0x00759185..0x007591e7): system.cfg's [systemHeap] systemHeapSize and guiHeapSize, when
// there (the original reports each one missing through its error log and keeps the default).
void readHeapSizes();
