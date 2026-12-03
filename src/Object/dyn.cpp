// The original's L:\mcx\Object\Dyn.cpp (the types). docs/objects.md, "Dynamics".
#include "Object/dyn.h"

#include "Lib/Heap.h"
#include "Object/objtype.h"

void* DynamicsType::operator new(size_t size, uint32_t originalSize) noexcept {
  return typeHeapRunning() ? heapObjectNew(ObjectTypeManager::objectTypeCache, size, originalSize) : nullptr;
}

void DynamicsType::operator delete(void* p) noexcept {
  if (typeHeapRunning()) {
    heapObjectDelete(ObjectTypeManager::objectTypeCache, p);
  } else {
    heapObjectAbandon(p);
  }
}

void DynamicsType::operator delete(void* p, uint32_t) noexcept { DynamicsType::operator delete(p); }

uint32_t DynamicsType::blockOf(const void* p) { return heapObjectAddress(ObjectTypeManager::objectTypeCache, p); }

// MCX.EXE 2.99.7.2601 @ 0x0065a440 ?init@DynamicsType@@UAEJPAVFitIniFile@@@Z (DynamicsType::init)
int32_t DynamicsType::init(FitIniFile*) { return 0; }

// MCX.EXE 2.99.7.2601 @ 0x0065a3e0 ?destroy@DynamicsType@@UAEXXZ (DynamicsType::destroy)
void DynamicsType::destroy() {}

// MCX.EXE 2.99.7.2601 @ 0x0065a970 ?getDynamicsTypeClass@DynamicsType@@UAEKXZ (DynamicsType::getDynamicsTypeClass)
uint32_t DynamicsType::getDynamicsTypeClass() { return 0; }
