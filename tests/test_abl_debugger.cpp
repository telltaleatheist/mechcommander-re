// ABL's debugger (abldbug.h, MC1-55; docs/abl.md "The debugger"), which the game never makes: driven from the test
// as its window's commands would, while a script runs. ABLi_init in debug mode makes it; a breakpoint stops the
// script on its line, a watched variable's stores and reads are printed (a read stopping it), print goes to it, and
// each stop runs the shell's frames until a command continues. And the watch list's FIX (A): after removeAll, a
// stale watch's removal takes the count below 0, where the original would write the next watch before the list.
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "Lib/Heap.h"
#include "abl/abldbug.h"
#include "abl/ablgen.h"
#include "check.h"
#include "gui/asystem.h"
#include "gui/display.h"
#include "main.h"

namespace {
std::vector<std::string> printed;
int32_t stops = 0;           // debug mode's frames (one each stop here: the first continues)
std::string stopStatement;  // what was printed last before each stop, joined by '|'
std::string shown;          // the window's "p x" at the second stop: what it printed

void collect(char* s) { printed.emplace_back(s); }

// The script: a breakpoint on line 7, x's stores watched, y's reads watched with a stop.
const char* const kScript =
    "module Game : integer;\n"   // 1
    "var\n"                       // 2
    "    integer x;\n"            // 3
    "    integer y;\n"            // 4
    "code\n"                      // 5
    "    x = 5;\n"                // 6
    "    y = x + 1;\n"            // 7
    "    x = y * 2;\n"            // 8
    "    print(x);\n"             // 9
    "endmodule.\n";

struct Session {
  UserHeap system;
  UserHeap* savedSystem = systemHeap;
  std::filesystem::path saved = std::filesystem::current_path();
  Display savedDisplay = display;
  int32_t savedActive = shell.applicationActive;
  AblAddr module = 0;

  Session() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::path(MCG_TEST_TMP) / "abl-debugger";
    fs::create_directories(folder);
    fs::current_path(folder);
    if (FILE* f = std::fopen("game.abl", "w")) {
      std::fputs(kScript, f);
      std::fclose(f);
    }
    EXPECT(system.init(0x100000, nullptr) == 0);
    systemHeap = &system;
    printed.clear();
    stops = 0;
    stopStatement.clear();
    shown.clear();
    // Debug mode's frames: the program in the background (no drawing), each frame's first look at the messages
    // continues, as the window's "continue" would.
    shell.applicationActive = 0;
    display.counter = [] { return uint64_t(1000); };
    display.peekMessage = [](DisplayMessage*) {
      if (debugger->debugCommand != 0) {
        stops++;
        stopStatement += (stopStatement.empty() ? "" : "|") + printed.back();
        if (stops == 2) {
          char x[] = "x";
          debugger->processCommand(DEBUG_COMMAND_PRINT, x, 0, 0);
          shown = printed.back();
        }
        debugger->processCommand(DEBUG_COMMAND_CONTINUE, nullptr, 0, 0);
      }
      return false;
    };
    ABLi_init(1023999, 511999, 307199, 20479, 51199, 200, 1000, collect, 0, 1, 0);
    EXPECT(debugger != nullptr);
    char name[] = "game.abl";
    int32_t errors = 0, lines = 0, files = 0;
    int32_t handle = ABLi_preProcess(name, &errors, &lines, &files, 0);
    EXPECT(handle >= 0 && errors == 0);
    module = ABLModule::operator_new(sizeof(ABLModule));
    ABLModule* m = ABLModule::at(module);
    *m = ABLModule{};
    m->id = -1;
    m->handle = -1;
    EXPECT(m->init(handle) == 0);
    m->setName("Game");
    EXPECT(m->watchManager != 0 && m->breakPointManager != 0);
  }
  ~Session() {
    ABLModule::at(module)->destroy();
    ABLModule::operator_delete(module);
    NumOpenFiles = 0;
    ABLi_close();
    EXPECT(debugger == nullptr);
    display = savedDisplay;
    shell.applicationActive = savedActive;
    std::filesystem::current_path(saved);
    systemHeap = savedSystem;
  }
  ABLModule* m() { return ABLModule::at(module); }
};

bool has(const std::string& line) {
  for (const std::string& p : printed)
    if (p == line) return true;
  return false;
}
size_t indexOf(const std::string& line) {
  for (size_t i = 0; i < printed.size(); i++)
    if (printed[i] == line) return i;
  return printed.size();
}
}  // namespace

