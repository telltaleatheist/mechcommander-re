// UPGRADE (settings without the game, BT-133): docs/setup-menu.md
#include "upgrades/configure/configure.h"

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "build_info.h"
#include "fixes/fixes.h"
#include "frontend/sdl/launcher.h"
#include "frontend/sdl/setup.h"
#include "rekit/sdl/configure.h"
#include "rekit/status.h"
#include "upgrades/wheel/wheel.h"
#include "upgrades/widescreen/widescreen.h"

namespace upgrades::configure {

namespace {
namespace fs = std::filesystem;
namespace ws = upgrades::widescreen;

constexpr const char* kLater = "Takes effect when the game starts.";
int window = 1, shape = 0;

std::string lowered(std::string s) {
  for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// The DirectDraw line's start and end in `text`, or npos.
size_t findLine(const std::string& text, size_t* end) {
  for (size_t at = 0; at < text.size();) {
    size_t eol = text.find_first_of("\r\n", at);
    if (eol == std::string::npos) eol = text.size();
    std::string bare = text.substr(at, eol - at);
    bare.erase(0, bare.find_first_not_of(" \t"));
    if (bare.size() > 1 && (bare[0] == 'b' || bare[0] == 'B') && (bare[1] == ' ' || bare[1] == '\t')) {
      std::string name = bare.substr(2);
      name.erase(0, name.find_first_not_of(" \t"));
      if (lowered(name.substr(0, 10)) == "directdraw" && name.find('=') != std::string::npos &&
          name.substr(10, name.find('=') - 10).find_first_not_of(" \t") == std::string::npos) {
        *end = eol;
        return at;
      }
    }
    at = eol + 1;
  }
  return std::string::npos;
}

std::string readFile(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  if (!in) return {};
  std::stringstream all;
  all << in.rdbuf();
  return all.str();
}

// prefs.cfg in `dir`, in any case.
fs::path prefsIn(const std::string& dir) {
  std::error_code ec;
  if (dir.empty()) return {};
  for (const auto& e : fs::directory_iterator(dir, ec))
    if (lowered(e.path().filename().string()) == "prefs.cfg" && e.is_regular_file(ec)) return e.path();
  return {};
}
}  // namespace

int directDraw(const std::string& text) {
  size_t end = 0;
  const size_t at = findLine(text, &end);
  if (at == std::string::npos) return -1;
  std::string v = text.substr(text.find('=', at) + 1, end - text.find('=', at) - 1);
  v.erase(0, v.find_first_not_of(" \t"));
  return !v.empty() && (v[0] == 't' || v[0] == 'T' || v[0] == '1') ? 1 : 0;
}

std::string withDirectDraw(const std::string& text, bool on) {
  const std::string line = std::string("b DirectDraw=") + (on ? "TRUE" : "FALSE");
  std::string out = text;
  size_t end = 0;
  if (const size_t at = findLine(text, &end); at != std::string::npos) return out.replace(at, end - at, line);
  const size_t block = out.find("[MechCommander]");
  if (block == std::string::npos) return {};
  size_t after = out.find('\n', block);
  after = after == std::string::npos ? out.size() : after + 1;
  return out.insert(after, line + "\r\n");
}

int run(const std::string& user, const std::string& gameDir) {
  const std::string cfg = (fs::path(user) / "mcg.cfg").string();
  const fs::path prefs = fs::path(user) / "prefs.cfg";
  std::error_code ec;
  fs::create_directories(user, ec);
  if (!mcfix::readSettings(cfg)) std::fprintf(stderr, "configure: mcg.cfg in the write folder couldn't be read\n");
  // The window mode's file: the write folder's prefs.cfg (the game reads it first), else the game folder's.
  const fs::path from = fs::exists(prefs, ec) ? prefs : prefsIn(gameDir);
  const std::string prefsText = from.empty() ? std::string() : readFile(from);
  window = directDraw(prefsText) == 0 ? 0 : 1;  // none read: the original's default, fullscreen
  shape = ws::settings().off ? 1 : 0;

  rekit::sdl::MenuHooks h;
  h.title = "MechCommander Gold";
  h.version = sdlfe::launcher::program_version(mcg::version());
  h.user_folder = user;
  h.settings = {cfg};
  h.reset_settings = [cfg] {
    std::error_code e;
    fs::remove(cfg, e);
    if (e) return false;
    ws::settings() = {}, upgrades::wheel::enabled() = upgrades::wheel::kDefaultOn, shape = 0;
    return true;
  };
  rekit::sdl::DisplaySetting shapeSetting;
  shapeSetting.label = "Screen shape";
  shapeSetting.choices = {"Fit my screen", "Original 4:3"};
  shapeSetting.current = [] { return shape; };
  shapeSetting.choose = [cfg](int c) {
    if (!ws::save(cfg, c == 0 ? ws::Settings{} : ws::Settings{0, 0, true})) return std::string("Could not save it in mcg.cfg.");
    shape = c;
    return std::string(kLater);
  };
  h.display.push_back(shapeSetting);
  if (!prefsText.empty() && !withDirectDraw(prefsText, true).empty()) {  // none before the game is set up
    rekit::sdl::DisplaySetting mode;
    mode.label = "Window";
    mode.choices = {"Window", "Fullscreen"};
    mode.current = [] { return window; };
    mode.choose = [prefs, from](int c) {
      const std::string text = withDirectDraw(readFile(fs::exists(prefs) ? prefs : from), c == 1);
      std::ofstream out(prefs, std::ios::binary | std::ios::trunc);
      out << text;
      if (text.empty() || !out) return std::string("Could not save it in prefs.cfg.");
      window = c;
      return std::string(kLater);
    };
    h.display.push_back(mode);
  }
  rekit::sdl::DisplaySetting wheel;  // UPGRADE (mouse wheel): docs/mouse-wheel.md
  wheel.label = "Mouse wheel";
  wheel.choices = {"Scrolls lists", "Off"};
  wheel.current = [] { return upgrades::wheel::enabled() ? 0 : 1; };
  wheel.choose = [cfg](int c) {
    if (!upgrades::wheel::save(cfg, c == 0)) return std::string("Could not save it in mcg.cfg.");
    upgrades::wheel::enabled() = c == 0;
    return std::string(kLater);
  };
  h.display.push_back(wheel);
  h.log = [](const std::string& line) { std::fprintf(stderr, "configure: %s\n", line.c_str()); };
  return rekit::sdl::run_configure(std::move(h), sdlfe::setup::theme());
}

}  // namespace upgrades::configure
