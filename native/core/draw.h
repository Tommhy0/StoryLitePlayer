#pragma once
#include "io.h"
#include <memory>
namespace sl {
struct Vertex { float x,y,u,v; unsigned char r,g,b,a; };
// CPU decode may be scheduled on a worker. Upload owns the GL context.
struct Pixels { int w=0,h=0; std::shared_ptr<unsigned char> p; };
Pixels decode(const std::string& name);
unsigned uploadPixels(Pixels&& pixels);
unsigned texture(const std::string& path,int &w,int &h);
unsigned rgbaTexture(int w,int h,const unsigned char* pixels);
void releaseTexture(unsigned id);
void scaleUI(float x=0,float y=0,float factor=1,float degrees=0);
void mesh(unsigned id,int mode,bool pma,const Vertex* vertices,int n,const unsigned short *indices,int count);
using Color=uint32_t; // RGBA, high byte red
constexpr Color navy=0x2d4664ff, blue=0x148ad9ff, cyan=0x72daffff, pale=0xeaf4ffff, white=0xffffffff, yellow=0xffd340ff;
extern float W,H;
void symbol(const std::string& name,float cx,float cy,float side,Color tint=navy);
void clearSymbols();
void initGL();
void endGL();
void beginGL(int w,int h);
void presentGL();
void clip(float x=0,float y=0,float w=0,float h=0);
Color fade(Color c,float opacity);
void rect(float x,float y,float w,float h,Color c,float slant=0);
void gradient(float x,float y,float w,float h,Color top,Color bottom);
void line(float x,float y,float X,float Y,float thick,Color c);
void tri(float x,float y,float X,float Y,float a,float b,Color c);
void disc(float x,float y,float radius,Color c,float stroke=0);
void label(const std::string&,float x,float y,float sz,Color c=navy,int align=0,float maxW=0,bool bold=false);
float length(const std::string&,float sz);
Strings wrap(const std::string&,float sz,float w);
std::string slice(const std::string& s,int n);
int chars(const std::string&);
struct Image { unsigned id=0; int w=0,h=0; };
Image image(const std::string& path,bool urgent=true);
void paint(Image t,float x,float y,float w,float h,Color c=white,bool cover=false,float skew=0);
void cover(const std::string& path,float x,float y,float w,float h,Color c=white,float skew=0);
void warm(const Strings& paths);
void clearImages();
void cacheLimit(bool reduced);
bool pumping();
unsigned gpuMB();
void capture(const std::string& path);
}
