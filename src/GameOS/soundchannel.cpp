// The sound renderer's channels (the original's L:\mcx\Game OS\Sound Renderer\Sound Channel.cpp): docs/sound.md.
#include <cstring>
#include <mutex>

#include "GameOS/soundrenderer.h"
#include "Lib/aError.h"
#include "crt/ftol.h"
#include "fixes/fixes.h"
#include "gui/mouse.h"

namespace {
SoundChannel* channel(int32_t i) { return g_SRData.channels[i]; }

// FIX (A): the game's thread changes a channel's buffer while the timer thread may be refilling it (the original
// takes SoundCritSec only around the refills): each call that changes a channel takes it too.
using SoundLock = std::lock_guard<std::recursive_mutex>;

// DirectSound's buffer flags for a channel's properties.
uint32_t bufferFlags(uint32_t properties) {
  uint32_t flags = 0;
  if (properties & SOUND_STATIC) flags = dsound::DSBCAPS_STATIC;
  if (properties & SOUND_FREQUENCY) flags |= dsound::DSBCAPS_CTRLFREQUENCY;
  if (properties & SOUND_PANNING) flags |= dsound::DSBCAPS_CTRLPAN;
  if (properties & SOUND_VOLUME) flags |= dsound::DSBCAPS_CTRLVOLUME;
  return flags;
}

// DirectSound's pan for the channel's -1..1. FIX (bug): the original cuts the pan to a whole number before scaling
// it, so only -1, 0 and 1 move a sound, and the game's own pans (never past a half) all play in the middle; with
// the fix, scaled first (docs/sound.md, "Volume and pan").
int32_t panOf(float panning) {
  return mcfix::bugFixes() ? crt_ftol(double(panning) * 10000.0) : crt_ftol(double(panning)) * 10000;
}

// The channel's volume, frequency and pan on its new buffer, those its properties allow. Quirk (kept): the volume
// runs from -20 dB (0) to full (1), never silent.
void applyControls(SoundChannel* c, dsound::Buffer* b) {
  if (c->properties & SOUND_VOLUME) b->SetVolume(-2000 - crt_ftol(double(c->volume) * -2000.0));
  if (c->properties & SOUND_FREQUENCY) {
    uint32_t f;
    b->GetFrequency(&f);
    b->SetFrequency(uint32_t(crt_ftol(double(int64_t(f)) * double(c->frequency))));
  }
  if (c->properties & SOUND_PANNING) b->SetPan(panOf(c->panning));
}
}  // namespace

float gos_GetChannelVolume(int32_t ch) { return channel(ch)->volume; }

void gos_SetChannelVolume(int32_t ch, float volume) {
  SoundLock lock(soundCritSec());
  dsound::Buffer* b = channel(ch)->buffer;
  if (b) b->SetVolume(-2000 - crt_ftol(double(volume) * -2000.0));
  channel(ch)->volume = volume;
}

float gos_GetChannelPanning(int32_t ch) { return channel(ch)->panning; }

void gos_SetChannelPanning(int32_t ch, float panning) {
  SoundLock lock(soundCritSec());
  dsound::Buffer* b = channel(ch)->buffer;
  if (b) b->SetPan(panOf(panning));
  channel(ch)->panning = panning;
}

float gos_GetChannelFrequency(int32_t ch) { return channel(ch)->frequency; }

// The buffer's frequency times this, no more than 100 kHz.
void gos_SetChannelFrequency(int32_t ch, float frequency) {
  SoundLock lock(soundCritSec());
  dsound::Buffer* b = channel(ch)->buffer;
  if (b) {
    uint32_t f;
    b->GetFrequency(&f);
    uint32_t to = uint32_t(crt_ftol(double(int64_t(f)) * double(frequency)));
    if (to > 100000) to = 100000;
    channel(ch)->buffer->SetFrequency(to);
  }
  channel(ch)->frequency = frequency;
}

void gos_SetChannelProperties(int32_t ch, uint32_t properties) { channel(ch)->properties = properties; }
uint32_t gos_GetChannelProperties(int32_t ch) { return channel(ch)->properties; }
void gos_SetChannelVolumeOverTime(int32_t, float, float, int32_t) {}
void gos_SetChannelPanningOverTime(int32_t, float, float, int32_t) {}
void gos_SetChannelFrequencyOverTime(int32_t, int32_t, int32_t, int32_t) {}
int32_t gos_GetChannelPosition(int32_t) { return 0; }
void gos_SetChannelPosition(int32_t, int32_t) {}
void gos_SetChannelLooping(int32_t ch, bool looping) { channel(ch)->looping = looping; }
bool gos_GetChannelLooping(int32_t ch) { return channel(ch)->looping; }

