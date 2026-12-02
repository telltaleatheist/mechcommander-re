// FIX (A): the shell's window, messages and screen on SDL 3 (gui/display.h, docs/shell.md).
#include "frontend/sdl/display_sdl.h"

#include <SDL3/SDL.h>

#include <deque>
#include <vector>

#include "gui/asystem.h"
#include "gui/display.h"

namespace sdlfe {

namespace {
SDL_Window* window = nullptr;
SDL_Renderer* renderer = nullptr;
SDL_Texture* texture = nullptr;
int32_t texWidth = 0, texHeight = 0;
std::vector<uint32_t> argb;
std::deque<DisplayMessage> posted;  // PostQuitMessage's WM_QUIT, and the messages DefWindowProc sends
bool videoStarted = false;

bool open(const char* title, int32_t width, int32_t height, bool fullScreen) {
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    SDL_Log("mcg: SDL_Init failed: %s", SDL_GetError());
    return false;
  }
  videoStarted = true;
  posted.clear();
  if (!SDL_CreateWindowAndRenderer(title, width, height, SDL_WINDOW_RESIZABLE, &window, &renderer)) {
    SDL_Log("mcg: no window: %s", SDL_GetError());
    return false;
  }
  SDL_SetRenderVSync(renderer, 1);
  // The game's screen scaled to the window, its shape kept (a window sized other than the screen).
  SDL_SetRenderLogicalPresentation(renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
  texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
  if (!texture) {
    SDL_Log("mcg: no screen texture: %s", SDL_GetError());
    return false;
  }
  SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
  texWidth = width;
  texHeight = height;
  argb.assign(size_t(width) * size_t(height), 0);
  if (fullScreen) SDL_SetWindowFullscreen(window, true);
  return true;
}

void setFullScreen(bool on) {
  if (window) SDL_SetWindowFullscreen(window, on);
}

void close() {
  if (texture) SDL_DestroyTexture(texture);
  if (renderer) SDL_DestroyRenderer(renderer);
  if (window) SDL_DestroyWindow(window);
  texture = nullptr;
  renderer = nullptr;
  window = nullptr;
  posted.clear();
  if (videoStarted) SDL_QuitSubSystem(SDL_INIT_VIDEO);
  videoStarted = false;
}

// The 8-bit screen through its colors (blue, green, red, unused) into the texture, then shown.
void present(const uint8_t* pixels, int32_t width, int32_t height, const uint8_t* colors) {
  if (!renderer || !texture || !pixels || width != texWidth || height != texHeight) return;
  uint32_t lut[256];
  for (int i = 0; i < 256; ++i) {
    const uint8_t* c = colors + i * 4;
    lut[i] = uint32_t(c[2]) << 16 | uint32_t(c[1]) << 8 | c[0];
  }
  const size_t n = size_t(width) * size_t(height);
  for (size_t i = 0; i < n; ++i) argb[i] = lut[pixels[i]];
  SDL_UpdateTexture(texture, nullptr, argb.data(), width * 4);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  SDL_RenderTexture(renderer, texture, nullptr, nullptr);
  SDL_RenderPresent(renderer);
}

// An SDL event as the window message Windows would have sent; false for one the game never saw.
bool translate(const SDL_Event& e, DisplayMessage* m) {
  switch (e.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      *m = DisplayMessage{WM_CLOSE, 0, 0};
      return true;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
      *m = DisplayMessage{WM_ACTIVATEAPP, 1, 0};
      return true;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
      *m = DisplayMessage{WM_ACTIVATEAPP, 0, 0};
      return true;
    case SDL_EVENT_WINDOW_EXPOSED:
      *m = DisplayMessage{WM_PAINT, 0, 0};
      return true;
    case SDL_EVENT_WINDOW_MOVED:
      *m = DisplayMessage{WM_MOVE, 0, intptr_t((uint32_t(e.window.data2) & 0xffff) << 16 | (uint32_t(e.window.data1) & 0xffff))};
      return true;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
      *m = DisplayMessage{WM_SIZE, 0, intptr_t((uint32_t(e.window.data2) & 0xffff) << 16 | (uint32_t(e.window.data1) & 0xffff))};
      return true;
    case SDL_EVENT_KEY_DOWN:
      if ((e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) && (e.key.mod & SDL_KMOD_ALT)) {
        *m = DisplayMessage{WM_SYSKEYDOWN, 0xd, 0};
        return true;
      }
      if (e.key.key == SDLK_ESCAPE) {  // the rest of the keys: MC1-39
        *m = DisplayMessage{WM_KEYDOWN, 0x1b, 0};
        return true;
      }
      return false;
    default:
      return false;
  }
}

bool peekMessage(DisplayMessage* m) {
  if (!posted.empty()) {
    *m = posted.front();
    posted.pop_front();
    return true;
  }
  SDL_Event e;
  while (SDL_PollEvent(&e))
    if (translate(e, m)) return true;
  return false;
}

void waitMessage() {
  if (posted.empty()) SDL_WaitEvent(nullptr);
}

void postQuit() { posted.push_back(DisplayMessage{WM_QUIT, 0, 0}); }

// DefWindowProc: closing the window destroys it, and the window gets WM_DESTROY.
intptr_t defWindowProc(uint32_t message, uintptr_t, intptr_t) {
  if (message == WM_CLOSE) WndProc(WM_DESTROY, 0, 0);
  return 0;
}

uint64_t counter() { return SDL_GetPerformanceCounter(); }
uint64_t frequency() { return SDL_GetPerformanceFrequency(); }
void sleep(uint32_t ms) { SDL_Delay(ms); }
void beep() {}  // MessageBeep: no system beep here
}  // namespace

void useSdlDisplay() {
  display = Display{open, setFullScreen, close, present, peekMessage, waitMessage, postQuit, defWindowProc,
                    counter, frequency, sleep, beep};
}

}  // namespace sdlfe
