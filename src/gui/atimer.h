#pragma once
// The interface's timers (the original's aTimerManager, G:\mcx\gui\Asystem.cpp, 0x4b8 bytes at aSystem +0xae4): up to
// 99 (one more by a quirk) events due to objects after a time, checked each frame by a callback. docs/gui.md.
#include <cstddef>
#include <cstdint>

class aObject;
class aCallback;

// One timer (0x1c bytes, from guiHeap).
struct aTimer {
  uint32_t interval = 0;   // +0x00 milliseconds
  uint32_t last = 0;       // +0x04 GetTickCount when it last fired (made: then, or ftol(scenarioTime))
  aObject* object = nullptr;  // +0x08
  int16_t id = 0;          // +0x0c
  int32_t eventType = 0;   // +0x10 0: a timer event (0x13) each interval; else that event once, then removed
  int32_t param = 0;       // +0x14 the one-off event's wParam (a timer event's: the id)
  int32_t scenarioTimed = 0;  // +0x18 due by the mission's clock (scenarioTime) rather than GetTickCount
};

class aTimerManager {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00615b40 ??2aTimerManager@@SAPAXI@Z (aTimerManager::operator new): from guiHeap
  static void* operator new(size_t size);
  // MCX.EXE 2.99.7.2601 @ 0x00615b60 ??3aTimerManager@@SAXPAX@Z (aTimerManager::operator delete)
  static void operator delete(void* p);
  // MCX.EXE 2.99.7.2601 @ 0x00615af0 ??0aTimerManager@@QAE@XZ (aTimerManager::aTimerManager)
  aTimerManager() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00615b10 ??1aTimerManager@@QAE@XZ (aTimerManager::~aTimerManager)
  // Frees the timers. Never called (aSystem::stop calls destroy and frees the block); preserved.
  ~aTimerManager();

  // MCX.EXE 2.99.7.2601 @ 0x00615b80 ?Init@aTimerManager@@QAEJXZ (aTimerManager::Init)
  int32_t Init();
  // MCX.EXE 2.99.7.2601 @ 0x00615bc0 ?destroy@aTimerManager@@QAEXXZ (aTimerManager::destroy)
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x00615c30 ?AddUniqueTimer@aTimerManager@@QAEJPAVaObject@@FKKKH@Z (aTimerManager::AddUniqueTimer)
  int32_t AddUniqueTimer(aObject* object, int16_t id, uint32_t interval, int32_t eventType, int32_t param,
                         int32_t scenarioTimed);
  // MCX.EXE 2.99.7.2601 @ 0x00615cb0 ?AddTimer@aTimerManager@@QAEJPAVaObject@@FKKKH@Z (aTimerManager::AddTimer)
  int32_t AddTimer(aObject* object, int16_t id, uint32_t interval, int32_t eventType, int32_t param,
                   int32_t scenarioTimed);
  // MCX.EXE 2.99.7.2601 @ 0x00615d60 ?RemoveTimers@aTimerManager@@QAEXPAVaObject@@@Z (aTimerManager::RemoveTimers)
  void RemoveTimers(aObject* object);
  // MCX.EXE 2.99.7.2601 @ 0x00615e40 ?RemoveTimer@aTimerManager@@QAEXPAVaObject@@F@Z (aTimerManager::RemoveTimer)
  void RemoveTimer(aObject* object, int16_t id);
  // MCX.EXE 2.99.7.2601 @ 0x00615f10 ?RemoveTimer@aTimerManager@@QAEXJ@Z (aTimerManager::RemoveTimer)
  void RemoveTimer(int32_t index);
  // MCX.EXE 2.99.7.2601 @ 0x00615fc0 ?GetTimer@aTimerManager@@QAEPAVaTimer@@F@Z (aTimerManager::GetTimer)
  aTimer* GetTimer(int16_t index);
  // MCX.EXE 2.99.7.2601 @ 0x00615fe0 ?GetTimer@aTimerManager@@QAEPAVaTimer@@PAVaObject@@F@Z (aTimerManager::GetTimer)
  aTimer* GetTimer(aObject* object, int16_t id);
  // MCX.EXE 2.99.7.2601 @ 0x00616030 ?LockTimersExcept@aTimerManager@@QAEXPAVaTimer@@@Z (aTimerManager::LockTimersExcept)
  void LockTimersExcept(aTimer* timer) {
    locked = -1;
    except = timer;
  }
  // MCX.EXE 2.99.7.2601 @ 0x00616050 ?UnlockTimers@aTimerManager@@QAEXXZ (aTimerManager::UnlockTimers)
  void UnlockTimers();

  // The timers' slots: 99, and the 100th (AddTimer lets the count reach 100), which in the original is the first
  // deferred removal's object (+0x194). Quirk (kept), through slot(): the 100th timer and that object are one word.
  aTimer*& slot(int32_t i);
  // The deferred removals' fields: the 100th's are the callback and the lock in the original (+0x4ac, +0x4b0); kept.
  void*& whackObject(int32_t k);
  int32_t& whackId(int32_t k);
  // A removal left waiting for the unlock (RemoveTimers and both RemoveTimer, while locked).
  void waitRemoval(void* object, int32_t id);
  // Whether the timer is in the list (TimerCallback's FIX (A)).
  bool listed(const aTimer* timer);

  int32_t count = 0;             // +0x000
  int32_t whackCount = 0;        // +0x004 removals waiting for the unlock
  aTimer* timers[99] = {};       // +0x008
  struct Whack {
    void* object = nullptr;      // the object (RemoveTimer(s) by object), or none (by index)
    int32_t id = 0;              // the id, -1 (all the object's), or the index
  } timersToWhack[99];           // +0x194
  aCallback* callback = nullptr; // +0x4ac TimerCallback's, in the application's while there are timers
  int32_t locked = 0;            // +0x4b0 while an event is out (removals then wait, but for `except`'s)
  aTimer* except = nullptr;      // +0x4b4 the timer whose event is out
};

// MCX.EXE 2.99.7.2601 @ 0x006158f0 ?TimerCallback@@YAXXZ (TimerCallback)
void TimerCallback();
