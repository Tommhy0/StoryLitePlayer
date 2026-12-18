#pragma once
#include <memory>
#include <string>
#include <vector>

namespace sl {
inline constexpr int fallMs=1783;
inline int fallDirection(const std::string& cmd){
    if(cmd=="falldownl"||cmd=="falldownleft")return -1;
    return cmd=="falldownr"||cmd=="falldownright"||cmd=="fall"?1:0;
}
struct Episode {
    std::string id, title, subtitle, memorial, section;
};
struct Chapter {
    std::string title, image, intro;
    int first=0,count=0;
};
struct CastItem {
    std::string name, group, image;
    int count=0;
};
struct Book {
    int category = 0; // main, bond, event, fan
    std::string key, title, subtitle, image;
    std::vector<Episode> episodes;
    std::string shortName, mapImage, logo, source, cover;
    std::vector<Chapter> chapters;
    bool volume=false;
};
struct Actor {
    std::string key, image, patch, action, enter, exit, emote, shape;
    bool lit = true;
    float x = .5f, height = .91f, lift = 0;
    float px = 0, py = 0, pw = 1, ph = 1; // patch normalized to image
    float fromX = .5f, origin = 0; // origin: fraction of width to offset
    int order = 0;
    std::string face, emoteImage,rig,base;
    float widthPx=800,heightPx=1400;
    float headX=.5f,headY=.28f,emoteY=.18f; // normalized to the cropped portrait
    int hit = 0, slot = 0;
    float enterDelay = 0; // seconds until a falling predecessor clears the slot
};
struct Emote {
    struct Key {float tick,x,y,degrees,sx,sy,alpha;};
    struct Part {float u,v,w,h,width,height;std::vector<Key> keys;};
    float ticks = 0;
    std::vector<Part> parts;
};
struct Overlay {
    std::string text;
    float x=0,y=0,size=64;
    int align=1;
    bool instant=false,serial=false;
};
struct Message {
    std::string text, image;
    bool mine = false;
};
struct Frame {
    std::string kind = "end"; // d, s, p, q, fx, chat, end
    std::string markup;
    std::string text, speaker, bg, music, sound, voice, popup, transition, effect, screen, memorial;
    int waitMs = -1, transitionMs = 500, defaultChoice = -1;
    std::vector<Actor> actors;
    std::vector<std::pair<std::string,std::string>> exits;
    std::vector<std::string> choices;
    std::vector<Message> messages;
    float progress = 0;
    bool shake = false;
    std::string clip; // memorial animation, retain while unchanged
    int timedMs = -1; // exact memorial advance delay, if >=0
    float zoom = 1, zoomX = 0, zoomY = 0;
    int zoomMs = 0;
    bool instant = false, touch = false, continuesClip = false;
    float musicStart = 0, musicEnd = 0, musicVolume = 1;
    std::vector<std::string> sounds;
    std::string overlay;
    std::vector<Overlay> captions;
    bool menu=true, panY=false, bondCard=false;
    float panFrom=0,panTo=0,panSec=0;
};
struct Data {
    std::vector<Book> books;
    Frame frame;
    std::string error, lobbyMusic, clickSound;
    int indexedEpisodes=0;
    size_t resources=0;
    void scan();
    bool start(int book, int episode, bool linked = true);
    bool next(int choice = -1); // invalid choices or end => false
    bool back();
    // One standalone AAP/AAP2 episode, compressed as SLS2. No media are read.
    std::vector<unsigned char> compile(int book) const;
    std::string resource(const std::string& key) const; // e.g. music/12.ogg
    std::vector<std::string> preload() const;
    const Emote* emote(const std::string& key) const;
    std::vector<CastItem> people(int book, int first=-1, int count=1) const;
    std::vector<std::string> cast(int book, int episode = -1, bool npc = false) const;
private:
    struct Impl;
    std::shared_ptr<Impl> impl;
};
} // namespace sl
