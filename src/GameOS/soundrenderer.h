#pragma once
// The sound renderer (the original's L:\mcx\Game OS\Sound Renderer\): numbered channels, each a DirectSound buffer
// playing one sound resource, a WAV in memory or one streamed from its file in a ring the timer thread refills.
// DirectSound is the stand-in in dsound.h. docs/sound.md.
#include <atomic>
#include <cstdint>

#include "GameOS/dsound.h"

class File;
class SoundResource;
class SoundTimer;

// gosEnum_SoundResourceType: a file read whole (LoadFile, which nothing uses), a WAV already in memory, a file
// streamed.
enum gosEnum_SoundResourceType : int32_t { SOUNDRESOURCE_FILE = 0, SOUNDRESOURCE_MEMORY = 1, SOUNDRESOURCE_STREAM = 2 };
// gosEnum_ChannelStatus.
enum gosEnum_ChannelStatus : int32_t { CHANNEL_PLAYING = 0, CHANNEL_PAUSED = 1, CHANNEL_STOPPED = 2 };
// A channel's properties (gos_SetChannelProperties): the buffer's controls.
constexpr uint32_t SOUND_STATIC = 1, SOUND_VOLUME = 2, SOUND_FREQUENCY = 4, SOUND_PANNING = 8;

// One sound (0x40 bytes).
class SoundResource {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00758490 ??0SoundResource@@QAE@PBDW4gosEnum_SoundResourceType@@K@Z
  SoundResource(const char* name, gosEnum_SoundResourceType type, uint32_t flags);
  // MCX.EXE 2.99.7.2601 @ 0x00758620 ??1SoundResource@@QAE@XZ (SoundResource::~SoundResource)
  ~SoundResource();
  // MCX.EXE 2.99.7.2601 @ 0x007586f0 ?LoadFile@SoundResource@@QAEXXZ (SoundResource::LoadFile)
  // A file resource's (type 0), which nothing makes. Never called; preserved.
  void LoadFile();
  // MCX.EXE 2.99.7.2601 @ 0x00758790 ?GetWaveInfo@SoundResource@@QAEXPAEPAPAUtWAVEFORMATEX@@PAPAEPAK@Z
  void GetWaveInfo(uint8_t* riff, dsound::WaveFormat** format, uint8_t** data, uint32_t* size);
  // MCX.EXE 2.99.7.2601 @ 0x00758830 ?Read@SoundResource@@QAEIPAEI_N@Z (SoundResource::Read)
  uint32_t Read(uint8_t* buffer, uint32_t bytes, bool loop);
  // MCX.EXE 2.99.7.2601 @ 0x00758920 ?CloseStream@SoundResource@@QAEXXZ (SoundResource::CloseStream)
  // Never called; preserved.
  void CloseStream();
  // MCX.EXE 2.99.7.2601 @ 0x00758970 ?Cue@SoundResource@@QAEXXZ (SoundResource::Cue)
  void Cue();
  // MCX.EXE 2.99.7.2601 @ 0x00758990 ?Open@SoundResource@@QAEXXZ (SoundResource::Open)
  void Open();
  // MCX.EXE 2.99.7.2601 @ 0x00758ca0 ?OpenFromMemory@SoundResource@@QAEXXZ (SoundResource::OpenFromMemory)
  void OpenFromMemory();

  gosEnum_SoundResourceType type;      // +0x00
  char* fileName = nullptr;            // +0x04 a copy (file and stream)
  uint8_t* data = nullptr;             // +0x08 the RIFF image (memory: the caller's)
  uint8_t* waveData = nullptr;         // +0x0c its data chunk
  uint32_t fileSize = 0;               // +0x10
  uint32_t waveSize = 0;               // +0x14 the data chunk's size (0 for a stream)
  uint32_t flags = 0;                  // +0x1c
  dsound::WaveFormat* format = nullptr;  // +0x20 into the image, or 0x12 bytes of its own (a stream)
  File* stream = nullptr;              // +0x24
  int32_t dataStart = 0;               // +0x28 where the stream's data starts in its file
  uint32_t milliseconds = 0;           // +0x2c the stream's length
  uint32_t streamSize = 0;             // +0x38 its data chunk's size, whole blocks
  uint32_t readPosition = 0;           // +0x3c Cue clears it; nothing reads it
};

