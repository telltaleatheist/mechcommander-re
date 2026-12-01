// The mcg program: the SDL3 front end's entry point.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "build_info.h"
#include "frontend/sdl/app.h"

namespace {

void usage() {
  std::printf(
      "%s %s\n"
      "\n"
      "  mcg               start the game\n"
      "  mcg --frames N    quit by itself after N frames (tests)\n"
      "  mcg --version     print the version and quit\n"
      "  mcg --help        this text\n",
      mcg::program_name(), mcg::version());
}

}  // namespace

int main(int argc, char** argv) {
  sdlfe::AppOptions options;
  for (int i = 1; i < argc; ++i) {
    const char* a = argv[i];
    if (std::strcmp(a, "--version") == 0) {
      std::printf("%s %s (build %d)\n", mcg::program_name(), mcg::version(), mcg::build_number());
      return 0;
    }
    if (std::strcmp(a, "--help") == 0 || std::strcmp(a, "-h") == 0) {
      usage();
      return 0;
    }
    if (std::strcmp(a, "--frames") == 0 && i + 1 < argc) {
      options.frames = std::atoi(argv[++i]);
      if (options.frames <= 0) {
        std::fprintf(stderr, "mcg: --frames takes a number above 0\n");
        return 2;
      }
      continue;
    }
    std::fprintf(stderr, "mcg: unknown option %s (mcg --help)\n", a);
    return 2;
  }
  return sdlfe::run_app(options);
}
