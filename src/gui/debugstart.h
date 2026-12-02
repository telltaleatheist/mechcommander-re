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
};

// The debug start's screen while it runs (screenWindow's one child, the whole screen): every event that reaches an
// object under it reaches it. The events it got, as events.log has them.
aObject* debugScreenWindow();

// Sets gameHooks to the debug start's systemInit, userInit and userDestroy.
void installDebugStart(const DebugStart& options);

// systemInit's FastFile part (0x007590d0): every *.fst in the current folder, counted, then each opened. FIX (A):
// _findfirst's order on Windows is by name, ignoring case; the port sorts the names so.
void openFastFiles();

// systemInit's heap sizes (0x00759185..0x007591e7): system.cfg's [systemHeap] systemHeapSize and guiHeapSize, when
// there (the original reports each one missing through its error log and keeps the default).
void readHeapSizes();
