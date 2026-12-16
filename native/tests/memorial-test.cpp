// Run the real Spine parser, rig, callbacks, clipping and mesh generation without
// requiring a window. Read only the PNG header in the texture test adapter.
#include "memorial.h"
#include "io.h"
#include "draw.h"
#include "audio.h"
#include <cstdio>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unordered_set>
#include <nlohmann/json.hpp>
#include <chrono>

namespace {
int pages=0;
unsigned sequence=1;
int64_t triangles=0,draws=0;
void check(bool ok,const char* reason){ if(!ok) throw std::runtime_error(reason); }

// memorial-test --names <new-directory>. No art, window or preference file
// is needed: the scanner only looks for a pair of filenames per loose scene.
void checkNames(const char* output){
    namespace fs=std::filesystem;
    using namespace sl;
    auto root=fs::u8path(output);
    check(fs::create_directories(root),"pass a new scratch directory");
    auto write=[&](const std::string& file,const std::string& value){
        auto p=root/fs::u8path(file);
        fs::create_directories(p.parent_path());
        std::ofstream f(p,std::ios::binary);
        f<<value;f.close();check(bool(f),"fixture");
    };
    for(const char* id:{"CH0063_home","CH0063_home_teen","CH0060BG_home","CH0263_home",
                        "Shiroko_RidingSuit_home","Guest_home","Extra_home","Mystery_home","Duo_home"}){
        auto base=std::string("models/assets/")+id;
        write(base+".skel","test");write(base+".atlas.txt","test");
    }
    write("metadata/Characters.json",R"json({"characters":[
        {"id":"ch0063_HOME","name":"히나(수영복)"},{"id":"guest_HOME","name":"Guest"},
        {"id":"EXTRA_home","name":"新同学(便装)"},{"id":"mystery_home","name":"甲"},
        {"id":"MYSTERY_home","name":"乙"}]})json");
    write("metadata/zh-CN.yaml",R"yaml(memorialLobbies:
  - name: '访客（参观）'
  - name: "多人"
memorialLobbies[1]:
  voice:
    Duo_MemorialLobby_1: one
    Mystery_MemorialLobby_2: two
memorialLobbies[0]:
  voice:
    GUEST_MemorialLobby_1: hi
)yaml");
    write("metadata/memorial-index.json",R"({"version":1,"catalog":{"ch0063_home":{"title":"随附名称"}}})");
    write("external/memorial-index.json",R"({"version":1,"catalog":{
        "CH0063_HOME":{"title":"自选（节日）","fullName":"自选姓名","bgm":41},
        "CH0060bg_home":{"title":"   "},"ch0263_home":{"title":"CH0263_home"},
        "shiroko_ridingsuit_home":{"title":"白子＊恐怖（骑行）","speaker":"白子＊恐怖"},
        "Extra_home":{"title":"另取名","speaker":"说话人"}}})");
    write("single/memorial.json",R"({"version":1,"id":"manual","title":"自制场景","speaker":"自制角色",
        "model":{"kind":"spine","entry":"CH0063_home.skel","atlas":"CH0063_home.atlas"}})");
    write("single/CH0063_home.skel","test");write("single/CH0063_home.atlas","test");
    const auto models="mem:"+(root/"models").u8string(),meta="mem:"+(root/"metadata").u8string();
    const auto index=(root/"external/memorial-index.json").u8string(),single=(root/"single").u8string();
    Memorial m;
    auto scan=[&](const Strings& roots){mount(roots);m.scan();check(m.error().empty(),"scan");};
    auto get=[&](const char* id)->const MemItem&{return m.items().at(m.find(id));};
    scan({index});check(m.items().empty(),"index must not create scenes");
    scan({models});
    auto& first=get("CH0063_HOME");
    check(first.title=="日奈（泳装）"&&first.speaker=="日奈"&&first.fullName=="空崎日奈"&&
          first.stem=="CH0063_home","first import without an index");
    check(get("CH0063_home_teen").title=="CH0063_home_teen","no prefix match");
    scan({models,meta});
    check(get("ch0063_home").title=="随附名称","bundled index");
    check(get("guest_home").title=="访客（参观）"&&get("guest_home").speaker=="访客","localized event owner");
    check(get("extra_home").title=="新同学(便装)"&&get("extra_home").speaker=="新同学","viewer id");
    check(get("mystery_home").title=="Mystery_home"&&get("duo_home").title=="Duo_home","ambiguous names");
    for(auto order:{Strings{index,models,meta},Strings{models,meta,index}}){
        scan(order);
        auto& v=get("ch0063_home");
        check(v.title=="自选（节日）"&&v.speaker=="自选"&&v.fullName=="自选姓名"&&v.bgm==41,"external index");
        check(get("extra_home").speaker=="说话人","explicit speaker");
        check(get("ch0060bg_home").title=="背景场景"&&get("ch0263_home").title=="白子＊恐怖","placeholder titles");
        auto& bike=get("shiroko_ridingsuit_home");
        check(bike.title=="白子（骑行服）"&&bike.speaker=="白子","legacy cycling label");
        Memorial restored;mount(order);restored.scan();
        check(restored.items().at(restored.find("ch0063_home")).title==v.title,"restore");
    }
    scan({models});check(get("ch0063_home").title=="日奈（泳装）"&&get("guest_home").title=="Guest_home","removed sources");
    scan({single,index});check(m.items().size()==1&&get("manual").title=="自制场景","package keeps its own title");
    std::puts("memorial names passed");
}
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
    if(argc==3&&std::string(argv[1])=="--names"){checkNames(argv[2]);return 0;}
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
