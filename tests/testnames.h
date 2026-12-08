#pragma once
#include <cstring>
#include <string>

// MCG_TEST and MCG_SKIP: comma-separated test names, each matched whole (tools/test_ledger.py names tests by their
// full names, and a name that begins another's must not run it too).
inline bool test_name_listed(const char* list, const char* name) {
  if (list == nullptr || name == nullptr) return false;
  for (const char* p = list; *p;) {
    const char* e = std::strchr(p, ',');
    const std::string part(p, e ? size_t(e - p) : std::strlen(p));
    if (!part.empty() && part == name) return true;
    if (!e) break;
    p = e + 1;
  }
  return false;
}
