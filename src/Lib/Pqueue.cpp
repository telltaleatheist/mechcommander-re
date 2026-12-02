// lib\pqueue: a priority queue (docs/heaps.md, Sorting).
#include "Lib/Pqueue.h"

#include "Lib/Heap.h"
#include "Lib/aError.h"

// MCX.EXE 2.99.7.2601 @ 0x006c51b0 ?init@PriorityQueue@@QAEJJJ@Z (PriorityQueue::init)
// Room for maxItems + 2 nodes, and maxItems + 2 is the most insert takes, one past the room (docs/heaps.md).
int32_t PriorityQueue::init(int32_t max, int32_t keyMin) {
  pqList = static_cast<PQNode*>(systemHeap->malloc(uint32_t(max + 2) * 0x10));
  if (pqList == nullptr) Fatal(0, " Unable to init PriorityQueue ");
  maxItems = max + 2;
  keyMinimum = keyMin;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006c5200 ?upHeap@PriorityQueue@@IAEXJ@Z (PriorityQueue::upHeap)
// Up past every parent whose key is the same or larger, so a new item goes above its equals.
void PriorityQueue::upHeap(int32_t curIndex) {
  PQNode item = pqList[curIndex];
  pqList[0].key = keyMinimum;
  pqList[0].id = -1;
  int32_t parent = curIndex / 2;
  // FIX (bug): stops at the top. The original goes on into the sentinel, and loops for ever, when the key is
  // keyMinimum or less.
  while (curIndex > 1 && pqList[parent].key >= item.key) {
    pqList[curIndex] = pqList[parent];
    curIndex = parent;
    parent = curIndex / 2;
  }
  pqList[curIndex] = item;
}

// MCX.EXE 2.99.7.2601 @ 0x006c52a0 ?insert@PriorityQueue@@QAEJAAU_PQNode@@@Z (PriorityQueue::insert)
int32_t PriorityQueue::insert(PQNode& item) {
  if (numItems == maxItems) return 1;
  numItems++;
  pqList[numItems] = item;
  upHeap(numItems);
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006c52f0 ?downHeap@PriorityQueue@@IAEXJ@Z (PriorityQueue::downHeap)
// Down while a child's key is smaller; of two equal children, the left.
void PriorityQueue::downHeap(int32_t curIndex) {
  PQNode item = pqList[curIndex];
  int32_t n = numItems;
  while (curIndex <= n / 2) {
    int32_t j = curIndex * 2;
    if (j < n && pqList[j].key > pqList[j + 1].key) j++;
    if (item.key <= pqList[j].key) break;
    pqList[curIndex] = pqList[j];
    curIndex = j;
  }
  pqList[curIndex] = item;
}

// MCX.EXE 2.99.7.2601 @ 0x006c53b0 ?remove@PriorityQueue@@QAEXAAU_PQNode@@@Z (PriorityQueue::remove)
// The top, with no check for an empty queue.
void PriorityQueue::remove(PQNode& item) {
  item = pqList[1];
  pqList[1] = pqList[numItems];
  numItems--;
  downHeap(1);
}

// MCX.EXE 2.99.7.2601 @ 0x006c5410 ?change@PriorityQueue@@QAEXJJ@Z (PriorityQueue::change)
void PriorityQueue::change(int32_t index, int32_t newKey) {
  if (pqList[index].key < newKey) {
    pqList[index].key = newKey;
    downHeap(index);
  } else if (newKey < pqList[index].key) {
    pqList[index].key = newKey;
    upHeap(index);
  }
}

// MCX.EXE 2.99.7.2601 @ 0x006c5450 ?find@PriorityQueue@@QAEJJ@Z (PriorityQueue::find)
// The index of the first node with the id, from the sentinel up; 0 when there's none.
int32_t PriorityQueue::find(int32_t id) {
  for (int32_t i = 0; i <= numItems; i++)
    if (pqList[i].id == id) return i;
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x006c5480 ?destroy@PriorityQueue@@QAEXXZ (PriorityQueue::destroy)
void PriorityQueue::destroy() {
  systemHeap->free(pqList);
  pqList = nullptr;
  maxItems = 0;
  numItems = 0;
}
