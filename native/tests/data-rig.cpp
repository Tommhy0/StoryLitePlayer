// CPU-only verification of all external sampled meshes and their WebP atlases.
// This file includes the implementation to check file internals; do not link fx.cpp twice.
#include "../core/fx.cpp"
#include <iostream>
#include <filesystem>
namespace sl {
float W=1280,H=720;
const Emote* Data::emote(const std::string&) const{return nullptr;}
Color fade(Color c,float){return c;}
void rect(float,float,float,float,Color,float){}
void gradient(float,float,float,float,Color,Color){}
void line(float,float,float,float,float,Color){}
void tri(float,float,float,float,float,float,Color){}
void disc(float,float,float,Color,float){}
void label(const std::string&,float,float,float,Color,int,float,bool){}
float length(const std::string&,float){return 1;}
Strings wrap(const std::string& t,float,float){return {t};}
std::string slice(const std::string& t,int){return t;}
int chars(const std::string&){return 1;}
Image image(const std::string&,bool){return {};}
void paint(Image,float,float,float,float,Color,bool,float){}
void cover(const std::string&,float,float,float,float,Color,float){}
unsigned rawPixels=0,meshes=0;
unsigned rgbaTexture(int w,int h,const unsigned char* p){return p&&w>0&&h>0?++rawPixels:0;}
void releaseTexture(unsigned){}
void mesh(unsigned id,int,bool,const Vertex* v,int n,const unsigned short* indices,int count){
    if(!id||n<=0||count<=0||count%3)throw std::runtime_error("invalid geometry");
    for(int i=0;i<count;++i)if(indices[i]>=n)throw std::runtime_error("invalid indices");
    for(int i=0;i<n;++i)if(!std::isfinite(v[i].x)||!std::isfinite(v[i].y))throw std::runtime_error("invalid positions");
    ++meshes;
}
static void checkEmotionLayout(){
    Actor a;a.emote="Exclaim";
    std::vector<EmotionAnchor> row;
    for(int n:{5,8,12,16,19})row.push_back({&a,W*n/24-160,130,320,550,.5f,1});
    for(auto& p:row){
        auto mark=placeEmotion(p,row);
        float x=p.left+p.width*.5f;
        if(mark.x>=x||mark.y>=p.top+p.height*a.headY)throw std::runtime_error("misplaced emote");
        for(auto& q:row)if(std::abs(mark.x-(q.left+q.width*.5f))<std::abs(mark.x-x))
            throw std::runtime_error("emote crossed onto a neighbour");
    }
    auto mark=placeEmotion(row.front(),row);
    a.emote="Sigh";
    if(placeEmotion(row.front(),row).y<=mark.y)throw std::runtime_error("missing clip offset");
}
int run(){
    checkEmotionLayout();
    int good=0,bad=0,blink=0,faces=0;
    for(auto& path:files()){
        auto file=std::filesystem::u8path(path);
        if(file.extension()!=".json")continue;
        auto key=file.stem().u8string();
        auto rig=decodeRig(path,key);
        if(!rig){++bad;std::cout<<"failed "<<key<<std::endl;continue;}
        if(rig->faces.count("blink"))++blink;
        Actor a;a.key=key;a.rig=path;
        rig->id=rgbaTexture(rig->w,rig->h,rig->pixels.data());Bytes().swap(rig->pixels);
        rigs.cache[path]=std::move(rig);
        for(auto& choice:rigs.cache[path]->faces){
            a.face=choice.first;
            if(choice.second.empty())continue;
            if(!portrait(a,0,0,760,1080,white,1.3f)){++bad;std::cout<<"failed face "<<key<<":"<<a.face<<std::endl;continue;}
            ++faces;
        }
        clearPortraits();
        ++good;
    }
    std::cout<<"rigs "<<good<<" failures "<<bad<<" blink "<<blink<<" faces "<<faces<<" meshes "<<meshes<<std::endl;
    return bad||!meshes?1:0;
}
}
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 2;
    sl::mount({std::filesystem::path(argv[1]).u8string()});
    return sl::run();
}
