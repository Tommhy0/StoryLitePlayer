#include "draw.h"
#include "clickfx.h"
#ifdef _WIN32
#include <windows.h>
#include <GL/gl.h>
#else
#include <GLES2/gl2.h>
#endif
#include <algorithm>
#include <unordered_map>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <filesystem>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb/stb_truetype.h"
#define STBI_NO_STDIO
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_MAX_DIMENSIONS 8192
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>
#include <webp/decode.h>
namespace sl {
using namespace std;
float W=1280,H=720;
static int ww,hh,maxTex;
static unsigned solid,atlas;
static unsigned tick;
static int drawTex=-1,blend=-1;
static vector<Vertex> verts;
static vector<unsigned short> inds;
#ifndef _WIN32
static GLuint program;
static int isFont,res;
static GLuint shader(GLenum type,const char* s) {
 GLuint t=glCreateShader(type);glShaderSource(t,1,&s,nullptr);glCompileShader(t);
 GLint ok;glGetShaderiv(t,GL_COMPILE_STATUS,&ok);if(!ok)throw runtime_error("GL shader");return t;
}
#endif
static void flush(){
 if(inds.empty())return;
 glBindTexture(GL_TEXTURE_2D,drawTex);
 if((blend&3)==1)glBlendFunc(blend&4?GL_ONE:GL_SRC_ALPHA,GL_ONE);
 else if((blend&3)==2)glBlendFunc(GL_DST_COLOR,GL_ONE_MINUS_SRC_ALPHA);
 else if((blend&3)==3)glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_COLOR);
 else glBlendFunc(blend&4?GL_ONE:GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 auto p=verts.data();
#ifdef _WIN32
 glVertexPointer(2,GL_FLOAT,sizeof(Vertex),&p->x);
 glTexCoordPointer(2,GL_FLOAT,sizeof(Vertex),&p->u);
 glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(Vertex),&p->r);
#else
 glUniform1i(isFont,(GLuint)drawTex==atlas);
 glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),&p->x);
 glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),&p->u);
 glVertexAttribPointer(2,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(Vertex),&p->r);
