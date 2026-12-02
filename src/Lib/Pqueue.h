#pragma once
// lib\pqueue: a priority queue, a binary heap with the smallest key on top (the original's L:\mcx\Lib\Pqueue.cpp).
// docs/heaps.md, Sorting.
#include <cstdint>

struct PQNode {
  int32_t key;   // +0x0
  int32_t id;    // +0x4
  int32_t data[2];
};

class PriorityQueue {
 public:
  PQNode* pqList = nullptr;  // +0x0 from systemHeap; [0] is a sentinel, the items from [1]
  int32_t maxItems = 0;      // +0x4
  int32_t numItems = 0;      // +0x8
  int32_t keyMinimum = 0;    // +0xc the sentinel's key

  int32_t init(int32_t maxItems, int32_t keyMinimum);
  int32_t insert(PQNode& item);
  void remove(PQNode& item);
  void change(int32_t index, int32_t newKey);
  int32_t find(int32_t id);
  void destroy();

 protected:
  void upHeap(int32_t curIndex);
  void downHeap(int32_t curIndex);
};
