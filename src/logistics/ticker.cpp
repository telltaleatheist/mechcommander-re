// The logistics screens' news ticker (the original's L:\mcx\logistics\ticker.cpp): docs/gui.md, "The ticker".
#include "logistics/ticker.h"

#include <cstring>

#include "Vfx/vfx.h"
#include "gui/afont.h"
#include "gui/asystem.h"
#include "gui/events.h"

Ticker* logisticsTicker = nullptr;

namespace {
// FIX (A): a port the logistics heap had no room for (no port, or no pane: lPort::init gave 3) is neither drawn
// from nor drawn into; the original works through the null port or pane, a crash. So is a port never given
// (setPort), which the original draws into the same way.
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

// No text, ports or place; a timer every 75 ms (id 4), which only puts the background back (handleEvent).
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

// An lObject drawing into the port given (none of its own), its strip at x, y and w wide (h isn't used again).
void Ticker::init(int32_t atX, int32_t atY, int32_t w, int32_t h, lPort* given) {
  lObject::init(atX, atY, w, h, nullptr, given);
  setPos(atX, atY);
  setMaxWidth(w);
}

// Its three ports deleted, the port it drew into let go of (not its own), then lObject's destroy.
void Ticker::destroy() {
  lportValue = nullptr;
  if (backPane) {
    delete backPane;  // inline: lPort's destroy, aPort's destructor, lPort::operator delete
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

// Every event, with text: the background put back under the strip (in the port and in the strip). Then text that
// fits is drawn at the strip's place, whatever the event. Text wider than the strip moves on only at a timer event
// of id 7 (not its own timer's 4; docs/gui.md, "The ticker"): the text port from the scroll on copied into the
// strip, its start again after its end where the end comes before the strip's, the strip drawn into the port, and
// the scroll on 2 pixels, or round to the start once past the end.
void Ticker::handleEvent(aEvent* event) {
  const int32_t w = textWidth;
  if (w == 0) return;
  if (backPane && lportValue) {
    copyPort(backPane, lportValue, stripX, stripY);
    copyPort(backPane, stripPort, 0, 0);  // FIX (A): a strip the heap had no room for, as paneOf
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

// New text (the same text again does nothing): kept (254 characters at most) and measured in its font, then drawn
// in medWhiteFont into a new text port, wiped to 0xff (see-through), as wide as it is. Text wider than the strip
// starts half the strip in, and its port is that much wider (a gap before it comes round again). No text: the
// background put back at the strip's place, and nothing shown.
// Quirks (kept): what is drawn is the string given (all of it), what is measured the 254 kept; it is measured in
// the ticker's font but drawn in medWhiteFont, its port as high as medWhiteFont (the game sets medWhiteFont).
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
  // FIX (A): with no font set the original measures through null (a crash); no width here.
  const int32_t w = font ? font->width(reinterpret_cast<const uint8_t*>(text)) : 0;
  textWidth = w;
  delete textPort;  // inline, as destroy
  lPort* port = new lPort;
  textPort = port;
  int32_t at = 0;
  if (w > maxWidth) {
    at = maxWidth / 2;
    textWidth = int32_t(uint32_t(at) + uint32_t(w));
  }
  if (port) {  // FIX (A): the heap full, the original initializes no port (a crash); then nothing drawn
    port->init(textWidth, guiFonts.medWhiteFont->height(), -1);
    if (PANE* pane = port->frame()) {  // FIX (A): no room for its pane or pixels, as paneOf
      VFX_pane_wipe(pane, 0xff);
      // writeString leaves the text as it was without a width limit.
      aFont::writeString(guiFonts.medWhiteFont, pane, at, 0, reinterpret_cast<uint8_t*>(const_cast<char*>(string)),
                         -1);
    }
  }
  scroll = 0;
}

// The strip made again, w wide and as high as medWhiteFont.
void Ticker::setMaxWidth(int32_t w) {
  maxWidth = w;
  delete stripPort;  // inline, as destroy
  lPort* port = new lPort;
  stripPort = port;
  if (port) port->init(w, guiFonts.medWhiteFont->height(), -1);  // FIX (A): the heap full, as setString
}

// A copy of the port given (the size of all of it) kept as the background under the strip.
void Ticker::setBackPane(lPort* port) {
  delete backPane;  // inline, as destroy
  lPort* copy = new lPort;
  backPane = copy;
  if (!copy) return;  // FIX (A): the heap full, as setString
  copy->init(port->width(), port->height(), -1);
  copyPort(port, copy, 0, 0);
}
