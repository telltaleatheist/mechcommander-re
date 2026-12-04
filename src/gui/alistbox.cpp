// The interface's list box and combo box (the original's L:\mcx\gui\Alistbox.cpp): docs/gui.md.
#include "gui/alistbox.h"

#include <cstdlib>
#include <cstring>

#include "Lib/Heap.h"
#include "Vfx/vfx.h"
#include "gui/abutton.h"
#include "gui/afont.h"
#include "gui/aport.h"
#include "gui/ascroll.h"
#include "gui/asystem.h"
#include "gui/atextbox.h"
#include "gui/events.h"

namespace {
// The scroll bar told the first line shown, without telling the list back (0x6b).
void setBarPosition(aScrollBar* bar, int32_t position) {
  aEvent e;
  e.clear();
  e.type = 0x6b;
  e.lParam = position;
  bar->handleEvent(&e);
}

// The 40-byte line, cut to 39 characters in the caller's string first.
void copyItem(char* to, char* item) {
  if (std::strlen(item) > 0x27) item[0x27] = 0;
  std::strcpy(to, item);
}
}  // namespace

void CloseListOnMousedown(aObject* list, aEvent* e) {
  if (e->type == EVENT_LEFT_DOWN) aPostMessage(list->parent, 0x15);
}

// aObject's init, greyFont, the scroll bar made (not set up), the height rounded up to whole lines, the lines'
// buffer, back color 0. -0x4522ffff without the buffer.
int32_t aListBox::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  const int32_t error = aObject::init(atX, atY, w, h, name);
  if (error != 0) return error;
  font = guiFonts.greyFont;
  scrollBar = new aScrollBar;
  itemHeight = font->height() + 8;
  const std::div_t d = std::div(h, itemHeight);
  if (d.rem != 0) resize(w, itemHeight - d.rem + h);
  items = static_cast<char*>(guiHeap->malloc(4000));
  if (!items) return -0x4522ffff;
  std::memset(items, 0, 4000);
  setBackColor(0);
  return 0;
}

// Quirk (kept): a scroll bar never activated is deleted without its destroy (it was never set up).
void aListBox::destroy() {
  if (items) {
    guiHeap->free(items);
    items = nullptr;
  }
  if (aScrollBar* bar = scrollBar) {
    if (scrollActive != 0) bar->destroy();
    delete bar;
    scrollBar = nullptr;
  }
  count = 0;
  selected = -1;
  aObject::destroy();
}

// Left down: the keys and the mouse taken, the line under the cursor selected. Dragged: the line under it, or a
// line scrolled when above or below the box. Page Up, Page Down, End, Home, Up and Down. 0x6c: the scroll bar
// moved. Drawn when something changed, then aObject's handling.
void aListBox::handleEvent(aEvent* e) {
  const int32_t visible = height() / itemHeight;
  bool redraw = false;
  switch (e->type) {
    case EVENT_LEFT_DOWN: {
      application->setText(this);
      application->grab(this);
      const int32_t line = (e->y - globalY()) / itemHeight + top;
      selected = line;
      if (highlighted != line) {
        highlighted = line;
        redraw = true;
      }
      break;
    }
    case EVENT_LEFT_UP:
      application->release();
      break;
    case EVENT_MOUSE_MOVE: {
      if (application->grabbedObject() != this) break;
      const int32_t atY = e->y;
      if (atY < globalY()) {
        if (top < 1) break;
        top--;
        if (scrollActive != 0) aPostMessage(scrollBar, 0x65);
        selected = top;
        if (highlighted != top) highlighted = top;
        redraw = true;
      } else if (globalY() + height() < atY) {
        if (top + visible >= count) break;
        const int32_t old = top;
        top = old + 1;
        if (scrollActive != 0) aPostMessage(scrollBar, 0x66);
        selected = old + visible;
        if (highlighted != selected) highlighted = selected;
        redraw = true;
      } else {
        const int32_t line = (atY - globalY()) / itemHeight + top;
        selected = line;
        if (highlighted == line) break;
        highlighted = line;
        redraw = true;
      }
      break;
    }
    case EVENT_KEY_DOWN:
      switch (e->key) {
        case 0x21:  // Page Up
          top -= height() / itemHeight;
          if (top < 0) top = 0;
          if (scrollActive != 0) setBarPosition(scrollBar, top);
          if (selected > 0) {
            selected -= height() / itemHeight;
            if (selected < 0) selected = 0;
            highlighted = selected;
          }
          redraw = true;
          break;
        case 0x22: {  // Page Down
          const int32_t old = top;
          top = old + visible;
          if (count < old + visible + visible) top = count - visible;
          if (scrollActive != 0) setBarPosition(scrollBar, top);
          if (selected < count && selected != -1) {
            selected += visible;
            if (selected >= count) selected = count - 1;
            highlighted = selected;
          }
          redraw = true;
          break;
        }
        case 0x23:  // End
          top = count - visible;
          if (scrollActive != 0) setBarPosition(scrollBar, top);
          selected = count - 1;
          highlighted = count - 1;
          redraw = true;
          break;
        case 0x24:  // Home
          top = 0;
          if (scrollActive != 0) setBarPosition(scrollBar, 0);
          selected = 0;
          highlighted = 0;
          redraw = true;
          break;
        case 0x26:  // Up
          if (highlighted < 1) break;
          selected--;
          if (selected < top) {
            top = selected;
            if (scrollActive != 0) aPostMessage(scrollBar, 0x65);
          }
          highlighted = selected;
          redraw = true;
          break;
        case 0x28:  // Down
          if (highlighted >= count - 1 || highlighted == -1) break;
          selected++;
          if (top + visible <= selected) {
            top++;
            if (scrollActive != 0) aPostMessage(scrollBar, 0x66);
          }
          highlighted = selected;
          redraw = true;
          break;
        default:
          break;
      }
      break;
    case 0x6c: {
      int16_t position = scrollBar->scrollPos;
      if (count - visible < position) position = int16_t(int16_t(count) - int16_t(visible));
      top = position;
      redraw = true;
      break;
    }
    default:
      break;
  }
  if (redraw) draw();
  aObject::handleEvent(e);
}