// A sound in memory: a new buffer, then played from the start (or on, when paused). A stream: the one playing
// stopped, a ring for the new one, then played.
int32_t gos_PlayChannel(int32_t ch, void* resource) {
  SoundLock lock(soundCritSec());
  if (!resource) return 0;
  SoundResource* r = static_cast<SoundResource*>(resource);
  SoundChannel* c = channel(ch);
  if (c->paused == 0) {
    if (r->type != SOUNDRESOURCE_STREAM) {
      c->CreateAndLoadBuffer(r);
      channel(ch)->Play();
      return 0;
    }
    if (c->streaming != 0) c->StopStream();
    channel(ch)->CreateStreamBuffer(r);
    r->Cue();
    c = channel(ch);
  } else if (r->type != SOUNDRESOURCE_STREAM) {
    c->Play();
    return 0;
  }
  c->PlayStream();
  return 0;
}

void gos_StopChannel(int32_t ch) {
  SoundLock lock(soundCritSec());
  SoundChannel* c = channel(ch);
  if (!c->resource) return;
  c->paused = 0;
  if (c->resource->type != SOUNDRESOURCE_STREAM) {
    c->Stop();
    return;
  }
  c->StopStream();
}

void gos_PauseChannel(int32_t ch) {
  SoundLock lock(soundCritSec());
  SoundChannel* c = channel(ch);
  if (!c->resource) return;
  if (c->resource->type != SOUNDRESOURCE_STREAM) {
    c->Pause();
    return;
  }
  c->PauseStream();
}

// Stopped with no sound; paused; playing while its buffer plays or it streams; else stopped.
gosEnum_ChannelStatus gos_GetChannelStatus(int32_t ch) {
  SoundLock lock(soundCritSec());
  SoundChannel* c = channel(ch);
  if (!c->resource) return CHANNEL_STOPPED;
  if (c->paused != 0) return CHANNEL_PAUSED;
  uint32_t status;
  c->buffer->GetStatus(&status);
  if (!(status & dsound::DSBSTATUS_PLAYING) && channel(ch)->streaming == 0) return CHANNEL_STOPPED;
  return CHANNEL_PLAYING;
}

SoundChannel::~SoundChannel() {
  if (timer) {
    delete timer;
    timer = nullptr;
  }
  if (buffer) {
    buffer->Release();
    buffer = nullptr;
  }
}

// A buffer the sound's size, the sound copied in, then the channel's controls.
void SoundChannel::CreateAndLoadBuffer(SoundResource* r) {
  if (buffer) buffer->Release();
  resource = r;
  if (!g_SRData.directSound) Fatal(0xffffffff, "DirectSound isn't initialized!\n");
  CreateBuffer();
  dsound::Buffer* b = buffer;
  void* p1 = nullptr;
  void* p2 = nullptr;
  uint32_t n1 = 0, n2 = 0;
  // FIX (A): when Lock refuses (a sound with no data), the original copies through the pointers it never got.
  if (b->Lock(0, r->waveSize, &p1, &n1, &p2, &n2, 0) == dsound::DS_OK) {
    std::memcpy(p1, r->waveData, n1);
    if (n2 != 0) std::memcpy(p2, r->waveData + n1, n2);
  }
  b->Unlock(p1, n1, p2, n2);
  applyControls(this, b);
}

void SoundChannel::CreateBuffer() {
  dsound::BufferDesc desc;
  desc.flags = bufferFlags(properties);
  desc.bufferBytes = resource->waveSize;
  desc.format = resource->format;
  if (g_SRData.directSound->CreateSoundBuffer(&desc, &buffer, nullptr) != dsound::DS_OK)
    Fatal(0xffffffff, "CreateSoundBuffer failed!");
}

void SoundChannel::Stop() {
  dsound::Buffer* b = buffer;
  uint32_t status;
  b->GetStatus(&status);
  if (status & dsound::DSBSTATUS_PLAYING) {
    b->Stop();
    b->SetCurrentPosition(0);
  }
}

// From the start unless paused; looping as the channel says.
void SoundChannel::Play() {
  dsound::Buffer* b = buffer;
  uint32_t status;
  b->GetStatus(&status);
  if (status & dsound::DSBSTATUS_PLAYING) b->Stop();
  if (paused == 0) b->SetCurrentPosition(0);
  paused = 0;
  b->Play(0, 0, looping ? dsound::DSBPLAY_LOOPING : 0);
}

// The ring filled first (unless paused or already), then played round and round; the clock started.
void SoundChannel::PlayStream() {
  if (!buffer) return;
  if (streaming != 0) StopStream();
  if (cued == 0 && paused == 0) Cue();
  paused = 0;
  if (buffer->Play(0, 0, dsound::DSBPLAY_LOOPING) == dsound::DS_OK) {
    startTime = soundTime();
    streaming = 1;
    cued = 0;
    return;
  }
  Fatal(0xffffffff, "Error, playstream failed\n\r");
}

