#pragma once
// object\objwtch: the watchers (the original's L:\mcx\Object\Objwtch.cpp). A watcher is a pointer to an object that
// the world clears when the object is destroyed (BaseObject::destroy), so nothing holds a destroyed object.
// docs/objects.md, "Watchers".
#include <cstdint>

class BaseObject;

// Every watcher in the world: up to 200, each the address of a BaseObjectWatcher's pointer.
class ObjectWatcherList {
 public:
  int32_t numWatchers = 0;      // +0x00
  int32_t maxWatchers = 0;      // +0x04
  BaseObject*** watchers = nullptr;  // +0x08 from systemHeap (an 800-byte block in the original)

  void init(int32_t maxCount);
  void free();
  void watch(BaseObject** watcher);
  int32_t removeAnyWatches(BaseObject* object);
  int32_t removeWatch(BaseObject** watcher);
  void restart();
};
extern ObjectWatcherList* objectWatchers;  // 0x007e3740

// A pointer to an object, cleared when the object goes (the list keeps its address).
class BaseObjectWatcher {
 public:
  BaseObject* object = nullptr;  // +0x00

  void free();
  void setWatcher(BaseObject* newObject);
};
