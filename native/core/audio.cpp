#include "audio.h"
#include "io.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define STB_VORBIS_HEADER_ONLY
#include "../third/miniaudio/stb_vorbis.c"
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_GENERATION
#define MA_NO_ENCODING
#define MA_NO_NULL
#define MINIAUDIO_IMPLEMENTATION
#include "../third/miniaudio/miniaudio.h"
#undef STB_VORBIS_HEADER_ONLY
#include "../third/miniaudio/stb_vorbis.c"

namespace sl::audio {
namespace {
// Two music lanes crossfade. A voice can interrupt the previous line without
// stealing one of the six concurrent effects. All counters wrap unsigned.
constexpr unsigned Voice = 2, FirstFx = 3, Lanes = 9;
constexpr unsigned Frames = 1024, Blocks = 8;
constexpr unsigned Page = 65536;
using uint = unsigned;

float level(float x) {
    return std::isfinite(x) ? std::clamp(x, 0.f, 1.f) : 0;
}

struct Cue {
    std::string path;
    float gain = 1;
    double first = 0, last = 0;
    bool repeat = false;
    uint id = 0;
};

// Keep only a few small *compressed* sound effects to avoid seeks on HDDs.
struct Cache {
    struct Entry { std::string path; std::shared_ptr<Bytes> bytes; };
    std::array<Entry, 12> ring;
    uint next = 0;
    std::shared_ptr<Bytes> get(const std::string& path, bool shortClip) {
        if (shortClip) for (auto& entry : ring)
            if (path == entry.path) return entry.bytes;
        auto data = std::make_shared<Bytes>(sl::read(path));
        if (shortClip && !data->empty() && data->size() <= 96 * 1024)
            ring[next++ % ring.size()] = {path, data};
        return data;
    }
};

struct Stream {
    ma_decoder decoder{};
    Cue cue;
    std::shared_ptr<Bytes> source;
    Bytes page;
    uint64_t length = 0, offset = 0, base = 0, cursor = 0, first = 0, last = 0;
    bool ready = false;

    ~Stream() { if (ready) ma_decoder_uninit(&decoder); }

    // Large PCM or compressed tracks use the virtual filesystem's range API.
    static ma_result readPage(ma_decoder* d, void* out, size_t bytes, size_t* done) {
        auto& s = *static_cast<Stream*>(d->pUserData);
        size_t n = 0;
        while (n < bytes && s.offset < s.length) {
            if (s.offset < s.base || s.offset >= s.base + s.page.size()) {
                s.base = s.offset;
                s.page = sl::read(s.cue.path, s.base, std::min<uint64_t>(s.length - s.base, Page));
                if (s.page.empty()) break;
            }
            size_t from = size_t(s.offset - s.base);
            size_t take = std::min(bytes - n, s.page.size() - from);
            if (out) std::memcpy(static_cast<unsigned char*>(out) + n, s.page.data() + from, take);
            n += take;
            s.offset += take;
        }
        if (done) *done = n;
        return n ? MA_SUCCESS : MA_AT_END;
    }

    static ma_result seekPage(ma_decoder* d, ma_int64 by, ma_seek_origin from) {
        auto& s = *static_cast<Stream*>(d->pUserData);
        ma_int64 p = from == ma_seek_origin_current ? s.offset :
                     from == ma_seek_origin_end ? s.length : 0;
        if (by < -p || by > ma_int64(s.length) - p) return MA_BAD_SEEK;
        s.offset = uint64_t(p + by);
        return MA_SUCCESS;
    }

