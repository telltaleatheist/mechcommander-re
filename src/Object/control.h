#pragma once
// object\control: what drives a mover, and the orders it is given (the original's L:\mcx\Object\Control.cpp).
// A mover's Control (+0x1c8, setControl makes it) holds the mover and its ControlData. docs/objects.md, "Control".
#include <cstddef>
#include <cstdint>
#include <new>

class GameObject;

// The orders a mover is given (throttle, turns, fire), set by its Control and read by its Dynamics.
class ControlData {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x006599e0 ??2ControlData@@SAPAXI@Z (ControlData::operator new)
  // From objectCache while it runs (a block of the original's size), else nullptr.
  static void* operator new(size_t size, uint32_t originalSize) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00659a10 ??3ControlData@@SAXPAX@Z (ControlData::operator delete)
  static void operator delete(void* p) noexcept;
  static void operator delete(void* p, uint32_t originalSize) noexcept;  // a constructor's throw: never
  static uint32_t blockOf(const void* p);

  // The original's vtable: init, destroy, reset, brake, getControlDataClass (each kind's own: no base one).
  virtual ~ControlData() = default;
  virtual int32_t init(int32_t);
  virtual void destroy();
  virtual void reset();
  virtual int32_t brake();
  virtual uint32_t getControlDataClass() = 0;
};

// What drives a mover: the player, the AI or the network.
class Control {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00659a60 ??2Control@@SAPAXI@Z (Control::operator new)
  // From objectCache while it runs (a block of the original's size), else nullptr.
  static void* operator new(size_t size, uint32_t originalSize) noexcept;
  // MCX.EXE 2.99.7.2601 @ 0x00659a90 ??3Control@@SAXPAX@Z (Control::operator delete)
  static void operator delete(void* p) noexcept;
  static void operator delete(void* p, uint32_t originalSize) noexcept;  // a constructor's throw: never
  static uint32_t blockOf(const void* p);

  GameObject* object = nullptr;     // +0x04 the mover
  ControlData* data = nullptr;      // +0x08 its orders (setControl sets it)

  // The original's vtable: init, destroy, update, getControlClass (the AI's and network's add init(GameObject*)).
  virtual ~Control() = default;
  virtual int32_t init(GameObject* owner, int32_t);
  virtual void destroy();
  virtual int32_t update();
  // MCX.EXE 2.99.7.2601 @ 0x0065c070 ?getControlClass@Control@@UAEKXZ (Control::getControlClass)
  virtual uint32_t getControlClass() { return 0; }
};

class Appearance;
class MechWarrior;

// The parts of the movers and their pilots that the controls and dynamics reach, which later stories port: hooks
// until then. FIX (A): the original reads and writes the mover's fields and calls its own virtual functions (past
// GameObject's) and the pilot's directly. docs/objects.md, "Control".
struct MoverHooks {
  // A mover's field at its original offset (an int, or a float), and setting one.
  int32_t (*field)(GameObject* mover, int32_t offset) = nullptr;
  void (*setField)(GameObject* mover, int32_t offset, int32_t value) = nullptr;
  float (*fieldFloat)(GameObject* mover, int32_t offset) = nullptr;
  void (*setFieldFloat)(GameObject* mover, int32_t offset, float value) = nullptr;
  // One of Mover's own virtual functions, by its vtable offset (+0x1c4 on), with one argument where it takes one.
  void (*call)(GameObject* mover, int32_t slot, int32_t arg) = nullptr;
  // A mover's Control (+0x1c8).
  Control* (*control)(GameObject* mover) = nullptr;
  // A mover's appearance (+0x1c4, a mech's MechActor).
  Appearance* (*appearance)(GameObject* mover) = nullptr;
  // The pilot's fields (its float +0x2c, its int +0x34), and its mainDecisionTree (0) and checkAlarms (1).
  float (*pilotFloat)(MechWarrior* pilot, int32_t offset) = nullptr;
  int32_t (*pilotField)(MechWarrior* pilot, int32_t offset) = nullptr;
  void (*pilotCall)(MechWarrior* pilot, int32_t which) = nullptr;
};
extern MoverHooks moverHooks;

// The end of the AI's and network's updates (the original repeats it in each), port only. The mover readies
// itself (the AI's +0x1f8, the network's +0x244, +0x248 and +0x24c with 1); while it isn't disabled and its pilot
// is fit (+0x2c not 6 or more, and for a mech +0x34 not 3, 5 or 6), the pilot decides (the AI's mainDecisionTree, the
// network's checkAlarms) and the mover acts on it (its virtual at actSlot); else it acts while +0x17c or +0x184 is
// set. Answers 1.
int32_t pilotThink(GameObject* mover, MechWarrior* pilot, bool checkState, bool network, int32_t actSlot);
