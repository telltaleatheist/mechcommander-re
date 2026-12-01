#include "frontend/sdl/app.h"

#include <SDL3/SDL.h>

#include "build_info.h"

namespace sdlfe {

namespace {
// A placeholder size until the original's display setup is ported (its modes are read from the exe then).
constexpr int kWidth = 640;
constexpr int kHeight = 480;
}  // namespace

int run_app(const AppOptions& options) {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    SDL_Log("mcg: SDL_Init failed: %s", SDL_GetError());
    return 1;
  }
  SDL_Window* window = nullptr;
  SDL_Renderer* renderer = nullptr;
  if (!SDL_CreateWindowAndRenderer(mcg::program_name(), kWidth, kHeight, 0, &window, &renderer)) {
    SDL_Log("mcg: no window: %s", SDL_GetError());
    SDL_Quit();
    return 1;
  }
  const bool vsync = SDL_SetRenderVSync(renderer, 1);

  bool running = true;
  for (int frame = 0; running; ++frame) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) running = false;
      if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) running = false;
    }
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderPresent(renderer);
    if (options.frames > 0 && frame + 1 >= options.frames) running = false;
    if (!vsync) SDL_Delay(16);  // no vsync (the dummy driver): about 60 frames a second
  }

  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}

}  // namespace sdlfe
