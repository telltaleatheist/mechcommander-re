#pragma once
// mission\mission.cpp: so far its opening movie's window (docs/movies.md).
#include <cstdint>

#include "gui/awindow.h"

// A movie window that slides down off the screen once over, 20 pixels a frame (0x4c4 bytes). Nothing in the exe
// makes one (no constructor, no caller): every function never called; preserved.
class aOpeningSmackerWindow : public aSmackerWindow {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0072c360 ?init@aOpeningSmackerWindow@@QAEJPAUtagRECT@@PAUtagPOINT@@@Z
  // (aOpeningSmackerWindow::init). Never called; preserved.
  int32_t init(const GuiRect* r, const GuiPoint* at);
  // MCX.EXE 2.99.7.2601 @ 0x0072c390 ?display@aOpeningSmackerWindow@@UAEXXZ (aOpeningSmackerWindow::display).
  // Never called; preserved.
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x0072c420 ?endSmackerMovie@aOpeningSmackerWindow@@UAEXXZ
  // (aOpeningSmackerWindow::endSmackerMovie). Never called; preserved.
  void endSmackerMovie() override;
  // MCX.EXE 2.99.7.2601 @ 0x0072c460 ?escapeSmackerMovie@aOpeningSmackerWindow@@QAEXXZ
  // (aOpeningSmackerWindow::escapeSmackerMovie). Never called; preserved.
  void escapeSmackerMovie();

  int32_t slid = 0;  // +0x4c0 0 playing; then how far it has slid down (1 more when the movie ended)
};
