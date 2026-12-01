// The differential tests, one TEST per script in tests/differential, so they run through the test ledger
// (docs/testing.md). Each script runs on MCG_PYTHON (the .venv with Unicorn) with the build's probe library, and
// passes when it exits 0. They need the player's MCX.EXE (game/install or game/disc, or MCG_EXE).
#include <cstdlib>
#include <string>

#include "check.h"
#include "probe_link.h"

namespace {

bool run_script(const char* name) {
  probe_link();  // the probe is linked in: its code is in this binary's fingerprint
  std::string env = std::string("MCG_PROBE=") + MCG_PROBE_PATH;
#if defined(_WIN32)
  _putenv(env.c_str());
#else
  setenv("MCG_PROBE", MCG_PROBE_PATH, 1);
#endif
  std::string cmd = std::string("\"") + MCG_PYTHON + "\" -I \"" + MCG_SOURCE_DIR + "/tests/differential/" + name + "\"";
#if defined(_WIN32)
  cmd = "\"" + cmd + "\"";  // cmd.exe strips one pair of quotes around the whole line
#endif
  return std::system(cmd.c_str()) == 0;
}

}  // namespace

// Each TEST written out: the test ledger finds the tests by their TEST(name) lines.
TEST(diff_fpu_default) { EXPECT(run_script("test_fpu_default.py")); }
TEST(diff_cvmath_dot) { EXPECT(run_script("test_cvmath_dot.py")); }
TEST(diff_lzdecomp) { EXPECT(run_script("test_lzdecomp.py")); }
TEST(diff_fastfile) { EXPECT(run_script("test_fastfile.py")); }
TEST(diff_file_open) { EXPECT(run_script("test_file_open.py")); }
TEST(diff_fastfile_all) { EXPECT(run_script("test_fastfile_all.py")); }
