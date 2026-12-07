#pragma once
// object\control: what drives a mover, and the orders it is given (the original's L:\mcx\Object\Control.cpp).
// A mover's Control (+0x1c8, setControl makes it) holds the mover and its ControlData. docs/objects.md, "Control".
#include <cstddef>
#include <cstdint>
#include <new>

class GameObject;

class ControlData {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006599e0 ??2ControlData@@SAPAXI@Z (ControlData::operator new)
  // From objectCache while it runs (a block of the original's size), else nullptr.
  static void* operator new(size_t size, uint32_t originalSize) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00659a10 ??3ControlData@@SAXPAX@Z (ControlData::operator delete)
  static void operator delete(void* p) noexcept;
  static void operator delete(void* p, uint32_t originalSize) noexcept;
  static uint32_t blockOf(const void* p);

  virtual ~ControlData() = default;
  virtual int32_t init(int32_t);
  virtual void destroy();
  virtual void reset();
  virtual int32_t brake();
  virtual uint32_t getControlDataClass() = 0;
};

class Control {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00659a60 ??2Control@@SAPAXI@Z (Control::operator new)
  // From objectCache while it runs (a block of the original's size), else nullptr.
  static void* operator new(size_t size, uint32_t originalSize) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00659a90 ??3Control@@SAXPAX@Z (Control::operator delete)
  static void operator delete(void* p) noexcept;
  static void operator delete(void* p, uint32_t originalSize) noexcept;
  static uint32_t blockOf(const void* p);

  GameObject* object = nullptr;     // +0x04 the mover
  ControlData* data = nullptr;      // +0x08 its orders (setControl sets it)

  virtual ~Control() = default;
  virtual int32_t init(GameObject* owner, int32_t);
  virtual void destroy();
  virtual int32_t update();
  // MCX.EXE 2.99.7.2601 @ 0x0065c070 ?getControlClass@Control@@UAEKXZ (Control::getControlClass)
  virtual uint32_t getControlClass() { return 0; }
};

class Appearance;
class MechWarrior;

// FIX (A): the original reads and writes the mech's fields and calls the mover's own virtual functions and the
// pilot's directly. docs/objects.md, "Control".
// A mech's own fields at their original offsets (+0x8d0, +0x8d4, +0x8e0, +0x8e4, +0x8e8) and its netUpdateMovement
// (slot 0x374, 0x0067a990), the hooks' defaults.
int32_t mechField(GameObject* mover, int32_t offset);
void setMechField(GameObject* mover, int32_t offset, int32_t value);
float mechFieldFloat(GameObject* mover, int32_t offset);
void setMechFieldFloat(GameObject* mover, int32_t offset, float value);
void mechCall(GameObject* mover, int32_t slot, int32_t arg);

struct MoverHooks {
  // A mech's field at its original offset (+0x8d0, +0x8d4, an int), and setting one.
  int32_t (*field)(GameObject* mover, int32_t offset) = ::mechField;  // reads BattleMech +0x8d0, +0x8d4
  void (*setField)(GameObject* mover, int32_t offset, int32_t value) = ::setMechField;  // reads BattleMech +0x8d0, +0x8d4 (set)
  // A mech's float at its original offset (+0x8e0, +0x8e4, +0x8e8), and setting one.
  float (*fieldFloat)(GameObject* mover, int32_t offset) = ::mechFieldFloat;  // reads BattleMech +0x8e0, +0x8e4, +0x8e8
  void (*setFieldFloat)(GameObject* mover, int32_t offset, float value) = ::setMechFieldFloat;  // reads BattleMech +0x8e0, +0x8e4, +0x8e8 (set)
  // +0x374 (0x0067a990).
  void (*call)(GameObject* mover, int32_t slot, int32_t arg) = ::mechCall;
  // The pilot's mainDecisionTree (0x006a7690).
  void (*mainDecisionTree)(MechWarrior* pilot) = nullptr;
};
extern MoverHooks moverHooks;
// +0x8d0, +0x8d4, +0x8e0, +0x8e4, +0x8e8: docs/objects.md, "Control".
int32_t moverField(GameObject* mover, int32_t offset);
void setMoverField(GameObject* mover, int32_t offset, int32_t value);
float moverFieldFloat(GameObject* mover, int32_t offset);
void setMoverFieldFloat(GameObject* mover, int32_t offset, float value);

// The end of the AI's and network's updates (the original repeats it in each), port only. The mover readies
// itself (the AI's +0x1f8, the network's +0x244, +0x248 and +0x24c with 1); while it isn't disabled and its pilot
// is fit (+0x2c not 6 or more, and for a mech +0x34 not 3, 5 or 6), the pilot decides (the AI's mainDecisionTree, the
// network's checkAlarms) and the mover acts on it (its virtual at actSlot); else it acts while +0x17c or +0x184 is
// set. Answers 1.
int32_t pilotThink(GameObject* mover, MechWarrior* pilot, bool checkState, bool network, int32_t actSlot);