// A ring of ringMilliseconds of the stream (4 seconds), or the sound's size if more (a stream's is 0).
void SoundChannel::CreateStreamBuffer(SoundResource* r) {
  if (buffer) buffer->Release();
  resource = r;
  dsound::BufferDesc desc;
  desc.flags = bufferFlags(properties);
  ringBytes = r->format->avgBytesPerSec * ringMilliseconds / 1000;
  if (ringBytes < r->waveSize) ringBytes = r->waveSize;
  desc.bufferBytes = ringBytes;
  milliseconds = r->milliseconds;
  desc.format = r->format;
  g_SRData.directSound->CreateSoundBuffer(&desc, &buffer, nullptr);
  applyControls(this, buffer);
}

void SoundChannel::Cue() {
  if (cued != 0) return;
  writePosition = 0;
  resource->Cue();
  buffer->SetCurrentPosition(0);
  WriteWaveData(ringBytes);
  cued = 1;
}

// The next `bytes` of the stream into the ring from writePosition (looping back to the stream's start if the
// channel loops; else silence after its end).
void SoundChannel::WriteWaveData(uint32_t bytes) {
  dsound::Buffer* b = buffer;
  uint8_t* p1 = nullptr;
  uint8_t* p2 = nullptr;
  uint32_t n1 = 0, n2 = 0;
  if (b->Lock(writePosition, bytes, reinterpret_cast<void**>(&p1), &n1, reinterpret_cast<void**>(&p2), &n2, 0) !=
      dsound::DS_OK) {
    Fatal(0xffffffff, "Cannot read wave data!\n");
    return;
  }
  uint32_t got2 = 0;
  const uint32_t got1 = resource->Read(p1, n1, looping);
  bool ok = false;
  if (got1 == n1) {
    if (!p2) {
      ok = true;
    } else {
      got2 = resource->Read(p2, n2, looping);
      ok = got2 == n2;
    }
  }
  if (!ok) Fatal(0xffffffff, "Cannot read wave data!\n");
  writePosition = (writePosition + got2 + got1) % ringBytes;
  b->Unlock(p1, got1, p2, got2);
}

void SoundChannel::StopStream() {
  if (streaming == 0) return;
  buffer->Stop();
  if (timer) delete timer;
  timer = nullptr;
  streaming = 0;
}

int32_t SoundChannel::TimerCallback(uintptr_t user) {
  SoundChannel* c = reinterpret_cast<SoundChannel*>(user);
  if (c->streaming != 0) return c->ServiceBuffer();
  return 1;
}

// The ring topped up to the play cursor; a stream that doesn't loop stops once its length has played (by the
// clock). 0 when a refill is already under way.
int32_t SoundChannel::ServiceBuffer() {
  if (servicing.exchange(1) != 0) return 0;
  elapsed = soundTime() - startTime;
  const uint32_t n = GetMaxWriteSize();
  if (n != 0) WriteWaveData(n);
  if (milliseconds <= elapsed && !looping) StopStream();
  servicing.exchange(0);
  return 1;
}

// Quirk (kept): past the ring's end, the silence goes over the first part again, not the second (both in the ring).
void SoundChannel::WriteSilence(uint32_t bytes) {
  uint8_t* p1 = nullptr;
  uint8_t* p2 = nullptr;
  uint32_t n1 = 0, n2 = 0;
  if (buffer->Lock(writePosition, bytes, reinterpret_cast<void**>(&p1), &n1, reinterpret_cast<void**>(&p2), &n2,
                   0) != dsound::DS_OK) {
    Fatal(0xffffffff, "Error, unable to lock sound buffer\n\r");
    return;
  }
  const uint8_t s = GetSilenceData();
  std::memset(p1, s, n1);
  uint32_t second = 0;
  if (p2) {
    std::memset(p1, s, n1);
    second = n2;
  }
  writePosition = (second + n1 + writePosition) % ringBytes;
  buffer->Unlock(p1, n1, p2, second);
}

// From writePosition up to the play cursor, round the ring.
uint32_t SoundChannel::GetMaxWriteSize() {
  uint32_t play, write;
  if (buffer->GetCurrentPosition(&play, &write) != dsound::DS_OK) {
    Fatal(0xffffffff, "GetCurrentPosition Failed!\n\r");
    return 0;
  }
  if (writePosition <= play) return play - writePosition;
  return ringBytes - writePosition + play;
}

uint8_t SoundChannel::GetSilenceData() {
  const uint16_t bits = resource->format->bitsPerSample;
  if (bits == 8) return 0x80;
  if (bits == 16) return 0;
  Fatal(0xffffffff, "Unsupported BitsPerSample");
  return 0;
}

void SoundChannel::Pause() {
  paused = 1;
  buffer->Stop();
}

void SoundChannel::PauseStream() {
  paused = 1;
  StopStream();
}
