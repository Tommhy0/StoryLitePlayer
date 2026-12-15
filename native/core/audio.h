#pragma once
#include <string>

namespace sl::audio {
// Lifecycle and playback commands are serialized on the app thread. All paths
// refer to the mounted library. Decoding and file access run on a worker.
bool init();
void shutdown();
// Reusing the same cue preserves its position. Loop positions are in seconds.
// Empty paths silence the requested bus. stop() also evicts the clip cache.
void music(const std::string& path, float gain = 1, double loopStart = 0,
           double loopEnd = 0, bool loop = true);
void effect(const std::string& path, float gain = 1);
void voice(const std::string& path, float gain = 1);
void stop();
void volume(float music, float effects, float voice);
void mute(bool muted);
void pause(bool paused);
bool speaking();
double voiceTime(); // Playback clock in seconds, frozen while paused.

#ifdef SL_AUDIO_TEST
bool initManual(unsigned rate);
void render(float* stereo, unsigned frames);
#endif
}
