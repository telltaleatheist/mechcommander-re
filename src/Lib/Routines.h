#pragma once
// lib\routines: clearing and filling memory (the original's L:\mcx\Lib\Routines.cpp). docs/heaps.md.

// MCX.EXE 2.99.7.2601 @ 0x0064d9e0 ?memclear@@YAXPAXH@Z (memclear)
void memclear(void* dest, int length);
// MCX.EXE 2.99.7.2601 @ 0x0064da60 ?memfill@@YAXPAXH@Z (memfill)
void memfill(void* dest, int length);
