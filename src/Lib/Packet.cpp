// lib\packet: packet files (docs/packetfile.md).
#include "Lib/Packet.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "Lib/aError.h"
#include "Lib/ffile.h"
#include "Lib/lzcomp.h"
#include "Lib/lzdecomp.h"

// The table and the packing buffer come from systemHeap (docs/heaps.md, "The files' memory"); the unpacking buffer,
// insertPacket's and the checksum's from the C library, as in the original.

// MCX.EXE 2.99.7.2601 @ 0x0064ce50 ?clear@PacketFile@@IAEXXZ (PacketFile::clear)
void PacketFile::clear() {
  currentPacket = -1;
  numPackets = 0;
  packetBase = 0;
  packetSize = 0;
  systemHeapFree(seekTable);
  seekTable = nullptr;
}

// MCX.EXE 2.99.7.2601 @ 0x0064ce80 ?atClose@PacketFile@@IAEXXZ (PacketFile::atClose)
// A file open for writing: each entry still marked unwritten (top bits 111) gets the offset of the next written
// packet after it (or the end), so its size reads as 0; then the table goes back to the file, and the checksum.
void PacketFile::atClose() {
  if (isOpen() && fileMode != READ) {
    uint32_t next = getLength();
    currentPacket = numPackets;
    if (!seekTable) {
      for (currentPacket = currentPacket - 1; currentPacket > -1; currentPacket--) {
        seek(currentPacket * 4 + 8, 0);
        uint32_t entry = uint32_t(readLong());
        if ((entry & 0xe0000000) == 0xe0000000) {
          seek(currentPacket * 4 + 8, 0);
          writeLong(int32_t(next + 0xe0000000));
        } else {
          next = entry & 0x1fffffff;
        }
      }
    } else {
      for (currentPacket = currentPacket - 1; currentPacket > -1; currentPacket--) {
        uint32_t& entry = seekTable[currentPacket];
        if ((entry & 0xe0000000) == 0xe0000000) entry = next + 0xe0000000;
        else next = entry & 0x1fffffff;
      }
    }
    if (seekTable) {
      seek(8, 0);
      write(reinterpret_cast<const uint8_t*>(seekTable), numPackets << 2);  // little-endian, as on x86
    }
    if (usesCheckSum) {
      int32_t sum = checkSumFile();
      seek(0, 0);
      writeLong(sum);
    }
  }
  clear();
}

