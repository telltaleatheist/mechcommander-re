#pragma once
#include <cstdint>
#include <string>

class aObject;

struct DebugStart {
  std::string gif;
  int32_t frames = 0;
  int32_t screenshotFrame = 0;
  bool logEvents = false;
  bool window = false;
  void (*eachFrame)(int32_t frame) = nullptr;
  bool sound = false;
  int32_t sample = -1;
  int32_t music = -1;
  std::string movie;
  bool movieInWindow = false;
  std::string map;
  bool mapGrid = false;
  bool mapZoomedOut = false;
  bool units = false;
};

aObject* debugScreenWindow();

class Camera;
Camera* debugMapCamera();

int32_t debugMechPose(int32_t which, int32_t* gesture, int32_t* frame);

void installDebugStart(const DebugStart& options);

// FIX (A): docs/fixes.md (openFastFiles).
// systemInit's FastFile part 0x007590d0
void openFastFiles();

// systemInit's sound switches 0x0075918d to 0x0075924e
void readSoundSwitches();

// systemInit's heap sizes 0x00759185 to 0x007591e7
void readHeapSizes();
