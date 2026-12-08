#include "check.h"
#include "testnames.h"

// MCG_TEST and MCG_SKIP name tests whole: a name that begins or ends another's matches only itself.
TEST(testnames_whole_names_only) {
  EXPECT(test_name_listed("diff_scninit_world", "diff_scninit_world"));
  EXPECT(!test_name_listed("diff_scninit_world", "diff_scninit_world_all"));
  EXPECT(!test_name_listed("diff_scninit_world_all", "diff_scninit_world"));
  EXPECT(!test_name_listed("world", "diff_scninit_world"));
  EXPECT(!test_name_listed("diff_scninit", "diff_scninit_world"));
}

TEST(testnames_lists_and_empties) {
  EXPECT(test_name_listed("a,b,c", "a") && test_name_listed("a,b,c", "b") && test_name_listed("a,b,c", "c"));
  EXPECT(!test_name_listed("a,b,c", "d") && !test_name_listed("a,b,c", "ab") && !test_name_listed("a,b,c", "a,b"));
  EXPECT(test_name_listed(",a,,b,", "a") && test_name_listed(",a,,b,", "b") && !test_name_listed(",a,,b,", ""));
  EXPECT(!test_name_listed("", "a") && !test_name_listed(nullptr, "a") && !test_name_listed("a", nullptr));
}
