#pragma once
// mission\mission.cpp.
#include <cstdint>

#include "gui/awindow.h"

class aOpeningSmackerWindow : public aSmackerWindow {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x0072c360 ?init@aOpeningSmackerWindow@@QAEJPAUtagRECT@@PAUtagPOINT@@@Z
  int32_t init(const GuiRect* r, const GuiPoint* at);
  // MCX.EXE 2.99.7.2601 @ 0x0072c390 ?display@aOpeningSmackerWindow@@UAEXXZ (aOpeningSmackerWindow::display).
  void display() override;
  // MCX.EXE 2.99.7.2601 @ 0x0072c420 ?endSmackerMovie@aOpeningSmackerWindow@@UAEXXZ
  void endSmackerMovie() override;
  // MCX.EXE 2.99.7.2601 @ 0x0072c460 ?escapeSmackerMovie@aOpeningSmackerWindow@@QAEXXZ
  void escapeSmackerMovie();

  int32_t slid = 0;  // +0x4c0
};
