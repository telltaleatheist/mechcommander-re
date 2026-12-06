#include "logistics/ticker.h"

#include <cstring>

#include "Vfx/vfx.h"
#include "gui/afont.h"
#include "gui/asystem.h"
#include "gui/events.h"

Ticker* logisticsTicker = nullptr;

namespace {
// FIX (A): docs/fixes.md (Ticker).
PANE* paneOf(lPort* p) { return p ? p->frame() : nullptr; }

void copyPort(lPort* from, lPort* to, int32_t x, int32_t y) {
  PANE* target = paneOf(to);
  if (paneOf(from) && target) from->copyTo(target, x, y, -1);
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x007006c0 ??1Ticker@@UAE@XZ (Ticker::~Ticker)
Ticker::~Ticker() {
  Ticker::destroy();
  logisticsTicker = nullptr;
}

void Ticker::init() {
  text[0] = 0;
  backPane = nullptr;
  textPort = nullptr;
  stripPort = nullptr;
  scroll = 0;
  stripX = 0;
  stripY = 0;
  textWidth = 0;
  application->AddTimer(this, 4, 0x4b, 0, 0, 0);
}

void Ticker::init(int32_t atX, int32_t atY, int32_t w, int32_t h, lPort* given) {
  lObject::init(atX, atY, w, h, nullptr, given);
  setPos(atX, atY);
  setMaxWidth(w);
}

void Ticker::destroy() {
  lportValue = nullptr;
  if (backPane) {
    delete backPane;
    backPane = nullptr;
  }
  if (textPort) {
    delete textPort;
    textPort = nullptr;
  }
  if (stripPort) {
    delete stripPort;
    stripPort = nullptr;
  }
  scroll = 0;
  textWidth = 0;
  lObject::destroy();
}

void Ticker::handleEvent(aEvent* event) {
  const int32_t w = textWidth;
  if (w == 0) return;
  if (backPane && lportValue) {
    copyPort(backPane, lportValue, stripX, stripY);
    copyPort(backPane, stripPort, 0, 0);  // FIX (A): docs/fixes.md (Ticker::handleEvent).
  }
  if (w <= maxWidth) {
    copyPort(textPort, lportValue, stripX, stripY);
    return;
  }
  if (event->type != EVENT_TIMER || event->wParam != 7) return;
  lPort* strip = stripPort;
  const int32_t s = scroll;
  if (PANE* target = paneOf(strip); target && paneOf(textPort))
    VFX_pane_copy(textPort->frame(), s, 0, target, 0, 0, NO_COLOR);
  if (int32_t(uint32_t(s) + uint32_t(maxWidth)) > textWidth)
    copyPort(textPort, strip, int32_t(uint32_t(textWidth) - uint32_t(s)), 0);
  copyPort(strip, lportValue, stripX, stripY);
  if (s > textWidth)
    scroll = int32_t(uint32_t(s) - uint32_t(textWidth));
  else
    scroll = int32_t(uint32_t(s) + 2);
}

void Ticker::setString(const char* string) {
  if (!string || *string == 0) {
    if (backPane && lportValue) copyPort(backPane, lportValue, stripX, stripY);
    text[0] = 0;
    textWidth = 0;
    scroll = 0;
    return;
  }
  if (std::strcmp(text, string) == 0) return;
  std::strncpy(text, string, 0xfe);
  // FIX (A): docs/fixes.md (Ticker::setString).
  const int32_t w = font ? font->width(reinterpret_cast<const uint8_t*>(text)) : 0;
  textWidth = w;
  delete textPort;
  lPort* port = new lPort;
  textPort = port;
  int32_t at = 0;
  if (w > maxWidth) {
    at = maxWidth / 2;
    textWidth = int32_t(uint32_t(at) + uint32_t(w));
  }
  if (port) {  // FIX (A): docs/fixes.md (Ticker::setString).
    port->init(textWidth, guiFonts.medWhiteFont->height(), -1);
    if (PANE* pane = port->frame()) {  // FIX (A): docs/fixes.md (Ticker::setString).
      VFX_pane_wipe(pane, 0xff);
      aFont::writeString(guiFonts.medWhiteFont, pane, at, 0, reinterpret_cast<uint8_t*>(const_cast<char*>(string)),
                         -1);
    }
  }
  scroll = 0;
}

void Ticker::setMaxWidth(int32_t w) {
  maxWidth = w;
  delete stripPort;
  lPort* port = new lPort;
  stripPort = port;
  if (port) port->init(w, guiFonts.medWhiteFont->height(), -1);  // FIX (A): docs/fixes.md (Ticker::setMaxWidth).
}

void Ticker::setBackPane(lPort* port) {
  delete backPane;
  lPort* copy = new lPort;
  backPane = copy;
  if (!copy) return;  // FIX (A): docs/fixes.md (Ticker::setBackPane).
  copy->init(port->width(), port->height(), -1);
  copyPort(port, copy, 0, 0);
}
