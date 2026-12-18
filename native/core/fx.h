#pragma once
#include "data.h"
namespace sl {
// Render before emotions(). Draw normal static picture + face patch when false.
// Only call on the GL render thread with motion enabled. time is seconds since launch.
bool portrait(const Actor& actor,float x,float y,float w,float h,unsigned tint,float time,bool freeze=false);
// Call before clearing GL resources, changing library or entering a memorial.
void clearPortraits();
struct EmotionAnchor {const Actor* actor;float left,top,width,height,age,alpha,angle=0;};
void emotions(const Data& db,const std::vector<EmotionAnchor>& anchors);
void screenFX(const Frame& f,float age,float time,bool particles=true);
void moveBackground(const Frame& f,float age,float& zoom,float& dx,float& dy,float& skew);
}
