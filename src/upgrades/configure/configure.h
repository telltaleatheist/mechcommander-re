#pragma once
// UPGRADE (settings without the game, BT-133): docs/setup-menu.md
#include <string>

namespace upgrades::configure {

// `--setup --configure`: the kit's settings window (rekit/sdl/configure.h) with the in-game menu's DISPLAY settings,
// each saved for the game's next start; no game started. `user` the write folder, `gameDir` the game folder set up
// (its prefs.cfg read when the write folder has none; may be empty). The kit's exit (rekit/status.h).
int run(const std::string& user, const std::string& gameDir);

// prefs.cfg's DirectDraw (the original's "b DirectDraw=TRUE"; the setup's "b DirectDraw = T"): 1 on (fullscreen), 0 off,
// -1 none.
int directDraw(const std::string& text);
// `text` with DirectDraw set (its line replaced, else added after [MechCommander]); empty when it has neither.
std::string withDirectDraw(const std::string& text, bool on);

}  // namespace upgrades::configure