    bool open(const Cue& request, uint rate, Cache& cache, bool effect) {
        cue = request;
        length = sl::size(cue.path);
        if (!length || length > 0x7fffffff) return false;
        auto cfg = ma_decoder_config_init(ma_format_f32, 2, rate);
        // Pull-mode Vorbis permits precise loop seeks. For normal game files
        // retain only the encoded payload, never a full decoded PCM track.
        if (length <= 4 * 1024 * 1024) {
            source = cache.get(cue.path, effect);
            ready = source && !source->empty() &&
                ma_decoder_init_memory(source->data(), source->size(), &cfg, &decoder) == MA_SUCCESS;
        } else {
            ready = ma_decoder_init(readPage, seekPage, this, &cfg, &decoder) == MA_SUCCESS;
        }
        if (!ready) return false;
        auto frame = [rate](double s) -> uint64_t {
            return s > 0 && s < 86400 ? uint64_t(s * rate + .5) : 0;
        };
        if (cue.repeat) {
            first = frame(cue.first);
            last = frame(cue.last);
            ma_uint64 end = 0;
            if ((first || last) && ma_decoder_get_length_in_pcm_frames(&decoder, &end) == MA_SUCCESS && end) {
                if (first >= end) first = 0;
                if (last > end) last = end;
            }
            if (last <= first + 16) last = 0;
        }
        return true;
    }

    // Fill across a loop boundary in the same block. A bad/truncated loop
    // must never leave the decoder retrying an empty stream forever.
    bool decode(float* stereo, uint& n) {
        n = 0;
        bool rewound = false;
        while (n < Frames) {
            uint64_t wanted = Frames - n;
            if (last) wanted = std::min(wanted, last - cursor);
            ma_uint64 got = 0;
            auto result = wanted ? ma_decoder_read_pcm_frames(&decoder, stereo + 2*n, wanted, &got)
                                 : MA_AT_END;
            cursor += got;
            n += uint(got);
            if (got) rewound = false;
            if (result == MA_SUCCESS && got) continue;
            if (!cue.repeat || rewound || (result != MA_SUCCESS && result != MA_AT_END)) return false;
            if (ma_decoder_seek_to_pcm_frame(&decoder, first) != MA_SUCCESS) return false;
            cursor = first;
            rewound = true;
        }
        return true;
    }
};

struct Block {
    uint id, frames;
    bool final;
    float gain, samples[Frames * 2];
};

// Single producer (decoder), single consumer (device). Blocks carry their
// request ID so an interrupted cue can be dropped without flushing the device.
struct Lane {
    std::atomic<uint> id{0}, done{0}, tail{0}, head{0};
    std::array<Block, Blocks> blocks;
    std::unique_ptr<Stream> stream; // decoder thread only
    uint used = 0, playing = 0, elapsed = 0; // device thread only
    float fade = 0;
    bool active() const {
        auto current = id.load();
        return current && done.load() != current;
    }
    void fill() {
        if (!active()) { stream.reset(); return; }
        while (stream && stream->cue.id == id.load()) {
            uint write = tail.load(std::memory_order_relaxed);
            if (write - head.load(std::memory_order_acquire) == Blocks) break;
            auto& b = blocks[write % Blocks];
            b.id = stream->cue.id;
            b.gain = stream->cue.gain;
            b.final = !stream->decode(b.samples, b.frames);
            tail.store(write + 1, std::memory_order_release);
            if (b.final) stream.reset();
        }
    }
    Block* front() {
        uint read = head.load(std::memory_order_relaxed);
        while (read != tail.load(std::memory_order_acquire)) {
            auto& b = blocks[read % Blocks];
            if (b.id == id.load() && b.id != done.load()) return &b;
            used = 0;
            head.store(++read, std::memory_order_release);
        }
        return nullptr;
    }
    void pop() {
        used = 0;
        head.store(head.load(std::memory_order_relaxed) + 1, std::memory_order_release);
    }
};

struct Engine {
    ma_device device{};
    uint rate = 0, serial = 0, nextEffect = 0, musicLane = 0;
    Cue current;
    std::atomic<float> bg{1}, fx{1}, speech{1};
    std::atomic<bool> muted{false}, paused{false};
    std::atomic<uint> musicId{0}, voiceFrames{0};
    uint audible = 0;
    std::array<Lane, Lanes> lanes;
    std::array<Cue, Lanes> requested;
    std::thread worker;
    std::condition_variable wake;
    std::mutex mutex;
    bool changed = false, quit = false, clearCache = false, hardware = false;

