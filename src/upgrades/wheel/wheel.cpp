// UPGRADE (mouse wheel): docs/mouse-wheel.md
#include "upgrades/wheel/wheel.h"

#include <cstdio>
#include <fstream>
#include <vector>

#include "gui/asystem.h"
#include "gui/events.h"
#include "gui/mouse.h"
#include "gui/scrlpane.h"
#include "logistics/loggen.h"

namespace upgrades::wheel {

namespace {
float pending = 0.0f;

void arrow(ScrollPane* pane, bool up) {
  aEvent e;
  e.clear();
  e.type = EVENT_LEFT_DOWN;
  e.left = 0xff;
  e.x = pane->globalX() + pane->width() - 1;
  e.y = up ? pane->globalY() : pane->globalY() + pane->height() - 1;
  e.object = pane;
  pane->handleEvent(&e);
  e.type = EVENT_LEFT_UP;
  e.left = 0;
  pane->handleEvent(&e);
}
}  // namespace

bool& enabled() {
  static bool on = kDefaultOn;
  return on;
}

bool readLine(const std::string& name, const std::string& value) {
  if (name != "mouse_wheel") return false;
  if (value == "0" || value == "1")
    enabled() = value == "1";
  else
    std::fprintf(stderr, "mcg: mouse_wheel %s not understood (0 or 1)\n", value.c_str());
  return true;
}

bool save(const std::string& path, bool value) {
  std::vector<std::string> lines;
  {
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
      std::string bare = line.substr(0, line.find('#'));
      bare.erase(0, bare.find_first_not_of(" \t"));
      const bool ours = bare.compare(0, 11, "mouse_wheel") == 0 &&
                        (bare.size() == 11 || bare[11] == ' ' || bare[11] == '\t' || bare[11] == '=');
      if (!ours) lines.push_back(line);
    }
  }
  if (value != kDefaultOn) lines.push_back(std::string("mouse_wheel = ") + (value ? "1" : "0"));
  std::ofstream out(path, std::ios::trunc);
  for (const std::string& l : lines) out << l << '\n';
  return bool(out);
}

void add(float y) {
  if (enabled()) pending += y;
}

int32_t take() {
  const int32_t whole = int32_t(pending);
  pending -= float(whole);
  return whole;
}

void reset() { pending = 0.0f; }

bool scroll(aObject* at, int32_t notches) {
  if (notches == 0) return false;
  const bool up = notches > 0;
  const int32_t count = up ? notches : -notches;
  for (aObject* o = at; o; o = o->parent) {
    if (auto* pane = dynamic_cast<ScrollPane*>(o)) {
      if (!pane->lport()) return false;
      for (int32_t i = 0; i < count; ++i) arrow(pane, up);
      return true;
    }
    if (auto* text = dynamic_cast<lScrollTextObject*>(o)) {
      if (!text->lport()) return false;
      for (int32_t i = 0; i < count; ++i) text->ReceiveClick(up ? -1 : 1, 0);
      return true;
    }
  }
  return false;
}

void deliver() {
  const int32_t notches = take();
  if (notches == 0 || !application || !events.screenWindow) return;
  if (application->grabbedObject()) return;
  aObject* target = events.screenWindow->findObject(mouse.AG_mouseX, mouse.AG_mouseY);
  if (aObject* modal = application->modalObject()) {
    aObject* o = target;
    while (o && o != modal) o = o->parent;
    if (o != modal) return;
  }
  scroll(target, notches);
}

}  // namespace upgrades::wheel
