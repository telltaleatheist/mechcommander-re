#include "gui/ahelp.h"

#include <cmath>
#include <cstring>

#include "Appear/appear.h"
#include "Engine/font.h"
#include "Lib/Heap.h"
#include "Object/bridge.h"
#include "Object/gameobj.h"
#include "Vfx/vfx.h"
#include "crt/ftol.h"
#include "gui/aport.h"
#include "gui/asystem.h"
#include "gui/events.h"

FloatHelpHooks floatHelpHooks;

// MCX.EXE 2.99.7.2601 @ 0x00653ec0 (MiscTerrainObject::getScreenPos)
// FIX (A): docs/fixes.md (FloatHelpHooks): aFloatHelp::display takes a MiscTerrainObject by dynamic_cast; any other
// class-0x18 object has no screen position here.
bool floatHelpNoTerrainPos(GameObject*, vector_2d&) { return false; }

namespace {
uint8_t lineHeight(Font* font) {
  uint8_t h = font->height;
  if (font->scaled != 0) h = uint8_t(int16_t(crt_ftol(std::floor(double(h) * double(font->scale)))));
  return h;
}
}

int32_t aFloatHelp::init(int32_t atX, int32_t atY, int32_t w, int32_t h, const char* name) {
  setBackColor(0);
  color = 0x1f;
  text[0] = 0;
  object = nullptr;
  const int32_t error = aObject::init(atX, atY, w, h, name);
  field58 = 7;
  return error;
}

void aFloatHelp::tossBitmaps() {
  guiHeap->free(port()->frame()->window->buffer);
  port()->frame()->window->buffer = nullptr;
}

void aFloatHelp::draw() {
  VFX_pane_wipe(portValue->frame(), backColor());
  if (backColor() != 0) drawBox(0, -1, -1, -1, -1);
  if (text[0] == 0 || lineFont == nullptr) return;
  char* next = std::strchr(text, '\n');
  lineFont->scale = 1.0f;
  lineFont->scaled = 0;
  int32_t atY = 2;
  lineFont->printToNewline(2, 2, text, color, portValue->frame());
  if (next == nullptr) return;
  aPort* p = portValue;
  const uint8_t c = color;
  do {
    atY += lineHeight(lineFont) + 2;
    next++;
    lineFont->printToNewline(2, int16_t(atY), next, c, p->frame());
    next = std::strchr(next, '\n');
  } while (next != nullptr);
}

void aFloatHelp::display() {
  if (events.gamePaused != 0 || showing == 0 || object == nullptr) return;
  GameObject* o = object;
  double atX;
  double atY;
  if (o->objectClass == 0x18) {
    vector_2d pos{};
    if (auto* terrain = dynamic_cast<MiscTerrainObject*>(o)) {
      pos = terrain->getScreenPos();
    } else if (floatHelpHooks.miscTerrainScreenPos == nullptr || !floatHelpHooks.miscTerrainScreenPos(o, pos)) {
      return;
    }
    const float below = pos.y + 90.0f;
    atX = double(pos.x) - double(width() / 2);
    atY = below;
  } else {
    if (o->getWindowsVisible() != events.turn) return;
    const vector_2d pos = o->getScreenPos(0);
    float bottom = pos.y;
    if (auto* look = static_cast<Appearance*>(o->getAppearance())) bottom = look->lowerRightY;
    atX = double(pos.x) - double(width() / 2);
    switch (o->objectClass) {
      case 2:
        atY = double(bottom) + 7.0;
        break;
      case 3:
      case 0x10:
      case 0x1b:
        atY = double(bottom) + 10.0;
        break;
      default:
        atY = bottom;
        break;
    }
  }
  const int32_t newY = crt_ftol(atY);
  moveTo(crt_ftol(atX), newY, 0);
  aObject::display();
}

void aFloatHelp::SetHelpText(const char* newText) {
  if (std::strlen(newText) < 0x40) {
    std::strcpy(text, newText);
  } else {
    std::strncpy(text, newText, 0x3f);
    // FIX (A): docs/fixes.md (aFloatHelp::SetHelpText).
    text[0x3f] = 0;
  }
  if (lineFont != nullptr) {
    int16_t lines = 1;
    for (const char* p = std::strchr(newText, '\n'); p != nullptr; p = std::strchr(p + 1, '\n')) lines++;
    lineFont->scale = 1.0f;
    lineFont->scaled = 0;
    const int32_t w = lineFont->printWidth(text, -1) + 4;
    bool same = false;
    if (width() == w) {
      int32_t perLine = 6;
      if (lineFont->scaled != 0) perLine = int16_t(crt_ftol(std::floor(double(lineFont->scale) * 6.0)));
      same = height() == int32_t(lines) * perLine;
    }
    if (!same) {
      const int32_t h = (int32_t(lineHeight(lineFont)) + 2) * int32_t(lines);
      resize(lineFont->printWidth(text, -1) + 4, h);
    }
  }
  draw();
}
