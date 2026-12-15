#pragma once
#include "data.h"
namespace sl {
// Render before emotion(). Draw normal static picture + face patch when false.
// Only call on the GL render thread with motion enabled. time is seconds since launch.
bool portrait(const Actor& actor,float x,float y,float w,float h,unsigned tint,float time,bool freeze=false);
// Call before clearing GL resources, changing library or entering a memorial.
void clearPortraits();
void emotion(const Data& db,const Actor& actor,float x,float y,float age);
void screenFX(const Frame& f,float age,float time,bool particles=true);
void moveBackground(const Frame& f,float age,float& zoom,float& dx,float& dy,float& skew);
}
