// The interface's text boxes (the original's L:\mcx\gui\Atextbox.cpp): docs/gui.md.
#include "gui/atextbox.h"

#include <cstdio>
#include <cstring>
#include <new>

#include "Engine/celement.h"
#include "Lib/Heap.h"
#include "Lib/aError.h"
#include "Vfx/sprites.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "gui/abutton.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/winput.h"

ChatHooks chatHooks;
const int32_t playerColor[6] = {1, 3, 4, 2, 6, 5};
const int16_t rOffset = 3;

namespace {
// fonts[0][0] onward, read as one array: a size alone is the black font's; color * 3 + size any.
aFont* fontAt(int32_t i) { return (&guiFonts.fonts[0][0])[i]; }

// A scroll text box's color byte to its font's color: green, blue, black, grey, white, red, yellow; else dim.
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

bool printable(uint8_t c) { return c >= 0x20 && c < 0x7f; }  // isprint in the C locale
}  // namespace

// ---- aTextObject ----

// aObject's init without the name, the text copied in (up to 0xfe), greyFont, the port wiped to color 0.
int32_t aTextObject::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* s) {
  const int32_t error = aObject::init(atX, atY, w, h, nullptr);
  if (error != 0) return error;
  disabled = 0;
  font = guiFonts.greyFont;
  text[0xfe] = 0;
  if (!s) {
    text[0] = 0;
    length = 0;
  } else {
    std::strncpy(text, s, 0xfe);
    length = int16_t(std::strlen(s));
    if (length > 0xfe) length = 0xfe;
  }
  backColorValue = 0;
  VFX_pane_wipe(portValue->frame(), 0);
  return 0;
}

// Left down: the box takes the keys and comes to the front. A key while it has them: Backspace, Enter (0x17 to the
// parent), or a character added. Quirk (kept): Backspace clears the byte after the text, not the last character,
// so the character stays on screen until the next key replaces it. Then its event routine, with the event as it
// came.
void aTextObject::handleEvent(aEvent* e) {
  aEvent copy = *e;
  if (disabled == 0) {
    if (e->type == EVENT_LEFT_DOWN) {
      application->setText(this);
      if (parent) {
        bringToFront(0);
        aRedrawScreen();
      }
    } else if (e->type == EVENT_CHAR && application->textObject() == this) {
      const uint8_t c = e->key;
      if (c == 8 && length > 0) {
        text[length] = 0;
        length--;
        draw();
      } else if (c == 0xd && parent) {
        aPostMessage(parent, 0x17);
        draw();
      } else {
        if (c != 8 && length < 0xfe && (printable(c) || c == ' ')) {
          text[length] = char(c);
          length++;
          text[length] = 0;
        }
        draw();
      }
    }
  }
  if (eventRoutine) eventRoutine(this, &copy);
}

// Framed, the text at 3, 3 with a 0x7f cursor after it while it has the keys; characters dropped from the front until
// it fits in the width less 6.
void aTextObject::draw() {
  char shown[256];
  std::strcpy(shown, text);
  VFX_pane_wipe(portValue->frame(), backColorValue);
  drawFramed(0, 0);
  if (application->textObject() == this) {
    shown[length] = 0x7f;
    shown[length + 1] = 0;
  }
  char* p = shown;
  while (*p && font->width(reinterpret_cast<uint8_t*>(p)) > width() - 6) p++;
  if (*p) aFont::writeString(font, portValue->frame(), 3, 3, reinterpret_cast<uint8_t*>(p), -1);
}

// Not drawn.
void aTextObject::setText(const char* s) {
  if (!s) {
    text[0] = 0;
    length = 0;
    return;
  }
  std::strncpy(text, s, 0xfe);
  length = int16_t(std::strlen(text));
}

// ---- the scroll text box ----

