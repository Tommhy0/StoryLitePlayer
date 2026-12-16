#include "clickfx.h"
#include "io.h"
#include <Engine.hpp>
#include <chrono>
#include <cstdio>
#include <exception>
#ifdef _WIN32
#include <windows.h>
#include <GL/gl.h>
#else
#include <GLES3/gl3.h>
#endif

namespace sl::clickfx {
namespace {
std::unique_ptr<ba::Engine> engine;
std::unique_ptr<ba::Renderer> gpu;
int width=0,height=0;
bool supported=false;

double now(){
    using namespace std::chrono;
    return duration<double,std::milli>(steady_clock::now().time_since_epoch()).count();
}
void fallback(const std::exception& error){
    supported=false;
    gpu.reset();
    engine.reset();
    // A failed offscreen allocation must not make the next player upload fail.
    for(int i=0;i<8 && glGetError()!=GL_NO_ERROR;++i){}
    trace(std::string("ClickFX compatibility mode: ")+error.what());
}
}

void attach(){
    const auto* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major=0,minor=0;
#ifdef _WIN32
    if(version)std::sscanf(version,"%d.%d",&major,&minor);
    supported=major>3||(major==3&&minor>=3);
#else
    if(version)std::sscanf(version,"OpenGL ES %d.%d",&major,&minor);
    supported=major>=3;
#endif
    if(!supported)trace("ClickFX compatibility mode: legacy GL context");
}

void detach(){
    gpu.reset();
    engine.reset();
    width=height=0;
    supported=false;
}

void resize(int w,int h){
    if(w==width&&h==height)return;
    width=w;height=h;
    if(engine)try{
        engine->clear();
        engine->resize(w,h);
    }catch(const std::exception& e){fallback(e);}
}

void enable(bool value){
    if(!value){
        if(engine){gpu.reset();engine.reset();}
        return;
    }
    if(!supported||engine||!width||!height)return;
    try{
        auto next=std::make_unique<ba::Engine>();
        next->resize(width,height);
        gpu=ba::makeGL(true);
        engine=std::move(next);
        trace("ClickFX native: "+gpu->name());
    }catch(const std::exception& e){fallback(e);}
}

bool ready(){return !!engine;}
bool active(){return engine&&engine->active();}
void clear(){
    if(!engine)return;
    try{engine->blur();engine->clear();}
    catch(const std::exception& e){fallback(e);}
}

void input(int type,float x,float y,float logicalWidth,float logicalHeight){
    if(!engine||logicalWidth<=0||logicalHeight<=0)return;
    // Both hosts have already filtered to the primary contact. Use framebuffer
    // pixels on both axes, including on fractional DPI and ultrawide displays.
    const double px=double(x)*width/logicalWidth,py=double(y)*height/logicalHeight;
    try{
        switch(type){
        case 0:engine->down(px,py,1,now());break;
        case 1:engine->move(px,py,1,now());break;
        case 2:engine->up(1);break;
        case 3:engine->cancel(1);break;
        }
    }catch(const std::exception& e){fallback(e);}
}

void composite(){
    if(!active())return;
    try{
        const auto& frame=engine->frame(now());
        if(!engine->active())return; // The host has already redrawn the clean frame.
        gpu->render(frame,{});
        gpu->composite(0);
    }catch(const std::exception& e){fallback(e);}
}
}
