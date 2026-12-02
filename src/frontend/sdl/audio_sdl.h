#pragma once
// The sound's output on SDL 3: the DirectSound stand-in's mix (src/GameOS/dsound.h) pulled by SDL's audio device.
// docs/sound.md, "What reaches the speakers".
#include <cstdint>
#include <vector>

namespace sdlfe {
// Points dsound::audioOut at SDL: DirectSoundCreate opens the default playback device (or the dummy driver's, under
// SDL_AUDIO_DRIVER=dummy) at the mix's format, and the device's callback mixes as it needs.
void useSdlAudio();

// The tests': every frame the device took (16-bit stereo, 22050 Hz) appended to `out`, nullptr none.
void captureAudio(std::vector<int16_t>* out);
}  // namespace sdlfe