// MCX.EXE 2.99.7.2601 @ 0x0064cfb0 ?checkSumFile@PacketFile@@QAEJXZ (PacketFile::checkSumFile)
// The sum of the bytes after the first 4 (it reads the whole length from 4, so the last 4 read past the end).
int32_t PacketFile::checkSumFile() {
  uint32_t at = logicalPosition;
  seek(4, 0);
  uint32_t n = fileSize();
  uint8_t* image = static_cast<uint8_t*>(std::calloc(n ? n : 1, 1));
  read(image, int32_t(fileSize()));
  int32_t sum = 0;
  if (fileSize() > 4)
    for (uint32_t i = 0; i + 4 < fileSize(); i++) sum += image[i];
  std::free(image);
  seek(int32_t(at), 0);
  return sum;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d050 ?afterOpen@PacketFile@@IAEJXZ (PacketFile::afterOpen)
// The magic (or a checksum in its place), the table's size, and the table into memory when the file is read.
int32_t PacketFile::afterOpen() {
  if (numPackets == 0 && getLength() > 11) {
    int32_t first = readLong();
    if ((uint32_t(first) != PACKET_MAGIC || usesCheckSum) && checkSumFile() != first) return PACKET_OUT_OF_RANGE;
    numPackets = int32_t((uint32_t(readLong()) >> 2) - 2);
  }
  currentPacket = -1;
  if ((fileMode == READ || fileMode == RDWRITE) && numPackets != 0 && !seekTable) {
    seekTable = static_cast<uint32_t*>(systemHeapMalloc(uint32_t(numPackets) << 2));
    if (!seekTable) return PACKET_NO_TABLE_RAM;
    seek(8, 0);
    read(reinterpret_cast<uint8_t*>(seekTable), numPackets << 2);
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d110 ??0PacketFile@@QAE@XZ (PacketFile::PacketFile)
PacketFile::PacketFile() { clear(); }

// MCX.EXE 2.99.7.2601 @ 0x0064d150 ??1PacketFile@@QAE@XZ (PacketFile::~PacketFile)
PacketFile::~PacketFile() { PacketFile::close(); }

// MCX.EXE 2.99.7.2601 @ 0x0064d170 ?open@PacketFile@@UAEJPADW4FileMode@@J@Z (PacketFile::open)
int32_t PacketFile::open(const char* fname, FileMode mode, int32_t numChild) {
  int32_t result = File::open(fname, mode, numChild);
  return result == 0 ? afterOpen() : result;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d1a0 ?open@PacketFile@@UAEJPAVFile@@KJ@Z (PacketFile::open, a child)
int32_t PacketFile::open(File* parentFile, uint32_t size, int32_t numChild) {
  int32_t result = File::open(parentFile, size, numChild);
  return result == 0 ? afterOpen() : result;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d1d0 ?create@PacketFile@@UAEJPAD@Z (PacketFile::create)
// File::create calls the virtual open, this class's, which runs afterOpen; then afterOpen runs again.
int32_t PacketFile::create(const char* fname) {
  int32_t result = File::create(fname);
  return result == 0 ? afterOpen() : result;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d1f0 ?close@PacketFile@@UAEXXZ (PacketFile::close)
void PacketFile::close() {
  atClose();
  File::close();
}

// MCX.EXE 2.99.7.2601 @ 0x0064d210 ?readPacketOffset@PacketFile@@QAEJJPAJ@Z (PacketFile::readPacketOffset)
// With no table in memory every entry reads as 0xffffffff: type 7 at 0x1fffffff. Past the end, 0xffffffff and
// no type.
uint32_t PacketFile::readPacketOffset(int32_t packet, int32_t* type) {
  uint32_t entry = 0xffffffff;
  if (packet < numPackets && packet >= 0) {  // FIX (bug): a negative packet read before the table
    if (seekTable) entry = seekTable[packet];
    if (type) *type = int32_t(entry >> 29);
    entry &= 0x1fffffff;
  }
  return entry;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d250 ?readPacket@PacketFile@@QAEJJPAE@Z (PacketFile::readPacket)
// The packet's bytes, unpacked; the count, or 0 (also for type 7, and for a packed packet that unpacks to another
// size). -1 reads the current one.
int32_t PacketFile::readPacket(int32_t packet, uint8_t* buffer) {
  if (packet != -1 && packet != currentPacket && seekPacket(packet) != 0) return 0;
  if (getStorageType() == STORAGE_RAW || getStorageType() == STORAGE_FWF) {
    seek(packetBase, 0);
    return read(buffer, packetSize);
  }
  if (getStorageType() == STORAGE_LZD) {
    seek(packetBase + 4, 0);
    if (!lzPacket.buffer) {
      lzPacket.buffer = static_cast<uint8_t*>(std::malloc(lzPacket.bufferSize));
      if (!lzPacket.buffer) Fatal(-1, " No RAM to Unpack Files ");
    }
    uint32_t size = uint32_t(packetSize);
    if (int32_t(lzPacket.bufferSize) < int32_t(size)) {
      lzPacket.bufferSize = size;
      std::free(lzPacket.buffer);
      lzPacket.buffer = static_cast<uint8_t*>(std::malloc(lzPacket.bufferSize));
      if (!lzPacket.buffer) Fatal(-1, " No RAM to Unpack Files ");
    }
    if (lzPacket.buffer) {
      read(lzPacket.buffer, int32_t(size - 4));
      // FIX (A): no further than the packet's unpacked size, its buffer's (the original's stream runs on past it).
      uint32_t n = uint32_t(
          LZDecomp(buffer, lzPacket.buffer, uint32_t(packetSize - 4), uint32_t(std::max(packetUnpackedSize, 0))));
      return n == uint32_t(packetUnpackedSize) ? int32_t(n) : 0;
    }
  }
  return 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d3a0 ?readPackedPacket@PacketFile@@QAEJJPAE@Z (PacketFile::readPackedPacket)
// A packed packet's bytes as stored (it reads packetSize bytes from after the 4-byte size, 4 past its end);
// returns 0 for those, the count for the others.
int32_t PacketFile::readPackedPacket(int32_t packet, uint8_t* buffer) {
  if (packet != -1 && packet != currentPacket && seekPacket(packet) != 0) return 0;
  if (getStorageType() != STORAGE_RAW && getStorageType() != STORAGE_FWF) {
    if (getStorageType() == STORAGE_LZD) {
      seek(packetBase + 4, 0);
      read(buffer, packetSize);
    }
    return 0;
  }
  seek(packetBase, 0);
  return read(buffer, packetSize);
}

// MCX.EXE 2.99.7.2601 @ 0x0064d430 ?seekPacket@PacketFile@@QAEJJ@Z (PacketFile::seekPacket)
// Makes the packet current: its offset, its size (to the next entry's offset, or the end of the file), its type,
// and its unpacked size. Type 1 is refused here, though readPacket would read it. 0, or an error.
int32_t PacketFile::seekPacket(int32_t packet) {
  if (packet < 0) return PACKET_OUT_OF_RANGE;
  int32_t offset = int32_t(readPacketOffset(packet, &packetType));
  currentPacket = packet;
  uint32_t end = packet + 1 == numPackets ? getLength() : readPacketOffset(packet + 1);
  packetSize = int32_t(end - uint32_t(offset));
  packetBase = offset;
  seek(offset, 0);
  int32_t type = getStorageType();
  if (type == STORAGE_RAW) packetUnpackedSize = packetSize;
  else if (type == STORAGE_LZD) packetUnpackedSize = readLong();
  else if (type == STORAGE_NULL) packetUnpackedSize = 0;
  else return PACKET_WRONG_TYPE;
  return offset < 1 ? PACKET_OUT_OF_RANGE : 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d4e0 ??EPacketFile@@QAEXXZ (PacketFile::operator++): the next, kept to the last
void PacketFile::operator++() {
  if (numPackets <= ++currentPacket) currentPacket = numPackets - 1;
  seekPacket(currentPacket);
}

// MCX.EXE 2.99.7.2601 @ 0x0064d500 ??FPacketFile@@QAEXXZ (PacketFile::operator--): the one before, kept to 0
void PacketFile::operator--() {
  if (currentPacket-- < 1) currentPacket = 0;
  seekPacket(currentPacket);
}

// MCX.EXE 2.99.7.2601 @ 0x0064d520 ?getNumPackets@PacketFile@@QAEJXZ (PacketFile::getNumPackets)
int32_t PacketFile::getNumPackets() { return numPackets; }
// MCX.EXE 2.99.7.2601 @ 0x0064d530 ?getCurrentPacket@PacketFile@@QAEJXZ (PacketFile::getCurrentPacket)
int32_t PacketFile::getCurrentPacket() { return currentPacket; }
// MCX.EXE 2.99.7.2601 @ 0x0064d540 ?getPacketSize@PacketFile@@QAEJXZ (PacketFile::getPacketSize): unpacked
int32_t PacketFile::getPacketSize() { return packetUnpackedSize; }
// MCX.EXE 2.99.7.2601 @ 0x0064d550 ?getPackedPacketSize@PacketFile@@QAEJXZ (PacketFile::getPackedPacketSize)
int32_t PacketFile::getPackedPacketSize() { return packetSize; }
// MCX.EXE 2.99.7.2601 @ 0x0064d560 ?getStorageType@PacketFile@@QAEJXZ (PacketFile::getStorageType)
int32_t PacketFile::getStorageType() { return packetType; }

// MCX.EXE 2.99.7.2601 @ 0x0064d570 ?reserve@PacketFile@@QAEXJH@Z (PacketFile::reserve)
// A new file's header: the magic, the table's end, and every entry marked unwritten at that end.
void PacketFile::reserve(int32_t count, int32_t useCheckSum) {
  if (numPackets != 0) return;
  usesCheckSum = useCheckSum;
  numPackets = count;
  int32_t tableEnd = count * 4;
  writeLong(int32_t(PACKET_MAGIC));
  writeLong(tableEnd + 8);
  for (int32_t i = count; i > 0; i--) writeLong(tableEnd + 8 + int32_t(0xe0000000));
  if (!seekTable) {
    // While systemHeap runs; made but not running, none (the file's own table is used). FIX (A): with no
    // systemHeap at all, the C library (systemHeapMalloc).
    if (systemHeapRunning() || systemHeap == nullptr)
      seekTable = static_cast<uint32_t*>(systemHeapMalloc(uint32_t(numPackets) << 2));
    if (seekTable) {
      seek(8, 0);
      read(reinterpret_cast<uint8_t*>(seekTable), numPackets << 2);
    }
  }
}

// MCX.EXE 2.99.7.2601 @ 0x0064d620 ?writePacket@PacketFile@@QAEJJPAEJE@Z (PacketFile::writePacket)
// Appends the packet at the end of the file. Type 2 is packed; type 7 is packed when that is smaller, else stored
// as type 0; the packing is checked by unpacking it again, into the caller's buffer. The entries after it are
// marked unwritten at the new end, all but the last when the table is in memory (atClose mends them).
int32_t PacketFile::writePacket(int32_t packet, const uint8_t* buffer, int32_t size, uint8_t type) {
  uint8_t* packed = nullptr;
  if (type == STORAGE_NULL || type == STORAGE_LZD) {
    // +3: LZCompress's spill (FIX (A), docs/packetfile.md): the block up to 4 bytes bigger than the original's.
    packed = static_cast<uint8_t*>(systemHeapMalloc(uint32_t(size) * 2 + 3));
    if (!packed) return 0;
  }
  // Quirk (kept): a packet out of range returns with the buffer still taken (systemHeap's block stays used).
  if (packet < 0 || packet >= numPackets) return 0;
  uint32_t at = getLength();
  packetBase = int32_t(at);
  currentPacket = packet;
  packetUnpackedSize = size;
  packetSize = size;
  if (type == STORAGE_NULL) type = STORAGE_RAW;
  else if (type != STORAGE_LZD) goto store;
  {
    uint32_t n = uint32_t(LZCompress(packed, buffer, uint32_t(size)));
    if (n == 0xffffffff) return 0;
    // (Bounded by the packet's size, the buffer's: our own packing never gives more.)
    if (LZDecomp(const_cast<uint8_t*>(buffer), packed, n, uint32_t(size)) != size)
      Fatal(-1, " Holy Dogshit, Private Pyle ");
    if (type == STORAGE_LZD || int32_t(n) < size) {
      type = STORAGE_LZD;
      packetSize = int32_t(n);
    }
  }
store:
  packetType = type;
  seek(int32_t(at), 0);
  const uint8_t* bytes = buffer;
  if (packetType == STORAGE_LZD) {
    writeLong(packetUnpackedSize);
    bytes = packed;
  }
  int32_t written = write(bytes, packetSize);
  uint32_t entry = uint32_t(packetType) * 0x20000000 + uint32_t(packetBase);
  if (!seekTable) {
    seek(packet * 4 + 8, 0);
    writeLong(int32_t(entry));
  } else {
    seekTable[packet] = entry;
  }
  uint32_t* next = nullptr;
  if (seekTable) {
    packet++;
    next = seekTable + packet;
  }
  uint32_t end = getLength();
  for (; packet < numPackets - 1; packet++) {
    if (!seekTable) writeLong(int32_t(end + 0xe0000000));
    else *next++ = end + 0xe0000000;
  }
  systemHeapFree(packed);
  return written;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d980 ?writePacket@PacketFile@@QAEJJPAE@Z (PacketFile::writePacket, in place)
// Over an existing packet, at its size; 0, or an error. It writes at the file's position, which seekPacket left
// after the packet's start (and after the size of a packed one, which it refuses).
int32_t PacketFile::writePacket(int32_t packet, const uint8_t* buffer) {
  if (packet < 0 || numPackets <= packet) return 0;
  seekPacket(packet);
  if (packetType == STORAGE_LZD || packetType == STORAGE_HF) return PACKET_PACKED;
  int32_t written = write(buffer, packetSize);
  return written != packetUnpackedSize ? int32_t(PACKET_WRITE_SHORT) : 0;
}

// MCX.EXE 2.99.7.2601 @ 0x0064d7f0 ?insertPacket@PacketFile@@QAEJJPAEJE@Z (PacketFile::insertPacket)
// The whole file rewritten through "AF3456AF.788" in the current folder with the packet in place (or added at
// the end), then copied over it and reopened. Nothing in the game calls it.
int32_t PacketFile::insertPacket(int32_t packet, const uint8_t* buffer, int32_t size, uint8_t type) {
  if (packet < 0) return 0;
  uint8_t* work = static_cast<uint8_t*>(std::malloc(0xffff));
  PacketFile temp;
  int32_t result = temp.create("AF3456AF.788");
  if (numPackets <= packet) {
    numPackets++;
    // FIX (bug): the table grows with the count, the new entry at the file's end, so the packet before it reads
    // to there (the original reads one entry past its table for that packet's size).
    if (seekTable) {
      auto* grown = static_cast<uint32_t*>(std::realloc(seekTable, size_t(uint32_t(numPackets)) << 2));
      if (grown) {
        seekTable = grown;
        seekTable[numPackets - 1] = getLength() + 0xe0000000;
      }
    }
  }
  temp.reserve(numPackets, 0);
  for (int32_t i = 0; i < numPackets; i++) {
    const uint8_t* bytes;
    int32_t n;
    uint8_t t;
    if (i == packet) {
      bytes = buffer;
      n = size;
      t = type;
      if (size > 0xfffe) {  // grown to the current packet's size, and not used
        std::free(work);
        work = static_cast<uint8_t*>(std::malloc(size_t(uint32_t(packetSize))));
      }
    } else {
      seekPacket(i);
      t = uint8_t(getStorageType());
      n = getPacketSize();
      if (n > 0xfffe) {
        std::free(work);
        work = static_cast<uint8_t*>(std::malloc(size_t(uint32_t(n))));
      }
      readPacket(i, work);
      bytes = work;
    }
    temp.writePacket(i, bytes, n, t);
  }
  char name[256];
  std::strncpy(name, fileName, sizeof name - 1);  // FIX (bug): the original copies without a bound into 252 bytes
  name[sizeof name - 1] = 0;
  FileMode mode = fileMode;
  temp.close();
  close();
  win32::CopyFileA("AF3456AF.788", name, false);
  win32::DeleteFileA("AF3456AF.788");
  open(name, mode, 50);
  seekPacket(packet);
  std::free(work);  // FIX (bug): the original never frees it
  return result;
}
