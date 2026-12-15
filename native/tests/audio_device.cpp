// Link with core/audio.cpp and core/io.cpp. This test exercises the system
// device and the real VFS with a muted clip. No microphone is opened.
#include "audio.h"
#include "io.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <thread>

int main(int argc, char** argv) {
    using namespace sl::audio;
    using namespace std::chrono_literals;
    if (argc != 2) return 2;
    sl::mount({argv[1]});
    auto name = std::filesystem::u8path(argv[1]).filename().u8string();
    if (!sl::size(name)) return 3;
    if (!init()) {
        std::cerr << "no output device\n";
        return 4;
    }
    mute(true);
    auto wait = [](double value) {
        for (int n = 0; n < 150 && speaking() && voiceTime() < value; ++n)
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        return voiceTime() >= value;
    };
    voice(name);
    bool first = wait(.25);
    pause(true);
    std::this_thread::sleep_for(150ms);
    double pos = voiceTime();
    std::this_thread::sleep_for(160ms);
    bool frozen = pos == voiceTime();
    pause(false);
    bool resumed = wait(pos + .25);
    stop();
    std::this_thread::sleep_for(150ms);
    voice(name);
    bool restarted = wait(.2);
    shutdown();
    std::cout << "muted output initial=" << first << " pause=" << frozen
              << " resume=" << resumed << " restart=" << restarted << std::endl;
    return first && frozen && resumed && restarted ? 0 : 5;
}