void PaintScrollTab(aObject* tab) {
  int32_t w = tab->width();
  int32_t h = tab->height();
  PANE* p = tab->port()->frame();
  VFX_pane_wipe(p, 0x1a);
  VFX_line_draw(p, 0, 0, w - 2, 0, 0, 0x1f);
  VFX_line_draw(p, 0, 0, 0, h - 2, 0, 0x1f);
  h--;
  w--;
  VFX_line_draw(p, w, 0, w, h, 0, 0x16);
  VFX_line_draw(p, 0, h, w, h, 0, 0x16);
}

// Down: the tab takes the mouse, the drag measured from its top. Moved while anything has the mouse: the tab put
// under the cursor, kept 16 from the box's ends, and the text scrolled to match. Quirk (kept): the cursor is taken
// in the box's parent (the box's y, not its place on the screen), so a box inside a window drags off from the
// cursor.
void ScrollTabEventHandler(aObject* tab, aEvent* e) {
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
      // FIX (A): the original reads a scroll text box's tab (+0x4c8) from whatever the parent is (a crash with
      // none); here a tab outside one doesn't move.
      auto* box = dynamic_cast<aScrollTextObject*>(tab->parent);
      if (!box) break;
      const int32_t y = e->y - box->y() - tab->dragStartY();
      tab->moveTo(tab->x(), y, 0);
      if (tab->y() < 0x10) tab->moveTo(tab->x(), 0x10, 0);
      if (tab->y() > -0x10 - box->tab->height() + box->height()) {
        tab->moveTo(tab->x(), -0x10 - box->tab->height() + box->height(), 0);
      }
      box->CalcFirstPixel(tab->y() - 0x10);
      break;
    }
    default:
      break;
  }
}

// Set up without aObject's init: a scroll port the box's size, a frame on the screen (one past the right and
// bottom, as aObject's), shown (1, not -1), the tab (9 wide, 32 shorter than the box) just right of the box, and the
// text buffer. The name, if any, is its first line in white. 3, or the port's error, when it can't be made.
int32_t aScrollTextObject::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* s) {
  heightValue = h;
  maxH = h;
  normalH = h;
  iconH = h;
  failed = 0;
  widthValue = w;
  xValue = atX;
  yValue = atY;
  maxW = w;
  maxX = atX;
  maxY = atY;
  normalW = w;
  normalX = atX;
  normalY = atY;
  iconW = w;
  iconX = atX;
  iconY = atY;
  slide = 0;
  savedX = atX;
  savedY = atY;
  stateValue = 0;
  showing = 1;
  draggingValue = 0;
  transparent = 0;
  backColorValue = 0xff;
  if (portValue) {
    portValue->destroy();
    delete portValue;
    portValue = nullptr;
  }
  aPort* p = new aScrollPort;
  portValue = p;
  if (p) {
    if (const int32_t error = p->init(w, h)) {
      failed = 1;
      return error;
    }
    if (frameValue) {
      ::operator delete(frameValue);
      frameValue = nullptr;
    }
    auto* f = static_cast<PANE*>(::operator new(sizeof(PANE), std::nothrow));
    frameValue = f;
    if (f) {
      f->window = screenPort->bitmap();
      f->x0 = atX;
      f->y0 = atY;
      f->x1 = atX + w;
      f->y1 = atY + h;
      hidden = 0;
      hideDirection = 3;
      paintRoutine = nullptr;
      eventRoutine = nullptr;
      numChildren = 0;
      parent = nullptr;
      depthValue = 0;
      animationValue = nullptr;
      animating = 0;
      iconValue = nullptr;
      field58 = -1;

      aObject* t = new aObject;
      tab = t;
      if (!t) Fatal(0, "Not enough memory for scrollbar tab.", nullptr);
      if (const int32_t error = t->init(0, 0, 9, h - 0x20, nullptr)) {
        failed = 1;
        return error;
      }
      t->moveTo(width() + 2, 0x10, 0);
      t->setDepth(100);
      addChild(t);
      t->ShowGUIWindow(1);
      t->setEventRoutine(ScrollTabEventHandler);
      t->setPaintRoutine(PaintScrollTab);
      t->setDepth(1);

      textBuffer = static_cast<char*>(guiHeap->malloc(0x1001));
      if (!textBuffer) Fatal(0, "Not enough memory for text.", nullptr);
      std::memset(textBuffer, 0, 0x1000);  // not the last byte
      lines = 0;
      textLength = 0;
      firstPixel = 0;
      fontSize = 0;
      for (int32_t i = 0; i < 4; i++) {
        highlightLine[i] = -1;
        highlightColor[i] = 0xff;
      }
      if (s) Print(s, 0x1f);
      return 0;
    }
  }
  failed = 1;
  return 3;
}

