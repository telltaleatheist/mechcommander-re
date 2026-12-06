#pragma once
// A pilot's radio (the original's L:\mcx\Sound\radio.cpp). docs/sound.md, "The radio".
#include <cstdint>

class PacketFile;
class UserHeap;

// RadioData (0xac bytes in the original). Fields: docs/sound.md, "Layouts".
struct RadioData {
  uint32_t msgId = 0;               // +0x00
  uint32_t msgType = 0;             // +0x04
  uint32_t noiseId = 0;             // +0x08
  uint32_t unknown0c = 0;           // +0x0c
  uint8_t* data[16] = {};           // +0x10
  uint8_t* noise[16] = {};          // +0x50
  UserHeap* heap = nullptr;         // +0x90
  int32_t turn = 0;                 // +0x94
  void* movie = nullptr;            // +0x98
  void* smack = nullptr;            // +0x9c
  uint8_t priority = 0;             // +0xa0
  float expirationDate = 0;         // +0xa4
  void* pilot = nullptr;            // +0xa8
};

// RadioMessageInfo (0x1c bytes): one RADIO.CSV row. Fields: docs/sound.md, "Layouts".
struct RadioMessageInfo {
  uint8_t priority = 0;             // +0x00
  float shelfLife = 0;              // +0x04
  char movieCode = 0;               // +0x08
  uint8_t styles = 0;               // +0x09
  uint8_t styleChance[3] = {};      // +0x0a
  int32_t messageMapping = 0;       // +0x10
  int32_t pilotIdentifiesSelf = 0;  // +0x14
  int32_t kludgeStyle = 0;          // +0x18
};
extern RadioMessageInfo messageInfo[40];  // 0x007e3748

class Radio {
 public:
  // MechWarrior::init's inline set-up (0x10 bytes). Fields: docs/sound.md, "Layouts".
  Radio() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00692cc0 ?init@Radio@@QAEJPADK0@Z (Radio::init)
  int32_t init(const char* pakName, uint32_t heapSize, const char* movieName);
  // MCX.EXE 2.99.7.2601 @ 0x00692ee0 ?playMessage@Radio@@QAEJW4RadioMessageType@@@Z (Radio::playMessage)
  int32_t playMessage(int32_t type);
  // MCX.EXE 2.99.7.2601 @ 0x006933a0 ?loadMessageInfo@Radio@@QAEJXZ (Radio::loadMessageInfo)
  int32_t loadMessageInfo();

  PacketFile* radioMessages = nullptr;  // +0x00
  void* owner = nullptr;                // +0x04
  char* movieName = nullptr;            // +0x08
  int32_t enabled = 1;                  // +0x0c

  static Radio* radioList[256];  // 0x007e3ba8
  static PacketFile* noiseFile;  // 0x007e3fac
  static int32_t radioListGo;    // 0x007e3fb0
  static int32_t messageInfoLoaded;  // 0x007e3fb4
  static int32_t currentRadio;   // 0x007e3fb8
  static UserHeap* radioHeap;    // 0x007e3fbc
};

// Hooks to the game's pieces. docs/sound.md, "What is still a hook".
struct RadioGame {
  int32_t (*lastMessage)(void* pilot) = nullptr;  // +0x54
  bool (*playersPilot)(void* pilot) = nullptr;    // +0x64
  bool (*videoShowing)() = nullptr;
  void* (*makeMessageMovie)(const char* name, void** smack) = nullptr;
};
extern RadioGame radioGame;
