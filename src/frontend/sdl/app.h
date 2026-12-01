#pragma once

// The SDL3 front end's program: the window, the message pump and the frame. For now an empty window; the original's
// main loop takes its place once it is ported (docs/README.md).
namespace sdlfe {

struct AppOptions {
  // Quit by itself after this many frames (0: run until the window is closed). The tests and CI use it.
  int frames = 0;
};

// Opens the window, runs until it is closed (or for options.frames frames), and closes it. Returns the exit code.
int run_app(const AppOptions& options);

}  // namespace sdlfe
