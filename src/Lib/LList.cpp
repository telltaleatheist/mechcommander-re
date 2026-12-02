// lib\llist: a singly linked list (docs/heaps.md, Lists).
#include "Lib/LList.h"

// MCX.EXE 2.99.7.2601 @ 0x0064c730 ?AddToHead@LinkedList@@QAEXPAULink@@@Z (LinkedList::AddToHead)
void LinkedList::AddToHead(Link* l) {
  if (l == nullptr) return;
  Link* old = head;
  head = l;
  l->next = old;
  if (tail == nullptr) tail = l;
}

// MCX.EXE 2.99.7.2601 @ 0x0064c760 ?AddToTail@LinkedList@@QAEXPAULink@@@Z (LinkedList::AddToTail)
// The new link's next is left as it was.
void LinkedList::AddToTail(Link* l) {
  if (l == nullptr) return;
  if (tail != nullptr) {
    tail->next = l;
    tail = l;
  } else {
    head = l;
    tail = l;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0064c790 ?Destroy@LinkedList@@QAEXPAULink@@0@Z (LinkedList::Destroy)
void LinkedList::Destroy(Link* l, Link* prev) {
  Remove(l, prev);
  if (l != nullptr) delete l;
}

// MCX.EXE 2.99.7.2601 @ 0x0064c7c0 ?InsertAfter@LinkedList@@QAEXPAULink@@0@Z (LinkedList::InsertAfter)
void LinkedList::InsertAfter(Link* after, Link* l) {
  if (after == nullptr || l == nullptr) return;
  if (after != tail) {
    Link* n = after->next;
    after->next = l;
    l->next = n;
    return;
  }
  tail = l;
  l->next = nullptr;
  after->next = l;
}

// MCX.EXE 2.99.7.2601 @ 0x0064c800 ?Remove@LinkedList@@QAEXPAULink@@0@Z (LinkedList::Remove)
// With no prev given, the link is looked for from the head; a link not in the list is left alone. The removed
// link's next is left as it was.
void LinkedList::Remove(Link* l, Link* prev) {
  if (prev == nullptr) {
    Link* cur = head;
    if (cur == nullptr) return;
    while (cur != l) {
      prev = cur;
      cur = cur->next;
      if (cur == nullptr) return;
    }
    if (prev == nullptr) {
      head = cur->next;
      if (head == nullptr) tail = nullptr;
      return;
    }
  }
  if (tail == l) {
    tail = prev;
    prev->next = nullptr;
  } else {
    Link* n = l->next;
    prev->next = n;
    if (head == l) head = n;
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0064c880 ?Kill@LinkedList@@QAEXXZ (LinkedList::Kill)
void LinkedList::Kill() {
  while (head != nullptr) {
    Link* l = head;
    Link* n = l->next;
    delete l;
    head = n;
  }
  tail = nullptr;
  head = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0064c8c0 ?Traverse@LinkedList@@QAEHAAPAULink@@@Z (LinkedList::Traverse)
int32_t LinkedList::Traverse(Link*& current) {
  current = current == nullptr ? head : current->next;
  return current != nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0064c900 ?Count@LinkedList@@QAEKXZ (LinkedList::Count)
uint32_t LinkedList::Count() {
  uint32_t n = 0;
  for (Link* l = head; l != nullptr; l = l->next) n++;
  return n;
}
