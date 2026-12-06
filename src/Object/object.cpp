#include "Object/object.h"

#include "Object/gameobj.h"
#include "Object/objque.h"
#include "Object/objtype.h"
#include "Object/objwtch.h"

namespace {

ObjectQueueNode* findOrAddList(ObjectQueue* queue, const char* name) {
  ObjectQueueNode* list = queue->findList(name);
  if (list == nullptr) {
    list = new ObjectQueueNode(name);
    queue->addList(list);
  }
  return list;
}

}

// MCX.EXE 2.99.7.2601 @ 0x0068dea0 ?createObject@@YAPAVGameObject@@J@Z (createObject)
GameObject* createObject(int32_t typeNum) {
  GameObject* object = nullptr;
  // FIX (A): with no type manager (only in tests: startObjects makes it first) none, where the original reads
  if (typeNum >= 0 && objectTypeManager != nullptr) object = objectTypeManager->get(typeNum);
  return object;
}

// MCX.EXE 2.99.7.2601 @ 0x0068dec0 ?destroyObject@@YAXPAVGameObject@@@Z (destroyObject)
// The object killed, and when its kill says it's gone (0xbeaddead), taken off the first list that holds it (and
void destroyObject(GameObject* object) {
  if (object->kill() != int32_t(0xbeaddead)) return;
  for (ObjectQueueNode* list = objectList->head; list != nullptr; list = list->next)
    if (list->remove(object) != 0) break;
}

// MCX.EXE 2.99.7.2601 @ 0x0068df00 ?startObjects@@YAJPADJJJ@Z (startObjects)
int32_t startObjects(const char* objectFileName, int32_t typeHeapSize, int32_t objectHeapSize, int32_t maxWatchers) {
  int32_t result = 0;
  // The floor is 0x180000, but a smaller heap is raised to one byte under it (as the original).
  if (typeHeapSize < 0x180000) typeHeapSize = 0x17ffff;
  if (objectTypeManager == nullptr) {
    objectTypeManager = new ObjectTypeManager;
    result = objectTypeManager->init(objectFileName, typeHeapSize, objectHeapSize);
    if (result != 0) return result;
  }
  if (objectList == nullptr) {
    auto* queue = new ObjectQueue;
    ObjectQueueNode* first = findOrAddList(queue, DEFAULT_LIST_ID);
    queue->tail = first;
    queue->head = first;
    objectList = queue;
    clanMechList = findOrAddList(objectList, CLANMECH_LIST_ID);
    innerSphereMechList = findOrAddList(objectList, ISMECH_LIST_ID);
    iconList = findOrAddList(objectList, ICON_LIST_ID);
    weaponList = findOrAddList(objectList, WEAPON_LIST_ID);
  }
  if (objectWatchers == nullptr) {
    objectWatchers = new ObjectWatcherList;
    objectWatchers->init(maxWatchers);
  }
  return result;
}

// MCX.EXE 2.99.7.2601 @ 0x0068e320 ?endObjects@@YAXXZ (endObjects)
void endObjects() {
  ObjectQueue* queue = objectList;
  if (queue != nullptr) {
    for (int pass = 0; pass < 2; ++pass) {
      while (queue->head != nullptr) {
        ObjectQueueNode* list = queue->head;
        ObjectQueueNode* following = list->next;
        list->destroy();
        delete list;
        queue->head = following;
      }
      queue->tail = nullptr;
      queue->head = nullptr;
    }
    delete queue;
    objectList = nullptr;
  }
  if (objectWatchers != nullptr) {
    objectWatchers->free();
    delete objectWatchers;
    objectWatchers = nullptr;
  }
  clanMechList = nullptr;
  innerSphereMechList = nullptr;
  iconList = nullptr;
}
