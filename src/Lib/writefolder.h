#pragma once
// FIX (A): the player's write folder (docs/fixes.md). The original writes its files (screenshots) in the game's
// folder, which a modern install can't write and which belongs to the player's copy of the game; the rebuild writes
// them in a folder of the player's own, which the program sets at its start. Unset: the current folder.
#include <string>

void setWriteFolder(const std::string& folder);
// `name` in the write folder (a name with a folder of its own, or none set, is kept as it is).
std::string inWriteFolder(const char* name);
