// The sound renderer's install and the timer (the original's L:\mcx\Game OS\Sound Renderer\Sound Renderer.cpp and
// Sound Timer.cpp): docs/sound.md.
#include "GameOS/soundrenderer.h"

#include <atomic>
#include <chrono>
#include <thread>

#include "Lib/aError.h"

SRData g_SRData;
int32_t globalSoundUninstalled = 0;

namespace {
uint32_t steadyMilliseconds() {
  using namespace std::chrono;
  return uint32_t(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}
}  // namespace

uint32_t (*soundTime)() = steadyMilliseconds;

// DirectSound made (a Fatal when it can't be), the primary buffer at 22050 Hz, 16-bit stereo, played; then the
// channels made.
void SoundRendererInstall(int32_t channels) {
  g_SRData = SRData{};
  if (dsound::DirectSoundCreate(nullptr, &g_SRData.directSound, nullptr) != dsound::DS_OK)
    Fatal(0xffffffff,
          "DirectSound was unable to initialize itself.\nShutdown any other sound-producing application.");
  const dsound::WaveFormat primary{1, 2, 0x5622, 0x15888, 4, 16, 0};
  dsound::BufferDesc desc;
  desc.flags = dsound::DSBCAPS_PRIMARYBUFFER;
  g_SRData.directSound->SetCooperativeLevel(nullptr, 3);  // the application's window, DSSCL_EXCLUSIVE
  g_SRData.directSound->CreateSoundBuffer(&desc, &g_SRData.primary, nullptr);
  g_SRData.primary->SetFormat(&primary);
  g_SRData.primary->Play(0, 0, dsound::DSBPLAY_LOOPING);
  g_SRData.numChannels = channels;
  for (int32_t i = 0; i < channels; ++i) g_SRData.channels[i] = new SoundChannel;
}

// Once: the channels and every sound deleted, DirectSound let go.
void SoundRendererUninstall() {
  if (globalSoundUninstalled != 0) return;
  for (int32_t i = 0; i < g_SRData.numChannels; ++i) {
    if (g_SRData.channels[i]) delete g_SRData.channels[i];
  }
  for (SRLink* l = m_soundResources.head; l;) {
    SoundResource* r = l->item;
    l = l->next;
    if (!r) break;
    delete r;
  }
  if (g_SRData.directSound) g_SRData.directSound->Release();
  globalSoundUninstalled = 1;
}

void SoundRendererUpdate() {}

// MouseTimer's every 11th tick: each channel with a stream playing has its ring refilled.
void serviceStreams() {
  for (int32_t i = 0; i < g_SRData.numChannels; ++i) {
    SoundChannel* c = g_SRData.channels[i];
    if (c && c->resource && c->resource->type == SOUNDRESOURCE_STREAM && c->streaming != 0) c->ServiceBuffer();
  }
}

// SoundTimer: never made. FIX (A): timeSetEvent and timeKillEvent are a thread of our own, ticking every period.
namespace {
struct TimerThread {
  std::atomic<bool> running{true};
  std::thread thread;
};
}  // namespace

SoundTimer::~SoundTimer() {
  if (event) {
    TimerThread* t = static_cast<TimerThread*>(event);
    t->running = false;
    t->thread.join();
    delete t;
  }
}

void SoundTimer::Create(uint32_t p, uint32_t r, uintptr_t u, int32_t (*cb)(uintptr_t)) {
  user = u;
  period = p;
  resolution = r;
  callback = cb;
  TimerThread* t = new TimerThread;
  t->thread = std::thread([this, t] {
    auto next = std::chrono::steady_clock::now();
    while (t->running) {
      next += std::chrono::milliseconds(period);
      std::this_thread::sleep_until(next);
      if (t->running) TimeProc(this);
    }
  });
  event = t;
  if (!event) Fatal(0xffffffff, "SoundTimer: Couldn't create timer!\n\r");
}

void SoundTimer::TimeProc(SoundTimer* timer) { timer->callback(timer->user); }
