// Compile with core/audio.cpp and -DSL_AUDIO_TEST. Do not link io.cpp: the
// virtual files below let this test verify the exact byte ranges requested.
#include "audio.h"
#include "io.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <thread>

namespace {
std::atomic<unsigned> reads{0}, maxRead{0};
sl::Bytes wave;
const char* song;
const char* sfx;
const char* line;
void check(bool ok, const char* why) {
    if (!ok) { std::cerr << "FAIL " << why << std::endl; std::exit(1); }
}
void makeWave() {
    // 48 kHz 16-bit mono, virtual 60-second source. A one-second period
    // starts loud then falls to silence. Looping the first 50ms stays loud.
    unsigned bytes = 48000 * 2 * 60;
    wave.resize(44 + bytes);
    auto word = [](unsigned at, unsigned x, unsigned n = 4) {
        for (unsigned i = 0; i < n; ++i) wave[at+i] = (x >> (8*i)) & 255;
    };
    std::memcpy(&wave[0], "RIFF", 4); word(4, bytes+36);
    std::memcpy(&wave[8], "WAVEfmt ", 8); word(16, 16);
    word(20, 1, 2); word(22, 1, 2); word(24, 48000);
    word(28, 96000); word(32, 2, 2); word(34, 16, 2);
    std::memcpy(&wave[36], "data", 4); word(40, bytes);
    for (unsigned i = 0; i < 2400; ++i) word(44+i*2, 16384, 2);
}
using namespace std::chrono_literals;
float pump(unsigned blocks) {
    float data[2*480];
    float peak = 0;
    while (blocks--) {
        sl::audio::render(data, 480);
        for (float x : data) {
            check(std::isfinite(x) && x >= -1 && x <= 1, "sample range");
            peak = std::max(peak, std::abs(x));
        }
        std::this_thread::sleep_for(4ms);
    }
    return peak;
}
}

namespace sl {
uint64_t size(const std::string& path) {
    if (path == "wave") return wave.size();
    std::ifstream f(path, std::ios::binary|std::ios::ate);
    return f ? uint64_t(f.tellg()) : 0;
}
Bytes read(const std::string& path, uint64_t offset, uint64_t count) {
    ++reads;
    uint64_t end = size(path);
    if (offset >= end) return {};
    count = count ? std::min(count, end-offset) : end-offset;
    maxRead = std::max(maxRead.load(), unsigned(count));
    if (path == "wave") return Bytes(wave.begin()+offset, wave.begin()+offset+count);
    std::ifstream f(path, std::ios::binary);
    Bytes result(static_cast<size_t>(count));
    f.seekg(offset);
    if (!f.read(reinterpret_cast<char*>(result.data()), count)) return {};
    return result;
}
}

int main(int argc, char** argv) {
    using namespace sl::audio;
    makeWave();
    check(initManual(48000), "manual mixer");
    music("wave", 1, .01, .05);
    check(pump(60) > .4f, "PCM loop / fade in");
    check(pump(12) > .4f, "loop remains in first 50ms");
    check(maxRead <= 65536, "paged WAV range");
    volume(.25f, 1, 1);
    float peak = pump(4);
    check(peak > .1f && peak < .14f, "independent BGM gain");
    volume(1, 1, 1);
    music("");
    pump(40);
    check(pump(4) == 0, "fade out");
    voice("missing");
    pump(10);
    check(!speaking(), "missing clip");
    if (argc == 4) {
        song = argv[1]; sfx = argv[2]; line = argv[3];
        music(song, 1, .1, .6);
        check(pump(110) > .001f && pump(24) > .001f, "real Ogg loop");
        auto n = reads.load();
        music(song, 1, .1, .6);
        pump(12);
        check(reads == n, "same cue isn't reloaded");
        stop();
        effect(sfx);
        check(pump(65) > .001f, "real MP3");
        n = reads;
        effect(sfx);
        check(pump(65) > .001f && reads == n, "effect cache");
        stop();
        voice(line);
        check(speaking() && pump(140) > .001f && voiceTime() > .8, "real Vorbis voice");
        pause(true);
        double t = voiceTime();
        check(pump(10) == 0 && voiceTime() == t, "pause");
        mute(true);
        pause(false);
        check(pump(20) == 0 && voiceTime() > t, "mute advances voice");
        mute(false);
        check(pump(60) > .001f, "voice resumes");
        for (unsigned i = 0; i < 90 && speaking(); ++i) pump(10);
        check(!speaking() && voiceTime() > 2, "voice completed");
        for (int i = 0; i < 100; ++i) {
            if (!(i % 7)) stop();
            music(i%2 ? song : "wave", 1, .002, .08);
            voice(line);
            effect(sfx);
            if (!(i%9)) pump(1);
        }
        stop();
        check(!speaking() && pump(12) == 0, "stale requests discarded");
    }
    shutdown();
    check(initManual(44100), "sample rate reinit");
    voice("wave");
    check(pump(12) > .1f, "resampling");
    shutdown();
    std::cout << "pass: native audio, read calls " << reads.load() << std::endl;
}