#endif
 glDrawElements(GL_TRIANGLES,(int)inds.size(),GL_UNSIGNED_SHORT,inds.data());
 verts.clear();inds.clear();
}
static float centerX=0,centerY=0,transform=1,rotation=0;
void scaleUI(float x,float y,float factor,float degrees){
 centerX=x;centerY=y;
 const float angle=degrees*.01745329252f;
 transform=degrees?factor*cosf(angle):factor;
 rotation=degrees?factor*sinf(angle):0;
}
void mesh(unsigned id,int mode,bool pma,const Vertex* vs,int n,const unsigned short* idx,int count){
 if(n<=0||count<=0||n>65535)return;
 if(!id)id=solid;
 int mix=mode|(pma?4:0);
 if((unsigned)drawTex!=id||blend!=mix||verts.size()+n>65535)flush();
 drawTex=id;blend=mix;
 size_t start=verts.size();verts.insert(verts.end(),vs,vs+n);
 if(transform!=1||rotation!=0)for(size_t i=start;i<verts.size();i++){
  auto& a=verts[i];float x=a.x-centerX,y=a.y-centerY;
  a.x=centerX+x*transform-y*rotation;a.y=centerY+y*transform+x*rotation;
 }
 for(int i=0;i<count;i++)inds.push_back((unsigned short)(start+idx[i]));
}
static Vertex pt(float x,float y,float u,float v,Color c){
 return {x,y,u,v,(unsigned char)(c>>24),(unsigned char)(c>>16),(unsigned char)(c>>8),(unsigned char)c};
}
static void quad(unsigned id,Vertex a,Vertex b,Vertex c,Vertex d){
 Vertex v[]={a,b,c,d};static const unsigned short i[]={0,1,2,2,3,0};mesh(id,0,false,v,4,i,6);
}
static void box(unsigned t,float x,float y,float w,float h,float u,float v,float r,float b,Color a,Color c,float s=0){
 quad(t,pt(x+s,y,u,v,a),pt(x+w+s,y,r,v,a),pt(x+w,y+h,r,b,c),pt(x,y+h,u,b,c));
}
Color fade(Color c,float op){return (c&0xffffff00u)|(unsigned)((c&255)*clamp(op,0.f,1.f));}
void rect(float x,float y,float w,float h,Color c,float s){box(0,x,y,w,h,0,0,1,1,c,c,s);}
void gradient(float x,float y,float w,float h,Color a,Color b){box(0,x,y,w,h,0,0,1,1,a,b);}
void line(float x,float y,float X,float Y,float t,Color c){
 float z=.5f*t/max(.001f,hypotf(X-x,Y-y)),a=z*(Y-y),b=z*(x-X);
 quad(0,pt(x-a,y-b,0,0,c),pt(x+a,y+b,0,0,c),pt(X+a,Y+b,0,0,c),pt(X-a,Y-b,0,0,c));
}
void tri(float x,float y,float X,float Y,float a,float b,Color c){
 Vertex vs[]={pt(x,y,0,0,c),pt(X,Y,0,0,c),pt(a,b,0,0,c)};const unsigned short i[]={0,1,2};mesh(0,0,false,vs,3,i,3);
}
void disc(float x,float y,float r,Color c,float t){
 int n=clamp(int(r*1.8f),12,64);float a=1,b=0,rr=t?max(0.f,r-t):0;
 for(int i=1;i<=n;++i){
  float d=i*6.2831853f/n,u=cosf(d),v=sinf(d);
  quad(0,pt(x+a*rr,y+b*rr,0,0,c),pt(x+a*r,y+b*r,0,0,c),pt(x+u*r,y+v*r,0,0,c),pt(x+u*rr,y+v*rr,0,0,c));a=u;b=v;
 }
}
void clip(float x,float y,float w,float h){
 flush();if(w<=0||h<=0){glDisable(GL_SCISSOR_TEST);return;}
 glEnable(GL_SCISSOR_TEST);glScissor(int(x*ww/W),int((H-y-h)*hh/H),int(w*ww/W+.5f),int(h*hh/H+.5f));
}
static unsigned upload(int w,int h,const void* data,int fmt=GL_RGBA){
 unsigned t=0;glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812f);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812f);
 glTexImage2D(GL_TEXTURE_2D,0,fmt,w,h,0,fmt,GL_UNSIGNED_BYTE,data);
 if(glGetError()!=GL_NO_ERROR){glDeleteTextures(1,&t);return 0;}return t;
}
unsigned rgbaTexture(int w,int h,const unsigned char* pixels){return upload(w,h,pixels);}
void releaseTexture(unsigned t){if(t){flush();glDeleteTextures(1,&t);}}
Pixels decode(const string& name){
 auto buf=sl::read(name);if(buf.empty())return {};
 auto p=buf.data();auto n=(int)buf.size();int w=0,h=0,num;
 bool webp=WebPGetInfo(p,n,&w,&h);
 if(!webp&&!stbi_info_from_memory(p,n,&w,&h,&num))return {};
 if(w<1||h<1||w>8192||h>8192||int64_t(w)*h>20*1024*1024)return {};
 if(webp)return {w,h,{WebPDecodeRGBA(p,n,&w,&h),WebPFree}};
 return {w,h,{stbi_load_from_memory(p,n,&w,&h,&num,4),stbi_image_free}};
}
static Image gpu(Pixels px){
 if(!px.p)return {};
 if(px.w>maxTex||px.h>maxTex){
  int f=(max(px.w,px.h)+maxTex-1)/maxTex;
  int nx=max(1,px.w/f),ny=max(1,px.h/f);
  auto data=reinterpret_cast<uint32_t*>(px.p.get());
  for(int y=0;y<ny;++y)for(int x=0;x<nx;++x)data[y*nx+x]=data[(y*px.w+x)*f];
  px.w=nx;px.h=ny;
 }
 return {upload(px.w,px.h,px.p.get()),px.w,px.h};
}
unsigned uploadPixels(Pixels&& pixels){return gpu(std::move(pixels)).id;}
unsigned texture(const string& path,int& w,int& h){
 auto px=decode(path);w=px.w;h=px.h;return gpu(std::move(px)).id;
}
struct Entry { Image t;unsigned used;bool pending;};
static unordered_map<string,Entry> cache;
static size_t bytes=0,budget=56u<<20;
void cacheLimit(bool reduced){budget=(reduced?24u:56u)<<20;}
static mutex gate;
static condition_variable wake;
static deque<string> todo;
static deque<pair<string,Pixels>> ready;
static string inFlight;
static bool stopping=false;
static unsigned epoch=0;
static thread worker;
static void decoder(){
 unique_lock<mutex> l(gate);
 for(;;){
  wake.wait(l,[]{return stopping||(!todo.empty()&&ready.size()<2);});
  if(stopping)break;
  auto name=todo.front();todo.pop_front();inFlight=name;auto generation=epoch;
  l.unlock();auto px=decode(name);l.lock();inFlight.clear();
  if(generation==epoch)ready.emplace_back(name,std::move(px));
 }
}
static void store(const string& name,Pixels px){
 Image t=gpu(std::move(px));cache[name]={t,tick,false};bytes+=size_t(t.w)*t.h*4;
}
static void pump(){
 unique_lock<mutex> l(gate);
 if(ready.empty())return;
 auto entry=std::move(ready.front());ready.pop_front();l.unlock();wake.notify_one();
 auto i=cache.find(entry.first);
 if(i!=cache.end()&&i->second.pending)store(entry.first,std::move(entry.second));
}
bool pumping(){lock_guard<mutex> l(gate);return !inFlight.empty()||!ready.empty()||!todo.empty();}
Image image(const string& name,bool urgent){
 if(name.empty())return {};
 auto i=cache.find(name);
 if(i!=cache.end()){
  i->second.used=tick;
  if(urgent&&i->second.pending){
   lock_guard<mutex> l(gate);
   auto j=find(todo.begin(),todo.end(),name);
   if(j!=todo.end()&&j!=todo.begin()){todo.erase(j);todo.push_front(name);}
  }
  return i->second.t;
 }
 lock_guard<mutex> l(gate);if(todo.size()>24&&!urgent)return {};
 cache[name]={{},tick,true};
 if(urgent)todo.push_front(name);else todo.push_back(name);
 wake.notify_one();return {};
}
void warm(const Strings& paths){for(auto& s:paths)image(s,false);}
void clearImages(){
 {lock_guard<mutex> l(gate);epoch++;todo.clear();ready.clear();}
 for(auto& c:cache)releaseTexture(c.second.t.id);cache.clear();bytes=0;
}
unsigned gpuMB(){return (unsigned)(bytes>>20);}
void paint(Image t,float x,float y,float w,float h,Color c,bool fill,float s){
 if(!t.id||w<=0||h<=0)return;
 float u=0,v=0;
 if(fill){
  float ar=t.w*h/(t.h*w);
  if(ar>1)u=(1-1/ar)*.5f;else v=(1-ar)*.5f;
 }
 box(t.id,x,y,w,h,u,v,1-u,1-v,c,c,s);
}
void cover(const string& p,float x,float y,float w,float h,Color c,float s){paint(image(p),x,y,w,h,c,true,s);}
// Rasterize a glyph once at a common em size, then batch all visible text into one atlas.
struct Font { Bytes bytes;stbtt_fontinfo info{};float scale=0;
 bool load(const string& name,int idx=0){
  bytes=localFile(name);if(bytes.empty())return false;
  int off=stbtt_GetFontOffsetForIndex(bytes.data(),idx);
  if(off<0||!stbtt_InitFont(&info,bytes.data(),off))return false;
  scale=stbtt_ScaleForMappingEmToPixels(&info,40);return true;
 }
};
static Font chinese,latin;
#ifdef __ANDROID__
bool systemGlyph(int codepoint,unsigned char* alpha64);
#endif
struct Glyph{float x,y,w,h,u,v,advance;};
static unordered_map<int,Glyph> glyphs;
static int ax,ay,row,side;
static int nextChar(const string& s,size_t& i){
 unsigned char b=s[i++];if(b<128)return b;
 int n=b<192?0:b<224?1:b<240?2:3,k=b&((1<<(6-n))-1);
 if(!n)return 0xfffd;
 for(int j=0;j<n;j++){if(i>=s.size()||(s[i]&0xc0)!=0x80)return 0xfffd;k=k*64+(s[i++]&63);}
 return k<=0x10ffff?k:0xfffd;
}
int chars(const string& s){int n=0;for(unsigned char c:s)n+=(c&192)!=128;return n;}
string slice(const string& s,int n){size_t i=0;while(i<s.size()&&n-->0)nextChar(s,i);return s.substr(0,i);}
static Font& font(int cp){return ((cp<128&&latin.scale)||!chinese.scale)?latin:chinese;}
static float advance(int cp){
 auto it=glyphs.find(cp);if(it!=glyphs.end())return it->second.advance;
 if(cp>=0x3000&&cp<0xff00)return 40;
#ifdef __ANDROID__
 if(cp>=128)return cp>=0x3000?40.f:24.f;
#endif
 auto& f=font(cp);if(!f.scale)return 30;
 int a,b;stbtt_GetCodepointHMetrics(&f.info,cp,&a,&b);return a*f.scale;
}
static Glyph glyph(int cp){
 auto it=glyphs.find(cp);if(it!=glyphs.end())return it->second;
 #ifdef __ANDROID__
 if(cp>=128){
  unsigned char alpha[64*64]={};
  if(systemGlyph(cp,alpha)){
   if(ax+67>=side){ay+=row;row=0;ax=1;}
   if(ay+67>=side){flush();glyphs.clear();ax=ay=1;row=0;}
   glBindTexture(GL_TEXTURE_2D,atlas);glTexSubImage2D(GL_TEXTURE_2D,0,ax,ay,64,64,GL_ALPHA,GL_UNSIGNED_BYTE,alpha);
   Glyph g{-4,-48,64,64,float(ax)/side,float(ay)/side,advance(cp)};
   ax+=66;row=max(row,66);glyphs.emplace(cp,g);return g;
  }
 }
#endif
 auto& f=font(cp);if(!f.scale)return {};
 int w,h,x,y;auto p=stbtt_GetCodepointBitmap(&f.info,0,f.scale,cp,&w,&h,&x,&y);
 if(ax+w+3>=side){ay+=row;row=0;ax=1;}
 if(ay+h+3>=side){flush();glyphs.clear();ax=ay=1;row=0;}
 if(p&&w&&h){
  Bytes pad((w+2)*(h+2));for(int r=0;r<h;r++)memcpy(pad.data()+1+(r+1)*(w+2),p+r*w,w);
  glBindTexture(GL_TEXTURE_2D,atlas);glTexSubImage2D(GL_TEXTURE_2D,0,ax-1,ay-1,w+2,h+2,GL_ALPHA,GL_UNSIGNED_BYTE,pad.data());
 }
 stbtt_FreeBitmap(p,nullptr);
 Glyph g{float(x),float(y),float(w),float(h),float(ax)/side,float(ay)/side,advance(cp)};
 ax+=w+3;row=max(row,h+3);glyphs.emplace(cp,g);return g;
}
float length(const string& s,float sz){float sum=0;for(size_t i=0;i<s.size();)sum+=advance(nextChar(s,i));return sum*sz/40;}
Strings wrap(const string& s,float sz,float w){
 Strings out;size_t from=0;float line=0;
 for(size_t i=0;i<s.size();){
  auto a=i;int cp=nextChar(s,i);float dw=advance(cp)*sz/40;
  if(cp==10||(line+dw>w&&a>from)){
   out.emplace_back(s.substr(from,a-from));from=cp==10?i:a;line=0;
  }
  if(cp!=10)line+=dw;
 }
 if(from<s.size())out.emplace_back(s.substr(from));return out;
}
void label(const string& s,float x,float y,float sz,Color col,int align,float limit,bool bold){
 if(s.empty())return;
 float k=sz/40,needed=(align||limit)?length(s,sz):0;
 bool cut=limit>0&&needed>limit;
 if(cut){k*=max(.79f,limit/needed);needed=min(limit,needed*k*40/sz);}
 if(align)x-=align==1?needed*.5f:needed;
 float right=x+limit;y+=k*34;
 for(size_t i=0;i<s.size();){
  int cp=nextChar(s,i);Glyph g=glyph(cp);
  bool last=cut&&i<s.size()&&x+k*(g.advance+20)>right;
  if(last)g=glyph(0x2026);
  if(g.w&&g.h){
   for(int j=0;j<=(bold?2:0);++j)box(atlas,x+g.x*k+(j==1?.91f:j==2?.38f:0.f),y+g.y*k+(j==2?.65f:0.f),g.w*k,g.h*k,g.u,g.v,g.u+g.w/side,g.v+g.h/side,col,col);
  }
  x+=g.advance*k;if(last)break;
 }
}
void initGL(){
 clickfx::attach();
 glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTex);maxTex=max(256,maxTex);
 glPixelStorei(GL_UNPACK_ALIGNMENT,1);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);
