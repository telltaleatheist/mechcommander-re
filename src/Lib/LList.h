#pragma once
#include <cstdint>

struct Link {
  Link* next = nullptr;  // +0x4
  virtual ~Link() {}
};

class LinkedList {
 public:
  Link* head = nullptr;  // +0x4
  Link* tail = nullptr;  // +0x8

  void AddToHead(Link* l);
  void AddToTail(Link* l);
  void Destroy(Link* l, Link* prev);
  void InsertAfter(Link* after, Link* l);
  void Remove(Link* l, Link* prev);
  void Kill();
  int32_t Traverse(Link*& current);
  uint32_t Count();
};
