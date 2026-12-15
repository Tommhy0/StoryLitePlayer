#pragma once
#include <memory>
#include <string>
#include <vector>

namespace sl {
struct MemItem {
    std::string key, title, speaker, music;
    int bgm = 0;
    std::string stem, fullName;
    unsigned voices=0; // Japanese, Chinese and Korean bitmask
};

// All GL interaction runs on the caller's render thread. Close before destroying
// the surface. scan() keeps paths and small metadata, never a resident skeleton.
class Memorial {
public:
    Memorial();
    ~Memorial();
    Memorial(const Memorial&) = delete;
    Memorial& operator=(const Memorial&) = delete;
    void scan();
    const std::vector<MemItem>& items() const;
    int find(const std::string& key) const;
    bool open(int idx, int language=0, bool intro=true);
    // prepare parses the skeleton and decodes atlas pages off the render thread.
    // pump uploads at most one page. open consumes a matching prepared scene.
    void prepare(int idx,int language=0,bool intro=true);
    bool pump();
    bool preparing() const;
    void language(int value);
    void close();
    bool active() const;
    const std::string& error() const;
    void draw(float dtSeconds, float width, float height);
    void press(float x, float y);
    void move(float x, float y);
    void release(bool cancel=false);
    void tap();
    // In-story clip from the external episode index, e.g. Idle_01 or Talk_1_M.
    // Pass the clip on a cue change only. A blank clip leaves the rig running.
    void play(const std::string& clip);
    const std::string& subtitle() const;
    std::string voice(); // consume the next exact event-matched local audio path
    const char* mode() const;
    bool talking() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
