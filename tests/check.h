#pragma once
#include <cstdio>
#include <functional>
#include <vector>

// A minimal test runner, the BattleTech rebuilds' own: no dependencies, so the tests build anywhere the game does.
// Each test prints "ok   <name>" or "FAIL <name>", the lines tools/test_ledger.py records (docs/testing.md).
namespace check {

struct Test {
  const char* name;
  std::function<void()> fn;
};
std::vector<Test>& registry();
extern int failures;

struct Register {
  Register(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

}  // namespace check

// The tests' scratch root: <build>/test-tmp/<pid>, one per process, so suites run at once never share a folder;
// made at the first ask, removed at exit. Tests write only here, never in the player's folders.
const char* mcg_test_tmp();
#define MCG_TEST_TMP mcg_test_tmp()

#define CHECK_CAT2(a, b) a##b
#define CHECK_CAT(a, b) CHECK_CAT2(a, b)
#define TEST(name)                                                     \
  static void name();                                                  \
  static check::Register CHECK_CAT(reg_, name)(#name, name);           \
  static void name()
#define EXPECT(cond)                                                                   \
  do {                                                                                 \
    if (!(cond)) {                                                                     \
      std::printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);                  \
      ++check::failures;                                                               \
    }                                                                                  \
  } while (0)