void aScrollTextObject::destroy() {
  if (aObject* t = tab) {
    t->destroy();
    delete t;
    tab = nullptr;
  }
  if (textBuffer) {
    guiHeap->free(textBuffer);
    textBuffer = nullptr;
  }
  aObject::destroy();
}

// The port wiped to 0x10, the highlighted lines filled, then each entry in its color's font a line apart (the
// font's height and 2), from 2, 2. A tab in the text starts a second column at tabColumn. Quirks (kept): the tab
// looked for is the first one anywhere after the entry, so a later line's tab makes this line run on into the next
// at that column; and a tab found is changed in the buffer (to a space below 0; else to a newline, put back as a
// tab where this line's newline was). Then its children drawn, without aObject's draw.
void aScrollTextObject::draw() {
  int32_t y = 2;
  auto* s = reinterpret_cast<uint8_t*>(textBuffer);
  const int32_t lineHeight = fontAt(fontSize)->height() + 2;
  VFX_pane_wipe(port()->frame(), 0x10);
  for (int32_t i = 0; i < 4; i++) {
    const int32_t line = highlightLine[i];
    if (line != -1 && line != INT32_MAX) {
      FillBox(1, int16_t(lineHeight * line + 1), int16_t(width() - rOffset), int16_t((line + 1) * lineHeight - 1),
              highlightColor[i]);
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
      aFont::writeStringToNewline(fontAt(color * 3 + fontSize), port()->frame(), x, y, s);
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

// The port onto the screen from row firstPixel, then the children; not aObject's display (no slide).
void aScrollTextObject::display() {
  if (showing == 0) return;
  if (IsHidden() != 0 && slide == 0) return;
  if (port()) VFX_pane_copy(port()->frame(), 0, 0, frameValue, 0, -firstPixel, -1);
  for (int32_t i = 0; i < numChildren; i++) childList[i]->display();
}

// A new size (both above 0, and not the same): the frame from its corner, the port at least as tall as the lines,
// the tab kept beside it.
void aScrollTextObject::resize(int32_t w, int32_t h) {
  const int32_t fontHeight = fontAt(fontSize)->height();
  if (w <= 0 || h <= 0 || (w == widthValue && h == heightValue)) return;
  widthValue = w;
  heightValue = h;
  frameValue->x1 = frameValue->x0 - 1 + w;
  frameValue->y1 = frameValue->y0 - 1 + h;
  int32_t portHeight = int32_t(lines) * (fontHeight + 2);
  if (portHeight <= h) portHeight = h;
  port()->resize(w, portHeight);
  tab->moveTo(w + 2, tab->y(), 0);
  PositionScrollTab();
}

// The port as tall as the lines, never shorter than it is.
void aScrollTextObject::ResetPortSize() {
  int32_t portHeight = (fontAt(fontSize)->height() + 2) * int32_t(lines);
  if (portHeight <= port()->height()) portHeight = port()->height();
  port()->resize(port()->width(), portHeight);
}

// An entry added: the color byte, the line and a newline (no line: an empty one), the port grown to fit. Quirk
// (kept): a line that doesn't fit is cut at the buffer's end and the length not moved past it, so the next line
// writes over it.
void aScrollTextObject::Print(const char* line, uint8_t color) {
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
  // FIX (A): no line and two bytes left takes strlen of nothing in the original (a crash); here the color stays.
  if (!line) return;
  if (int32_t(std::strlen(line)) + next < 0x1001) {
    // At the limit the end goes one past the 0x1001 bytes, as the original's: the block is rounded to 0x1004.
    std::snprintf(dest, size_t(0x1002 - next), "%s\n", line);
    textLength = int32_t(std::strlen(line)) + 1 + next;
  } else {
    std::strncpy(dest, line, size_t(0x1000 - next));
    textBuffer[0x1000] = 0;
  }
  lines++;
  const int32_t needed = int32_t(lines) * (fontHeight + 2);
  if (needed > port()->height()) {
    if (port()->resize(port()->width(), needed) != 0) failed = 1;
  }
  PositionScrollTab();
}

// The text cut at spaces into lines that fit the width less 6 (-1: the box's), each Printed. A word too long for
// the width is a line of its own. The spaces are cut in place and put back.
void aScrollTextObject::PrintWrapped(char* s, uint8_t color, int32_t maxWidth) {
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

// Empty, scrolled to the top, no line highlighted (their colors kept), drawn.
void aScrollTextObject::Clear() {
  firstPixel = 0;
  textLength = 0;
  lines = 0;
  std::memset(textBuffer, 0, 0x1000);
  for (int32_t& line : highlightLine) line = -1;
  draw();
}

// The tab's place on its track (the box less 32 and the tab) to the port's row at the top.
void aScrollTextObject::CalcFirstPixel(int32_t tabY) {
  const int32_t track = -0x20 - tab->height() + height();
  const int32_t extra = port()->height() - height();
  if (track > 0 && extra > 0) {
    firstPixel = extra * tabY / track;
    return;
  }
  firstPixel = 0;
}

// While the tab isn't being dragged: hidden when the text fits; else its height the box's share of the port (at
// least 3) of the box less 32, placed for firstPixel.
void aScrollTextObject::PositionScrollTab() {
  if (application->grabbedObject() == tab) return;
  const int32_t track = height() - 0x20;
  const int32_t extra = port()->height() - height();
  if (extra == 0) {
    tab->ShowGUIWindow(0);
    return;
  }
  const float boxHeight = float(height());
  int32_t tabHeight = crt_ftol(double(boxHeight) / double(port()->height()) * double(track));
  if (tabHeight < 3) tabHeight = 3;
  tab->ShowGUIWindow(1);
  tab->resize(tab->width(), tabHeight);
  tab->moveTo(tab->x(), (track - tabHeight) * firstPixel / extra + 0x10, 0);
}

void aScrollTextObject::ReceiveClick(int32_t which, int32_t atY) {
  if (height() == port()->height()) return;
  int32_t step = fontAt(fontSize)->height() + 2;
  bool down = false;
  if (which == -1) {
    firstPixel -= step;
    if (firstPixel < 0) firstPixel = 0;
  } else if (which == 0) {
    if (atY < tab->y()) {
      firstPixel -= height();
      if (firstPixel < 0) firstPixel = 0;
    } else if (atY > tab->bottom()) {
      step = height();
      down = true;
    }
  } else if (which == 1) {
    down = true;
  }
  if (down) {
    firstPixel += step;
    if (firstPixel > port()->height() - height()) firstPixel = port()->height() - height();
  }
  PositionScrollTab();
  draw();
}

// ---- the transparent label ----

int32_t aTransparentTextObject::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* s) {
  const int32_t error = aObject::init(atX, atY, w, h, nullptr);
  if (error != 0) return error;
  VFX_pane_wipe(portValue->frame(), 0xff);
  std::memset(text, 0, 0xfe);
  color = 0xfd;
  setText(s);
  return 0;
}

// Its lines in lgGreyFont on color 0xff (left out when shown), then every pixel written put in its color.
void aTransparentTextObject::draw() {
  int32_t y = 0;
  char* p = text;
  const int32_t lineHeight = guiFonts.lgGreyFont->height();
  VFX_pane_wipe(portValue->frame(), 0xff);
  while (p) {
    aFont::writeStringToNewline(guiFonts.lgGreyFont, port()->frame(), 0, y, reinterpret_cast<uint8_t*>(p));
    p = std::strchr(p, '\n');
    if (p) p++;
    y += lineHeight + 1;
  }
  auto* bits = static_cast<uint8_t*>(port()->bits());
  for (int32_t n = heightValue * widthValue; n > 0; n--, bits++) {
    if (*bits != 0xff) *bits = color;
  }
}

// Onto globalPane at its place with 0xff left out, then its children.
void aTransparentTextObject::display() {
  if (IsShowing() == 0 || !globalPane) return;
  CopySprite(globalPane, portValue->bitmap()->buffer, xValue, yValue, widthValue, heightValue, 0, 1);
  for (int32_t i = 0; i < numChildren; i++) childList[i]->display();
}

// The text (up to 0xfe), the label sized to its widest line and its lines, drawn.
void aTransparentTextObject::setText(const char* s) {
  int32_t h = 0;
  int32_t w = 0;
  const int32_t lineHeight = guiFonts.lgGreyFont->height();
  if (!s) {
    text[0] = 0;
    length = 0;
  } else {
    std::strncpy(text, s, 0xfe);
    length = int16_t(std::strlen(text));
    char* p = text;
    while (p) {
      char* nl = std::strchr(p, '\n');
      if (nl) *nl = 0;
      const int32_t lw = guiFonts.lgGreyFont->width(reinterpret_cast<uint8_t*>(p));
      if (w < lw) w = lw;
      h += lineHeight + 1;
      if (!nl) break;
      *nl = '\n';
      p = nl + 1;
    }
  }
  resize(w, h);
  draw();
}

// ---- the chat ----

void ScenarioChatCallback(FIDPMessage* message, void*) {
  if (chatHooks.scenarioChat) chatHooks.scenarioChat(message);
}

// aObject's init without the name, the team button at 1, 1 (unframed, its pictures from three TGAs), the cursor
// at 21, the text, whiteFont, back color 0x10, drawn. Quirk (kept): text given isn't counted (length stays 0).
int32_t aChatInput::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* s) {
  const int32_t error = aObject::init(atX, atY, w, h, nullptr);
  Assert(error == 0, uint32_t(error), " Couldn't init chatsend window", nullptr);
  auto* button = new aToolButton;
  teamButton = button;
  const int32_t buttonError = button->init(1, 1, 0xc, 0x1a, nullptr);
  button->framed = 0;
  button->draw();
  const int ok = buttonError == 0;
  Assert(ok, uint32_t(buttonError), " Couldn't init team button for chatsend window", nullptr);
  button->setDownPicture("mfdsbg00.tga");
  Assert(ok, uint32_t(buttonError), " Couldn't load downstate team button for chatsend window", nullptr);
  button->setUpPicture("mfdsbh00.tga");
  Assert(ok, uint32_t(buttonError), " Couldn't load graystate team button for chatsend window", nullptr);
  button->setGrayPicture("mfdsbn00.tga");
  Assert(ok, uint32_t(buttonError), " Couldn't load graystate team button for chatsend window", nullptr);
  button->pushed = 0;
  addChild(button);
  cursorX = 0x15;
  if (s) std::strncpy(text, s, 0xff);
  font = guiFonts.whiteFont;
  backColorValue = 0x10;
  draw();
  return 0;
}

void aChatInput::destroy() {
  if (aToolButton* b = teamButton) {
    b->destroy();
    delete b;
    teamButton = nullptr;
  }
  aObject::destroy();
}

void aChatInput::draw() {
  drawAndCheck(0);
  aObject::draw();
}

// The text wrapped from x 20, the first line to the width less 24 (cut anywhere), the rest to the width less 20 at
// words, 3 apart. maxLines 0: drawn (and the cursor hidden). Else only counted: 1 if it takes fewer lines than that.
int32_t aChatInput::drawAndCheck(int32_t maxLines) {
  if (maxLines == 0) {
    VFX_pane_wipe(portValue->frame(), backColorValue);
    cursorOff = 1;
  }
  auto* p = reinterpret_cast<uint8_t*>(text);
  int32_t y = 1;
  int32_t count = 0;
  if (text[0] != 0) {
    int32_t fit = font->charactersToWidth(p, width() - 0x18, 0);
    while (fit > 0 && fit < int32_t(std::strlen(reinterpret_cast<char*>(p))) && (maxLines == 0 || count < maxLines)) {
      uint8_t* rest = p + fit;
      if (maxLines == 0) {
        const uint8_t saved = *rest;
        *rest = 0;
        aFont::writeString(font, portValue->frame(), 0x14, y, p, -1);
        *rest = saved;
      }
      fit = font->charactersToWidth(rest, width() - 0x14, 1);
      y += 3 + font->height();
      p = rest;
      count++;
    }
    if (maxLines == 0) aFont::writeString(font, portValue->frame(), 0x14, y, p, -1);
  }
  return count < maxLines ? 1 : 0;
}

// The cursor, a line the font's height and 3, in the back color while off, else 0x1f; then aObject's display.
void aChatInput::display() {
  const int32_t lineHeight = font->height();
  const int32_t atY = cursorY;
  const int32_t atX = cursorX;
  const int32_t color = cursorOff != 0 ? 0x10 : 0x1f;
  VFX_line_draw(portValue->frame(), atX, atY, atX, lineHeight + 3 + atY, 0, color);
  aObject::display();
}

// Left down in a mission (not on its results, nor paused for the others): the keys. Alt keys to the interface. A
// character while it has the keys: Backspace, Enter (sent to everyone or, with the team button pushed, the team, and
// shown in the chat window; the Enter that opened the box skipped), or a character added while it fits in two
// lines ('%' never: it would start a color code). The cursor blinks while it has the keys. aObject's handling after
// all of them.
void aChatInput::handleEvent(aEvent* e) {
  switch (e->type) {
    case EVENT_LEFT_DOWN:
      if (events.scenario && events.EventsToMissionResultsScreen == 0 && events.gameAsked == 0) {
        application->setText(this);
      }
      break;
    case EVENT_KEY_UP:
    case EVENT_KEY_DOWN:
      if (e->alt != 0 || e->scanCode == 0x38) {
        if (eventHooks.interfaceEvent) eventHooks.interfaceEvent(e);
      }
      break;
    case EVENT_CHAR: {
      if (application->textObject() != this || events.EventsToMissionResultsScreen != 0) break;
      const uint8_t c = e->key;
      if (c == 8) {
        if (length != 0) {
          text[length - 1] = 0;
          length--;
          setCursorPos(length);
          draw();
        }
      } else if (c == 0xd) {
        if (events.FirstReturn != 0) {
          events.FirstReturn = 0;
          break;
        }
        if (events.MPlayer && length > 0) {
          // FIX (A): the original takes the parent as the chat window whatever it is (a crash with none).
          auto* window = dynamic_cast<aChatWindow*>(parent);
          uint32_t from = 0;
          int32_t kind;
          if (teamButton->pushed == 0) {
            if (chatHooks.sendChat) chatHooks.sendChat(0, text);
            kind = 6;
          } else {
            if (chatHooks.sendChat) chatHooks.sendChat(chatHooks.teamId ? chatHooks.teamId() : 0, text);
            kind = 4;
          }
          if (chatHooks.localPlayerId) from = chatHooks.localPlayerId();
          if (window) window->processChatString(from, text, kind);
        }
        std::memset(text, 0, 0xff);
        length = 0;
        setCursorPos(0);
        application->releaseText();
        draw();
      } else if (length < 0xff && ((c > 0x1f && c < 0x7f) || (c > 0xbe && c < 0xfe)) && c != '%') {
        text[length] = char(c);
        length++;
        if (drawAndCheck(2) != 0) {
          setCursorPos(length);
          draw();
        } else {
          length--;
          text[length] = 0;
        }
      }
      break;
    }
    case EVENT_TIMER:
      if (e->wParam == 0) cursorOff = cursorOff == 0 ? 1 : 0;
      break;
    case EVENT_TEXT_FOCUS:
      if (e->wParam == 7) {
        // GetCaretBlinkTime through the platform layer (FIX (A)).
        application->AddTimer(this, 0, int32_t(winput::caretBlinkTime()), 0, 0, 0);
      } else if (e->wParam == 8) {
        application->RemoveTimer(this, 0);
        cursorOff = 1;
      }
      break;
    default:
      break;
  }
  aObject::handleEvent(e);
}

// The cursor put after the first position characters, on the line they end on. Quirk (kept): every line is
// measured to the width less 20 and cut anywhere, not at words as drawn, so past the first line the cursor can sit
// away from the text's end.
void aChatInput::setCursorPos(int32_t position) {
  char saved = 0;
  if (position < length) {
    saved = text[position];
    text[position] = 0;
  }
  auto* p = reinterpret_cast<uint8_t*>(text);
  cursorX = 0x14;
  cursorY = 0;
  if (text[0] != 0) {
    int32_t fit = font->charactersToWidth(p, width() - 0x18, 0);
    while (fit > 0 && fit < int32_t(std::strlen(reinterpret_cast<char*>(p)))) {
      p += fit;
      fit = font->charactersToWidth(p, width() - 0x14, 0);
      cursorY += font->height() + 3;
    }
    cursorX = font->width(p) + 0x15;
  }
  if (saved != 0) text[position] = saved;
}

// aObject's init, wiped to 0x10, its input line (28 high) 4 below it.
int32_t aChatWindow::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  int32_t error = aObject::init(atX, atY, w, h, name);
  if (error != 0) return error;
  VFX_pane_wipe(port()->frame(), 0x10);
  auto* line = new aChatInput;
  input = line;
  error = line->init(0, h + 4, width(), 0x1c, nullptr);
  if (error == 0) {
    addChild(line);
    input->ShowGUIWindow(1);
    input->draw();
  }
  return error;
}

void aChatWindow::destroy() {
  if (aChatInput* line = input) {
    line->destroy();
    delete line;
    input = nullptr;
  }
  aObject::destroy();
}

void aChatWindow::handleNetworkMessage(uint32_t from, const void* message) {
  const auto* m = static_cast<const uint8_t*>(message);
  processChatString(from, reinterpret_cast<const char*>(m + 9), m[8] != 0 ? 6 : 4);
}

// The port's rows scrolled up by the line's height, the space left filled with 0x10, the line written there.
void aChatWindow::processChatString(uint32_t from, const char* s, int32_t kind) {
  const char* name = "?";
  if (from != 0 && chatHooks.playerName) name = chatHooks.playerName(from);
  if (kind == -1) kind = 6;
  int32_t colorIndex = 0;
  if (from != 0 && chatHooks.playerColorIndex) colorIndex = chatHooks.playerColorIndex(from);
  char line[2048];
  // FIX (A): snprintf; the original's sprintf ran past its 2 KB for a longer message.
  std::snprintf(line, sizeof line, "%%fc%d%s: %%fc%d%s", playerColor[colorIndex], name, kind, s);
  auto* text = reinterpret_cast<uint8_t*>(line);
  if (!chatHooks.smutiProcess) return;
  const int32_t h = chatHooks.smutiProcess(text, nullptr, port()->width(), 0);
  uint8_t* pixels = port()->bitmap()->buffer;
  // FIX (A): a line taller than the window made the original's move size negative (a crash); here nothing moves.
  if (h < port()->height()) std::memmove(pixels, pixels + width() * h, size_t((port()->height() - h) * width()));
  FillBox(0, int16_t(port()->height() - h - 1), int16_t(width() - 1), int16_t(port()->height() - 1), 0x10);
  chatHooks.smutiProcess(text, port(), 0, port()->height() - h - 1);
}
