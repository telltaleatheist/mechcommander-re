#pragma once
// A pilot's radio (the original's L:\mcx\Sound\radio.cpp): each MechWarrior's own .PAK of spoken lines, a message made
// from one of them (and the static after it) and queued with SoundSystem, which plays it on channel 0. docs/sound.md,
// "The radio".
#include <cstdint>

class PacketFile;
class UserHeap;

// One message waiting or playing (RadioData, 0xac bytes in the original; here the pointers are the machine's).
struct RadioData {
  uint32_t msgId = 0;               // +0x00 the packet in the pilot's .PAK
  uint32_t msgType = 0;             // +0x04 the RadioMessageType
  uint32_t noiseId = 0;             // +0x08 the static's packet in NOISE.PAK (always 0)
  uint32_t unknown0c = 0;           // +0x0c
  uint8_t* data[16] = {};           // +0x10 each fragment's words (a WAV), nullptr after the last
  uint8_t* noise[16] = {};          // +0x50 each fragment's static after it
  UserHeap* heap = nullptr;         // +0x90 radioHeap
  int32_t turn = 0;                 // +0x94 the frame it was made
  void* movie = nullptr;            // +0x98 the pilot's face (an aSmackerWindow), on the tactical map
  void* smack = nullptr;            // +0x9c its Smacker movie (SmackOpen)
  uint8_t priority = 0;             // +0xa0 1 cuts in; lower plays first
  float expirationDate = 0;         // +0xa4 scenarioTime + the message's shelf life (nothing reads it)
  void* pilot = nullptr;            // +0xa8 the MechWarrior speaking
};

// RadioMessageInfo (0x1c bytes): RADIO.CSV's row for each message type.
struct RadioMessageInfo {
  uint8_t priority = 0;             // +0x00 (default 4)
  float shelfLife = 0;              // +0x04 seconds
  char movieCode = 0;               // +0x08 the face movie's letter; 'x' none
  uint8_t styles = 0;               // +0x09 how many ways the pilot says it (default 1)
  uint8_t styleChance[3] = {};      // +0x0a each way's percent
  int32_t messageMapping = 0;       // +0x10 the first way's packet in the pilot's .PAK
  int32_t pilotIdentifiesSelf = 0;  // +0x14 'y': the pilot's call sign first (packet 9 or 10), sometimes
  int32_t kludgeStyle = 0;          // +0x18 the twelfth column's 'x' (the file has ten: always 0)
};
extern RadioMessageInfo messageInfo[40];  // 0x007e3748

class Radio {
 public:
  // MechWarrior::init's (inline, 0x10 bytes): nothing open, enabled.
  Radio() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00692cc0 ?init@Radio@@QAEJPADK0@Z (Radio::init)
  int32_t init(const char* pakName, uint32_t heapSize, const char* movieName);
  // MCX.EXE 2.99.7.2601 @ 0x00692ee0 ?playMessage@Radio@@QAEJW4RadioMessageType@@@Z (Radio::playMessage)
  int32_t playMessage(int32_t type);
  // MCX.EXE 2.99.7.2601 @ 0x006933a0 ?loadMessageInfo@Radio@@QAEJXZ (Radio::loadMessageInfo)
  int32_t loadMessageInfo();

  PacketFile* radioMessages = nullptr;  // +0x00 the pilot's .PAK
  void* owner = nullptr;                // +0x04 the MechWarrior (it sets this)
  char* movieName = nullptr;            // +0x08 its face movies' name, in radioHeap
  int32_t enabled = 1;                  // +0x0c

  static Radio* radioList[256];  // 0x007e3ba8
  static PacketFile* noiseFile;  // 0x007e3fac
  static int32_t radioListGo;    // 0x007e3fb0
  static int32_t messageInfoLoaded;  // 0x007e3fb4
  static int32_t currentRadio;   // 0x007e3fb8
  static UserHeap* radioHeap;    // 0x007e3fbc
};

// The game's pieces a message reaches, not yet ported (nullptr: as there is no pilot or tactical map).
struct RadioGame {
  int32_t (*lastMessage)(void* pilot) = nullptr;  // the MechWarrior's last message (+0x54)
  bool (*playersPilot)(void* pilot) = nullptr;    // its vehicle's (+0x64) +4 is 2
  // The tactical map shows its video window: terrainTacticalMap's vtable +0x104 true, +0x10c false, +0x7c4 and
  // +0x744 set.
  bool (*videoShowing)() = nullptr;
  // aSmackerWindow (0x4c0 bytes) made over TacticalMap::GetVideoRect and the movie (moviePath + name + ".smk")
  // opened (SmackOpen(name, 0xfe000, -1)): the window, or nullptr when it couldn't be made; *smack the movie.
  void* (*makeMessageMovie)(const char* name, void** smack) = nullptr;
};
extern RadioGame radioGame;