// One channel (0x4c bytes).
class SoundChannel {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x007578b0 ??0SoundChannel@@QAE@XZ (SoundChannel::SoundChannel)
  SoundChannel() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00757900 ??1SoundChannel@@QAE@XZ (SoundChannel::~SoundChannel)
  ~SoundChannel();
  // MCX.EXE 2.99.7.2601 @ 0x00757940 ?CreateAndLoadBuffer@SoundChannel@@QAEXPAVSoundResource@@@Z
  void CreateAndLoadBuffer(SoundResource* resource);
  // MCX.EXE 2.99.7.2601 @ 0x00757a80 ?CreateBuffer@SoundChannel@@QAEXXZ (SoundChannel::CreateBuffer)
  void CreateBuffer();
  // MCX.EXE 2.99.7.2601 @ 0x00757b10 ?Stop@SoundChannel@@QAEXXZ (SoundChannel::Stop)
  void Stop();
  // MCX.EXE 2.99.7.2601 @ 0x00757b40 ?Play@SoundChannel@@QAEXXZ (SoundChannel::Play)
  void Play();
  // MCX.EXE 2.99.7.2601 @ 0x00757bb0 ?PlayStream@SoundChannel@@QAEXXZ (SoundChannel::PlayStream)
  void PlayStream();
  // MCX.EXE 2.99.7.2601 @ 0x00757c30 ?CreateStreamBuffer@SoundChannel@@QAEXPAVSoundResource@@@Z
  void CreateStreamBuffer(SoundResource* resource);
  // MCX.EXE 2.99.7.2601 @ 0x00757d60 ?Cue@SoundChannel@@QAEXXZ (SoundChannel::Cue)
  void Cue();
  // MCX.EXE 2.99.7.2601 @ 0x00757da0 ?WriteWaveData@SoundChannel@@QAEXI@Z (SoundChannel::WriteWaveData)
  void WriteWaveData(uint32_t bytes);
  // MCX.EXE 2.99.7.2601 @ 0x00757e80 ?StopStream@SoundChannel@@QAEXXZ (SoundChannel::StopStream)
  void StopStream();
  // MCX.EXE 2.99.7.2601 @ 0x00757ec0 ?TimerCallback@SoundChannel@@SAHK@Z (SoundChannel::TimerCallback)
  // SoundTimer's callback; no SoundTimer is ever made. Never called; preserved.
  static int32_t TimerCallback(uintptr_t channel);
  // MCX.EXE 2.99.7.2601 @ 0x00757ee0 ?ServiceBuffer@SoundChannel@@QAEHXZ (SoundChannel::ServiceBuffer)
  int32_t ServiceBuffer();
  // MCX.EXE 2.99.7.2601 @ 0x00757f60 ?WriteSilence@SoundChannel@@QAEXI@Z (SoundChannel::WriteSilence)
  // Never called; preserved.
  void WriteSilence(uint32_t bytes);
  // MCX.EXE 2.99.7.2601 @ 0x00758060 ?GetMaxWriteSize@SoundChannel@@QAEKXZ (SoundChannel::GetMaxWriteSize)
  uint32_t GetMaxWriteSize();
  // MCX.EXE 2.99.7.2601 @ 0x007580c0 ?GetSilenceData@SoundChannel@@QAEEXZ (SoundChannel::GetSilenceData)
  // WriteSilence's only. Never called; preserved.
  uint8_t GetSilenceData();
  // MCX.EXE 2.99.7.2601 @ 0x00758100 ?Pause@SoundChannel@@QAEXXZ (SoundChannel::Pause)
  // gos_PauseChannel's only. Never called; preserved.
  void Pause();
  // MCX.EXE 2.99.7.2601 @ 0x00758120 ?PauseStream@SoundChannel@@QAEXXZ (SoundChannel::PauseStream)
  // gos_PauseChannel's only. Never called; preserved.
  void PauseStream();

  float volume = 1.0f;                 // +0x00
  float panning = 0.0f;                // +0x04
  float frequency = 1.0f;              // +0x08 a multiple of the sound's own
  uint32_t properties = 0;             // +0x0c
  SoundResource* resource = nullptr;   // +0x10
  dsound::Buffer* buffer = nullptr;    // +0x14
  bool looping = false;                // +0x18
  SoundTimer* timer = nullptr;         // +0x1c never made
  int32_t cued = 0;                    // +0x20 the stream's ring filled from its start
  int32_t streaming = 0;               // +0x24
  int32_t paused = 0;                  // +0x28
  std::atomic<int32_t> servicing{0};   // +0x2c ServiceBuffer's guard (InterlockedExchange)
  uint32_t writePosition = 0;          // +0x30 where the ring is filled up to
  uint32_t ringMilliseconds = 4000;    // +0x34
  uint32_t ringBytes = 0;              // +0x38
  uint32_t timerPeriod = 125;          // +0x3c SoundTimer's, never used
  uint32_t milliseconds = 0;           // +0x40 the stream's length
  uint32_t startTime = 0;              // +0x44 timeGetTime when it started
  uint32_t elapsed = 0;                // +0x48
};

