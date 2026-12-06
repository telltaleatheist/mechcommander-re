#pragma once
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/heaptable.h"

struct SpriteTreeInfo {
  uint8_t numGestures;
  uint8_t unused;
  uint8_t numParts;
};

#pragma pack(push, 1)
struct SpriteTreeGesture {
  uint8_t state;            // +0x00
  uint8_t forwardResult;    // +0x01
  uint8_t reverseResult;    // +0x02
  uint8_t symmetrical;      // +0x03
  uint8_t armSymmetrical;   // +0x04
  uint8_t numRotations[4];  // +0x05
  uint32_t numFrames;       // +0x09
  uint32_t basePacket;      // +0x0d
  float frameRate;          // +0x11
  float startVelocity;      // +0x15
  float endVelocity;        // +0x19
};
#pragma pack(pop)
static_assert(sizeof(SpriteTreeGesture) == 0x1d);

struct SpriteTreeSpecial {
  float fbXlat;                        // +0x00
  uint32_t jumpAirborne;               // +0x04
  uint32_t jumpHold;                   // +0x08
  float jumpStartLandTime;             // +0x0c
  float jumpMaxDistance;               // +0x10
  float jumpGravity;                   // +0x14
  float jumpStartVel;                  // +0x18
  uint32_t rfbWfbFrame;                // +0x1c
  uint32_t rffWffFrame;                // +0x20
  uint32_t sfbWfbFrame;                // +0x24
  uint32_t sffWffFrame;                // +0x28
  uint32_t walkToWRFrame;              // +0x2c
  uint32_t runToRWFrame;               // +0x30
  uint32_t walkToWSFrame;              // +0x34
  uint32_t sWToWalkFrame;              // +0x38
  uint32_t stupidJamieReverseFlag;     // +0x3c
  uint32_t otherJamieReverseFlag;      // +0x40
  uint32_t specialDuaneFlag;           // +0x44
  uint32_t standToGunPose;             // +0x48
  uint32_t walkToGunPose;              // +0x4c
  uint32_t runToGunPose;               // +0x50
  uint32_t reallyStupidJamieReverseFlag;  // +0x54
};
static_assert(sizeof(SpriteTreeSpecial) == 0x58);

class SpriteTree : public AppearanceType {
 public:
  SpriteTreeInfo* info = nullptr;         // +0x2c
  SpriteTreeGesture* gestures = nullptr;  // +0x30
  SpriteTreeSpecial* special = nullptr;   // +0x34
  HeapTable<Shape> shapes;
  uint32_t legFile = 0xffffffff;       // +0x3c
  uint32_t torsoFile = 0xffffffff;     // +0x40
  uint32_t rightArmFile = 0xffffffff;  // +0x44
  uint32_t leftArmFile = 0xffffffff;   // +0x48
  char* transitions = nullptr;         // +0x4c
  int32_t preloaded = 0;               // +0x50
  int32_t numShapes = 0;               // +0x54

  static void* operator new(size_t size) noexcept { return newBlock(size, 0x58); }
  ~SpriteTree() override { SpriteTree::destroy(); }

  int32_t init(PacketFile* file, uint32_t size, int32_t keepIt) override;
  void destroy() override;
  void removeShape(Shape* shape) override;
  HeapTable<Shape>* frameTable() override { return &shapes; }

  void preloadGestures(int32_t unused1, float unused2);
  int32_t loadIniFile(PacketFile* file, uint32_t size);
  void setGesture(int32_t gesture, int32_t part, float rotation, float unused, int32_t& flip, float& frameRate);
  Shape* getGesture(int32_t gesture, int32_t part, float rotation, float unused, int32_t& flip, float& frameRate,
                    int32_t unused2, int32_t use90);
};

extern const uint32_t packetFinderArray[28];

