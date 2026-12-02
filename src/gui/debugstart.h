#pragma once
// The port's own start (not the original's), until the game's systemInit, userInit and userDestroy are ported (step
// 6 and step 5): it opens the FastFiles as systemInit does, can show one of the game's GIF pictures with its colors, take
// a screenshot and quit after so many frames. docs/shell.md, "The debug start".
#include <cstdint>
#include <string>

struct DebugStart {
  std::string gif;             // a GIF to show, by the game's name for it (data\\palette\\palettex.gif), "" none
  int32_t frames = 0;          // quit after this many frames, 0 never
  int32_t screenshotFrame = 0; // take a screenshot (scrn0001.tga in the write folder) at this frame, 0 none
};

// Sets gameHooks to the debug start's systemInit, userInit and userDestroy.
void installDebugStart(const DebugStart& options);

// systemInit's FastFile part (0x007590d0): every *.fst in the current folder, counted, then each opened. FIX (A):
// _findfirst's order on Windows is by name, ignoring case; the port sorts the names so.
void openFastFiles();