#ifdef _WIN32
 glEnable(GL_TEXTURE_2D);glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
 char path[MAX_PATH];GetWindowsDirectoryA(path,MAX_PATH);string dir=string(path)+"/Fonts/";
 if(!chinese.scale&&!chinese.load(dir+"msyh.ttc"))chinese.load(dir+"msyh.ttf");
#else
 program=glCreateProgram();
 auto vs=shader(GL_VERTEX_SHADER,"attribute vec2 pos,uv;attribute vec4 color;uniform vec2 scale;varying vec2 tc;varying vec4 tint;void main(){tc=uv;tint=color;gl_Position=vec4(pos*scale+vec2(-1.,1.),0.,1.);}");
 auto fs=shader(GL_FRAGMENT_SHADER,"precision mediump float;varying vec2 tc;varying vec4 tint;uniform sampler2D tex;uniform bool font;void main(){vec4 t=texture2D(tex,tc);gl_FragColor=tint*(font?vec4(1.,1.,1.,t.a):t);}");
 glAttachShader(program,vs);glAttachShader(program,fs);glDeleteShader(vs);glDeleteShader(fs);
 glBindAttribLocation(program,0,"pos");glBindAttribLocation(program,1,"uv");glBindAttribLocation(program,2,"color");
 glLinkProgram(program);glUseProgram(program);res=glGetUniformLocation(program,"scale");isFont=glGetUniformLocation(program,"font");
 for(int i=0;i<3;i++)glEnableVertexAttribArray(i);
 // System rasterizer supports Android's variable CFF2 collections without loading the TTC.
 if(!latin.scale&&!latin.load(workDir()+"/AnthropicSans.ttf"))latin.load("/system/fonts/Roboto-Regular.ttf");
