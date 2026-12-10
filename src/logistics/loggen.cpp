#include "logistics/loggen.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Sound/soundsys.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "fixes/fixes.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "logistics/lport.h"

int32_t logPlaySample(uint32_t bite) { return soundSystem->playDigitalSample(bite, 1, nullptr, 0, 0); }
int32_t logUpdateDisplay() { return UpdateDisplay(0, 0, 0, 0, 0); }

LogGenHooks logGenHooks;
GameListHooks gameListHooks;
const char* EmptyFile = "";
uint32_t deletedSessions[64][4] = {};
int32_t nextDeletedSession = 0;

namespace {
aFont* fontAt(int32_t i) { return (&guiFonts.fonts[0][0])[i]; }

int32_t lineColor(uint8_t c) {
  switch (c) {
    case 0x0b: return 3;
    case 0x0c: return 4;
    case 0x10: return 0;
    case 0x19: return 5;
    case 0x1f: return 6;
    case 0xef: return 1;
    case 0xf2: return 2;
    default: return 7;
  }
}

void freeLPort(lPort*& slot) {
  if (lPort* p = slot) {
    p->destroy();
    delete p;
    slot = nullptr;
  }
}

// The picture's port made from a file (lButton::setUpPicture and the others): the old one freed, a new one read; a
// failure frees the new one again and leaves the slot empty.
int32_t loadPicture(lPort*& slot, const char* fileName) {
  freeLPort(slot);
  lPort* port = new lPort;
  slot = port;
  const int32_t error = port ? port->init(fileName) : 3;
  if (error != 0 && port) {
    port->lPort::destroy();
    delete port;
    slot = nullptr;
  }
  return error;
}
}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x006e4b30 lCallback::operator_new
void* lCallback::operator new(size_t size) noexcept { return heapObjectNew(logisticsHeap, size, 0x10); }
// MCX.EXE 2.99.7.2601 @ 0x006e4b50 lCallback::operator_delete
void lCallback::operator delete(void* block) { heapObjectDelete(logisticsHeap, block); }

// ---------------------------------------------------------------- lButton
// MCX.EXE 2.99.7.2601 @ 0x006e4420 lButton::init
int32_t lButton::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  const int32_t error = lObject::init(atX, atY, w, h, name, nullptr);
  if (error != 0) return error;
  callbackValue = new lCallback;
  upPicture = nullptr;
  downPicture = nullptr;
  grayPicture = nullptr;
  overPicture = nullptr;
  disabled = 0;
  over = 0;
  pressed = 0;
  backColorValue = 0;
  clickSound = 0xf;
  enterSound = 0xffffffff;
  VFX_pane_wipe(lportValue->frame(), 0);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006e44e0 lButton::destroy
