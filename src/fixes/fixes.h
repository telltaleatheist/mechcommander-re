#pragma once
// The rebuild's switch for the fixes that change play against the original: the FIX (bug)s (docs/fixes.md, "The
// bug-fix switch"). Not original code. On for players; the settings file (mcg.cfg's bugfixes) or --original turns
// it off. The probe library turns it off, so the differential tests check the original path.
#include <string>

namespace mcfix {

struct Options {
  bool bugFixes = true;  // every FIX (bug) that changes what a player sees or hears
};

inline Options& options() {
  static Options o;
  return o;
}

inline bool bugFixes() { return options().bugFixes; }

// The rebuild's settings file (mcg.cfg in the player's write folder): lines of `name = value`, `#` starting a
// comment. Read: bugfixes (0 or 1). A missing file changes nothing; false when it is there and can't be read whole
// (a bad line is skipped and reported on stderr).
bool readSettings(const std::string& path);

}  // namespace mcfix