// Its back color, aObject's draw, a box in color 0xf, then the lines from top while whole ones fit: the selected
// one filled with 0xb, each at 2 and 4 below a line across its top.
void aListBox::draw() {
  char* line = items + top * 0x28;
  VFX_pane_wipe(portValue->frame(), backColorValue);
  aObject::draw();
  VFX_line_draw(portValue->frame(), 0, 0, width() - 1, 0, 0, 0xf);
  VFX_line_draw(portValue->frame(), width() - 1, 0, width() - 1, height() - 1, 0, 0xf);
  VFX_line_draw(portValue->frame(), 0, height() - 1, width() - 1, height() - 1, 0, 0xf);
  VFX_line_draw(portValue->frame(), 0, 0, 0, height() - 1, 0, 0xf);
  int16_t index = int16_t(top);
  int32_t atY = 0;
  if (itemHeight > height()) return;
  do {
    if (index >= count) return;
    if (selected == index) {
      const int32_t fill = width() - 2;
      for (int16_t row = int16_t(atY + 1); row < atY + itemHeight; row = int16_t(row + 1)) {
        auto* bits = static_cast<uint8_t*>(portValue->bits());
        std::memset(bits + width() * row + 1, 0xb, size_t(uint32_t(fill)));
      }
    }
    // FIX (A): a row above the first line (the top below 0: End or Page Down with fewer lines than it shows) wrote
    // the 40 bytes before the lines as text in the original; here it has none.
    if (index >= 0) aFont::writeString(font, portValue->frame(), 2, atY + 4, reinterpret_cast<uint8_t*>(line), -1);
    VFX_line_draw(portValue->frame(), 1, atY, width() - 2, atY, 0, 0xf);
    line += 0x28;
    atY += itemHeight;
    index++;
  } while (atY + itemHeight <= height());
}

// Without a scroll bar the box grows to show every line; with one, its maximum set.
int32_t aListBox::AddItem(char* item) {
  const int32_t n = count;
  if (n > 99) return -0x1111ffff;
  copyItem(items + n * 0x28, item);
  count = n + 1;
  if (scrollActive == 0) {
    resize(width(), (font->height() + 8) * (n + 1));
  } else {
    const int32_t visible = height() / itemHeight;
    if (visible < count) {
      scrollBar->SetScrollMax(int16_t(int16_t(count) - int16_t(visible)));
      scrollBar->SetScrollPos(int16_t(top));
    }
  }
  return 0;
}

// -0x1111fffd past the last. FIX (A): a negative index wrote before the buffer in the original; here it is refused.
int32_t aListBox::ChangeItemString(int16_t index, char* item) {
  if (index >= count || index < 0) return -0x1111fffd;
  copyItem(items + index * 0x28, item);
  return 0;
}