void lButton::destroy() {
  freeLPort(upPicture);
  freeLPort(downPicture);
  freeLPort(grayPicture);
  freeLPort(overPicture);
  if (lCallback* c = callbackValue) {
    c->destroy();
    c->~lCallback();
    lCallback::operator delete(c);
    callbackValue = nullptr;
  }
  lObject::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006e4600 lButton::setUpPicture
int32_t lButton::setUpPicture(const char* fileName) {
  const int32_t error = loadPicture(upPicture, fileName);
  if (error != 0) return error;
  backColorValue = 0xff;
  resize(upPicture->width(), upPicture->height());
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006e46f0 lButton::setOverPicture
int32_t lButton::setOverPicture(const char* fileName) { return loadPicture(overPicture, fileName); }
// MCX.EXE 2.99.7.2601 @ 0x006e47b0 lButton::setGrayPicture
int32_t lButton::setGrayPicture(const char* fileName) { return loadPicture(grayPicture, fileName); }
// MCX.EXE 2.99.7.2601 @ 0x006e4870 lButton::setDownPicture
int32_t lButton::setDownPicture(const char* fileName) { return loadPicture(downPicture, fileName); }

// MCX.EXE 2.99.7.2601 @ 0x006e4930 lButton::handleEvent
void lButton::handleEvent(aEvent* event) {
  if (event->type == 1) {
    if (disabled == 0) {
      pressed = -1;
      logGenHooks.playSample(clickSound);
      draw();
      logGenHooks.updateDisplay();
      callbackValue->exec();
    } else {
      logGenHooks.playSample(0x33);
    }
  }
  if (disabled == 0 && eventRoutine != nullptr) eventRoutine(this, event);
}

// MCX.EXE 2.99.7.2601 @ 0x006e49d0 lButton::draw
void lButton::draw() {
  lPort* picture;
  if (disabled == 0) {
    if (pressed == 0 && (application->grabbedObject() != this || application->currentObject() != this)) {
      picture = over == 0 ? upPicture : overPicture;
    } else {
      picture = downPicture;
      pressed = 0;
    }
  } else {
    picture = grayPicture;
  }
  if (picture != nullptr) {
    picture->copyTo(lportValue->frame(), 0, 0, 0);
  } else {
    VFX_pane_wipe(lportValue->frame(), backColorValue);
  }
  lObject::draw();
}

// MCX.EXE 2.99.7.2601 @ 0x006e4af0 lButton::enter
void lButton::enter() {
  if (disabled == 0) {
    over = -1;
    logGenHooks.playSample(enterSound);
    draw();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006e0690 lButton::leave
void lButton::leave() {
  if (over != 0) {
    over = 0;
    draw();
  }
}

// ---------------------------------------------------------------- lTextObject
// MCX.EXE 2.99.7.2601 @ 0x006e1400 lTextObject::destroy
void lTextObject::destroy() {
  lObject::destroy();
  bufferSize = 0;
  logisticsHeap->free(buffer);
  buffer = nullptr;
  logisticsHeap->free(original);
  original = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x006e1460 lTextObject::draw
void lTextObject::draw() {
  aPort* p = lportValue;
  VFX_pane_wipe(p->frame(), backColorValue);
  blink = -1;
  aFont::writeString(font, p->frame(), 1, 1, reinterpret_cast<uint8_t*>(buffer), -1);
}

// MCX.EXE 2.99.7.2601 @ 0x006e14b0 lTextObject::display
void lTextObject::display() {
  if (cursor >= 0 && cursor < bufferSize) {
    VFX_line_draw(lportValue->frame(), cursorX, 0, cursorX, height(), 0, blink != 0 ? 0x10 : 0x1f);
  }
  lObject::display();
}

// MCX.EXE 2.99.7.2601 @ 0x006e1520 lTextObject::setCursorPos
void lTextObject::setCursorPos(int32_t position) {
  cursor = position;
  const char saved = buffer[position];
  buffer[position] = '\0';
  const int32_t w = font->width(reinterpret_cast<uint8_t*>(buffer));
  buffer[position] = saved;
  cursorX = w + 1;
}

// MCX.EXE 2.99.7.2601 @ 0x006e1570 lTextObject::isValid
int32_t lTextObject::isValid(char c) {
  switch (type) {
    case 0:
      if (c < ' ') return 0;
      if (c > '~') return 0;
      return -1;
    case 2: return -1;
    case 1:
      if (c > '/' && c < ':') return -1;
      return 0;
    case 3:
      if (c > '1' && c < '7') return -1;
      return 0;
    default: return 0;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006e15e0 lTextObject::handleEvent
void lTextObject::handleEvent(aEvent* event) {
  switch (event->type) {
    case 1:
      application->setText(this);
      aObject::handleEvent(event);
      return;
    case 10:
      if (type != -1) {
        const uint8_t key = event->key;
        if (key == 0x8) {
          if (length != 0) {
            int32_t at;
            if (std::strcmp(buffer, original) == 0) {
              at = 0;
              // FIX (A): docs/fixes.md (lTextObject::handleEvent): initBuffer leaves length, so it can pass the buffer.
              std::memset(buffer, 0, size_t(std::min(length, bufferSize)));
              length = 0;
            } else {
              // FIX (A): docs/fixes.md (lTextObject::handleEvent).
              if (length - 1 < bufferSize) buffer[length - 1] = 0;
              at = cursor - 1;
              length--;
            }
            setCursorPos(at);
            draw();
          }
        } else {
          if (key == 0xd) {
            aEvent sent;
            sent.clear();
            sent.type = 0x1e;
            sent.wParam = 5;
            parent->handleEvent(&sent);
            aObject::handleEvent(event);
            return;
          }
          if (key == 0x1b) {
            if (logGenHooks.cancel) logGenHooks.cancel();
            aObject::handleEvent(event);
            return;
          }
          if (length + 1 < bufferSize && isValid(char(key)) != 0) {
            buffer[length] = char(key);
            length++;
            setCursorPos(cursor + 1);
            draw();
            aObject::handleEvent(event);
            return;
          }
        }
      }
      break;
    case 0x10: {
      aEvent sent;
      sent.clear();
      sent.type = 0x1e;
      sent.wParam = 5;
      parent->handleEvent(&sent);
      aObject::handleEvent(event);
      return;
    }
    case 0x13:
      if (event->wParam == 0) {
        blink = blink == 0 ? 1 : 0;
        aObject::handleEvent(event);
        return;
      }
      break;
    case 0x1e:
      if (event->wParam == 7) {
        application->AddTimer(this, 0, int32_t(logGenHooks.caretBlinkTime ? logGenHooks.caretBlinkTime() : 530), 0, 0,
                              0);
        if (clearOnFocus != 0 && std::strcmp(buffer, EmptyFile) == 0) {
          std::memset(buffer, 0, size_t(uint32_t(length)));
          length = 0;
          setCursorPos(0);
          draw();
          aObject::handleEvent(event);
          return;
        }
      } else if (event->wParam == 8) {
        application->RemoveTimer(this, 0);
        blink = -1;
        aObject::handleEvent(event);
        return;
      }
      break;
    default: break;
  }
  aObject::handleEvent(event);
}

// MCX.EXE 2.99.7.2601 @ 0x006e1930 lTextObject::initBuffer
void lTextObject::initBuffer(int32_t size, int32_t newType) {
  if (bufferSize != 0) {
    logisticsHeap->free(buffer);
    buffer = nullptr;
    logisticsHeap->free(original);
    original = nullptr;
    bufferSize = 0;
  }
  if (size != 0) {
    bufferSize = size;
    buffer = static_cast<char*>(logisticsHeap->malloc(uint32_t(size)));
    original = static_cast<char*>(logisticsHeap->malloc(uint32_t(size)));
  }
  if (buffer) std::memset(buffer, 0, size_t(uint32_t(bufferSize)));
  if (original) std::memset(original, 0, size_t(uint32_t(bufferSize)));
  type = newType;
}

// MCX.EXE 2.99.7.2601 @ 0x006e1a20 lTextObject::setStringBuffer
int32_t lTextObject::setStringBuffer(const char* text) {
  const int32_t len = int32_t(std::strlen(text));
  int32_t result;
  int32_t at;
  if (len < bufferSize) {
    std::memcpy(buffer, text, size_t(len) + 1);
    std::memcpy(original, text, size_t(len) + 1);
    length = len;
    at = len;
    result = 0;
  } else {
    std::strncpy(buffer, text, size_t(bufferSize - 1));
    std::strncpy(original, text, size_t(bufferSize - 1));
    at = bufferSize - 1;
    result = -1;
  }
  setCursorPos(at);
  draw();
  return result;
}

// ---------------------------------------------------------------- lScrollTextObject
// MCX.EXE 2.99.7.2601 @ 0x006e6260 LogPaintScrollTab
void LogPaintScrollTab(aObject* tab) {
  const int32_t w = tab->width();
  const int32_t h = tab->height();
  PANE* p = static_cast<lObject*>(tab)->lport()->frame();
  VFX_pane_wipe(p, 0x1a);
  VFX_line_draw(p, 0, 0, w - 2, 0, 0, 0x1f);
  VFX_line_draw(p, 0, 0, 0, h - 2, 0, 0x1f);
  VFX_line_draw(p, w - 1, 0, w - 1, h - 1, 0, 0x16);
  VFX_line_draw(p, 0, h - 1, w - 1, h - 1, 0, 0x16);
}

// MCX.EXE 2.99.7.2601 @ 0x006e62f0 LogScrollTabEventHandler
void LogScrollTabEventHandler(aObject* tab, aEvent* e) {
  switch (e->type) {
    case EVENT_LEFT_DOWN:
      application->grab(tab);
      tab->startDrag(0, e->y - tab->globalY());
      break;
    case EVENT_LEFT_UP:
      application->release();
      tab->stopDrag();
      break;
    case EVENT_MOUSE_MOVE: {
      if (!application->grabbedObject()) break;
      // FIX (A) and FIX (bug) (the switch): docs/fixes.md (LogScrollTabEventHandler).
      if (!mcfix::bugFixes()) break;
      auto* box = dynamic_cast<lScrollTextObject*>(tab->parent);
      if (!box) break;
      const int32_t y = e->y - box->y() - tab->dragStartY();
      tab->moveTo(tab->x(), y, 0);
      if (tab->y() < 0xf) tab->moveTo(tab->x(), 0xf, 0);
      if (tab->y() > -0x10 - box->tab->height() + box->height()) {
        tab->moveTo(tab->x(), -0x10 - box->tab->height() + box->height(), 0);
      }
      box->CalcFirstPixel(tab->y() - 0xf);
      break;
    }
    default: break;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006e6440 lScrollTextObject::init
int32_t lScrollTextObject::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  const int32_t error = lObject::init(atX, atY, w, h, nullptr, nullptr);
  if (error != 0) return error;
  lObject* bar = new lObject;
  tab = bar;
  if (bar == nullptr) Fatal(0, "Not enough memory for scrollbar tab.", nullptr);
  const int32_t barError = bar->init(0, 0, 9, h - 0x1e, nullptr, nullptr);
  if (barError != 0) return barError;
  bar->moveTo(width() + 2, 0xf, 0);
  bar->setDepth(100);
  addChild(bar);
  bar->ShowGUIWindow(-1);
  bar->setEventRoutine(LogScrollTabEventHandler);
  bar->setPaintRoutine(LogPaintScrollTab);
  bar->setDepth(1);
  textBuffer = static_cast<char*>(logisticsHeap->malloc(0x1001));
  if (textBuffer == nullptr) Fatal(0, "Not enough memory for text.", nullptr);
  std::memset(textBuffer, 0, 0x1000);
  fontSize = 0;
  lines = 0;
  textLength = 0;
  firstPixel = 0;
  tab->ShowGUIWindow(-1);
  scrolling = -1;
  for (int32_t i = 0; i < 4; ++i) {
    highlightLine[i] = -1;
    highlightColor[i] = 0xff;
  }
  if (name == nullptr) {
    scrolling = 0;
  } else {
    Print(name, 0x1f);
  }
  tabColumn = -1;
  PositionScrollTab();
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006e65f0 lScrollTextObject::destroy
void lScrollTextObject::destroy() {
  if (lObject* bar = tab) {
    bar->destroy();
    delete bar;
    tab = nullptr;
  }
  if (textBuffer != nullptr) {
    logisticsHeap->free(textBuffer);
    textBuffer = nullptr;
  }
  lObject::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006e6650 lScrollTextObject::draw
void lScrollTextObject::draw() {
  int32_t y = 2;
  auto* s = reinterpret_cast<uint8_t*>(textBuffer);
  const int32_t lineHeight = fontAt(fontSize)->height() + 4;
  VFX_pane_wipe(lportValue->frame(), 0x10);
  for (int32_t i = 0; i < 4; ++i) {
    const int32_t line = highlightLine[i];
    if (line != -1 && line < line + 1) {
      PANE box = *lportValue->frame();
      box.x0 = 0;
      box.y0 = line * lineHeight;
      box.x1 = width();
      box.y1 = (line + 1) * lineHeight;
      VFX_pane_wipe(&box, highlightColor[i]);
    }
  }
  while (s && *s) {
    const uint8_t c = *s;
    int32_t parts = 0;
    s++;
    int32_t x = 2;
    if (auto* t = reinterpret_cast<uint8_t*>(std::strchr(reinterpret_cast<char*>(s), 9))) {
      if (tabColumn < 0) {
        *t = ' ';
      } else {
        *t = '\n';
        parts = 1;
      }
    }
    const int32_t color = lineColor(c);
    do {
      aFont::writeStringToNewline(fontAt(color * 3 + fontSize), lportValue->frame(), x, y, s);
      s = reinterpret_cast<uint8_t*>(std::strchr(reinterpret_cast<char*>(s), '\n'));
      if (parts > 0) {
        if (s) *s = 9;
        x = tabColumn;
      }
      parts--;
      if (s) s++;
    } while (parts >= 0 && s);
    y += lineHeight;
  }
  for (int32_t i = 0; i < numChildren; i++) childList[i]->draw();
}

// MCX.EXE 2.99.7.2601 @ 0x006e6990 lScrollTextObject::display
void lScrollTextObject::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  if (lportValue != nullptr) {
    VFX_pane_copy(lportValue->frame(), 0, 0, frameValue, 0, scrolling == 0 ? 0 : -firstPixel, -1);
  }
  for (int32_t i = 0; i < numChildren; i++) childList[i]->display();
}

// MCX.EXE 2.99.7.2601 @ 0x006e6a20 lScrollTextObject::resize
void lScrollTextObject::resize(int32_t w, int32_t h) {
  const int32_t fontHeight = fontAt(fontSize)->height();
  if (w <= 0 || h <= 0 || (w == widthValue && h == heightValue)) return;
  widthValue = w;
  heightValue = h;
  frameValue->x1 = frameValue->x0 - 1 + w;
  frameValue->y1 = frameValue->y0 - 1 + h;
  int32_t portHeight = h;
  if (scrolling != 0) {
    const int32_t content = int32_t(lines) * (fontHeight + 4);
    if (content > h) portHeight = content;
  }
  lportValue->resize(w, portHeight);
  tab->moveTo(w + 2, tab->y(), 0);
  PositionScrollTab();
}

// MCX.EXE 2.99.7.2601 @ 0x006e6ad0 lScrollTextObject::ResetPortSize
void lScrollTextObject::ResetPortSize() {
  if (scrolling == 0) return;
  int32_t portHeight = (fontAt(fontSize)->height() + 4) * int32_t(lines);
  if (portHeight <= lportValue->height()) portHeight = lportValue->height();
  lportValue->resize(lportValue->width(), portHeight);
}

// MCX.EXE 2.99.7.2601 @ 0x006e6b60 lScrollTextObject::Print
void lScrollTextObject::Print(const char* line, uint8_t color) {
  const int32_t at = textLength;
  char* buffer = textBuffer;
  const int32_t fontHeight = fontAt(fontSize)->height();
  if (0x1000 - at <= 2) return;
  buffer[at] = char(color);
  char* dest = buffer + at + 1;
  const int32_t next = at + 1;
  textLength = next;
  if (!line && 0x1000 - next > 2) {
    lines++;
    textLength = at + 2;
    textBuffer[at + 1] = '\n';
    return;
  }
  // FIX (A): docs/fixes.md (aScrollTextObject::Print): a null line with no room left takes the length of nothing.
  if (!line) return;
  if (int32_t(std::strlen(line)) + next < 0x1001) {
    std::snprintf(dest, size_t(0x1002 - next), "%s\n", line);
    textLength = int32_t(std::strlen(line)) + 1 + next;
  } else {
    std::strncpy(dest, line, size_t(0x1000 - next));
    textBuffer[0x1000] = 0;
  }
  lines++;
  const int32_t contentHeight = int32_t(lines) * (fontHeight + 4);
  if (scrolling != 0) {
    const int32_t portHeight = lportValue->height();
    if (contentHeight - portHeight != 0 && portHeight <= contentHeight) {
      lportValue->resize(lportValue->width(), contentHeight);
    }
  }
  PositionScrollTab();
}

// MCX.EXE 2.99.7.2601 @ 0x006e6cb0 lScrollTextObject::PrintWrapped
void lScrollTextObject::PrintWrapped(char* s, uint8_t color, int32_t maxWidth) {
  if (maxWidth == -1) maxWidth = width();
  while (s) {
    aFont* f = fontAt(fontSize);
    char* cut = nullptr;
    if (f->width(reinterpret_cast<uint8_t*>(s)) > maxWidth - 6 && (cut = std::strrchr(s, ' ')) != nullptr) {
      *cut = 0;
      char* last = cut;
      while (f->width(reinterpret_cast<uint8_t*>(s)) > maxWidth - 6) {
        cut = std::strrchr(s, ' ');
        *last = ' ';
        if (!cut) break;
        *cut = 0;
        last = cut;
      }
      if (cut) cut = last;
    }
    Print(s, color);
    if (!cut) return;
    s = cut + 1;
    *cut = ' ';
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006e6d80 lScrollTextObject::Clear
void lScrollTextObject::Clear() {
  firstPixel = 0;
  textLength = 0;
  lines = 0;
  std::memset(textBuffer, 0, 0x1000);
  for (int32_t& line : highlightLine) line = -1;
  draw();
}

// MCX.EXE 2.99.7.2601 @ 0x006e6dd0 lScrollTextObject::CalcFirstPixel
void lScrollTextObject::CalcFirstPixel(int32_t tabY) {
  const int32_t track = (-0x1e - tab->height()) + height();
  const int32_t portHeight = lportValue->height();
  const int32_t extra = portHeight - height();
  if (scrolling != 0 && track > 0 && extra > 0) {
    firstPixel = extra * tabY / track;
    return;
  }
  firstPixel = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006e6e50 lScrollTextObject::PositionScrollTab
void lScrollTextObject::PositionScrollTab() {
  if (application->grabbedObject() == tab) return;
  const int32_t track = height() - 0x1e;
  const int32_t extra = lportValue->height() - height();
  if (extra == 0) {
    tab->ShowGUIWindow(0);
    return;
  }
  const float boxHeight = float(height());
  int32_t tabHeight = crt_ftol(double(boxHeight) / double(lportValue->height()) * double(track));
  if (tabHeight < 3) tabHeight = 3;
  tab->ShowGUIWindow(-1);
  tab->resize(tab->width(), tabHeight);
  tab->moveTo(tab->x(), (track - tabHeight) * firstPixel / extra + 0xf, 0);
}

// MCX.EXE 2.99.7.2601 @ 0x006e6f70 lScrollTextObject::ReceiveClick
void lScrollTextObject::ReceiveClick(int32_t which, int32_t atY) {
  if (height() == lportValue->height()) return;
  int32_t step = fontAt(fontSize)->height() + 4;
  if (which == -1) {
    firstPixel -= step;
    if (firstPixel < 0) firstPixel = 0;
  } else {
    if (which == 0) {
      if (atY < tab->y()) {
        firstPixel -= height();
        if (firstPixel < 0) firstPixel = 0;
        PositionScrollTab();
        draw();
        return;
      }
      if (atY <= tab->bottom()) {
        PositionScrollTab();
        draw();
        return;
      }
      step = height();
    } else if (which != 1) {
      PositionScrollTab();
      draw();
      return;
    }
    firstPixel += step;
    if (lportValue->height() - height() < firstPixel) firstPixel = lportValue->height() - height();
  }
  PositionScrollTab();
  draw();
}

// MCX.EXE 2.99.7.2601 @ 0x006e7090 lScrollTextObject::getTextLine
int32_t lScrollTextObject::getTextLine(int32_t line, char* out, int32_t size) {
  char* p = textBuffer;
  if (line > -1) {
    while (p != nullptr) {
      line--;
      if (*p == '\0' || line < 1) {
        if (*p == '\0') return 0;
        if (out != nullptr && size > 0) {
          std::strncpy(out, p + 1, size_t(size - 1));
          if (char* newline = std::strchr(out, '\n')) *newline = '\0';
          out[size - 1] = '\0';
        }
        return -1;
      }
      p = std::strchr(p + 1, '\n');
      if (p != nullptr) p++;
    }
  }
  return 0;
}

// ---------------------------------------------------------------- GameList
// MCX.EXE 2.99.7.2601 @ 0x006e7110 GameList::init
int32_t GameList::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  numGames = -1;
  selected = -1;
  const int32_t result = lScrollTextObject::init(atX, atY, w, h, name);
  tabColumn = 0x73;
  highlightColor[0] = 0x14;
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x006e7270 IsSessionDeleted
bool IsSessionDeleted(const uint32_t guid[4]) {
  for (int32_t i = 0; i < nextDeletedSession; ++i) {
    if (std::memcmp(guid, deletedSessions[i], 16) == 0) return true;
  }
  return false;
}

// MCX.EXE 2.99.7.2601 @ 0x006e7160 GameList::draw
void GameList::draw() {
  firstPixel = 0;
  textLength = 0;
  lines = 0;
  for (int32_t& line : highlightLine) line = -1;
  std::memset(textBuffer, 0, 0x1000);
  if (events.MPlayer != nullptr && gameListHooks.findSession != nullptr) {
    for (int32_t i = 0; i < numGames; ++i) {
      GameListSession session;
      if (!gameListHooks.findSession(guids[i], &session)) continue;
      char text[256];
      const int32_t free = session.maxPlayers - session.numPlayers;
      if (free == 0) {
        std::snprintf(text, sizeof text, "%s\tFULL", session.name);
      } else {
        std::snprintf(text, sizeof text, "%s\t%d", session.name, free);
      }
      if (i == selected) {
        Print(text, 0x1f);
        highlightLine[0] = i;
      } else {
        Print(text, 0xc);
      }
    }
  }
  lScrollTextObject::draw();
}

// MCX.EXE 2.99.7.2601 @ 0x006e72c0 GameList::handleEvent
void GameList::handleEvent(aEvent* event) {
  if (event->type == 1) {
    const int32_t fontHeight = fontAt(fontSize)->height();
    const int32_t atX = event->x - globalX();
    const int32_t gy = globalY();
    const int32_t atY = firstPixel + event->y - gy;
    int32_t row = 0;
    int32_t top = 0;
    for (;; ++row, top += fontHeight + 4) {
      if (numGames <= row) return;
      if (atX >= 1 && atX < width() - 0xd && atY >= top && atY < top + fontHeight + 4) break;
    }
    if (row < numGames) {
      selected = row;
      std::memcpy(selectedGuid, guids[row], 16);
    }
    draw();
    aEvent sent;
    sent.type = 0x1e;
    sent.wParam = 3;
    sent.lParam = row;
    parent->handleEvent(&sent);
  } else if (event->type == 0x13) {
    numGames = 0;
    if (events.MPlayer != nullptr && gameListHooks.sessions != nullptr) {
      GameListSession list[64];
      const int32_t count = gameListHooks.sessions(list, 64);
      for (int32_t k = 0; k < count; ++k) {
        GameListSession& session = list[k];
        if (IsSessionDeleted(session.guid)) break;
        if (session.playerCount < 1) {
          // FIX (A): docs/fixes.md (GameList::handleEvent): the 64 entries the lists hold.
          if (nextDeletedSession < 64) std::memcpy(deletedSessions[nextDeletedSession++], session.guid, 16);
        } else if (numGames < 64) {
          std::memcpy(guids[numGames++], session.guid, 16);
        }
      }
      int32_t i = 0;
      for (; i < numGames; ++i) {
        if (std::memcmp(guids[i], selectedGuid, 16) == 0) {
          selected = i;
          break;
        }
      }
      if (i == numGames) {
        aEvent sent;
        sent.type = 0x1e;
        sent.wParam = 4;
        sent.lParam = -1;
        parent->handleEvent(&sent);
        selected = -1;
      }
    }
    draw();
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006e7570 GameList::getSelectedGame
uint32_t* GameList::getSelectedGame() {
  if (numGames <= selected) {
    selected = -1;
    aEvent changed;
    changed.clear();
    changed.type = 0x13;
    handleEvent(&changed);
    return nullptr;
  }
  return &guids[0][0] + selected * 4;
}

// ---------------------------------------------------------------- lSlider
// MCX.EXE 2.99.7.2601 @ 0x006e75d0 lSlider::lSlider
lSlider::lSlider() {
  currentValue = 0;
  maxValue = 0;
  minValue = 0;
  thumb = new lPort;
  char path[256];
  std::snprintf(path, sizeof path, "%sprefs_02.tga", artPath);
  thumb->init(path);
}

// MCX.EXE 2.99.7.2601 @ 0x006e76a0 lSlider::init
int32_t lSlider::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  const int32_t result = lObject::init(atX, atY, w, h, name, nullptr);
  SetTransparent(-1);
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x006e76e0 lSlider::destroy
void lSlider::destroy() {
  if (lPort* p = thumb) {
    p->lPort::destroy();
    delete p;
  }
  thumb = nullptr;
  lObject::destroy();
}

// MCX.EXE 2.99.7.2601 @ 0x006e7720 lSlider::draw
void lSlider::draw() {
  VFX_pane_wipe(lportValue->frame(), 0xff);
  const int32_t room = width() - thumb->width();
  const int32_t x = crt_ftol(double(room) * (double(currentValue - minValue) / double(maxValue - minValue)));
  thumb->copyTo(lportValue->frame(), x, 0, 0);
}

// MCX.EXE 2.99.7.2601 @ 0x006e77b0 lSlider::setCurrentValue
void lSlider::setCurrentValue(int32_t value) {
  int32_t at = minValue;
  if (value >= minValue) {
    if (value <= maxValue) {
      currentValue = value;
      draw();
      return;
    }
    if (value >= minValue) at = maxValue;
  }
  currentValue = at;
  draw();
}

// MCX.EXE 2.99.7.2601 @ 0x006e7800 lSlider::handleEvent
void lSlider::handleEvent(aEvent* event) {
  if (event->type == 1 || event->type == 4 || event->type == 7) {
    bool compute = true;
    if (event->type == 1) {
      application->grab(this);
    }
    if (event->type == 4) {
      application->release();
    } else if (application->grabbedObject() == nullptr) {
      compute = false;
    }
    if (compute) {
      const float offset = float(event->x - x());
      const int32_t room = width() - thumb->width();
      const int32_t value = crt_ftol(double(offset) / double(room) * double(maxValue - minValue));
      setCurrentValue(value + minValue);
    }
  }
  if (eventRoutine != nullptr) eventRoutine(this, event);
}
