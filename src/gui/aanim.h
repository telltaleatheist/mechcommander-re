#pragma once
// An interface object's animation or icon (the original's L:\mcx\gui\Aanim.cpp): a VFX shape table from
// <artPath><name>, its shapes shown one after another at a frame rate. docs/gui.md.
#include <cstdint>

struct PANE;

class aAnimation {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00609450 ??0aAnimation@@QAE@XZ (aAnimation::aAnimation)
  aAnimation() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00609470 ??1aAnimation@@QAE@XZ (aAnimation::~aAnimation)
  // Clears the fields; the shapes stay (destroy frees them).
  ~aAnimation();

  // MCX.EXE 2.99.7.2601 @ 0x00609490 ?init@aAnimation@@QAEJPAD@Z (aAnimation::init)
  int32_t init(const char* shapeName);
  // MCX.EXE 2.99.7.2601 @ 0x006094e0 ?destroy@aAnimation@@QAEXXZ (aAnimation::destroy)
  void destroy();
  // MCX.EXE 2.99.7.2601 @ 0x00609520 ?shapeTable@aAnimation@@QAEPAXXZ (aAnimation::shapeTable)
  void* shapeTable() { return shapes; }
  // MCX.EXE 2.99.7.2601 @ 0x00609530 ?loadShape@aAnimation@@QAEJPAD@Z (aAnimation::loadShape)
  int32_t loadShape(const char* shapeName);
  // MCX.EXE 2.99.7.2601 @ 0x00609690 ?width@aAnimation@@QAEJXZ (aAnimation::width)
  int32_t width() { return widthValue; }
  // MCX.EXE 2.99.7.2601 @ 0x006096a0 ?height@aAnimation@@QAEJXZ (aAnimation::height)
  int32_t height() { return heightValue; }
  // MCX.EXE 2.99.7.2601 @ 0x006096b0 ?drawFrame@aAnimation@@QAEXJPAU_pane@@JJ@Z (aAnimation::drawFrame)
  void drawFrame(int32_t which, PANE* pane, int32_t x, int32_t y);
  // MCX.EXE 2.99.7.2601 @ 0x006096e0 ?draw@aAnimation@@QAEXPAU_pane@@JJ@Z (aAnimation::draw)
  void draw(PANE* pane, int32_t x, int32_t y);
  // MCX.EXE 2.99.7.2601 @ 0x00609750 ?nextFrame@aAnimation@@QAEJXZ (aAnimation::nextFrame)
  int32_t nextFrame();
  // MCX.EXE 2.99.7.2601 @ 0x00609770 ?setFrame@aAnimation@@QAEXJ@Z (aAnimation::setFrame)
  void setFrame(int32_t which) { frame = which; }
  // MCX.EXE 2.99.7.2601 @ 0x00609780 ?setFrameRate@aAnimation@@QAEXM@Z (aAnimation::setFrameRate)
  void setFrameRate(float rate) { frameRateValue = rate; }
  // MCX.EXE 2.99.7.2601 @ 0x00609790 ?currentFrame@aAnimation@@QAEJXZ (aAnimation::currentFrame)
  int32_t currentFrame() { return frame; }
  // MCX.EXE 2.99.7.2601 @ 0x006097a0 ?numberOfFrames@aAnimation@@QAEJXZ (aAnimation::numberOfFrames)
  int32_t numberOfFrames() { return frames; }
  // MCX.EXE 2.99.7.2601 @ 0x006097b0 ?frameRate@aAnimation@@QAEMXZ (aAnimation::frameRate)
  float frameRate() { return frameRateValue; }

  int32_t frame = 0;              // +0x00 the shape shown
  int32_t frames = 0;             // +0x04 the table's shapes
  uint8_t* shapes = nullptr;      // +0x08 the shape table, from guiHeap
  float frameRateValue = 15.0f;   // +0x0c frames a second
  int32_t widthValue = 0;         // +0x10 the first shape's bounds
  int32_t heightValue = 0;        // +0x14
  int32_t lastTime = 0;           // +0x18 clock() at the last frame change (loadShape: at loading)
  int32_t now = 0;                // +0x1c clock() at the last draw
};