int32_t aListBox::SelectItem(int16_t index) {
  if (index >= count) return -0x1111fffd;
  selected = index;
  draw();
  return 0;
}

// The scroll bar set up beside the box (one past its right), the box's height, shown only when lines are hidden.
int32_t aListBox::ActivateScrollbar() {
  const int32_t h = height();
  const int32_t lineHeight = itemHeight;
  if (scrollActive != 0) return 0;
  aScrollBar* bar = scrollBar;
  if (const int32_t error = bar->init(10, 10, 0, height(), nullptr)) return error;
  addChild(bar);
  scrollBar->moveTo(width() + 1, 0, 0);
  scrollActive = 1;
  if (h / lineHeight < count) {
    scrollBar->SetScrollMax(int16_t(int16_t(count) - int16_t(h / lineHeight)));
    scrollBar->SetScrollPos(int16_t(top));
    return 0;
  }
  scrollBar->ShowGUIWindow(0);
  return 0;
}

// Nothing past the last. FIX (A): a negative index (nothing selected: -1) gave the 40 bytes before the buffer in
// the original; here nothing.
char* aListBox::GetItemString(int16_t index) {
  if (index >= count || index < 0) return nullptr;
  return items + index * 0x28;
}

// aObject's init; the list (hidden) below it; the button (art 0xe, 0xf; its callback posts 0x15 here) at the right;
// the text box (not typed into) filling the rest; back color 3. Quirk (kept): the button is made h wide and w high
// before its picture sizes it.
int32_t aComboBox::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  const int32_t error = aObject::init(atX, atY, w, h, name);
  if (error != 0) return error;
  auto* l = new aListBox;
  list = l;
  l->init(10, 10, w, h, nullptr);
  l->ShowGUIWindow(0);
  addChild(l);
  list->moveTo(2, h + 2, 0);
  list->setEventRoutine(CloseListOnMousedown);
  auto* b = new aToolButton;
  button = b;
  b->init(10, 10, h, w, nullptr);
  b->setUpPicture(0xe);
  b->setDownPicture(0xf);
  b->callback()->setMessage(this, 0x15);
  addChild(button);
  const int32_t buttonWidth = button->width();
  button->moveTo(width() - (buttonWidth + 2), 2, 0);
  auto* t = new aTextObject;
  text = t;
  t->init(10, 10, w - (buttonWidth + 2) - 2, h - 4, nullptr);
  addChild(t);
  text->moveTo(2, 2, 0);
  text->disabled = 1;
  setBackColor(3);
  return 0;
}

void aComboBox::destroy() {
  if (aTextObject* t = text) {
    t->destroy();
    delete t;
    text = nullptr;
  }
  if (aListBox* l = list) {
    l->destroy();
    delete l;
    list = nullptr;
  }
  if (aToolButton* b = button) {
    b->destroy();
    delete b;
    button = nullptr;
  }
  aObject::destroy();
}

// 0x15 (the button, or a click in the list): the list shown, or hidden with its selected line put in the text box.
// Nothing else is handled.
void aComboBox::handleEvent(aEvent* e) {
  if (e->type != 0x15) return;
  aListBox* l = list;
  if (l->IsShowing() != 0) {
    l->ShowGUIWindow(0);
    char* line = l->GetItemString(int16_t(l->selected));
    text->setText(line);
    text->draw();
    button->pushed = 0;
    button->draw();
    return;
  }
  l->ShowGUIWindow(1);
  button->pushed = 1;
  button->draw();
}

void aComboBox::draw() {
  drawFramed(0, 1);
  aObject::draw();
}

void aComboBox::resize(int32_t w, int32_t h) {
  aObject::resize(w, h);
  list->resize(w, list->height());
  list->moveTo(2, h + 2, 0);
  const int32_t buttonX = w - (button->width() + 2);
  button->moveTo(buttonX, 2, 0);
  text->resize(buttonX - 2, h - 4);
  draw();
}

// The list's line changed, and the text box's when it is the selected one.
int32_t aComboBox::ChangeItemString(int16_t index, char* item) {
  aListBox* l = list;
  const int32_t error = l->ChangeItemString(index, item);
  if (error != 0) return error;
  if (int32_t(index) == l->selected) {
    text->setText(item);
    text->draw();
  }
  return 0;
}

int32_t aComboBox::SelectItem(int16_t index) {
  aListBox* l = list;
  const int32_t error = l->SelectItem(index);
  if (error != 0) return error;
  text->setText(l->GetItemString(index));
  text->draw();
  return 0;
}
