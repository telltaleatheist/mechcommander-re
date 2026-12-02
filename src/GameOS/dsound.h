#pragma once
// FIX (A): DirectSound, which the sound renderer (src/GameOS/) plays through, as a stand-in of our own: the device,
// its primary buffer and the secondary buffers with the methods the original calls, each as DirectSound answers
// it, and a mixer of our own in place of DirectSound's. The front end pulls the mix (src/frontend/sdl/audio_sdl.cpp);
// a test can pull it itself. docs/sound.md, "DirectSound".
#include <cstdint>
#include <mutex>

namespace dsound {

// The results the original checks (DS_OK, and DirectSound's errors as the stand-in gives them).
constexpr int32_t DS_OK = 0;
constexpr int32_t DSERR_INVALIDPARAM = int32_t(0x80070057);
constexpr int32_t DSERR_NODRIVER = int32_t(0x88780078);

// DSBUFFERDESC flags and the status and play flags.
constexpr uint32_t DSBCAPS_PRIMARYBUFFER = 0x1, DSBCAPS_STATIC = 0x2, DSBCAPS_CTRLFREQUENCY = 0x20,
                   DSBCAPS_CTRLPAN = 0x40, DSBCAPS_CTRLVOLUME = 0x80;
constexpr uint32_t DSBSTATUS_PLAYING = 0x1, DSBSTATUS_LOOPING = 0x4;
constexpr uint32_t DSBPLAY_LOOPING = 0x1;
constexpr int32_t DSBVOLUME_MIN = -10000, DSBVOLUME_MAX = 0;
constexpr int32_t DSBPAN_LEFT = -10000, DSBPAN_RIGHT = 10000;
constexpr uint32_t DSBFREQUENCY_MIN = 100, DSBFREQUENCY_MAX = 100000;

// WAVEFORMATEX (0x12 bytes in the original; packed so).
#pragma pack(push, 1)
struct WaveFormat {
  uint16_t formatTag = 0;       // +0x00 1: PCM
  uint16_t channels = 0;        // +0x02
  uint32_t samplesPerSec = 0;   // +0x04
  uint32_t avgBytesPerSec = 0;  // +0x08
  uint16_t blockAlign = 0;      // +0x0c
  uint16_t bitsPerSample = 0;   // +0x0e
  uint16_t cbSize = 0;          // +0x10
};
#pragma pack(pop)
static_assert(sizeof(WaveFormat) == 0x12, "WAVEFORMATEX");

// DSBUFFERDESC (0x14 bytes).
struct BufferDesc {
  uint32_t size = 0x14;
  uint32_t flags = 0;
  uint32_t bufferBytes = 0;
  uint32_t reserved = 0;
  const WaveFormat* format = nullptr;
};

class Device;

// IDirectSoundBuffer: a block of sound in its own format, played from its play cursor, at its volume, pan and
// frequency. The primary buffer only takes its format (the mix's) and Play.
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

  // The test's view (not DirectSound's).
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
  double position_ = 0;   // in frames, the mixer's
  int32_t volume_ = 0;    // hundredths of a decibel, 0 full
  int32_t pan_ = 0;       // hundredths of a decibel off the other side
  uint32_t frequency_ = 0;  // 0: the format's
  int32_t id_ = 0;
  Buffer* next_ = nullptr;
};

// IDirectSound.
class Device {
 public:
  int32_t CreateSoundBuffer(const BufferDesc* desc, Buffer** out, void* outer);
  int32_t SetCooperativeLevel(void* window, uint32_t level);
  uint32_t Release();
  const WaveFormat& primaryFormat() const;
};

// DirectSoundCreate: the one device (DSERR_NODRIVER when the front end has no sound to give: audioOut.open).
int32_t DirectSoundCreate(void* guid, Device** out, void* outer);

// The mix of every playing buffer, `frames` frames in the primary buffer's format (16-bit stereo), into `out`; each
// buffer's play cursor moved on. The front end's audio thread calls it (and a test may).
void mix(int16_t* out, int32_t frames);

// What the front end gives (src/frontend/sdl/audio_sdl.cpp): open starts pulling mix at the primary format's rate
// (false: no sound device), close stops. Without a front end, nothing pulls the mix: buffers then stand still.
struct AudioOut {
  bool (*open)(uint32_t sampleRate) = nullptr;
  void (*close)() = nullptr;
};
extern AudioOut audioOut;

// Each call the original makes on a buffer, for the differential tests: the method's vtable offset, the buffer's id
// and its arguments. nullptr: none.
extern void (*trace)(int32_t method, int32_t buffer, uint32_t a, uint32_t b, uint32_t c);

// Taken around the mix and every buffer change (the audio thread's and the game's).
std::recursive_mutex& mixLock();

}  // namespace dsound
