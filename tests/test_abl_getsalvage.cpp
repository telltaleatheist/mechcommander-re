// A mission script that calls getsalvage by its name (docs/abl.md, "getsalvage"): its compiler skips the token
// after the second comma, so the run would read the first array's symbol pointer one byte off, outside anything
// of ABL's. The port stops the script there with ABL's runtime error (FIX (A)), as the differential test checks
// against the original's fault; under the address sanitizer, the stop reads nothing outside ABL's memory.
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>

#include "Lib/Heap.h"
#include "abl/ablgen.h"
#include "check.h"
#include "main.h"

namespace {
struct ScriptStop {};
std::string stopText;

// Fatal (through AssertTest's dialog) unwinds to the test, as in the probe.
void hooks() {
  assertHooks.stopMovies = [] {};
  assertHooks.symbolFromAddress = [](uint32_t) { return ""; };
  assertHooks.locationFromAddress = [](uint32_t) { return ""; };
  assertHooks.captureAddress = []() -> uint32_t { return 0; };
  assertHooks.initStackWalk = [] {};
  assertHooks.walkStack = []() -> uint32_t { return 0; };
  assertHooks.processorDetails = [](FixedLengthString&) {};
  assertHooks.machineDetails = [](FixedLengthString&) {};
  assertHooks.gameDetails = [](FixedLengthString&) {};
  assertHooks.hideCursor = [] {};
  assertHooks.showDialog = [](const char* report, uint32_t) {
    stopText = report;
    throw ScriptStop{};
  };
}

// The script compiled and run as the game does (the mission's module, stepped): how it stopped ("" when it ran
// through). ABL closed after, its files counted closed as the game's end leaves them.
std::string run(const char* call) {
  namespace fs = std::filesystem;
  const fs::path folder = fs::path(MCG_TEST_TMP) / "abl-getsalvage";
  fs::create_directories(folder);
  const fs::path saved = fs::current_path();
  fs::current_path(folder);
  if (FILE* f = std::fopen("game.abl", "w")) {
    std::fprintf(f,
                 "module Game : integer;\nvar\n    integer x;\n    integer[24] res;\n    integer[8] a;\n"
                 "    integer[8] g;\ncode\n    res[0] = 77;\n    %s;\n    res[1] = 78;\nendmodule.\n",
                 call);
    std::fclose(f);
  }
  UserHeap system;
  UserHeap* savedSystem = systemHeap;
  EXPECT(system.init(0x100000, nullptr) == 0);
  systemHeap = &system;
  stopText.clear();
  try {
    ABLi_init(1023999, 511999, 307199, 20479, 51199, 200, 1000, nullptr, 0, 0, 0);
    char name[] = "game.abl";
    int32_t errors = 0, lines = 0, files = 0;
    int32_t handle = ABLi_preProcess(name, &errors, &lines, &files, 0);
    EXPECT(handle >= 0 && errors == 0);
    AblAddr address = ABLModule::operator_new(sizeof(ABLModule));
    ABLModule* m = ABLModule::at(address);
    m->id = -1;
    m->name[0] = 0;
    m->handle = -1;
    m->staticData = 0;
    m->initCalled = 0;
    m->watchManager = m->breakPointManager = 0;
    m->trace = m->step = m->traceEntry = m->traceExit = 0;
    EXPECT(m->init(handle) == 0);
    m->setName("Game");
    m->step = 1;
    m->execute(0);
  } catch (const ScriptStop&) {
    assertState.inAssert = false;
  }
  NumOpenFiles = 0;
  ABLi_close();
  fs::current_path(saved);
  systemHeap = savedSystem;
  return stopText;
}
}  // namespace

TEST(abl_getsalvage_by_name_stops_the_script) {
  hooks();
  for (const char* call : {"getsalvage(4098, 5, , a, g)", "getsalvage(4097, 1, x a, g)"}) {
    std::string stop = run(call);
    EXPECT(stop.find("ABL RUNTIME ERROR") != std::string::npos);
    EXPECT(stop.find("(type 6) Invalid function argument") != std::string::npos);
  }
}