// SoundTimer (0x14 bytes): a multimedia timer calling a channel's callback. Nothing makes one.
class SoundTimer {
 public:
  // MCX.EXE 2.99.7.2601 @ 0x00758cc0 ??0SoundTimer@@QAE@XZ (SoundTimer::SoundTimer). Never called; preserved.
  SoundTimer() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00758cd0 ??1SoundTimer@@QAE@XZ (SoundTimer::~SoundTimer)
  ~SoundTimer();
  // MCX.EXE 2.99.7.2601 @ 0x00758ce0 ?Create@SoundTimer@@QAEXIIKP6AHK@Z@Z (SoundTimer::Create). Never called;
  // preserved. FIX (A): timeSetEvent is a thread of our own.
  void Create(uint32_t period, uint32_t resolution, uintptr_t user, int32_t (*callback)(uintptr_t));
  // MCX.EXE 2.99.7.2601 @ 0x00758d30 ?TimeProc@SoundTimer@@SGXIIKKK@Z (SoundTimer::TimeProc). Never called;
  // preserved.
  static void TimeProc(SoundTimer* timer);

  int32_t (*callback)(uintptr_t) = nullptr;  // +0x00
  uintptr_t user = 0;                         // +0x04
  uint32_t period = 0;                        // +0x08
  uint32_t resolution = 0;                    // +0x0c
  void* event = nullptr;                      // +0x10 the timer (timeSetEvent's id)
};

// SRLink (0x10 bytes, with a vtable) and SRLinkedList: the list of every sound resource.
struct SRLink {
  SRLink* next = nullptr;              // +0x04
  SRLink* prev = nullptr;              // +0x08
  SoundResource* item = nullptr;       // +0x0c
};
struct SRLinkedList {
  // MCX.EXE 2.99.7.2601 @ 0x00758140 (Sound Renderer.cpp:27, m_soundResources's constructor)
  SRLinkedList() = default;
  // MCX.EXE 2.99.7.2601 @ 0x00758160 (the atexit FUN_00758150 registers: m_soundResources's destructor): every
  // link let go, the resources left.
  ~SRLinkedList();
  void add(SoundResource* item);     // inline in SoundResource's constructor
  void remove(SoundResource* item);  // inline in its destructor
  SRLink* head = nullptr;              // +0x0 (0x0080a6a8)
  int32_t count = 0;                   // +0x4
};
extern SRLinkedList m_soundResources;  // 0x0080a6a8

// _srdata g_SRData (0x0080a6b0, 0x90 bytes).
struct SRData {
  int32_t numChannels = 0;             // +0x00
  SoundChannel* channels[32] = {};     // +0x04
  dsound::Device* directSound = nullptr;  // +0x84
  dsound::Buffer* primary = nullptr;   // +0x88
  int32_t unknown8c = 0;               // +0x8c
};
extern SRData g_SRData;                // 0x0080a6b0
extern int32_t globalSoundUninstalled; // 0x0080a744
extern int32_t readEntries;            // 0x0080a74c SoundResource::Read's depth

// timeGetTime (the streams' clock, milliseconds); a test may set its own.
extern uint32_t (*soundTime)();

// MCX.EXE 2.99.7.2601 @ 0x00758200 ?SoundRendererInstall@@YAXH@Z (SoundRendererInstall)
void SoundRendererInstall(int32_t channels);
// MCX.EXE 2.99.7.2601 @ 0x00758320 ?SoundRendererUninstall@@YAXXZ (SoundRendererUninstall)
void SoundRendererUninstall();
// MCX.EXE 2.99.7.2601 @ 0x007583b0 ?SoundRendererUpdate@@YAXXZ (SoundRendererUpdate). Empty; never called;
// preserved.
void SoundRendererUpdate();

// MCX.EXE 2.99.7.2601 @ 0x007583c0 ?gos_CreateSoundResource@@YAXPAPAXPBDW4gosEnum_SoundResourceType@@K@Z
void gos_CreateSoundResource(void** out, const char* name, gosEnum_SoundResourceType type, uint32_t flags);
// MCX.EXE 2.99.7.2601 @ 0x00758400 ?gos_DestroySoundResource@@YAXPAX@Z (gos_DestroySoundResource)
void gos_DestroySoundResource(void* resource);

