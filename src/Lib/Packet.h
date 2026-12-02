#pragma once
// lib\packet: a packet file (.pak), a table of offsets and the packets they point to (the original's
// L:\mcx\Lib\Packet.cpp). The format, the packet types and the quirks: docs/packetfile.md.
#include <cstdint>

#include "Lib/File.h"
#include "Lib/Heap.h"

// Packet storage types, the top 3 bits of a table entry.
enum PacketType : uint8_t { STORAGE_RAW = 0, STORAGE_FWF = 1, STORAGE_LZD = 2, STORAGE_HF = 3, STORAGE_NULL = 7 };

constexpr int32_t PACKET_OUT_OF_RANGE = -0x4520fffc;  // also a bad checksum
constexpr int32_t PACKET_WRONG_TYPE = -0x4520fff5;
constexpr int32_t PACKET_NO_TABLE_RAM = -0x4520fff4;
constexpr int32_t PACKET_PACKED = -0x4520fffb;       // writePacket in place on a packed packet
constexpr uint32_t PACKET_WRITE_SHORT = 0xbadf000a;
constexpr uint32_t PACKET_MAGIC = 0xfeedface;

class PacketFile : public File {
 public:
  // File::operator new (0x006453a0) with this class's size: its block in systemHeap the original's 0x6c bytes.
  static void* operator new(size_t size) noexcept { return fileObjectNew(size, 0x6c); }
  int32_t numPackets = 0;        // +0x4c
  int32_t currentPacket = -1;    // +0x50
  int32_t packetSize = 0;        // +0x54 its bytes in the file (packed, with the 4-byte size, for type 2)
  int32_t packetBase = 0;        // +0x58 its offset
  int32_t packetType = 0;        // +0x5c
  int32_t packetUnpackedSize = 0;// +0x60
  uint32_t* seekTable = nullptr; // +0x64 the table, in memory
  int32_t usesCheckSum = 0;      // +0x68

  PacketFile();
  ~PacketFile();

  int32_t open(File* parentFile, uint32_t fileSize, int32_t numChildren = 50) override;
  int32_t open(const char* fname, FileMode mode = READ, int32_t numChildren = 50) override;
  int32_t create(const char* fname) override;
  void close() override;
  // MCX.EXE 2.99.7.2601 @ 0x0064d140 ?getFileClass@PacketFile@@UAE?AW4FileClass@@XZ (PacketFile::getFileClass)
  FileClass getFileClass() override { return PACKETFILE; }

  int32_t afterOpen();
  void atClose();
  void clear();
  int32_t checkSumFile();

  uint32_t readPacketOffset(int32_t packet, int32_t* type = nullptr);
  int32_t seekPacket(int32_t packet);
  int32_t readPacket(int32_t packet, uint8_t* buffer);
  int32_t readPackedPacket(int32_t packet, uint8_t* buffer);
  void operator++();
  void operator--();
  int32_t getNumPackets();
  int32_t getCurrentPacket();
  int32_t getPacketSize();
  int32_t getPackedPacketSize();
  int32_t getStorageType();

  void reserve(int32_t count, int32_t useCheckSum = 0);
  int32_t writePacket(int32_t packet, const uint8_t* buffer, int32_t size, uint8_t type);
  int32_t writePacket(int32_t packet, const uint8_t* buffer);
  int32_t insertPacket(int32_t packet, const uint8_t* buffer, int32_t size, uint8_t type);
};
