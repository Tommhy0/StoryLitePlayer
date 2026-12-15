// Run the real Spine parser, rig, callbacks, clipping and mesh generation without
// requiring a window. Read only the PNG header in the texture test adapter.
#include "memorial.h"
#include "io.h"
#include "draw.h"
#include "audio.h"
#include <cstdio>
#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include <nlohmann/json.hpp>
#include <chrono>

namespace {
int pages=0;
unsigned sequence=1;
int64_t triangles=0,draws=0;
void check(bool ok,const char* reason){ if(!ok) throw std::runtime_error(reason); }
}
namespace sl {
#ifdef __ANDROID__
std::vector<Document> enumerateDocuments(const std::string&){return {};}
int openDocument(const std::string&){return -1;}
#endif
namespace audio {
bool speaking(){return false;}
void effect(const std::string&,float){}
void voice(const std::string&,float){}
}
Pixels decode(const std::string& p){
    auto data=read(p,0,24);
    if(data.size()!=24||data[0]!=137)return {};
    auto n=[&](int i){return (data[i]<<24)|(data[i+1]<<16)|(data[i+2]<<8)|data[i+3];};
    return {n(16),n(20),std::make_shared<unsigned char>(1)};
}
unsigned uploadPixels(Pixels&& px){if(!px.p)return 0;pages++;return sequence++;}
void releaseTexture(unsigned id){if(id)pages--;}
void cover(const std::string&,float,float,float,float,Color,float){}
void mesh(unsigned id,int mode,bool,const Vertex* v,int n,const unsigned short* indices,int count){
    check(id&&n&&count&&mode>=0&&mode<4&&count%3==0,"mesh");
    for(int i=0;i<count;i++)check(indices[i]<n,"indices");
    for(int i=0;i<n;i++)check(std::isfinite(v[i].x+v[i].y+v[i].u+v[i].v),"vertex");
    draws++;triangles+=count/3;
}
}
int main(int argc,char**argv) try {
    using namespace sl;
    if(argc<2) {std::fprintf(stderr,"pass model directory and optional index file\n");return 2;}
    Strings roots={std::string("mem:")+argv[1]};
    if(argc>=3) roots.emplace_back(argv[2]);
    mount(roots);
    Memorial m;
    m.scan();
    std::printf("scenes %zu\n",m.items().size());std::fflush(stdout);
    check(!m.items().empty(),"missing data");
    if(argc==3&&std::string(argv[2])=="--package"){
        check(m.open(0),"scene package");
        m.draw(.1f,1280,720);
        auto first=m.subtitle();
        m.tap();m.draw(.1f,1280,720);
        check(!first.empty()&&first!=m.subtitle()&&triangles>0,"manual dialogue queue");
        m.close();check(!pages,"package leak");
        std::puts("scene package passed");return 0;
    }
    int loaded=0,animated=0,spoken=0,captions=0,failed=0;
    nlohmann::json episodes;
    int linked=0,cues=0,missed=0;
    if(argc>2){
        auto index=localFile(argv[2]);
        episodes=nlohmann::json::parse(index.begin(),index.end()).at("episodes");
    }
    for(int i=0;i<int(m.items().size());i++){
        auto& item=m.items()[i];
        check(m.find(item.key)>=0,"model lookup");
        if(!m.open(i,false,false)){
            std::printf("fail %s: %s\n",item.key.c_str(),m.error().c_str());std::fflush(stdout);failed++;continue;
        }
        loaded++;
        auto before=triangles;
        m.draw(1.f/60,1280,720);
        check(before<triangles,"empty mesh");
        m.press(673,385);m.release();
        if(std::string(m.mode())=="talk") animated++;
        bool hadVoice=false,hadCaption=false;
        for(int step=0;step<180;step++){
            m.draw(1.f/12,1280,720);
            if(!m.subtitle().empty())hadCaption=true;
            if(!m.voice().empty()) hadVoice=true;
            if(hadCaption&&hadVoice)break;
            if(!m.talking())break;
        }
        if(!hadVoice||!hadCaption)std::printf("first clip %s audio=%d caption=%d\n",item.key.c_str(),int(hadVoice),int(hadCaption));
        if(hadVoice)spoken++;
        if(hadCaption)captions++;
        if(item.key=="airi_home"){
            std::printf("first %s spoken=%d subtitle=%d\n",item.key.c_str(),int(hadVoice),int(hadCaption));
            auto swipe=[&](float x,float y,float tx,float ty){
                m.press(x*1280,y*720);m.move(tx*1280,ty*720);
                m.draw(1.f/30,1280,720);
                bool pat=std::string(m.mode())=="pat";
                m.release(true);
                return pat;
            };
            check(!swipe(.82f,.095f,.89f,.095f),"background must not trigger a pat");
            check(!swipe(.36f,.78f,.43f,.78f),"low hair must not trigger a pat");
            check(swipe(.36f,.095f,.43f,.125f),"hairline interaction during speech");
            check(swipe(.43f,.095f,.36f,.095f),"horizontal hairline interaction");
            std::puts("pat passed: talk, horizontal, background, body");std::fflush(stdout);
            m.play("Idle_01");m.draw(.2f,400,800);m.play("Talk_01_M");
            hadVoice=false;
            for(int step=0;step<96;step++){
                m.draw(1.f/30,1280,720);
                if(!m.voice().empty()&&!m.subtitle().empty()) hadVoice=true;
            }
            check(hadVoice,"scripted speech");
        }
        for(auto& episode:episodes)if(m.find(episode.at("key").get<std::string>())==i){
            linked++;
            auto play=[&](const nlohmann::json& value){
                if(!value.is_string())return;
                auto key=value.get<std::string>();
                m.play(key);cues++;
                if(key.find("Talk_")==0&&std::string(m.mode())!="talk"){
                    missed++;
                    std::fprintf(stderr,"missing %s %s\n",item.key.c_str(),key.c_str());
                }
                m.draw(.12f,960,540);
                m.voice();
            };
            for(auto& cue:episode["cues"])play(cue[1]);
            if(episode.contains("repairs"))for(auto& repair:episode["repairs"])play(repair[2]);
            if(episode.contains("silent"))for(auto& cue:episode["silent"]["events"])play(cue[1]);
        }
        m.close();
        check(!pages,"scene leaked pages");
        if((i+1)%25==0){std::printf("checked %d\n",i+1);std::fflush(stdout);}
    }
    std::printf("loaded %d failed %d talk %d spoken %d captions %d draws %lld triangles %lld\n",loaded,failed,animated,spoken,captions,(long long)draws,(long long)triangles);
    std::printf("linked %d/%zu scripted cues %d missing %d\n",linked,episodes.size(),cues,missed);
    return int(failed!=0||missed!=0||linked!=int(episodes.size()));
} catch(const std::exception& e){
    std::fprintf(stderr,"FAIL %s\n",e.what());return 3;
}
