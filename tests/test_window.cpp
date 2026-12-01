#include <SDL3/SDL.h>

#include "check.h"
#include "frontend/sdl/app.h"

// The program opens its window, draws and quits by itself, on SDL's dummy video driver (CTest sets it; set here too
// for a run outside CTest, so no window shows on the screen).
TEST(window_opens_and_quits) {
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
  sdlfe::AppOptions options;
  options.frames = 3;
  EXPECT(sdlfe::run_app(options) == 0);
  EXPECT(SDL_WasInit(0) == 0);  // everything shut down again
}
