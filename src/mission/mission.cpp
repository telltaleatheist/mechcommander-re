// mission\mission.cpp (L:\mcx\mission\mission.cpp): the opening movie's window.
#include "mission/mission.h"

#include "Smacker/smacker.h"
#include "Vfx/vfx.h"
#include "gui/asystem.h"

int32_t aOpeningSmackerWindow::init(const GuiRect* r, const GuiPoint* at) {
  slid = 0;
  application->openingMovie = this;
  return aSmackerWindow::init(r, at);
}

// Playing, the movie's frame; over, its last frame copied 20 pixels further down each time, and once below its
// window's bottom the window destroyed and deleted.
void aOpeningSmackerWindow::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  if (slid < 1) {
    aSmackerWindow::display();
  } else {
    VFX_pane_copy(moviePane, 0, 0, frame(), 0, slid, -1);
    slid += 0x14;
  }
  if (height() + 0x14 <= slid) {
    destroy();
    delete this;
  }
}

void aOpeningSmackerWindow::endSmackerMovie() {
  SmackClose(smack);
  smack = nullptr;
  ++slid;
  application->openingMovie = nullptr;
}

// Escape: slid off at once, ended, and the shell's movie (+0xaec) destroyed and deleted.
void aOpeningSmackerWindow::escapeSmackerMovie() {
  slid += height();
  endSmackerMovie();
  application->smackerWindow->destroy();
  if (application->smackerWindow) delete application->smackerWindow;
  application->smackerWindow = nullptr;
}
