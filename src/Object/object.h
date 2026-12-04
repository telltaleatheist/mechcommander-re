#pragma once
// object\object: starting and ending the world's objects (the original's L:\mcx\Object\Object.cpp): the type table,
// objectList with its first lists, and the watchers. docs/objects.md, "Starting and ending the objects".
#include <cstdint>

class GameObject;

// MCX.EXE 2.99.7.2601 @ 0x0068dea0 ?createObject@@YAPAVGameObject@@J@Z (createObject)
GameObject* createObject(int32_t typeNum);
// MCX.EXE 2.99.7.2601 @ 0x0068dec0 ?destroyObject@@YAXPAVGameObject@@@Z (destroyObject)
void destroyObject(GameObject* object);
// MCX.EXE 2.99.7.2601 @ 0x0068df00 ?startObjects@@YAJPADJJJ@Z (startObjects)
int32_t startObjects(const char* objectFileName, int32_t typeHeapSize, int32_t objectHeapSize, int32_t maxWatchers);
// MCX.EXE 2.99.7.2601 @ 0x0068e320 ?endObjects@@YAXXZ (endObjects)
void endObjects();
