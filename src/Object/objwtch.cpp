// object\objwtch: the watchers (L:\mcx\Object\Objwtch.cpp). docs/objects.md, "Watchers".
#include "Object/objwtch.h"

#include "Lib/Heap.h"
#include "Lib/aError.h"

ObjectWatcherList* objectWatchers = nullptr;

// MCX.EXE 2.99.7.2601 @ 0x00690bd0 ?init@ObjectWatcherList@@QAEXJ@Z (ObjectWatcherList::init)
void ObjectWatcherList::init(int32_t) {
  maxWatchers = 200;
  // FIX (A): the original's 800 bytes held 200 4-byte pointers; the block is taken as the original took it, the
  watchers = static_cast<BaseObject***>(heapObjectNew(systemHeap, 200 * sizeof(BaseObject**), 800));
}

// MCX.EXE 2.99.7.2601 @ 0x00690c00 ?free@ObjectWatcherList@@QAEXXZ (ObjectWatcherList::free)
void ObjectWatcherList::free() {
  heapObjectDelete(systemHeap, watchers);
  watchers = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x00690c20 ?watch@ObjectWatcherList@@QAEXPAPAVBaseObject@@@Z (ObjectWatcherList::watch)
void ObjectWatcherList::watch(BaseObject** watcher) {
  if (numWatchers < maxWatchers) {
    watchers[numWatchers] = watcher;
    numWatchers++;
    return;
  }
  Fatal(0xfeef0002, " Out of Object Watchers ");
}

// MCX.EXE 2.99.7.2601 @ 0x00690c60 ?removeAnyWatches@ObjectWatcherList@@QAEJPAVBaseObject@@@Z (ObjectWatcherList::removeAnyWatches)
int32_t ObjectWatcherList::removeAnyWatches(BaseObject* object) {
  int32_t removed = 0;
  if (object == nullptr) return 0;
  int32_t count = numWatchers;
  int32_t i = 0;
  if (count <= 0) return 0;
  do {
    if (*watchers[i] == object) {
      *watchers[i] = nullptr;
      numWatchers = count - 1;
      watchers[i] = watchers[count - 1];
      removed++;
    } else {
      i++;
    }
    count = numWatchers;
  } while (i < count);
  return removed;
}

// MCX.EXE 2.99.7.2601 @ 0x00690cd0 ?removeWatch@ObjectWatcherList@@QAEJPAPAVBaseObject@@@Z (ObjectWatcherList::removeWatch)
int32_t ObjectWatcherList::removeWatch(BaseObject** watcher) {
  const int32_t count = numWatchers;
  for (int32_t i = 0; i < count; ++i) {
    if (watchers[i] == watcher) {
      numWatchers = count - 1;
      *watchers[i] = nullptr;
      watchers[i] = watchers[count - 1];
      return 1;
    }
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00690d20 ?restart@ObjectWatcherList@@QAEXXZ (ObjectWatcherList::restart)
void ObjectWatcherList::restart() {
  for (int32_t i = 0; i < numWatchers; ++i)
    if (watchers[i] != nullptr) *watchers[i] = nullptr;
  numWatchers = 0;
}

// MCX.EXE 2.99.7.2601 @ 0x00690d50 ?free@BaseObjectWatcher@@QAEXXZ (BaseObjectWatcher::free)
void BaseObjectWatcher::free() {
  if (object != nullptr) {
    objectWatchers->removeWatch(&object);
    object = nullptr;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x00690d70 ?setWatcher@BaseObjectWatcher@@QAEXPAVBaseObject@@@Z (BaseObjectWatcher::setWatcher)
void BaseObjectWatcher::setWatcher(BaseObject* newObject) {
  free();
  object = newObject;
  if (newObject != nullptr) objectWatchers->watch(&object);
}
