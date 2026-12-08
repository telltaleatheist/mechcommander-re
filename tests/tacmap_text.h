#pragma once
#include <cstdint>
#include <string>
#include <vector>

class aScrollTextObject;

// What a counting text window saw (tests/probe_tacmap.cpp): the headers printed (color 0xb) outside a refresh, the
// refreshes (Clear), the redraws outside a refresh. Inside a refresh (Clear until the draw that ends it) nothing is
// counted but the Clear: the originals the refit and salvage tests stand in for count AddSalvageString's calls from
// AddSalvage and RefreshSalvage's calls, not what a refresh does inside.
struct TextCounts {
  int32_t headers = 0, clears = 0, draws = 0;
  bool inRefresh = false;
  std::vector<std::pair<int32_t, std::string>> prints;  // every Print: its color, its text ("" for none), in order
};

// A real aScrollTextObject (a dot font, a small screen) whose Print, Clear and draw count into `counts`.
aScrollTextObject* makeCountingText(TextCounts* counts);
void useCountingFonts();

class UserHeap;
extern UserHeap* guiHeap;
// The heap the counting text window lives in: guiHeap while this exists (the maps the tests load swap and free their own).
struct TextHeapScope {
  UserHeap* saved;
  TextHeapScope();
  ~TextHeapScope();
};
