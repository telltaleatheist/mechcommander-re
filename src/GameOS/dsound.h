#pragma once
// FIX (A): docs/fixes.md (DirectSoundCreate).
#include <cstdint>
#include <mutex>

namespace dsound {

constexpr int32_t DS_OK = 0;
constexpr int32_t DSERR_INVALIDPARAM = int32_t(0x80070057);
constexpr int32_t DSERR_NODRIVER = int32_t(0x88780078);

constexpr uint32_t DSBCAPS_PRIMARYBUFFER = 0x1, DSBCAPS_STATIC = 0x2, DSBCAPS_CTRLFREQUENCY = 0x20,
                   DSBCAPS_CTRLPAN = 0x40, DSBCAPS_CTRLVOLUME = 0x80;
constexpr uint32_t DSBSTATUS_PLAYING = 0x1, DSBSTATUS_LOOPING = 0x4;
constexpr uint32_t DSBPLAY_LOOPING = 0x1;
constexpr int32_t DSBVOLUME_MIN = -10000, DSBVOLUME_MAX = 0;
constexpr int32_t DSBPAN_LEFT = -10000, DSBPAN_RIGHT = 10000;
constexpr uint32_t DSBFREQUENCY_MIN = 100, DSBFREQUENCY_MAX = 100000;

#pragma pack(push, 1)
struct WaveFormat {
  uint16_t formatTag = 0;       // +0x00
  uint16_t channels = 0;        // +0x02
  uint32_t samplesPerSec = 0;   // +0x04
  uint32_t avgBytesPerSec = 0;  // +0x08
  uint16_t blockAlign = 0;      // +0x0c
  uint16_t bitsPerSample = 0;   // +0x0e
  uint16_t cbSize = 0;          // +0x10
};
#pragma pack(pop)
static_assert(sizeof(WaveFormat) == 0x12, "WAVEFORMATEX");

struct BufferDesc {
  uint32_t size = 0x14;
  uint32_t flags = 0;
  uint32_t bufferBytes = 0;
  uint32_t reserved = 0;
  const WaveFormat* format = nullptr;
};

class Device;

class Buffer {
 public:
  int32_t GetCurrentPosition(uint32_t* play, uint32_t* write);
  int32_t GetFrequency(uint32_t* frequency);
  int32_t GetStatus(uint32_t* status);
  int32_t Lock(uint32_t offset, uint32_t bytes, void** p1, uint32_t* n1, void** p2, uint32_t* n2, uint32_t flags);
  int32_t Play(uint32_t reserved1, uint32_t priority, uint32_t flags);
  int32_t SetCurrentPosition(uint32_t position);
  int32_t SetFormat(const WaveFormat* format);
  int32_t SetVolume(int32_t volume);
  int32_t SetPan(int32_t pan);
  int32_t SetFrequency(uint32_t frequency);
  int32_t Stop();
  int32_t Unlock(void* p1, uint32_t n1, void* p2, uint32_t n2);
  uint32_t Release();

  int32_t volume() const { return volume_; }
  int32_t pan() const { return pan_; }
  uint32_t bytes() const { return bytes_; }
  const uint8_t* data() const { return data_; }
  const WaveFormat& format() const { return format_; }
  int32_t id() const { return id_; }

 private:
  friend class Device;
  friend void mix(int16_t*, int32_t);
  Buffer() = default;
  ~Buffer();
  bool primary_ = false;
  uint32_t flags_ = 0;
  WaveFormat format_;
  uint8_t* data_ = nullptr;
  uint32_t bytes_ = 0;
  bool playing_ = false;
  bool looping_ = false;
  double position_ = 0;
  int32_t volume_ = 0;
  int32_t pan_ = 0;
  uint32_t frequency_ = 0;
  int32_t id_ = 0;
  Buffer* next_ = nullptr;
};

class Device {
 public:
  int32_t CreateSoundBuffer(const BufferDesc* desc, Buffer** out, void* outer);
  int32_t SetCooperativeLevel(void* window, uint32_t level);
  uint32_t Release();
  const WaveFormat& primaryFormat() const;
};

int32_t DirectSoundCreate(void* guid, Device** out, void* outer);

void mix(int16_t* out, int32_t frames);

struct AudioOut {
  bool (*open)(uint32_t sampleRate) = nullptr;
  void (*close)() = nullptr;
};
extern AudioOut audioOut;

extern void (*trace)(int32_t method, int32_t buffer, uint32_t a, uint32_t b, uint32_t c);

std::recursive_mutex& mixLock();

}  // namespace dsound
