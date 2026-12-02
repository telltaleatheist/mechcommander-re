#include "Lib/writefolder.h"

namespace {
std::string folder;
}

void setWriteFolder(const std::string& f) { folder = f; }

std::string inWriteFolder(const char* name) {
  const std::string n = name ? name : "";
  if (folder.empty() || n.find_first_of("/\\:") != std::string::npos) return n;
  const char last = folder.back();
  return folder + (last == '/' || last == '\\' ? "" : "/") + n;
}
