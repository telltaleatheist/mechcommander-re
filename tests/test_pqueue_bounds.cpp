// A full PriorityQueue writes its last node 16 bytes past its block (docs/heaps.md, PriorityQueue). When the block
// is the last in its heap, those bytes land on the heap's end marker, still inside the heap's own memory: the
// marker takes the last 16 to 19 bytes. Run under the address sanitizer, a write past the memory fails the run.
#include <cstdint>
#include <cstring>

#include "Lib/Heap.h"
#include "Lib/Pqueue.h"
#include "check.h"

TEST(pqueue_full_last_block_stays_in_heap) {
  UserHeap* saved = systemHeap;
  int queues = 0;
  for (uint32_t memSize = 0x400; memSize < 0x410; ++memSize) {
    for (int32_t max = 1; max <= 40; ++max) {
      UserHeap heap;
      EXPECT(heap.init(memSize, "pqueue bounds") == 0);
      systemHeap = &heap;
      PriorityQueue q;
      q.init(max, -1000);
      // malloc hands out the top of the free block, so the queue's block is the last before the end marker.
      const uint32_t node0 = heap.addressOf(q.pqList);
      const uint32_t blockEnd = node0 - 8 + (heap.block(node0 - 8)->blockSize & ~1u);
      EXPECT(blockEnd == heap.heapEnd);
      int32_t n = 0;
      for (PQNode item{}; item.key = 500 - n, item.id = n, q.insert(item) == 0;) ++n;
      EXPECT(n == max + 2);
      // The last node sits at the block's end, over the end marker, and ends inside the heap's memory.
      const uint32_t last = node0 + uint32_t(n) * 0x10;
      EXPECT(last == blockEnd);
      EXPECT(heap.at(last) + 0x10 <= heap.getHeapPtr() + memSize);
      PQNode written;
      std::memcpy(&written, heap.at(last), sizeof written);
      EXPECT(written.id >= 0 && written.id < n);
      systemHeap = saved;
      heap.destroy();
      ++queues;
    }
  }
  EXPECT(queues == 16 * 40);
}
