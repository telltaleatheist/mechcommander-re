#pragma once
// FIX (bug): docs/fixes.md, "The bug-fix switch".
#include <string>

namespace mcfix {

struct Options {
  bool bugFixes = true;  // FIX (bug): docs/fixes.md, "The bug-fix switch"
};

inline Options& options() {
  static Options o;
  return o;
}

inline bool bugFixes() { return options().bugFixes; }

bool readSettings(const std::string& path);

}  // namespace mcfix
