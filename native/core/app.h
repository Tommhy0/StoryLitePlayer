#pragma once
#include "io.h"
namespace sl {
void init(const Strings& sources={});
void stop();
void pause(bool);
void clearPointerFX();
void reducedMotion(bool reduced);
void surfaceLost();
void surfaceRestored();
void directories(const Strings& paths,bool isMem=false);
void directory(const std::string& path,bool isMem=false);
void pointer(int type,float x,float y); // 0 down, 1 move, 2 up, 3 cancel, 4 hover
void wheel(float dy);
bool typing();
void replaceSearch(const std::string& text);
void inputText(const std::string& text);
void key(int code); // ASCII + 256 left 257 right
int draw(float dt); // milliseconds to next requested frame, -1 when idle
void invalidate();
extern bool dirty;
bool automate(const std::string& script,int& stage);
}
