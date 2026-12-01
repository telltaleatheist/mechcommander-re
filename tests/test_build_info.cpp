#include <cstring>
#include <filesystem>

#include "build_info.h"
#include "check.h"

// The version is set at configure time and never empty; "unknown" only outside git.
TEST(build_info_version_is_set) {
  EXPECT(mcg::version() != nullptr);
  EXPECT(std::strlen(mcg::version()) > 0);
  EXPECT(mcg::build_number() >= 0);
  EXPECT(std::strcmp(mcg::program_name(), "MechCommander Gold Rebuild") == 0);
}

// The tests' scratch folder exists, is the process's own, and is under the build folder.
TEST(test_tmp_is_made) {
  namespace fs = std::filesystem;
  const fs::path tmp = MCG_TEST_TMP;
  EXPECT(fs::is_directory(tmp));
  EXPECT(tmp.parent_path().filename() == "test-tmp");
}
