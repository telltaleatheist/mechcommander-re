#pragma once
// Mech appearances: a mech drawn in four parts (legs, torso, two arms), each from its own packet files, a frame
// for each gesture (stand, walk, run, jump, fall...) and facing (the original's L:\mcx\sprite\Spritree.cpp and
// sprite\spritree.h). The appearances themselves are MC1-48's. docs/appearance.md.
#include <cstdint>

#include "Appear/appear.h"
#include "Appear/apprtype.h"
#include "sprite/heaptable.h"

// The type's counts (3 bytes, in the data heap).
struct SpriteTreeInfo {
  uint8_t numGestures;  // +0 the FIT's NumGestures
  uint8_t unused;       // +1 never written
  uint8_t numParts;     // +2 the FIT's NumParts
};

#pragma pack(push, 1)
// A gesture (0x1d bytes, packed, in the data heap): the FIT's Gestures<n>.
struct SpriteTreeGesture {
  uint8_t state;            // +0x00
  uint8_t forwardResult;    // +0x01
  uint8_t reverseResult;    // +0x02
  uint8_t symmetrical;      // +0x03 the torso's left drawn as its right mirrored
  uint8_t armSymmetrical;   // +0x04 the arms' (1 when missing)
  uint8_t numRotations[4];  // +0x05 each part's (NumParts of them)
  uint32_t numFrames;       // +0x09
  uint32_t basePacket;      // +0x0d
  float frameRate;          // +0x11 negative: played backward
  float startVelocity;      // +0x15
  float endVelocity;        // +0x19
};
#pragma pack(pop)
static_assert(sizeof(SpriteTreeGesture) == 0x1d);

// The FIT's SpecialInfo block (0x58 bytes, in the data heap).
struct SpriteTreeSpecial {
  float fbXlat;                        // +0x00 fb_d_xlat
  uint32_t jumpAirborne;               // +0x04
  uint32_t jumpHold;                   // +0x08
  float jumpStartLandTime;             // +0x0c
  float jumpMaxDistance;               // +0x10
  float jumpGravity;                   // +0x14
  float jumpStartVel;                  // +0x18
  uint32_t rfbWfbFrame;                // +0x1c r_fb_w_fb_frame
  uint32_t rffWffFrame;                // +0x20 r_ff_w_ff_frame
  uint32_t sfbWfbFrame;                // +0x24 s_fb_w_fb_frame
  uint32_t sffWffFrame;                // +0x28 s_ff_w_ff_frame
  uint32_t walkToWRFrame;              // +0x2c walk_to_w_r_frame
  uint32_t runToRWFrame;               // +0x30 run_to_r_w_frame
  uint32_t walkToWSFrame;              // +0x34 walk_to_w_s_frame (0xffffffff when missing)
  uint32_t sWToWalkFrame;              // +0x38 s_w_to_walk_frame (0xffffffff when missing)
  uint32_t stupidJamieReverseFlag;     // +0x3c (the optional ones 0 when missing)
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
  // +0x38 0x96f frames: legs from 0, torso from 0xcf, right arm from 0x3af, left arm from 0x68f.
  HeapTable<Shape> shapes;
  uint32_t legFile = 0xffffffff;       // +0x3c the mech's number in the LEGS packet files
  uint32_t torsoFile = 0xffffffff;     // +0x40
  uint32_t rightArmFile = 0xffffffff;  // +0x44
  uint32_t leftArmFile = 0xffffffff;   // +0x48
  char* transitions = nullptr;         // +0x4c the TransitionTable's 0x32a bytes (none when missing)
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

// The packet of each gesture's frames in the mech packet files (0x0078db9c, 28 of them).
extern const uint32_t packetFinderArray[28];

// A mech's appearance (MC1-48): here only its four frames, which the type clears when let go.
class MechAppearance : public Appearance {
 public:
  Shape* legShape = nullptr;       // +0x40
  Shape* torsoShape = nullptr;     // +0x44
  Shape* rightArmShape = nullptr;  // +0x48
  Shape* leftArmShape = nullptr;   // +0x4c
};
