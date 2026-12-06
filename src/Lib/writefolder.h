#pragma once
// FIX (A): docs/fixes.md (writeTGA).
#include <string>

void setWriteFolder(const std::string& folder);
std::string inWriteFolder(const char* name);