    ~Engine() {
        { std::lock_guard<std::mutex> guard(mutex); quit = true; }
        wake.notify_one();
        if (worker.joinable()) worker.join();
        if (hardware) ma_device_uninit(&device);
    }
    void send(uint i, Cue cue) {
        if (!cue.path.empty()) {
            if (!++serial) ++serial;
            cue.id = serial;
            cue.gain = level(cue.gain);
        }
        lanes[i].id.store(cue.id);
        requested[i] = std::move(cue);
        changed = true;
    }
    void run() {
        Cache cache;
        bool started = false, active = false;
        std::array<uint, Lanes> processed{};
        for (;;) {
            std::array<Cue, Lanes> pending;
            {
                std::unique_lock<std::mutex> lock(mutex);
                auto notified = [&]{ return changed || quit; };
                if (active) wake.wait_for(lock, std::chrono::milliseconds(32), notified);
                else wake.wait(lock, notified);
                if (quit) break;
                if (changed) {
                    for (uint i = 0; i < Lanes; ++i) {
                        if (processed[i] != requested[i].id) pending[i] = requested[i];
                        processed[i] = requested[i].id;
                    }
                    changed = false;
                }
                if (clearCache) { cache = {}; clearCache = false; }
            }
            // Refill active lanes before any new file read, then handle voices
            // and short effects first. A new song fades in when PCM is ready.
            for (auto& lane : lanes) lane.fill();
            for (uint j = 0; j < Lanes; ++j) {
                uint i = (Voice + j) % Lanes;
                auto& lane = lanes[i];
                auto& cue = pending[i];
                if (!cue.id || cue.id != lane.id.load()) continue;
                lane.stream = std::make_unique<Stream>();
                if (!lane.stream->open(cue, rate, cache, i >= FirstFx)) {
                    lane.stream.reset();
                    lane.done.store(cue.id);
                    continue;
                }
                lane.fill();
            }
            active = !paused.load() && std::any_of(lanes.begin(), lanes.end(),
                [](const Lane& l) { return l.active(); });
            if (hardware && started != active) {
                if (active) {
                    started = ma_device_start(&device) == MA_SUCCESS;
                    if (!started) {
                        for (auto& lane : lanes) lane.done.store(lane.id.load());
                        active = false;
                    }
                } else {
                    ma_device_stop(&device);
                    started = false;
                }
            }
        }
        if (hardware && started) ma_device_stop(&device);
    }
    // Hard real-time path. No disk I/O, heap traffic, locks or codec calls.
    void mix(float* out, uint frames) {
        std::fill_n(out, frames * 2, 0.f);
        if (paused.load()) return;
        auto target = musicId.load();
        if (!target) audible = 0;
        else for (uint i = 0; i < 2; ++i) {
            auto& lane = lanes[i];
            if (lane.id.load() != target) continue;
            if (lane.done.load() == target) audible = 0;
            else if (lane.front()) audible = target;
        }
        const float step = 1.f / (.310f * rate);
        for (uint i = 0; i < Lanes; ++i) {
            auto& lane = lanes[i];
            float base = (i < Voice ? bg : i == Voice ? speech : fx).load();
            uint pos = 0;
            while (pos < frames) {
                auto* b = lane.front();
                if (!b) break;
                // A decoder can publish a new lane between the target check
                // above and this loop. Begin its ramp on the next callback.
                if (i < Voice && b->id == musicId.load() && b->id != audible) break;
                if (lane.playing != b->id) {
                    lane.playing = b->id;
                    lane.elapsed = 0;
                    lane.fade = i < Voice ? 0.f : 1.f;
                }
                uint n = std::min(frames - pos, b->frames - lane.used);
                auto* src = b->samples + lane.used * 2;
                auto* dst = out + pos * 2;
                float gain = b->gain * base;
                bool retiring = i < Voice && b->id != audible;
                if (i < Voice && (retiring || lane.fade < 1)) {
                    for (uint f = 0; f < n; ++f) {
                        lane.fade = std::clamp(lane.fade + (retiring ? -step : step), 0.f, 1.f);
                        float g = gain * lane.fade;
                        dst[2*f] += g * src[2*f];
                        dst[2*f+1] += g * src[2*f+1];
                    }
                } else {
                    for (uint f = 0; f < 2*n; ++f) dst[f] += gain * src[f];
                }
                pos += n;
                lane.used += n;
                lane.elapsed += n;
                if (i == Voice && b->id == lane.id.load()) voiceFrames.store(lane.elapsed);
                bool end = (lane.used == b->frames && b->final) || (retiring && lane.fade == 0);
                if (end) lane.done.store(b->id);
                if (end || lane.used == b->frames) lane.pop();
                if (end) break;
            }
        }
        if (muted.load()) std::fill_n(out, frames * 2, 0.f);
        else for (uint i = 0; i < 2*frames; ++i) out[i] = std::clamp(out[i], -1.f, 1.f);
    }
};

std::unique_ptr<Engine> engine;
}

bool init() {
    if (engine) return true;
    auto e = std::make_unique<Engine>();
    auto cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.periodSizeInMilliseconds = 12;
    cfg.pUserData = e.get();
    cfg.dataCallback = [](ma_device* device, void* data, const void*, ma_uint32 count) {
        static_cast<Engine*>(device->pUserData)->mix(static_cast<float*>(data), count);
    };
    if (ma_device_init(nullptr, &cfg, &e->device) != MA_SUCCESS) return false;
    e->hardware = true;
    e->rate = e->device.sampleRate;
    e->worker = std::thread(&Engine::run, e.get());
    engine = std::move(e);
    return true;
}

void shutdown() { engine.reset(); }

void music(const std::string& path, float gain, double first, double last, bool loop) {
    if (!engine) return;
    auto& e = *engine;
    auto& old = e.current;
    if (path == old.path && gain == old.gain && first == old.first && last == old.last &&
        loop == old.repeat && (path.empty() || e.lanes[e.musicLane].active())) return;
    old = {path, gain, first, last, loop};
    std::lock_guard<std::mutex> lock(e.mutex);
    if (path.empty()) e.musicId.store(0);
    else {
        e.musicLane ^= 1;
        e.send(e.musicLane, old);
        e.musicId.store(e.requested[e.musicLane].id);
    }
    e.wake.notify_one();
}

void effect(const std::string& path, float gain) {
    if (!engine) return;
    auto& e = *engine;
    std::lock_guard<std::mutex> lock(e.mutex);
    if (path.empty()) for (uint i = FirstFx; i < Lanes; ++i) e.send(i, {});
    else if (!e.muted.load() && !e.paused.load() && e.fx.load() > 0)
        e.send(FirstFx + e.nextEffect++ % (Lanes - FirstFx), {path, gain});
    e.wake.notify_one();
}

void voice(const std::string& path, float gain) {
    if (!engine) return;
    auto& e = *engine;
    std::lock_guard<std::mutex> lock(e.mutex);
    e.send(Voice, {path, gain});
    e.voiceFrames.store(0);
    e.wake.notify_one();
}

void stop() {
    if (!engine) return;
    auto& e = *engine;
    std::lock_guard<std::mutex> lock(e.mutex);
    for (uint i = 0; i < Lanes; ++i) e.send(i, {});
    e.current = {};
    e.musicId.store(0);
    e.voiceFrames.store(0);
    e.clearCache = true;
    e.wake.notify_one();
}
void volume(float music, float effects, float voice) {
    if (!engine) return;
    engine->bg.store(level(music));
    engine->fx.store(level(effects));
    engine->speech.store(level(voice));
}
void mute(bool muted) { if (engine) engine->muted.store(muted); }
void pause(bool paused) {
    if (!engine || engine->paused.exchange(paused) == paused) return;
    std::lock_guard<std::mutex> lock(engine->mutex);
    engine->changed = true;
    engine->wake.notify_one();
}
bool speaking() { return engine && engine->lanes[Voice].active(); }
double voiceTime() { return engine ? double(engine->voiceFrames.load()) / engine->rate : 0; }

#ifdef SL_AUDIO_TEST
bool initManual(unsigned rate) {
    if (engine || !rate) return false;
    engine = std::make_unique<Engine>();
    engine->rate = rate;
    engine->worker = std::thread(&Engine::run, engine.get());
    return true;
}
void render(float* stereo, unsigned frames) { engine->mix(stereo, frames); }
#endif
}
