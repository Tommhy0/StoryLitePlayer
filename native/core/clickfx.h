#pragma once

namespace sl::clickfx {
// Single render thread. Attach and detach while the host's GL context is current.
void attach();
void detach();
void resize(int width,int height);
void enable(bool value);
bool ready();
bool active();
void clear();
void input(int type,float x,float y,float logicalWidth,float logicalHeight);
void composite();
}
