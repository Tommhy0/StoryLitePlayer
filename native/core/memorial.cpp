#include "memorial.h"
#include "memorial_names.h"
#include "draw.h"
#include "io.h"
#include "audio.h"
#include <nlohmann/json.hpp>
#include <spine/spine.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <future>
#include <chrono>
#include <atomic>
#include <map>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace sl {
namespace {
using std::string;
using std::vector;
using Json = nlohmann::json;
template<typename T> using Map = std::unordered_map<string,T>;

string lower(string s) {
    for(char& c:s) if(c>='A'&&c<='Z') c+='a'-'A';
    return s;
}
string trim(const string& s) {
    auto a=s.find_first_not_of(" \t\r\n");
    return a==string::npos ? "" : s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
bool ends(const string& s,const string& t) {
    return s.size()>=t.size() && s.compare(s.size()-t.size(),t.size(),t)==0;
}
string dir(const string& s){return s.substr(0,s.rfind('/')+1);}
string leaf(const string& s){return s.substr(s.rfind('/')+1);}
string stem(const string& s){return s.substr(0,s.rfind('.'));}
bool sanePath(const string& s){
    if(s.empty() || s[0]=='/' || s.find_first_of(":\\?#")!=string::npos || s.find('\0')!=string::npos) return false;
    string p="/"+s+"/";
    return p.find("/../")==string::npos && p.find("/./")==string::npos && p.find("//")==string::npos;
}
int number(const string& s) {
    if(s.empty() || s.size()>8 || s.find_first_not_of("0123456789")!=string::npos) return 0;
    return std::atoi(s.c_str());
}
string text(const string& path,uint64_t maxBytes=2<<20){
    uint64_t n=sl::size(path);
    if(!n || n>maxBytes) return {};
    auto bytes=sl::read(path,0,n);
    if(bytes.size()!=n) return {};
    size_t start=n>=3&&bytes[0]==239&&bytes[1]==187&&bytes[2]==191?3:0;
    return string(bytes.begin()+start,bytes.end());
}
struct Line {
    string ja,zh,ko,caption;
    const string& audio(int language) const {
        if(language==1&&!zh.empty()) return zh;
        if(language==2&&!ko.empty()) return ko;
        return !ja.empty()?ja:!zh.empty()?zh:ko;
    }
};
struct Manual {
    string body,mouth;
    Line speech;
};
struct Source {
    string skel,atlas;
    float focus=1506;
    float width=3012,height=1694.25f,originX=1506,originY=1694.25f;
    string background,idle;
    vector<Manual> dialogue;
};
string field(const Json& obj,const char* name){
    auto it=obj.find(name);
    return it!=obj.end()&&it->is_string()?it->get<string>():string{};
}
string labelText(const string& s){
    auto v=trim(s);
    if(v.size()>600||std::any_of(v.begin(),v.end(),[](unsigned char c){return c<32;}))return {};
    return v;
}
string speakerOf(const string& title){
    auto end=ends(title,"）")?title.rfind("（"):ends(title,")")?title.rfind('('):string::npos;
    return end&&end!=string::npos?trim(title.substr(0,end)):title;
}
// Conflicting metadata is not a reliable name. Never pair rows by file order.
void addUnique(Map<string>& names,const string& key,const string& value){
    if(key.empty()||value.empty())return;
    auto result=names.emplace(key,value);
    if(!result.second&&result.first->second!=value)result.first->second.clear();
}
void viewerNames(const string& path,Map<string>& names){
    auto data=Json::parse(text(path),nullptr,false);
    if(!data.is_object()||!data.contains("characters")||!data["characters"].is_array())return;
    for(const auto& row:data["characters"]){
        auto key=lower(trim(field(row,"id")));
        addUnique(names,key,labelText(field(row,"name")));
    }
}
// Only single-line scalars are allowed. Never resolve YAML tags, anchors or includes.
string scalar(string v){
    if(v.empty()||v.size()>4096)return {};
    if(v[0]=='"'||v[0]=='\''){
        auto end=v.rfind(v[0]);
        if(!end)return {};
        auto tail=trim(v.substr(end+1));
        if(!tail.empty()&&tail[0]!='#')return {};
        if(v[0]=='"'){
            auto value=Json::parse(v.substr(0,end+1),nullptr,false);
            return value.is_string()?value.get<string>():string{};
        }
        v=v.substr(1,end-1);
        for(size_t i=0;(i=v.find("''",i))!=string::npos;i++)v.erase(i,1);
        return v;
    }
    if(string("!&*|>{[#%@").find(v[0])!=string::npos)return {};
    return trim(v.substr(0,v.find(" #")));
}
void captions(const string& path,Map<Line>& lines,Map<string>& names){
    std::istringstream input(text(path,32<<20));
    string raw,section;
    int parent=-1,child=-1,listIndent=-1;
    const string prefix="memoriallobbies[";
    Map<string> owners;
    vector<string> titles;
    bool inList=false;
    while(std::getline(input,raw)){
        string s=trim(raw);
        if(s.empty()||s.front()=='#') continue;
        int indent=int(raw.find_first_not_of(" \t\r"));
        auto colon=s.find(':');
        string key=lower(trim(s.substr(0,colon)));
        if(indent<=parent) parent=-1;
        if(!indent){
            inList=key=="memoriallobbies";section.clear();
            if(key.rfind(prefix,0)==0&&ends(key,"]"))section=key.substr(prefix.size(),key.size()-prefix.size()-1);
        }
        if(inList&&indent>0&&s[0]=='-'){
            if(listIndent<0)listIndent=indent;
            if(indent==listIndent&&titles.size()<4096)
                titles.push_back(key=="- name"&&colon!=string::npos?labelText(scalar(trim(s.substr(colon+1)))):"");
            continue;
        }
        if(colon==string::npos)continue;
        if(key=="voice"){ parent=indent; child=-1; continue; }
        if(parent<0) continue;
        if(child<0) child=indent;
        auto marker=key.find("_memoriallobby_");
        if(indent!=child||key.size()>150||marker==string::npos||!marker)continue;
        string v=scalar(trim(s.substr(colon+1)));
        if(!section.empty())addUnique(owners,section,key.substr(0,marker)+"_home");
        if(!v.empty()) lines[key].caption=std::move(v);
    }
    // Fish identifies the speaker via memorialLobbies[n].voice event prefixes.
    for(size_t i=0;i<titles.size();++i){
        auto it=owners.find(std::to_string(i));
        if(it!=owners.end())addUnique(names,it->second,titles[i]);
    }
}
void sceneName(MemItem& item,const Json& row,const Map<string>& localized,const Map<string>& viewer){
    auto label=memorialLabel(item.key);
    auto value=[&](const char* key){
        auto s=labelText(field(row,key));
        return lower(s)==item.key?string{}:s;
    };
    item.title=value("title");
    item.speaker=value("speaker");
    item.fullName=value("fullName");
    // An older index confused the cycling outfit with a different character.
    if(item.key=="shiroko_ridingsuit_home"&&item.title=="白子＊恐怖（骑行）"){
        item.title.clear();
        if(item.speaker=="白子＊恐怖")item.speaker.clear();
    }
    if(label){
        if(item.title.empty())item.title=label->title;
        if(item.speaker.empty()&&item.title==label->title)item.speaker=label->speaker;
        if(item.fullName.empty())item.fullName=label->fullName;
    }
    if(item.title.empty())item.title=item.speaker.empty()?item.fullName:item.speaker;
    for(auto names:{&localized,&viewer}){
        if(!item.title.empty())break;
        auto it=names->find(item.key);
        if(it!=names->end())item.title=it->second;
    }
    if(item.title.empty())item.title=item.stem;
    if(item.speaker.empty())item.speaker=speakerOf(item.title);
}
struct Library {
    vector<MemItem> items;
    vector<Source> sources;
    Map<Line> lines;
    Map<string> images;
    bool packaged(const string& path,const vector<string>& paths){
        auto desc=Json::parse(text(path,256<<10),nullptr,false);
        if(!desc.is_object()||!desc.contains("version")||desc["version"]!=1)return false;
        string id=field(desc,"id");
        if(!sanePath(id)||id.size()>128||id.find('/')!=string::npos)return false;
        auto& model=desc["model"];
        if(field(model,"kind")!="spine")return false;
        auto resolve=[&](const string& rel){
            if(!sanePath(rel))return string{};
            auto full=dir(path)+rel;
            return std::binary_search(paths.begin(),paths.end(),full)?full:string{};
        };
        Source src;
        src.skel=resolve(field(model,"entry"));
        src.atlas=resolve(field(model,"atlas"));
        if((!ends(lower(src.skel),".skel")&&!ends(lower(src.skel),".json"))||
           (!ends(lower(src.atlas),".atlas")&&!ends(lower(src.atlas),".atlas.txt")))return false;
        MemItem item{lower(id),field(desc,"title"),field(desc,"speaker"),resolve(field(desc["music"],"path"))};
        item.stem=stem(leaf(src.skel));
        item.fullName=labelText(field(desc,"fullName"));
        if(item.title.empty())item.title=id;
        if(item.speaker.empty())item.speaker=item.title;
        src.idle=lower(field(desc["animations"],"idle"));
        src.background=resolve(field(desc,"background"));
        const auto& stage=desc["stage"];
        if(stage.is_object()){
            auto valid=[](const Json& a){return a.is_array()&&a.size()==2&&a[0].is_number()&&a[1].is_number();};
            if(!stage.contains("width")||!stage.contains("height")||!stage.contains("origin")||
               !stage["width"].is_number()||!stage["height"].is_number()||!valid(stage["origin"]))return false;
            src.width=stage["width"].get<float>();src.height=stage["height"].get<float>();
            if(!(src.width>0&&src.height>0&&src.width<100000&&src.height<100000)) return false;
            src.originX=stage["origin"][0].get<float>();src.originY=stage["origin"][1].get<float>();
            src.focus=stage.contains("focus")&&valid(stage["focus"])?stage["focus"][0].get<float>():src.width*.5f;
        }
        if(desc["dialogue"].is_array())for(const auto& row:desc["dialogue"]){
            Manual cue;
            cue.body=lower(field(row,"body"));cue.mouth=lower(field(row,"mouth"));
            cue.speech.caption=field(row,"text");cue.speech.ja=resolve(field(row,"voice"));
            if(!cue.speech.ja.empty())item.voices|=1;
            src.dialogue.push_back(std::move(cue));
        }
        items.push_back(std::move(item));
        sources.push_back(std::move(src));
        return true;
    }
    void scan(){
        Map<string> atlas;
        std::map<string,string> models;
        std::unordered_map<int,string> music;
        Map<vector<std::pair<int,string>>> themes;
        Map<string> localized,viewer;
        vector<string> indexes;
        auto paths=sl::files();
        std::unordered_set<string> folders;
        for(const auto& path:paths){
            string low=lower(path);
            if(low.find("_excluded_multi/")!=string::npos) continue;
            string name=leaf(low);
            if(name=="memorial.json"){
                if(packaged(path,paths)) folders.insert(lower(dir(sources.back().atlas)));
            }else if(name=="memorial-index.json")indexes.push_back(path);
            else if(name=="characters.json")viewerNames(path,viewer);
            else if(name=="zh-cn.yaml"||name=="zh-cn.yml")captions(path,lines,localized);
            else if(ends(low,".skel")){
                string k=stem(name);
                if((ends(k,"_home")||ends(k,"_home_teen")||(!k.compare(0,5,"lobby")&&ends(k,"_multi")))&&
                    k.find("_spr_")==string::npos && k.compare(0,4,"spr_")) models[stem(low)]=path;
            }else if(ends(low,".atlas")) atlas[stem(low)]=path;
            else if(ends(low,".atlas.txt")) atlas.emplace(stem(stem(low)),path);
            else if(ends(low,".ogg")||ends(low,".mp3")||ends(low,".wav")||ends(low,".m4a")){
                auto k=stem(name),folder=dir(low);
                if(k.find("_memoriallobby_")!=string::npos||k.compare(0,4,"talk")==0){
                    auto& row=lines[k];
                    auto locale="/"+folder;
                    if(locale.find("/_cn/")!=string::npos||ends(locale,"/zh-cn/")) row.zh=path;
                    else if(locale.find("/_kr/")!=string::npos||ends(locale,"/ko-kr/")) row.ko=path;
                    else row.ja=path;
                }else if(k.compare(0,6,"theme_")==0) themes[folder].emplace_back(number(k.substr(6)),path);
                else if(ends("/"+folder,"/music/")&&number(k)>0) music[number(k)]=path;
            }
        }
        // An explicitly selected index at the mount root overrides a bundled
        // one, independently of the order in which model folders were added.
        std::stable_partition(indexes.begin(),indexes.end(),[](const string& p){return p.find('/')!=string::npos;});
        Map<Json> catalog;
        Map<float> focus;
        for(const auto& path:indexes){
            auto data=Json::parse(text(path),nullptr,false);
            if(!data.is_object()||!data.contains("version")||data["version"]!=1)continue;
            if(data["catalog"].is_object())for(auto& entry:data["catalog"].items())
                if(entry.value().is_object())catalog[lower(entry.key())]=std::move(entry.value());
            if(data["focus"].is_object())for(auto& entry:data["focus"].items())
                if(entry.value().is_number())focus[lower(entry.key())]=std::clamp(entry.value().get<float>(),0.f,3012.f);
        }
        Map<unsigned> languages;
        for(auto& r:lines){
            auto end=r.first.find("_memoriallobby_");if(end==string::npos)continue;
            auto& row=r.second;
            languages[r.first.substr(0,end)]|=(!row.ja.empty()?1:0)|(!row.zh.empty()?2:0)|(!row.ko.empty()?4:0);
        }
        for(const auto& model:models) {
            const auto& low=model.first;
            auto a=atlas.find(low);
            if(a==atlas.end()) continue;
            const string key=leaf(low),folder=dir(low);
            if(folders.count(folder)&&std::any_of(sources.begin(),sources.end(),[&](const Source& s){return s.skel==model.second;}))continue;
            Source src{model.second,a->second};
            MemItem item{key};
            item.stem=stem(leaf(model.second));
            const auto& c=catalog[key];
            sceneName(item,c,localized,viewer);
            auto base=key.substr(0,key.find("_home"));
            if(base.rfind("lobby",0)==0&&ends(base,"_multi"))base=base.substr(5,base.size()-11);
            item.voices=languages[base];
            if(focus.count(key))src.focus=focus[key];
            if(c.contains("bgm")&&c["bgm"].is_number_integer())item.bgm=c["bgm"].get<int>();
            if(c.contains("offset")&&c["offset"].is_number())src.focus=3012.f*std::clamp(c["offset"].get<float>(),0.f,1.f);
            auto it=music.find(item.bgm);
            if(it!=music.end()) item.music=it->second;
            auto t=themes.find(folder);
            if(t!=themes.end()) for(const auto& p:t->second) if(p.first==item.bgm || (!item.bgm&&t->second.size()==1)) item.music=p.second;
            items.push_back(std::move(item));
            sources.push_back(std::move(src));
        }
        if(items.empty()){ lines.clear(); return; }
        // Keep the regular character list ahead of separately packaged scenes.
        if(!models.empty()){
            size_t custom=0;
            while(custom<sources.size()&&!ends(lower(sources[custom].skel),".skel"))++custom;
            if(custom&&custom<items.size()){
                std::rotate(items.begin(),items.begin()+custom,items.end());
                std::rotate(sources.begin(),sources.begin()+custom,sources.end());
            }
        }
        for(auto& scene:sources)folders.insert(lower(dir(scene.atlas)));
        // Don't keep an extra copy of the main story's entire art index.
        for(const auto& path:paths){
            auto low=lower(path);
            if(!ends(low,".png")&&!ends(low,".webp")&&!ends(low,".jpg")&&!ends(low,".jpeg"))continue;
            auto folder=dir(low);
            while(!folder.empty()&&!folders.count(folder))folder=dir(folder.substr(0,folder.size()-1));
            if(folders.count(folder))images.emplace(std::move(low),path);
        }
    }
};

string str(const spine::String& s){return s.buffer()?string(s.buffer(),s.length()):string{};}
string speechKey(spine::Event* event){
    string name="/"+lower(str(event->getData().getName()));
    std::replace(name.begin(),name.end(),'\\','/');
    if(!ends(name,"/talk")&&name.find("/sound/")==string::npos) return {};
    string key=lower(trim(str(event->getStringValue())));
    if(!key.compare(0,4,"dev_")) return {};
    std::replace(key.begin(),key.end(),'\\','/');
    return stem(leaf(key));
}
struct Loader final : spine::TextureLoader {
    const Library& library;
    string folder,error;
    bool cnPages=false;
    int pages=0;
    struct Texture {unsigned id; bool pma;};
    struct Page {Texture* target; Pixels pixels;};
    std::deque<Page> pending;
    const std::atomic<bool>* cancelled=nullptr;
    size_t total=0;
    bool pushPage(){
        if(pending.empty())return true;
        auto& p=pending.front();
        p.target->id=uploadPixels(std::move(p.pixels));
        if(!p.target->id)throw std::runtime_error("显存不足，无法上传图集");
        pending.pop_front();
        return pending.empty();
    }
    Loader(const Library& lib,const string& atlas):library(lib),folder(lower(dir(atlas))){}
    void load(spine::AtlasPage& page,const spine::String&) override {
        if(!error.empty()) return;
        auto name=lower(str(page.name));
        std::replace(name.begin(),name.end(),'\\','/');
        if(!sanePath(name)||++pages>48){error="图集页路径或数量异常";return;}
        auto f=library.images.find(folder+name);
        if(f==library.images.end()&&ends(name,".png")) f=library.images.find(folder+stem(name)+".webp");
        if(f==library.images.end()){error="缺少贴图 "+leaf(name);return;}
        if(cancelled&&cancelled->load()){error="已取消";return;}
        auto px=decode(f->second);
        int w=px.w,h=px.h;
        if(!px.p||!w||!h){error="贴图解码失败 "+leaf(name);return;}
        if((page.width&&page.width!=w)||(page.height&&page.height!=h)){
            error="贴图尺寸不符 "+leaf(name);return;
        }
        total+=size_t(w)*h*4;
        if(total>(128u<<20)){error="模型展开后超过 128 MiB";return;}
        auto target=new Texture{0,page.pma};
        page.texture=target;
        pending.push_back({target,std::move(px)});
        page.width=w;page.height=h;
        if(name.find("_cn_")!=string::npos||name.find("_cn.")!=string::npos) cnPages=true;
    }
    void unload(void* p) override {
        auto t=static_cast<Texture*>(p);
        if(t){ sl::releaseTexture(t->id);delete t; }
    }
};

using Anim=spine::Animation*;
struct Pair { Anim main=nullptr,accent=nullptr; };
struct Target {
    const char* name;
    float l,r,b,t,tau;
    spine::Bone* bone=nullptr;
    float x=0,y=0;
};
enum class Mode { Idle,Intro,Talk,Pat,Look,Hand,Face,Ending };
const char* kModes[]={"idle","intro","talk","pat","look","hand","face","ending"};

// The library has no GPU ownership. A scene has exclusive ownership of all
// live pages, animations and their reusable tessellation buffers.
struct Scene final: spine::AnimationStateListenerObject {
    const Library& library;
    const Source& source;
    Loader loader;
    std::unique_ptr<spine::Atlas> atlas;
    std::unique_ptr<spine::SkeletonData> data;
    std::unique_ptr<spine::Skeleton> skeleton;
    std::unique_ptr<spine::AnimationStateData> mix;
    std::unique_ptr<spine::AnimationState> state;
    spine::SkeletonRenderer renderer;
    vector<Vertex> vertices;
    Map<Anim> names;
    vector<Pair> talks;
    vector<std::pair<string,float>> heard;
    std::deque<const Line*> waiting;
    string subtitle,pending;
    Anim idle=nullptr,intro=nullptr,blink=nullptr,extra=nullptr,current=nullptr;
    Mode mode=Mode::Idle;
    int language=0;
    bool cnClips=false,finished=false,held=false,moved=false,pat=false,startedTalking=false,inStory=false,voiced=false;
    int talkIndex=-1,track=-1,target=-1;
    float t=0,hideAt=0,nextBlink=12,nextExtra=61,start=0,sx=0,sy=0,dx=0,dy=0;
    float scale=1,ox=0,oy=0;
    Target targets[5]={{"touch_eye",-48.1f,79,-57.2f,98.3f,.15f},
                       {"touch_point",-9.6f,13.5f,-33.9f,32.6f,.1f},
                       {"handfollow",-147.7f,179.3f,-148,148.4f,.15f},
                       {"face_ik",-30,30,-30,30,.1f},{"neck_ik",-30,30,-30,30,.1f}};
    spine::Bone* headRot=nullptr;
    vector<spine::Bone*> heads,fringe;

    Scene(const Library& lib,int idx,int locale,const std::atomic<bool>* abort):
        library(lib),source(lib.sources[idx]),loader(lib,source.atlas),language(locale){
        loader.cancelled=abort;
        auto bytes=sl::read(source.skel,0,32<<20);
        bool json=ends(lower(source.skel),".json");
        if(bytes.size()<128||bytes.size()!=sl::size(source.skel))throw std::runtime_error("骨架数据不完整");
        if(!json&&(bytes[8]<4||bytes[8]>32||bytes[9]!='4'||bytes[10]!='.'||bytes[11]!='2'))
            throw std::runtime_error("仅支持 Spine 4.2 骨架");
        auto file=text(source.atlas,8<<20);
        if(file.empty()||file.find('\0')!=string::npos) throw std::runtime_error("图集无效");
        atlas=std::make_unique<spine::Atlas>(file.c_str(),int(file.size()),"",&loader,true);
        if(!loader.error.empty()) throw std::runtime_error(loader.error);
        if(!atlas->getPages().size()||!atlas->getRegions().size()) throw std::runtime_error("图集为空");
        if(json){
            if(!Json::accept(bytes.begin(),bytes.end())) throw std::runtime_error("场景 JSON 格式错误");
            bytes.push_back(0);
            spine::SkeletonJson reader(atlas.get());
            data.reset(reader.readSkeletonData(reinterpret_cast<const char*>(bytes.data())));
            if(!data)throw std::runtime_error("骨架无法读取 "+str(reader.getError()));
        }else{
            spine::SkeletonBinary reader(atlas.get());
            data.reset(reader.readSkeletonData(bytes.data(),int(bytes.size())));
            if(!data) throw std::runtime_error("骨架无法读取 "+str(reader.getError()));
        }
        skeleton=std::make_unique<spine::Skeleton>(data.get());
        mix=std::make_unique<spine::AnimationStateData>(data.get());
        state=std::make_unique<spine::AnimationState>(mix.get());
        state->setListener(this);
        cnClips=loader.cnPages;
        auto& all=data->getAnimations();
        if(!all.size()) throw std::runtime_error("未找到动画轨道");
        std::map<int,string> spoken;
        for(size_t i=0;i<all.size();i++){
            auto name=lower(str(all[i]->getName()));
            names[name]=all[i];
            if(!idle&&!name.compare(0,4,"idle")) idle=all[i];
            if(!name.compare(0,5,"talk_")){
                if(ends(name,"_cn")) name.resize(name.size()-3);
                if(ends(name,"_m")){
                    name.resize(name.size()-2);
                    if(name.size()>5) spoken[number(name.substr(5))]=name;
                }
            }
        }
        for(const auto& row:spoken){
            auto p=pair(row.second);
            if(p.main) talks.push_back(p);
        }
        if(auto usual=pick("idle_01")) idle=usual;
        if(auto custom=find(source.idle)) idle=custom;
        if(!idle) idle=all[0];
        intro=pick("start_idle_01");
        blink=pick("eye_close_01");
        extra=pick("idle_01_r");
        auto& bones=skeleton->getBones();
        for(size_t i=0;i<bones.size();i++){
            auto b=bones[i];
            auto name=lower(str(b->getData().getName()));
            for(auto& a:targets) if(a.name==name) a.bone=b;
            if(name=="head_rot") headRot=b;
            if(name=="head_rot"||name=="head"||name=="face"||name=="neck"||name=="nose"||name=="eye_center") heads.push_back(b);
            if(name=="head_back"||name.find("f_hair")==0||name.find("front_hair")==0||
               name.find("hair_front")==0||name.find("bangs")==0) fringe.push_back(b);
        }
    }
    void activate(bool startIntro){
        if(startIntro&&intro&&intro!=idle&&intro->getDuration()>0) showIntro();
        else set(0,idle,true,0);
        if(!source.dialogue.empty())tap();
        step(0);
    }
    ~Scene() override {
        // AnimationState drains dispose events synchronously on destruction.
        if(state) state->setListener(static_cast<spine::AnimationStateListenerObject*>(nullptr));
    }
    Anim find(const string& name)const{
        auto i=names.find(name);
        return i==names.end()?nullptr:i->second;
    }
    Anim pick(const string& key)const {
        if(cnClips) if(auto alt=find(key+"_cn")) return alt;
        auto a=find(key);
        return a?a:find(key+"_cn");
    }
    Pair pair(const string& base)const {
        Pair localized{find(base+"_m_cn"),find(base+"_a_cn")};
        Pair regular{find(base+"_m"),find(base+"_a")};
        return (cnClips&&localized.main&&localized.accent)||!regular.main ? localized : regular;
    }
    void set(int i,Anim anim,bool loop=false,float fade=.14f){
        if(anim) state->setAnimation(i,anim,loop&&anim->getDuration()>0)->setMixDuration(fade);
        else if(state->getCurrent(i)) state->setEmptyAnimation(i,fade);
    }
    void then(int i,Anim anim){
        if(anim) state->addAnimation(i,anim,anim->getDuration()>0,0)->setMixDuration(.12f,0);
    }
    void reset(bool interrupt=false){
        set(1,nullptr);set(2,nullptr);
        if(mode==Mode::Intro&&interrupt) set(0,idle,true);
        mode=Mode::Idle; target=-1; current=nullptr; track=-1; finished=false;
    }
    void muteLine(){
        if(voiced&&audio::speaking())audio::voice({});
        voiced=false;
        subtitle.clear();pending.clear();waiting.clear();heard.clear();
    }
    void showIntro(){
        muteLine();set(1,nullptr);set(2,nullptr);
        mode=Mode::Intro; track=0;current=intro;finished=false;
        set(0,intro,false,0);then(0,idle);
    }
    void run(Mode next,Pair p,Pair tail={},bool loop=false){
        if(mode==Mode::Intro) set(0,idle,true);
        set(3,nullptr,false,.08f);set(4,nullptr);
        mode=next;current=p.main;track=1;finished=false;
        heard.clear();
        auto startPair=[&](int i,Anim a,Anim b){
            if(a){set(i,a,loop);then(i,b);}
            else set(i,b,true);
        };
        startPair(1,p.main,tail.main); startPair(2,p.accent,tail.accent);
    }


    void callback(spine::AnimationState*,spine::EventType type,spine::TrackEntry* entry,spine::Event* event) override {
        if(!entry||entry->getTrackIndex()!=track||entry->getAnimation()!=current) return;
        if(type==spine::EventType_Complete && (mode==Mode::Talk||mode==Mode::Ending||mode==Mode::Intro)){
            finished=true; return;
        }
        if(type!=spine::EventType_Event||!event||(mode!=Mode::Talk&&mode!=Mode::Intro)) return;
        if(!source.dialogue.empty()) return;
        auto key=speechKey(event);
        if(key.empty()) return;
        auto line=library.lines.find(key);
        if(line==library.lines.end()) return;
        for(auto& e:heard) if(e.first==key&&e.second==event->getTime()) return;
        heard.emplace_back(key,event->getTime());
        if(ends(key,"_sfx")){
            if(!line->second.audio(language).empty()) audio::effect(line->second.audio(language));
            return;
        }
        if(waiting.size()<8) waiting.push_back(&line->second);
    }
    void dispatch(){
        // Localized recordings may outlast the source animation. Keep sound
        // and words on the same queue so a delayed clip keeps its own text.
        if(!pending.empty()||audio::speaking()) return;
        if(!waiting.empty()){
            const auto& line=*waiting.front();waiting.pop_front();
            pending=line.audio(language);subtitle=line.caption;
            hideAt=t+std::clamp(float(subtitle.size())*.05f,4.f,10.f);
        }else if(t>=hideAt) subtitle.clear();
    }
    void play(const string& clip){
        if(clip.empty()) return;
        auto k=lower(clip);
        if(ends(k,"_cn")) k.resize(k.size()-3);
        if(ends(k,"_m")||ends(k,"_a")) k.resize(k.size()-2);
        auto p=pair(k);
        if(!p.main) p.main=pick(k);
        muteLine();
        if(p.main==idle) {
            if(!inStory&&intro&&intro->getDuration()>0) showIntro();
            else reset(true);
        } else if(p.main) run(Mode::Talk,p);
        else reset(true);
        inStory=true;
    }
    void tap(){
        if(held||inStory) return;
        if(!source.dialogue.empty()){
            muteLine();
            talkIndex=(talkIndex+1)%int(source.dialogue.size());
            const auto& cue=source.dialogue[talkIndex];
            auto a=find(cue.body),b=find(cue.mouth);
            if(a||b)run(Mode::Talk,{a?a:b,a?b:nullptr});
            else reset();
            waiting.push_back(&cue.speech);
            return;
        }
        if(talks.empty())return;
        if(mode==Mode::Ending) reset();
        if(mode!=Mode::Idle&&mode!=Mode::Intro) return;
        talkIndex=(talkIndex+1)%int(talks.size());
        muteLine();
        run(Mode::Talk,talks[talkIndex]);
    }
    bool nearPoint(spine::Bone* b,float radius)const{
        if(!b)return false;
        float x=b->getWorldX()-sx,y=b->getWorldY()-sy;
        return x*x+y*y<radius*radius;
    }
    bool head()const{
        auto eyes=targets[0].bone;
        auto point=targets[1].bone;
        if(nearPoint(point,245)||(nearPoint(headRot,205)&&sy>=(eyes?eyes->getWorldY():0)-65)) return true;
        // On some rigs the pat IK control is down at eyebrow level. Follow
        // the moving forelock instead of enlarging that circle over the face.
        // Hair chains may continue all the way to the waist, so constrain
        // their useful portion relative to the animated eyes and head.
        auto anchor=eyes?eyes:headRot?headRot:point;
        if(anchor){
            float x=sx-anchor->getWorldX(),y=sy-anchor->getWorldY();
            if(std::abs(x)<435&&y>45&&y<640){
                for(auto b:fringe){
                    if(!b->isActive()||b->getWorldY()<anchor->getWorldY()+45) continue;
                    if(nearPoint(b,145))return true;
                }
            }
        }
        if(point)return false;
        for(auto b:heads) if(nearPoint(b,210)) return true;
        return false;
    }
    void press(float x,float y){
        if(held||inStory) return;
        held=true;moved=false;start=t;startedTalking=mode==Mode::Talk;
        sx=(x-ox)/scale;sy=(oy-y)/scale;
        dx=dy=0;pat=head();
    }
    bool hold(){
        if(!held||!pat||!(mode==Mode::Idle||mode==Mode::Ending||mode==Mode::Talk||mode==Mode::Intro)) return false;
        Pair begin=pair("pat_01"),sustain=pair("pat_02");
        if(!begin.main&&!sustain.main) return false;
        muteLine();target=1;
        run(Mode::Pat,begin,sustain,!sustain.main);
        return true;
    }
    void move(float x,float y){
        if(!held) return;
        dx=(x-ox)/scale-sx;dy=(oy-y)/scale-sy;
        if(!moved&&(dx*dx+dy*dy)*scale*scale>=49){
            moved=true;
            if(hold()||mode!=Mode::Idle||startedTalking)return;
            if(nearPoint(targets[2].bone,180)&&pair("handfollow_01").main){
                target=2;run(Mode::Hand,pair("handfollow_01"),pair("handfollow_02"));
            }else if(pair("pinch_01").main&&(nearPoint(targets[3].bone,170)||nearPoint(targets[4].bone,170))){
                target=nearPoint(targets[3].bone,170)?3:4;
                run(Mode::Face,pair("pinch_01"),pair("pinch_02"));
            }else if(targets[0].bone||pair("look_01").main){
                target=0;run(Mode::Look,pair("look_01"),pair("look_02"));
            }
        }
    }
    void release(bool cancel){
        if(!held) return;
        held=false;target=-1;
        const char* end=nullptr;
        switch(mode){
            case Mode::Pat:end="patend_01";break;
            case Mode::Look:end="lookend_01";break;
            case Mode::Hand:end="handfollowend_01";break;
            case Mode::Face:end="pinchend_01";break;
            default: break;
        }
        if(end){
            Pair p=pair(end);
            if(p.main&&p.main->getDuration()>0) run(Mode::Ending,p);else reset();
        } else if(!cancel&&!moved&&(!startedTalking||!source.dialogue.empty())) tap();
    }
    void pose(float dt){
        for(int i=0;i<5;i++){
            auto& v=targets[i];
            if(!v.bone) continue;
            bool active=i==target;
            if(!active&&v.x==0&&v.y==0) continue;
            float x=0,y=0;
            if(active){
                x=dx;y=dy;
                if(auto p=v.bone->getParent()){
                    float a=p->getA(),b=p->getB(),c=p->getC(),d=p->getD(),det=a*d-b*c;
                    if(std::abs(det)>1e-6f){x=(d*dx-b*dy)/det;y=(a*dy-c*dx)/det;}
                }
            }
            float f=1-std::exp(-dt/(active?v.tau:.24f));
            v.x+=(std::clamp(x,v.l,v.r)-v.x)*f;
            v.y+=(std::clamp(y,v.b,v.t)-v.y)*f;
            if(!active&&std::abs(v.x)+std::abs(v.y)<.03f){v.x=v.y=0;continue;}
            v.bone->setX(v.bone->getX()+v.x);v.bone->setY(v.bone->getY()+v.y);
        }
    }
    void step(float dt){
        t+=dt;
        if(finished) reset();
        if(held&&!moved&&t-start>=.5f) hold();
        if(!inStory&&!held&&mode==Mode::Idle){
            if(blink&&t>nextBlink){set(3,blink,false,.03f);nextBlink=t+10+float(std::rand()%500)*.01f;}
            if(extra&&t>nextExtra){set(4,extra,false,.16f);nextExtra=t+60+float(std::rand()%1000)*.01f;}
        }
        for(int i=3;i<=4;i++) if(auto e=state->getCurrent(i))
            if(e->isComplete()&&(e->getAnimation()==blink||e->getAnimation()==extra)) set(i,nullptr);
        skeleton->update(dt);
        state->update(dt);
        skeleton->setToSetupPose(); // IK offsets must not accumulate on unkeyed bones
        state->apply(*skeleton);
        pose(dt);
        skeleton->updateWorldTransform(dt==0?spine::Physics_Reset:spine::Physics_Update);
        dispatch();
    }
    void render(float dt,float width,float height){
        if(!(width>0&&height>0))return;
        scale=height/source.height;
        float excess=width-source.width*scale;
        ox=source.originX*scale+(excess>=0?excess*.5f:std::clamp(width*.5f-source.focus*scale,excess,0.f));
        oy=source.originY*scale;
        if(!source.background.empty())sl::cover(source.background,0,0,width,height);
        step(std::clamp(dt,0.f,.25f));
        // Spine performs clipping and batches adjacent slots. The scratch
        // buffer grows to the largest command and is reused across frames.
        for(auto p=renderer.render(*skeleton);p;p=p->next){
            if(!p->texture || p->numVertices<=0 || p->numIndices<=0 || p->numVertices>65535) continue;
            auto page=static_cast<Loader::Texture*>(p->texture);
            if(int(vertices.size())<p->numVertices) vertices.resize(p->numVertices);
            for(int i=0;i<p->numVertices;i++){
                auto c=p->colors[i];
                unsigned a=c>>24,r=c>>16&255,g=c>>8&255,b=c&255;
                if(page->pma&&a!=255){r=r*a/255;g=g*a/255;b=b*a/255;}
                vertices[i]={ox+p->positions[2*i]*scale,oy-p->positions[2*i+1]*scale,
                    p->uvs[2*i],p->uvs[2*i+1],uint8_t(r),uint8_t(g),uint8_t(b),uint8_t(a)};
            }
            sl::mesh(page->id,int(p->blendMode),page->pma,vertices.data(),p->numVertices,p->indices,p->numIndices);
        }
    }
};
} // namespace

struct Memorial::Impl {
    Library library;
    std::unique_ptr<Scene> scene;
    string error,empty;
    std::atomic<bool> cancelled{false};
    std::future<std::unique_ptr<Scene>> task;
    std::unique_ptr<Scene> staged;
    int index=-1,locale=0;
    bool intro=false;
    bool pending() const {return task.valid()||(staged&&!staged->loader.pending.empty());}
    void discard(){
        cancelled.store(true);
        if(task.valid()){try{task.get();}catch(...){}}
        staged.reset();index=-1;cancelled.store(false);
    }
    ~Impl(){discard();}
};
Memorial::Memorial():impl(std::make_unique<Impl>()){}
Memorial::~Memorial()=default;
void Memorial::scan(){
    close();
    impl->library=Library{};
    impl->error.clear();
    try{impl->library.scan();}
    catch(const std::exception& e){impl->error=e.what();}
}
const vector<MemItem>& Memorial::items()const{return impl->library.items;}
int Memorial::find(const string& key)const{
    auto name=lower(key);
    for(size_t i=0;i<items().size();i++) if(items()[i].key==name) return int(i);
    return -1;
}
void Memorial::prepare(int idx,int locale,bool intro){
    auto& s=*impl;
    if(idx>=0&&idx==s.index&&s.intro==intro){language(locale);return;}
    s.discard();s.error.clear();
    if(idx<0||idx>=int(items().size())){s.error="未找到对应的本地场景";return;}
    s.index=idx;s.locale=locale;s.intro=intro;
    try{
        s.task=std::async(std::launch::async,[&s,idx,locale]{
            return std::make_unique<Scene>(s.library,idx,locale,&s.cancelled);
        });
    }catch(const std::exception& e){s.error=e.what();}
}
bool Memorial::preparing()const{return impl->pending();}
void Memorial::language(int value){
    impl->locale=value;
    if(impl->scene)impl->scene->language=value;
    if(impl->staged)impl->staged->language=value;
}
bool Memorial::pump(){
    auto& s=*impl;
    try{
        if(s.task.valid()){
            if(s.task.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return false;
            s.staged=s.task.get();
            s.staged->language=s.locale;
        }
        return !s.staged||s.staged->loader.pushPage();
    }catch(const std::exception& e){s.error=e.what();s.staged.reset();return true;}
}
bool Memorial::open(int idx,int locale,bool intro){
    auto& s=*impl;
    s.scene.reset();
    if(s.index!=idx||s.intro!=intro||idx<0)prepare(idx,locale,intro);
    if(s.task.valid())s.task.wait();
    while(!pump()){}
    s.index=-1;
    if(!s.staged)return false;
    s.scene=std::move(s.staged);
    s.scene->language=locale;
    s.scene->activate(intro);
    return true;
}
void Memorial::close(){impl->discard();impl->scene.reset();}
bool Memorial::active()const{return bool(impl->scene);}
const string& Memorial::error()const{return impl->error;}
void Memorial::draw(float dt,float w,float h){if(active())impl->scene->render(dt,w,h);}
void Memorial::press(float x,float y){if(active())impl->scene->press(x,y);}
void Memorial::move(float x,float y){if(active())impl->scene->move(x,y);}
void Memorial::release(bool cancel){if(active())impl->scene->release(cancel);}
void Memorial::tap(){if(active())impl->scene->tap();}
void Memorial::play(const string& clip){if(active())impl->scene->play(clip);}
const string& Memorial::subtitle()const{return active()?impl->scene->subtitle:impl->empty;}
string Memorial::voice(){
    string s;
    if(active()){
        s.swap(impl->scene->pending);
        if(!s.empty())impl->scene->voiced=true;
    }
    return s;
}
const char* Memorial::mode()const{return active()?kModes[int(impl->scene->mode)]:"closed";}
bool Memorial::talking()const{
    return active()&&(impl->scene->mode==Mode::Talk||impl->scene->mode==Mode::Intro||
        !impl->scene->pending.empty()||!impl->scene->waiting.empty()||audio::speaking());
}
} // namespace sl

namespace spine {
// The renderer reads VFS buffers directly; no runtime filesystem loader.
SpineExtension* getDefaultExtension(){
    static DefaultSpineExtension extension;
    return &extension;
}
}