// MCX.EXE 2.99.7.2601 @ 0x00757510 ?gos_GetChannelVolume@@YAMH@Z
float gos_GetChannelVolume(int32_t channel);
// MCX.EXE 2.99.7.2601 @ 0x00757530 ?gos_SetChannelVolume@@YAXHM@Z
void gos_SetChannelVolume(int32_t channel, float volume);
// MCX.EXE 2.99.7.2601 @ 0x00757580 ?gos_GetChannelPanning@@YAMH@Z. Never called; preserved.
float gos_GetChannelPanning(int32_t channel);
// MCX.EXE 2.99.7.2601 @ 0x007575a0 ?gos_SetChannelPanning@@YAXHM@Z
void gos_SetChannelPanning(int32_t channel, float panning);
// MCX.EXE 2.99.7.2601 @ 0x007575f0 ?gos_GetChannelFrequency@@YAMH@Z. Never called; preserved.
float gos_GetChannelFrequency(int32_t channel);
// MCX.EXE 2.99.7.2601 @ 0x00757610 ?gos_SetChannelFrequency@@YAXHM@Z. Never called; preserved.
void gos_SetChannelFrequency(int32_t channel, float frequency);
// MCX.EXE 2.99.7.2601 @ 0x00757690 ?gos_SetChannelProperties@@YAXHK@Z
void gos_SetChannelProperties(int32_t channel, uint32_t properties);
// MCX.EXE 2.99.7.2601 @ 0x007576b0 ?gos_GetChannelProperties@@YAKH@Z. Never called; preserved.
uint32_t gos_GetChannelProperties(int32_t channel);
// MCX.EXE 2.99.7.2601 @ 0x007576d0 ?gos_SetChannelVolumeOverTime@@YAXHMMH@Z. Empty; never called; preserved.
void gos_SetChannelVolumeOverTime(int32_t channel, float from, float to, int32_t time);
// MCX.EXE 2.99.7.2601 @ 0x007576e0 ?gos_SetChannelPanningOverTime@@YAXHMMH@Z. Empty; never called; preserved.
void gos_SetChannelPanningOverTime(int32_t channel, float from, float to, int32_t time);
// MCX.EXE 2.99.7.2601 @ 0x007576f0 ?gos_SetChannelFrequencyOverTime@@YAXHHHH@Z. Empty; never called; preserved.
void gos_SetChannelFrequencyOverTime(int32_t channel, int32_t from, int32_t to, int32_t time);
// MCX.EXE 2.99.7.2601 @ 0x00757700 ?gos_GetChannelPosition@@YAHH@Z. Always 0; never called; preserved.
int32_t gos_GetChannelPosition(int32_t channel);
// MCX.EXE 2.99.7.2601 @ 0x00757710 ?gos_SetChannelPosition@@YAXHH@Z. Empty; never called; preserved.
void gos_SetChannelPosition(int32_t channel, int32_t position);
// MCX.EXE 2.99.7.2601 @ 0x00757720 ?gos_SetChannelLooping@@YAXH_N@Z
void gos_SetChannelLooping(int32_t channel, bool looping);
// MCX.EXE 2.99.7.2601 @ 0x00757740 ?gos_GetChannelLooping@@YA_NH@Z. Never called; preserved.
bool gos_GetChannelLooping(int32_t channel);
// MCX.EXE 2.99.7.2601 @ 0x00757760 ?gos_PlayChannel@@YAHHPAX@Z
int32_t gos_PlayChannel(int32_t channel, void* resource);
// MCX.EXE 2.99.7.2601 @ 0x007577f0 ?gos_StopChannel@@YAXH@Z
void gos_StopChannel(int32_t channel);
// MCX.EXE 2.99.7.2601 @ 0x00757820 ?gos_PauseChannel@@YAXH@Z. Never called; preserved.
void gos_PauseChannel(int32_t channel);
// MCX.EXE 2.99.7.2601 @ 0x00757850 ?gos_GetChannelStatus@@YA?AW4gosEnum_ChannelStatus@@H@Z
gosEnum_ChannelStatus gos_GetChannelStatus(int32_t channel);

// MouseTimer's refill (updisp.cpp, 0x0061ef6f..): each channel streaming a file, its ring topped up.
void serviceStreams();