#endif
 if(!latin.scale)latin.load(workDir()+"/AnthropicSans.ttf");
#ifdef _WIN32
 if(!latin.scale)latin.load(dir+"segoeui.ttf");
#endif
 trace(string("OpenGL ")+(const char*)glGetString(GL_RENDERER)+(chinese.scale?" CJK=local":" CJK=system"));
 side=min(2048,maxTex);unsigned whitePixel=0xffffffff;solid=upload(1,1,&whitePixel);atlas=upload(side,side,nullptr,GL_ALPHA);ax=ay=1;row=0;
 stopping=false;worker=thread(decoder);
}
void beginGL(int w,int h){
 scaleUI();
 ww=max(1,w);hh=max(1,h);W=max(1024.f,720.f*ww/hh);H=W*hh/ww;
 clickfx::resize(ww,hh);
 glViewport(0,0,ww,hh);glClearColor(.91f,.96f,1,1);glClear(GL_COLOR_BUFFER_BIT);
#ifdef _WIN32
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,H,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
#else
 glUseProgram(program);glUniform2f(res,2.f/W,-2.f/H);
#endif
 tick++;pump();
}
void presentGL(){
 flush();
 clickfx::composite();
 while(bytes>budget||cache.size()>192){
  auto old=cache.end();
  for(auto it=cache.begin();it!=cache.end();++it)if(!it->second.pending&&it->second.used+2<tick&&(old==cache.end()||it->second.used<old->second.used))old=it;
  if(old==cache.end())break;
  auto t=old->second.t;releaseTexture(t.id);bytes-=size_t(t.w)*t.h*4;cache.erase(old);
 }
}
void endGL(){
 clickfx::detach();
 {lock_guard<mutex> l(gate);stopping=true;}wake.notify_one();if(worker.joinable())worker.join();
 clearSymbols();clearImages();releaseTexture(solid);releaseTexture(atlas);glyphs.clear();
#ifndef _WIN32
 glDeleteProgram(program);
#endif
}
void capture(const string& path){
#ifdef _WIN32
 flush();Bytes b(ww*hh*4);glReadPixels(0,0,ww,hh,GL_RGBA,GL_UNSIGNED_BYTE,b.data());
 for(size_t i=0;i<b.size();i+=4)swap(b[i],b[i+2]);
 BITMAPFILEHEADER h={0x4d42,(DWORD)b.size()+54,0,0,54};BITMAPINFOHEADER d={40,ww,hh,1,32,BI_RGB};
 FILE* f=_wfopen(filesystem::u8path(path).c_str(),L"wb");if(f){fwrite(&h,14,1,f);fwrite(&d,40,1,f);fwrite(b.data(),1,b.size(),f);fclose(f);}
#endif
}
}