TEST(abl_debugger_stops_at_a_breakpoint_and_a_watch) {
  Session s;
  char x[] = "x", y[] = "y";
  debugger->processCommand(DEBUG_COMMAND_SET_MODULE, nullptr, 0, s.module);
  debugger->processCommand(DEBUG_COMMAND_BREAKPOINT_SET, nullptr, 7, 0);
  debugger->processCommand(DEBUG_COMMAND_WATCH_SET, x, WATCH_STORE_ON, 0);
  debugger->processCommand(DEBUG_COMMAND_WATCH_SET, y, WATCH_FETCH_ON | WATCH_BREAK, 0);
  EXPECT(has("SET MODULE: Game"));
  EXPECT(has("SET BP: Game (7)"));
  EXPECT(has("SET WATCH: Game.x (s)"));
  EXPECT(has("SET WATCH: Game.y (f)"));
  printed.clear();
  s.m()->execute(0);
  const int32_t id = s.m()->id;
  char line[128];
  std::snprintf(line, sizeof line, "STORE: (%d) Game [6] -> x = 5\n", id);
  const size_t store5 = indexOf(line);
  std::snprintf(line, sizeof line, "HIT BP: (%d) Game [7]", id);
  const size_t bp = indexOf(line);
  std::snprintf(line, sizeof line, "FETCH: (%d) Game [8] - y = 6\n", id);
  const size_t fetch = indexOf(line);
  std::snprintf(line, sizeof line, "STORE: (%d) Game [8] -> x = 12\n", id);
  const size_t store12 = indexOf(line);
  const size_t print = indexOf("PRINT:  \"12\"");
  EXPECT(store5 < bp && bp < fetch && fetch < store12 && store12 < print && print < printed.size());
  EXPECT(print + 3 < printed.size() && printed[print + 1] == "   MODULE Game" &&
         printed[print + 3] == "   LINE 9");
  EXPECT(printed[print + 2].find("game.abl") != std::string::npos);
  // Two stops (the breakpoint's, then y's read), each after its statement was printed: the code read back.
  EXPECT(stops == 2);
  EXPECT(stopStatement == " y = x + 1 ;| x = y * 2 ;");
  // x's value at the second stop, as the window's "p x" shows it (5: line 8 hasn't stored it yet). After the run
  // its frame is gone: nothing (FIX (A); the original reads address 0x10).
  EXPECT(shown == "5");
  printed.clear();
  debugger->processCommand(DEBUG_COMMAND_PRINT, x, 0, 0);
  EXPECT(printed.size() == 2 && printed[0] == " " && printed[1].empty());
  debugger->processCommand(DEBUG_COMMAND_WATCH_SET, x, WATCH_STORE_OFF, 0);
  EXPECT(printed.back() == "REMOVE WATCH: Game.x");
  EXPECT(WatchManager::at(s.m()->watchManager)->numWatches == 1);
}

// Removing the first of three watches leaves the second twice and loses the third (the original's shift, kept);
// after removeAll, removing that third (its node still holding its old place) takes the count to -1. The next add
// then makes nothing (FIX (A)): the original writes it 0x14 bytes before the list, over the heap's own words.
TEST(abl_debugger_watch_list_count_below_zero_adds_nothing) {
  Session s;
  ABLModule* m = s.m();
  char x[] = "x", y[] = "y";
  AblAddr ids[2] = {m->findSymbol(x, 0, 0), m->findSymbol(y, 0, 0)};
  EXPECT(ids[0] != 0 && ids[1] != 0);
  WatchManager* w = WatchManager::at(m->watchManager);
  // A third node to watch: a copy of y's (the list only reads its kind and its info).
  AblAddr third = ablMalloc(AblSymTableHeap, sizeof(SymTableNode));
  *sym(third) = *sym(ids[1]);
  sym(third)->info = 0;
  EXPECT(w->add(ids[0]) == w->watches);
  EXPECT(w->add(ids[1]) == w->watches + 0x14);
  EXPECT(w->add(third) == w->watches + 0x28);
  EXPECT(w->remove(ids[0]) == 0);
  EXPECT(w->numWatches == 2);
  const Watch* list = ablPtr<Watch>(w->watches);
  EXPECT(list[0].idPtr == ids[1] && list[1].idPtr == ids[1]);
  EXPECT(sym(third)->info == w->watches + 0x28);  // stale: past the count
  EXPECT(w->removeAll() == 2);
  EXPECT(w->remove(third) == 0);
  EXPECT(w->numWatches == -1);
  const int32_t before = ablGet32(w->watches - 0x14);
  EXPECT(w->add(ids[0]) == 0);
  EXPECT(w->numWatches == -1);
  EXPECT(sym(ids[0])->info == 0);
  EXPECT(ablGet32(w->watches - 0x14) == before);
  ablFree(AblSymTableHeap, third);
}
