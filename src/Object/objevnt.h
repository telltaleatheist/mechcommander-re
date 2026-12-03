#pragma once
// object\objevnt: an event handed to an object (the original's L:\mcx\Object\Objevnt.cpp; 0x58 bytes, from
// systemHeap). docs/objects.md, "Events".
#include <cstddef>
#include <cstdint>

#include "gui/events.h"

class GameObject;

struct ObjectEvent {
  int32_t type = 0;          // +0x00 0 from init, 2 combat
  int32_t attackerId = 0;    // +0x04 initCombat: the attacker's partId
  int32_t targetId = 0;      // +0x08 initCombat: the target's partId
  int32_t value = 0;         // +0x0c
  aEvent event{};            // +0x10 the interface's event it carries (10 longs), or type 0x2401
  aObject* eventObject = nullptr;  // +0x38 the event's +0x04, or none
  int32_t field3c = 0;       // +0x3c
  int32_t field40 = 0;
  int32_t field44 = 0;
  int32_t field48 = 0;
  int32_t field4c = 0;
  int32_t field50 = 0;
  int32_t field54 = -1;      // +0x54

  static void* operator new(size_t size) noexcept;
  static void operator delete(void* p) noexcept;
  void init(int32_t newValue, aEvent* from);
  void initCombat(int32_t newValue, GameObject* attacker, GameObject* target);
};
