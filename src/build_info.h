#pragma once

// Ours: which build this is, for --version, the log and (later) --status. Not from the original.
namespace mcg {

// The rebuild's version: git's describe at configure time (a v tag, or the commit), "unknown" outside git.
const char* version();
// The number of commits in the build, a plain count that only grows.
int build_number();
// The game's name as the program shows it.
const char* program_name();

}  // namespace mcg
