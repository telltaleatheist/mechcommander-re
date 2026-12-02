// The program as a player starts it, on SDL's dummy video and audio (CTest sets them; set here too for a run outside
// CTest, so no window shows and nothing plays): docs/shell.md.
#include <SDL3/SDL.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "Color/Color.h"
#include "Lib/File.h"
#include "Lib/Heap.h"
#include "Lib/ffile.h"
#include "Lib/writefolder.h"
#include "Vfx/vfx.h"
#include "check.h"
#include "frontend/sdl/app.h"
#include "frontend/sdl/display_sdl.h"
#include "gui/asystem.h"
#include "gui/debugstart.h"
#include "main.h"

namespace {

namespace fs = std::filesystem;
const char* const kGif = "data\\palette\\palettex.gif";  // the game's one full-screen GIF (MISC.FST)

void headless() {
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
  SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
}

std::string install() { return std::string(MCG_GAME_DIR) + "/install"; }

std::vector<uint8_t> readAll(const std::string& name) {
  std::ifstream in(name, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// What the screen should hold: the GIF drawn at the top left of a 640x480 screen wiped to 0, its colors (6-bit),
// and the game palette (6-bit) the screenshot's colors come from. Read here, apart from the program.
struct Expected {
  std::vector<uint8_t> pixels = std::vector<uint8_t>(640 * 480, 0);
  uint8_t gifColors[0x300] = {};
  std::vector<uint8_t> gamePalette;
};

Expected expected() {
  Expected e;
  const fs::path before = fs::current_path();
  fs::current_path(install());
  openFastFiles();
  systemHeap = new UserHeap;
  systemHeap->init(0x100000, "SystemHeap");
  {
    File f;
    EXPECT(f.open(kGif, READ, 50) == 0);
    std::vector<uint8_t> gif(f.fileSize());
    f.read(gif.data(), uint32_t(gif.size()));
    f.close();
    std::vector<uint8_t> work(0x502e);
    WINDOW w{e.pixels.data(), 639, 479, nullptr, nullptr};
    PANE p{&w, 0, 0, 639, 479};
    VFX_GIF_draw(&p, gif.data(), work.data(), uint32_t(gif.size()));
    VFX_GIF_palette(gif.data(), e.gifColors, uint32_t(gif.size()));
    Palette palette;
    palette.init();
    std::strcpy(palettePath, "data\\palette\\");
    EXPECT(palette.init("palette") == 0);
    e.gamePalette.assign(palette.rgb, palette.rgb + palette.numColors * 3);
    palette.destroy();
  }
  systemHeap->destroy();
  delete systemHeap;
  systemHeap = nullptr;
  FastFileFini();
  numFastFiles = maxFastFiles = 0;
  fs::current_path(before);
  return e;
}

}  // namespace

// mcg's debug start: the program starts in the game's folder, opens its 640x480 window, shows the GIF with its colors,
// takes a screenshot through writeTGA8Bit at frame 2 into the write folder, and quits by itself after 4 frames. The
// screenshot is the expected picture with the game palette's colors (the original's screenshots always take those).
TEST(mcg_shows_a_picture_and_screenshots) {
  headless();
  const Expected want = expected();
  const std::string dir = std::string(MCG_TEST_TMP) + "/mcg_shows";
  sdlfe::AppOptions o;
  o.gameDir = install();
  o.writeDir = dir;
  o.showGif = kGif;
  o.frames = 4;
  o.screenshotFrame = 2;
  EXPECT(sdlfe::run_app(o) == 0);
  EXPECT(SDL_WasInit(0) == 0);  // everything shut down again
  EXPECT(fs::exists(dir + "/scrn0001.tga"));
  EXPECT(!fs::exists(dir + "/scrn0002.tga"));
  const std::vector<uint8_t> tga = readAll(dir + "/scrn0001.tga");
  EXPECT(tga.size() == 18 + 768 + 640 * 480);
  if (tga.size() != 18 + 768 + 640 * 480) return;
  EXPECT(tga[1] == 1 && tga[2] == 1 && tga[16] == 8);  // color-mapped, 8 bits
  EXPECT((tga[12] | tga[13] << 8) == 640 && (tga[14] | tga[15] << 8) == 480);
  int colorsWrong = 0, pixelsWrong = 0;
  for (int i = 0; i < 256; ++i) {
    const auto c = [&](int k) { return size_t(i * 3 + k) < want.gamePalette.size() ? want.gamePalette[i * 3 + k] : 0; };
    if (tga[18 + i * 3] != uint8_t(c(2) << 2) || tga[19 + i * 3] != uint8_t(c(1) << 2) ||
        tga[20 + i * 3] != uint8_t(c(0) << 2))
      ++colorsWrong;
  }
  for (size_t i = 0; i < want.pixels.size(); ++i) pixelsWrong += tga[18 + 768 + i] != want.pixels[i];
  EXPECT(colorsWrong == 0);
  EXPECT(pixelsWrong == 0);
}

// The screen as the window shows it, frame by frame: the picture from the first frame, and its colors once the
// palette activatePalette held goes up after that frame (colors 10..245; 0..9 and 246..255 stay Windows' own).
TEST(mcg_screen_and_its_colors) {
  headless();
  const Expected want = expected();
  static std::vector<std::vector<uint8_t>> frames, colors;
  frames.clear();
  colors.clear();
  const fs::path before = fs::current_path();
  fs::current_path(install());
  const std::string dir = std::string(MCG_TEST_TMP) + "/mcg_screen";
  fs::create_directories(dir);
  setWriteFolder(dir);
  EXPECT(loadStringResources("MCX.EXE"));
  sdlfe::useSdlDisplay();
  static void (*sdlPresent)(const uint8_t*, int32_t, int32_t, const uint8_t*) = nullptr;
  sdlPresent = display.present;
  display.present = [](const uint8_t* pixels, int32_t w, int32_t h, const uint8_t* c) {
    frames.emplace_back(pixels, pixels + size_t(w) * size_t(h));
    colors.emplace_back(c, c + 1024);
    sdlPresent(pixels, w, h, c);
  };
  DebugStart d;
  d.gif = kGif;
  d.frames = 3;
  installDebugStart(d);
  char line[] = "";
  EXPECT(WinMain(line) == 0);
  display = headlessDisplay();
  gameHooks = GameHooks{};
  setWriteFolder("");
  fs::current_path(before);
  SDL_Quit();
  // Start's own frame, the fade's steps, then the run's: the last is the picture with the GIF's colors.
  EXPECT(frames.size() >= 4);
  if (frames.empty()) return;
  EXPECT(frames.back() == want.pixels);
  const std::vector<uint8_t>& last = colors.back();
  static const uint8_t windows[20][3] = {
      {0, 0, 0},       {128, 0, 0},     {0, 128, 0},     {128, 128, 0},   {0, 0, 128},
      {128, 0, 128},   {0, 128, 128},   {192, 192, 192}, {192, 220, 192}, {166, 202, 240},
      {255, 251, 240}, {160, 160, 164}, {128, 128, 128}, {255, 0, 0},     {0, 255, 0},
      {255, 255, 0},   {0, 0, 255},     {255, 0, 255},   {0, 255, 255},   {255, 255, 255},
  };
  int wrong = 0;
  for (int i = 0; i < 256; ++i) {
    uint8_t r, g, b;
    if (i >= 10 && i < 246) {
      r = uint8_t(want.gifColors[i * 3] << 2), g = uint8_t(want.gifColors[i * 3 + 1] << 2),
      b = uint8_t(want.gifColors[i * 3 + 2] << 2);
    } else {
      const uint8_t* s = windows[i < 10 ? i : i - 236];
      r = s[0], g = s[1], b = s[2];
    }
    wrong += last[i * 4] != b || last[i * 4 + 1] != g || last[i * 4 + 2] != r;
  }
  EXPECT(wrong == 0);
}

// The game's own command line reaches ParseCommandLine: "-mission 12" sets the mission number.
TEST(mcg_passes_the_game_its_command_line) {
  headless();
  sdlfe::AppOptions o;
  o.gameDir = install();
  o.writeDir = std::string(MCG_TEST_TMP) + "/mcg_line";
  o.frames = 1;
  o.commandLine = "-mission 12";
  shell.globalGameSegment = 0;
  EXPECT(sdlfe::run_app(o) == 0);
  EXPECT(shell.globalGameSegment == 12);
  shell.globalGameSegment = 0;
}
