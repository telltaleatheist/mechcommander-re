#pragma once
// FIX (A): one copy of the game at a time (docs/shell.md). The original looks for its window ("MCX") and a named
// file mapping and leaves when either is there; the port holds a lock on a file in the player's write folder, so two
// copies on one save folder still refuse, as the original did, and runs with their own folders (the tests) don't
// collide.

// True when this copy holds the lock (or already did); false when another copy does.
bool claimSingleInstance();
// Lets go of it (the original's mapping went with the process).
void releaseSingleInstance();
