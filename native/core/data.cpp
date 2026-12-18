#include "data.h"
#include "io.h"
#include <nlohmann/json.hpp>
#include <zlib.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <map>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace sl {
namespace {
using J = nlohmann::json;
using std::string;
using std::to_string;
using std::vector;
using Dict = std::unordered_map<string,string>;
using Set = std::unordered_set<string>;
constexpr size_t limit = 32u << 20;
const J nil;
void require(bool ok,const char* why="剧情格式错误"){if(!ok)throw std::runtime_error(why);}
const J& get(const J& o,const string& k){
    if(!o.is_object())return nil;
    auto it=o.find(k);return it==o.end()?nil:*it;
}
const J& at(const J& a,size_t n){return a.is_array()&&n<a.size()?a[n]:nil;}
const J& list(const J& v){return v.is_array()?v:get(v,"$values");}
string str(const J& v,const string& d=""){
    if(v.is_string())return v.get_ref<const string&>();
    if(v.is_number())return v.dump();
    return d;
}
string field(const J& o,const string& k,const string& d=""){return str(get(o,k),d);}
string item(const J& a,size_t i,const string& d=""){return str(at(a,i),d);}
double num(const J& v,double fallback=0){
    if(v.is_number())return v.get<double>();
    if(v.is_boolean())return v.get<bool>()?1:0;
    if(v.is_string()){
        const string& s=v.get_ref<const string&>();char* end=nullptr;
        double n=std::strtod(s.c_str(),&end);
        if(end!=s.c_str()&&!*end&&std::isfinite(n))return n;
    }
    return fallback;
}
int integer(const J& v,int d=0){return int(std::clamp(num(v,d),-1e8,1e8));}
float coord(const J& a,int i,float d=0){return float(std::clamp(num(at(a,i),d),-100000.,100000.));}
bool truth(const J& v){return v.is_string()?!v.get_ref<const string&>().empty():num(v)!=0;}
string lower(string s){for(char& c:s)if(c>='A'&&c<='Z')c+='a'-'A';return s;}
string trim(string s){
    auto i=s.find_first_not_of("\r\n \t");if(i==string::npos)return {};
    return s.substr(i,s.find_last_not_of("\r\n \t")-i+1);
}
string fname(const string& s){return s.substr(s.rfind('/')+1);}
string dir(const string& s){return s.substr(0,s.rfind('/')+1);}
string stem(const string& path){auto n=fname(path);return n.substr(0,n.rfind('.'));}
string ext(const string& path){auto i=path.rfind('.');return i==string::npos?"":lower(path.substr(i+1));}
string clean(string s){
    std::replace(s.begin(),s.end(),'\\','/');
    if(s.compare(0,2,"./")==0)s.erase(0,2);
    if(s.empty()||s.front()=='/'||s.back()=='/'||s.find_first_of(":#?")!=string::npos)return {};
    auto wrapped="/"+s+"/";
    if(wrapped.find("/../")!=string::npos||wrapped.find("/./")!=string::npos||s.find("//")!=string::npos)return {};
    for(unsigned char c:s)if(c<32)return {};
    return s;
}
string lookup(const Dict& d,const string& k,const string& fallback=""){
    auto it=d.find(k);return it==d.end()?fallback:it->second;
}
string plain(const string& raw){
    string out;out.reserve(raw.size());
    for(size_t i=0;i<raw.size();){
        char c=raw[i++];
        if(c=='\r')continue;
        if(c=='<'||c=='['){
            auto end=raw.find(c=='<'?'>':']',i);
            if(end!=string::npos&&end-i<256){
                auto t=lower(raw.substr(i,end-i));
                if(t=="br"||t=="br/"||t=="br /"){out+='\n';i=end+1;continue;}
                if(t=="-"||t=="b"||t=="i"||t=="u"||t=="/b"||t=="/i"||t=="/u"||t=="/size"||t=="/color"||t=="/ruby"||
                   t.rfind("color=",0)==0||t.rfind("size=",0)==0||t.rfind("ruby=",0)==0||
                   ((t.size()==6||t.size()==8)&&t.find_first_not_of("abcdef0123456789")==string::npos)){
                    i=end+1;continue;
                }
            }
        }
        out+=c;
    }
    return out;
}
uint32_t utf16(const string& s){
    uint32_t n=0;
    for(unsigned char c:s)if((c&192)!=128)n+=1+(c>=240);
    return n;
}
J parse(const Bytes& b,bool aa=false){
    require(!b.empty()&&b.size()<=limit,"空文件或 JSON 块过大");
    size_t i=0;
    if(b.size()>=3&&b[0]==239&&b[1]==187&&b[2]==191)i=3;
    if(aa&&b.size()>i+3&&b[i]=='A'&&b[i+1]=='A'&&b[i+2]=='P'){
        i+=3;if(i<b.size()&&b[i]=='2')++i;
        if(i<b.size()&&b[i]=='\r')++i;
        require(i<b.size()&&b[i++]=='\n');
    }
    size_t count=0;
    return J::parse(b.begin()+i,b.end(),[&](int depth,J::parse_event_t,J&){
        require(depth<=128&&++count<=3000000,"剧情层级或节点数量超限");return true;
    });
}
J readJson(const string& p,bool aa=false){
    auto n=sl::size(p);require(n>0&&n<=limit,"JSON 文件过大或无法读取");return parse(read(p,0,n),aa);
}
struct Range {uint64_t offset,bytes;uint32_t raw;};
struct Package {
    string file,reader,project;
    int version=0;
    std::unordered_map<string,Range> index;
    J episodes;
    J block(const string& key)const{
        auto i=index.find(lower(key));require(i!=index.end(),"缺少剧情块");
        const Range& r=i->second;
        require(r.bytes<=limit+65536&&r.raw<=limit);
        auto b=read(file,r.offset,r.bytes);require(b.size()==r.bytes,"剧情块读取不完整");
        if(!r.raw)return parse(b);
        Bytes out(r.raw);
        z_stream z={};z.next_in=b.data();z.avail_in=uInt(b.size());
        z.next_out=out.data();z.avail_out=r.raw;
        require(inflateInit2(&z,31)==Z_OK,"无法初始化 GZIP");
        auto rc=inflate(&z,Z_FINISH);inflateEnd(&z);
        require(rc==Z_STREAM_END&&z.total_out==r.raw&&z.total_in==r.bytes,"剧情压缩数据损坏");
        return parse(out);
    }
    J open(const string& path){
        file=path;const auto total=sl::size(file);
        if(ext(path)!="slstory"){
            auto aa=readJson(file,true);
            require(integer(get(aa,"FormatVersion"))<=2&&list(get(aa,"nodes")).is_array(),"无效的 AA 工程");
            project=field(aa,"ProjectName",stem(path));reader="老师";return aa;
        }
        const Bytes head=read(file,0,8);
        require(head.size()==8&&head[0]=='S'&&head[1]=='L'&&head[2]=='S'&&(head[3]=='1'||head[3]=='2'),"无效的 SLStory 文件头");
        version=head[3]-'0';
        uint64_t n=head[4]+(uint64_t(head[5])<<8)+(uint64_t(head[6])<<16)+(uint64_t(head[7])<<24);
        uint64_t base=8+n;
        require(n>0&&n<=limit&&base<=total,"SLStory 索引越界");
        auto data=read(file,8,n);require(data.size()==n);
        auto d=parse(data);
        require(integer(get(d,"version"))==version);
        project=field(d,"project",stem(path));reader=field(d,"reader","我");
        auto& table=get(d,version==2?"blocks":"files");
        auto kind=field(d,"kind");
        require(kind=="fan"||kind=="official"||(version==1&&kind=="resources"),"未知内容类型");
        if(version==2)require(table.is_object()&&!d.contains("files")&&!d.contains("catalog"));
        else require(table.is_null()||table.is_object(),"旧版文件索引错误");
        vector<std::pair<uint64_t,uint64_t>> offsets;
        for(auto it=table.begin();it!=table.end();++it){
            auto& v=*it;
            require(!clean(it.key()).empty()&&v.is_array()&&v.size()==size_t(version+1));
            for(const auto& val:v)require(val.is_number_unsigned());
            const auto off=v[0].get<uint64_t>(),len=v[1].get<uint64_t>();
            const auto sz=version==2?v[2].get<uint64_t>():0;
            require(len&&off<=total-base&&len<=total-base-off,"剧情文件偏移无效");
            if(version==2)require(sz>0&&sz<=limit&&len<=limit+65536);
            offsets.emplace_back(off,len);
            require(index.emplace(lower(it.key()),Range{base+off,len,uint32_t(sz)}).second,"重复文件名");
        }
        std::sort(offsets.begin(),offsets.end());
        uint64_t end=0;
        for(const auto& p:offsets){
            require(version==2?p.first==end:p.first>=end,"剧情块重叠或不连续");
            end=p.first+p.second;
        }
        if(version==2)require(end==total-base,"SLStory 长度不符");
        return d;
    }
};
struct AssetSet {
    Dict paths,aliases,names,labels,types,effects;
    J faces,tracks,transitions,pans;
    std::unordered_map<string,Emote> emotes;
    string click;
    void bind(const string& key,const string& path){
        if(!path.empty()&&!key.empty())paths[lower(key)]=path;
    }
    void add(const string& relative,const string& path){
        string k=lower(relative),group=k.substr(0,k.find('/')),id=stem(k);
        if(group=="bgs")group="bg";
        if(group=="bgms")group="music";
        if(group=="sounds")group="se";
        if(group=="bg"||group=="music"||group=="se"||group=="voices"||group=="cast"||group=="face"||
           group=="popups"||group=="effects"||group=="ui"||group=="momo"||group=="rig"){
            bind(k,path);bind(k.substr(0,k.rfind('.')),path);
            if(group!="rig"&&group!="ui")bind(group+"/"+id,path);
            if(group=="music"&&id.rfind("theme_",0)==0&&id.size()>6&&id.find_first_not_of("0123456789",6)==string::npos)
                bind("music/"+to_string(integer(id.substr(6))),path);
        }
    }
    string find(const string& key)const{
        auto k=lower(key);auto i=paths.find(k);
        if(i!=paths.end())return i->second;
        if(k.find_last_of('.')!=string::npos)return lookup(paths,k.substr(0,k.rfind('.')));
        return {};
    }
    void merge(const J& d,const Dict& local){
        auto resolve=[&](const string& p){return lookup(local,lower(clean(p)));};
        auto& stage=get(d,"stage");
        auto copy=[](J& out,const J& obj){
            if(obj.is_object())for(auto it=obj.begin();it!=obj.end();++it)out[lower(it.key())]=*it;
        };
        copy(faces,get(stage,"faces"));copy(tracks,get(stage,"tracks"));copy(transitions,get(d,"transitionNames"));
        if(stage.contains("click"))click=field(stage,"click");
        auto& fx=get(d,"effectNames");
        if(fx.is_object())for(auto i=fx.begin();i!=fx.end();++i){
            if(i->is_object())pans[i.key()]=*i;
            else effects[i.key()]=str(*i);
        }
        const auto& emotions=get(d,"emotions");
        if(emotions.is_object())for(auto it=emotions.begin();it!=emotions.end();++it){
            auto& records=at(*it,1);
            if(!records.is_array()||records.size()>48)continue;
            Emote anim;anim.ticks=std::clamp(coord(*it,0),0.f,7200.f);
            for(auto& row:records){
                auto& r=at(row,0);auto& keys=at(row,1);
                if(!keys.is_array()||keys.empty()||keys.size()>8192||r.size()!=6)continue;
                Emote::Part part{coord(r,0),coord(r,1),coord(r,2),coord(r,3),coord(r,4),coord(r,5),{}};
                if(part.w<=0||part.h<=0||part.width<=0||part.height<=0)continue;
                part.keys.reserve(keys.size());
                for(auto& k:keys){
                    if(!part.keys.empty()&&part.keys.back().tick>coord(k,0))continue;
                    part.keys.push_back({coord(k,0),coord(k,1),coord(k,2),coord(k,3),
                        std::clamp(coord(k,4,1),-10.f,10.f),std::clamp(coord(k,5,1),-10.f,10.f),std::clamp(coord(k,6,1),0.f,1.f)});
                }
                anim.parts.push_back(std::move(part));
            }
            if(!anim.parts.empty())emotes[it.key()]=std::move(anim);
        }
        const Dict groups={{"backgrounds","bg"},{"sounds","se"},{"voices","voices"},{"music","music"},{"effects","effects"},{"popups","popups"}};
        for(const auto& group:groups){
            auto& fields=get(d,group.first);
            if(fields.is_object())for(auto it=fields.begin();it!=fields.end();++it)
                bind(group.second+"/"+it.key(),resolve(str(*it)));
        }
        auto addChar=[&](string key,const J& c,string id,string name,string image){
            if(key.empty())return;
            key=lower(key);id=lower(id.empty()?key:id);
            aliases[key]=id;names[key]=name;
            if(!name.empty()&&labels.find(id)==labels.end())labels[id]=name;
            if(c.contains("castType"))types[id]=field(c,"castType");
            if(!image.empty()){
                bind("cast/"+id,image);
                if(c.contains("box"))faces[id]["box"]=get(c,"box");
            }
            auto& parts=get(c,"faces");
            if(parts.is_object())for(auto i=parts.begin();i!=parts.end();++i)
                bind("cast/"+id+"@"+i.key(),resolve(str(*i)));
        };
        auto& chars=get(d,"characters");
        if(chars.is_object())for(auto i=chars.begin();i!=chars.end();++i)
            addChar(i.key(),*i,field(*i,"id"),field(*i,"name",i.key()),resolve(field(*i,"image")));
        const Dict overrides={{"BgOverrides","bg"},{"SoundOverrides","se"},{"VoiceOverrides","voices"},{"BgmOverrides","music"},{"BgEffectOverrides","effects"},{"PopupOverrides","popups"}};
        for(const auto& group:overrides)for(const auto& v:list(get(d,group.first))){
            string p=v.is_string()?str(v):field(v,"Path",field(v,"FilePath"));
            string id=field(v,"Identifier",field(v,"Id",field(v,"Name",stem(p))));
            bind(group.second+"/"+id,resolve(p));
            if(group.second=="music")tracks[lower(id)]={num(get(v,"LoopStartTime")),num(get(v,"LoopEndTime")),num(get(v,"Volume"),1)};
        }
        for(const auto& v:list(get(d,"CharacterOverrides"))){
            string key=field(v,"Identifier"),p=field(v,"SpinePortraitPath",field(v,"PortraitPath")),image;
            for(auto suffix:{"",".png",".webp",".jpg"})if(!(image=resolve(p+suffix)).empty())break;
            auto id=lower(stem(p));bool spine=id.size()>4&&id.substr(id.size()-4)=="_spr";
            if(spine)id.resize(id.size()-4);
            addChar(key,v,spine&&image.empty()?id:key,field(v,"Name",key),image);
        }
    }
};
struct Entry{
    int pack=0, order=0;
    string nickname;
    bool volume=false;
    vector<std::pair<string,string>> chat;
};
struct Step{
    enum Kind { Story, Graph, Choice, Reply, Chat, TalkChoice, Bond, Delay } type=Story;
    J raw;
    int next=-1,choice=-1,ms=-1;
    vector<int> links; Strings labels;
    string clip;
    bool join=false, mine=false,holdMusic=false;
};


string token(const J& v,std::initializer_list<const char*> values){
    int n=integer(v,-1);return n>=0&&size_t(n)<values.size()?*(values.begin()+n):"";
}
J commandLine(const string& raw,J& actors){
    J cues=J::array();string text;
    for(size_t pos=0;pos<raw.size();){
        auto end=raw.find('\n',pos);
        string s=trim(raw.substr(pos,end-pos));pos=end==string::npos?raw.size():end+1;
        if(!s.empty()&&s[0]=='#'){
            J cue=J::array();size_t start=1;
            for(;;){
                auto e=cue.size()==4?string::npos:s.find(';',start);
                auto t=s.substr(start,e-start);
                cue.push_back(cue.empty()?lower(t):t);
                if(e==string::npos)break;
                start=e+1;
            }
            string c=item(cue,0);
            static const Set known={"wait","bgshake","fx","zmc","clearst","hidemenu","showmenu","st","stm","str"};
            if(known.count(c)){cues.push_back(std::move(cue));continue;}
            if(c.size()==1&&c[0]>='1'&&c[0]<='5'&&lower(item(cue,1))=="fx"){
                cues.push_back(J::array({"hit",c,item(cue,2)}));continue;
            }
            if(c.size()==1&&c[0]>='1'&&c[0]<='5'&&fallDirection(lower(item(cue,1)))){
                auto actor=std::find_if(actors.begin(),actors.end(),[&](const J& a){return field(a,"index")==c;});
                if(actor!=actors.end())(*actor)["action"]=lower(item(cue,1));
                else cues.push_back(J::array({"fall",c,lower(item(cue,1))}));
                continue;
            }
        }
        if(!text.empty())text+='\n';
        text+=s;
    }
    for(auto i=cues.rbegin();i!=cues.rend();++i){
        auto c=item(*i,0);if(c!="st"&&c!="stm"&&c!="str")continue;
        if(item(*i,4).empty()&&!text.empty()){(*i)[4]=text;text.clear();}
        break;
    }
    return {{"text",text},{"cues",std::move(cues)}};
}
void aaScript(J& out,const J& s){
    auto& cast=list(get(s,"characters"));auto& light=list(get(s,"highlightedSlotNums"));
    int speaker=integer(get(s,"speakerSlotNum"));
    J actors=J::array();
    for(size_t i=1;i<cast.size()&&i<=5;++i){
        auto& c=at(cast,i);auto name=field(c,"name");if(name.empty())continue;
        bool lit=light.empty()?int(i)==speaker:std::find(light.begin(),light.end(),int(i))!=light.end();
        int pos=integer(get(c,"endingPos"));int from=integer(get(c,"startingPos"));
        J a={{"key",name},{"face",field(c,"faceId","01")},{"slot",pos?pos:int(i)},{"from",from?from:int(i)},
            {"index",i},{"order",integer(get(c,"displayOrder"),1)},{"lit",lit},
            {"emote",token(get(c,"emoticon"),{"Angry","Chat","Dot","Exclaim","Heart","Music","Question","Respond","Shy","Surprise","Sweat","Twinkle","Upset","Think","Bulb","Sad","Sigh","Steam","Tear","Zzz"})},
            {"action",token(get(c,"action"),{"","greeting","falldownl","falldownr","shake","stiff","jump","hophop"})},
            {"shape",token(get(c,"shapeOverride"),{"","sig","black","","near"})},
            {"enter",token(get(c,"appear"),{"","al","ar","a"})},{"exit",token(get(c,"appear"),{"","","","","dl","dr","d"})},
            {"effect",get(c,"effect")}};
        if(auto action=lower(field(c,"action"));fallDirection(action))a["action"]=action;
        actors.push_back(std::move(a));
    }
    auto l=commandLine(field(s,"text"),actors);
    l["speaker"]=field(at(cast,speaker),"name");
    l["actors"]=std::move(actors);
    string bg=field(s,"bgFriendlyName");
    l["background"]=bg.empty()?field(s,"bgName"):bg;l["hash"]=get(s,"bgName");
    l["music"]=integer(get(s,"bgmId"))==999?"":field(s,"bgmId");
    for(auto k:{"popup","bgEffect","sound","voice"})l[k]=get(s,k);
    l["lineId"]=get(s,"LineId");l["transitionId"]=get(s,"transition");
    static const Dict tt={{"1408872282","blend"},{"3854440696","fade"},{"3868567233","fade_white"},
        {"3957412172","left"},{"1127535352","right"},{"4152299906","up"},{"3029168926","down"},
        {"3344317924","tiles"},{"1914875660","circle"}};
    l["transition"]=lookup(tt,field(s,"transition"));
    if(get(s,"isDialogScript")==false)l["mode"]="caption";
    if(!field(s,"placeText").empty()){
        J intro=l;intro["mode"]="place";intro["text"]=get(s,"placeText");intro["voice"]="";
        intro["cues"]=J::array();out.push_back(std::move(intro));
        if(field(l,"text").empty()&&get(l,"cues").empty())return;
        l["sound"]="";l["transition"]="";
        auto& keep=l["actors"];
        keep.erase(std::remove_if(keep.begin(),keep.end(),[](const J& a){return fallDirection(field(a,"action"))!=0;}),keep.end());
        for(auto& a:keep){a["emote"]="";a["action"]="";a["enter"]="";a["effect"]=0;}
    }
    out.push_back(std::move(l));
}
J convertGraph(const J& ep,bool aa){
    auto& nodes=list(get(ep,"nodes"));require(nodes.is_array()&&nodes.size()<=50000);
    std::unordered_map<string,int> ids;
    for(const auto& node:nodes){
        auto id=field(node,aa?"Guid":"id");
        require(!id.empty()&&ids.emplace(id,int(ids.size())).second,"剧情节点重复或缺少 ID");
    }
    auto resolve=[&](const string& id){
        if(id.empty())return -1;
        auto i=ids.find(id);require(i!=ids.end(),"剧情目标不存在");return i->second;
    };
    int start=aa?-1:resolve(field(ep,"start"));
    J out=J::array();
    for(const auto& n:nodes){
        J lines=J::array(),choices=J::array();int next=-1;
        if(aa){
            auto kind=lower(field(n,"Kind"));
            if(kind.empty()){
                auto type=lower(field(n,"$type"));
                for(auto k:{"entry","script","selection","exit"})if(type.find(string(k)+"nodedata")!=string::npos)kind=k;
            }
            auto& links=list(get(n,"ConnectionsTo"));next=resolve(item(links,0));
            if(kind=="entry")start=resolve(field(n,"Guid"));
            else if(kind=="script"||kind=="dialogue"){
                for(const auto& script:list(get(n,"Scripts")))aaScript(lines,script);
            }else if(kind=="choice"||kind=="selection"){
                next=-1;
                if(get(n,"Options").is_array()||get(n,"Options").is_object()){
                    const auto def=field(n,"DefaultOptionId");
                    for(const auto& c:list(get(n,"Options")))
                        choices.push_back(J::array({field(c,"Text"),resolve(field(c,"TargetNodeId")),!def.empty()&&field(c,"OptionId")==def}));
                }else{
                    auto& texts=list(get(n,"selectionTexts"));
                    for(size_t i=0;i<std::min(links.size(),texts.size());++i)
                        choices.push_back(J::array({item(texts,i),resolve(item(links,i)),int(i)==integer(get(n,"defaultSelectionIndex"),-1)}));
                }
            }else if(kind=="exit"){
                next=-1;string text;
                if(truth(get(n,"IsEnding")))text=field(n,"EndText");
                else{
                    auto& script=get(n,"NeScriptDirty");
                    if(truth(get(script,"text"))||truth(get(script,"popup"))||truth(get(script,"bgName")))aaScript(lines,script);
                    text=field(n,"NeHeader");auto title=field(n,"NeTitle");if(!title.empty())text+=(text.empty()?"":" · ")+title;
                }
                if(!text.empty())lines.push_back(J{{"text",text},{"mode","caption"}});
            }else require(false,"无法读取 AA 节点类型");
        }else{
            if(n.contains("lines"))lines=get(n,"lines");
            next=resolve(field(n,"next"));
            for(auto& c:list(get(n,"options")))choices.push_back(J::array({field(c,"text"),resolve(field(c,"to")),truth(get(c,"default"))}));
        }
        J node=J::array();node.push_back(std::move(lines));node.push_back(next);node.push_back(std::move(choices));out.push_back(std::move(node));
    }
    require(start>=0,"缺少章节入口");
    J data=J::array();data.push_back(start);data.push_back(std::move(out));return data;
}

// Preserve the UTF-16 text length signature used by existing local indices.
uint32_t signature(const J& rows,uint32_t h=2166136261u){
    auto mix=[&](uint32_t n){h=(h^n)*16777619u;};
    mix(uint32_t(rows.size()));
    for(const auto& row:rows){
        auto k=item(row,0);require(!k.empty());
        mix(uint32_t(k[0]));
        if(k=="q"){
            mix(uint32_t(at(row,1).size()));
            for(const auto& choice:at(row,1)){mix(utf16(item(choice,0)));h=signature(at(choice,1),h);}
        }else mix(utf16(item(row,1)));
    }
    return h;
}
#include "story_rows.inc"
#include "fall_fixes.inc"
struct Program {
    vector<Step> steps;
    int start=-1,storyCount=0;
    string reader,memorial,music,contact;
    int add(Step::Kind kind){
        require(steps.size()<65000,"单话脚本过长");
        steps.emplace_back();steps.back().type=kind;return int(steps.size()-1);
    }
    void choice(int q,const string& label,bool def,int target){
        int reply=add(Step::Reply);auto& step=steps[q];
        if(def)step.choice=int(step.links.size());
        step.labels.push_back(plain(label));step.links.push_back(reply);
        steps[reply].raw=step.labels.back();steps[reply].next=target;
        steps[reply].clip=step.clip;
    }
    void graph(J data){
        int first=integer(at(data,0),-1);
        require(at(data,1).is_array()&&at(data,1).size()<=50000);
        auto& code=data[1];const int n=int(code.size());
        require(first>=0&&first<n);
        vector<int> head(n,-1),next(n,-1),state(n,0);
        for(int i=0;i<n;++i){
            auto& node=code[i];auto& opts=at(node,2);
            require(at(node,0).is_array()&&opts.is_array());
            next[i]=integer(at(node,1),-1);require(next[i]>=-1&&next[i]<n);
            if(!opts.empty())require(next[i]==-1);
            if(!at(node,0).empty()||!opts.empty()){
                head[i]=int(steps.size());
                for(auto& line:node[0]){
                    require(line.is_object()&&get(line,"actors").size()<=5&&field(line,"text").size()<=262144);
                    int id=add(Step::Graph);steps[id].raw=std::move(line);steps[id].next=id+1;
                }
                if(!opts.empty())add(Step::Choice);
            }
        }
        // Interactive loops are legal. A chain of unconditional links must end.
        for(int i=0;i<n;++i)if(!state[i]){
            int v=i;vector<int> stack;
            while(v>=0&&!state[v]){stack.push_back(v);state[v]=1;v=next[v];}
            require(v<0||state[v]==2,"章节存在无条件循环");
            for(auto p=stack.rbegin();p!=stack.rend();++p){
                int k=*p;state[k]=2;
                if(head[k]<0&&next[k]>=0)head[k]=head[next[k]];
            }
        }
        for(int i=0;i<n;++i){
            auto& opts=at(code[i],2);int end=head[i]+int(at(code[i],0).size());
            if(!opts.empty()){
                for(auto& c:opts){
                    int goal=integer(at(c,1),-1);require(goal>=0&&goal<n&&!item(c,0).empty(),"无效剧情选项");
                    choice(end,item(c,0),truth(at(c,2)),head[goal]);
                }
            }else if(at(code[i],0).size())steps[end-1].next=next[i]<0?-1:head[next[i]];
        }
        start=head[first];require(start>=0,"章节为空");
    }
    void story(J rows,const J& cues,const string& episode){
        require(rows.is_array()&&!rows.empty(),"剧情行为空");
        const bool indexed=!cues.empty()&&integer(get(cues,"length"))==int(rows.size())&&num(get(cues,"shape"))==signature(rows);
        Dict clips;Set join;
        const auto& timing=get(cues,"timing");
        struct Timed{string name;int ms;bool holdMusic=false;};
        std::unordered_map<int,vector<Timed>> before;
        if(indexed){
            memorial=lower(field(cues,"key"));music=field(cues,"music");
            const auto& marks=get(cues,"cues");
            for(auto& c:marks)clips[item(c,0)]=item(c,1);
            for(auto& j:get(cues,"join"))join.insert(str(j));
            auto& silent=get(cues,"silent");
            if(!silent.empty()){
                auto& events=get(silent,"events");int pos=integer(get(silent,"at"));
                for(size_t i=0;i+1<events.size();++i){
                    int ms=integer(at(at(events,i+1),0))-integer(at(at(events,i),0));
                    before[pos].push_back({item(at(events,i),1),ms});
                }
            }else if(auto lead=integer(get(cues,"lead"));lead>0){
                auto& intro=before[integer(at(at(marks,0),0))];
                int delay=std::clamp(integer(get(cues,"musicDelay")),0,lead);
                if(delay)intro.push_back({"Idle_01",delay,true});
                if(lead>delay)intro.push_back({"Idle_01",lead-delay});
            }
            // Missing dialogue may be supplied by the model. Never discard original script text.
            for(auto& r:get(cues,"repairs"))if(at(r,0)==at(r,1))
                before[integer(at(r,0))].push_back({item(r,2),integer(at(r,3))});
        }
        // The memorial index refers to the unmodified file, including its row
        // numbers. Adapt only after checking that signature.
        auto fall=legacy::restoreFall(rows,episode);
        legacy::restoreSelections(rows,episode);
        auto build=[&](auto& self,J& rows,const string& prefix,string active)->std::pair<int,string>{
            int begin=-1,tail=-1;
            vector<int> pending;
            auto append=[&](int node){
                if(begin<0)begin=node;
                if(tail>=0)steps[tail].next=node;
                for(int k:pending)steps[k].next=node;
                pending.clear();tail=node;
            };
            for(size_t i=0;i<=rows.size();++i){
                if(prefix.empty()){
                    auto d=before.find(int(i));
                    if(d!=before.end())for(auto& mark:d->second){
                        int wait=add(Step::Delay);append(wait);
                        steps[wait].clip=mark.name;steps[wait].ms=std::clamp(mark.ms,0,3600000);
                        steps[wait].holdMusic=mark.holdMusic;
                    }
                }
                if(i==rows.size())break;
                auto path=prefix+to_string(i);auto ch=clips.find(path);if(ch!=clips.end())active=ch->second;
                auto& row=rows[i];require(row.is_array()&&row.size()>=2&&at(row,0).is_string());
                if(item(row,0)=="merged")continue;
                if(prefix.empty()&&int(i)==fall.index){
                    int beat=add(Step::Story);append(beat);
                    steps[beat].raw=std::move(fall.row);
                }else legacy::adapt(row);
                int id=add(Step::Story);append(id);
                steps[id].clip=active;
                if(indexed&&!active.empty()){
                    steps[id].ms=std::clamp(integer(get(timing,path),-1),-1,120000);
                    steps[id].join=join.count(path)>0;
                }
                if(item(row,0)=="q"){
                    auto& opts=row[1];require(opts.is_array()&&!opts.empty());
                    string same;bool carry=true;
                    for(size_t b=0;b<opts.size();++b){
                        auto& c=opts[b];require(at(c,1).is_array());
                        int target=int(steps.size());
                        auto branch=self(self,c[1],path+"/"+to_string(b)+"/",active);
                        if(b==0)same=branch.second;else if(same!=branch.second)carry=false;
                        // Unresolved exits of this branch rejoin the outer sequence.
                        for(int k=target;k<int(steps.size());++k)
                            if(steps[k].next<0)pending.push_back(k);
                        // A volume choice is the line itself. Only standalone
                        // authored graphs insert a separate reader reply.
                        if(truth(at(c,2)))steps[id].choice=int(b);
                        steps[id].labels.push_back(plain(legacy::cleanText(item(c,0))));
                        steps[id].links.push_back(branch.first);
                    }
                    if(carry&&!same.empty())active=same;
                    opts.clear();
                }
                steps[id].raw=std::move(row);
            }
            return {begin,active};
        };
        start=build(build,rows,"","").first;storyCount=int(steps.size());
    }


    void chat(const J& data,const std::pair<string,string>& cue,const string& title){
        auto& groups=get(data,"groups");auto& stops=get(data,"starts");
        if(!groups.is_object()||!groups.contains(cue.first))return;
        Set starts;
        for(const auto& s:stops)starts.insert(str(s));
        std::unordered_map<string,int> heads;
        vector<std::pair<int,string>> routes;
        const int storyStart=start,storyCount=int(steps.size());
        string resume;bool found=false;
        auto link=[&](int src,const J& msg,const string& sc){
            string dest=item(msg,2);
            if(sc==cue.second&&!sc.empty()&&sc!="0"){
                int gate=add(Step::Bond);
                steps[src].next=gate;steps[gate].labels={"前往  「"+title+"」"};steps[gate].links={storyStart};
                found=true;resume=dest;
            }else routes.emplace_back(src,dest);
        };
        for(auto it=groups.begin();it!=groups.end();++it){
            const auto& g=*it;
            if(!g.is_array()||g.empty())continue;
            heads[it.key()]=int(steps.size());
            if(truth(at(g[0],0))){
                int q=add(Step::TalkChoice);string sc;
                for(auto& m:g)if(truth(at(m,3))){sc=item(m,3);break;}
                for(auto& m:g){
                    int i=add(Step::Chat);steps[i].mine=true;
                    steps[i].raw=item(m,1);steps[q].labels.push_back(plain(item(m,1)));steps[q].links.push_back(i);
                    link(i,m,truth(at(m,3))?item(m,3):sc);
                }
            }else{
                for(size_t n=0;n<g.size();++n){
                    int i=add(Step::Chat);steps[i].raw=item(g[n],1);
                    if(item(g[n],3)==cue.second||n+1==g.size()){link(i,g[n],item(g[n],3));break;}
                    steps[i].next=i+1;
                }
            }
        }
        if(!found||!heads.count(cue.first)){steps.resize(storyCount);return;}
        auto route=[&](const string& dest){
            auto p=heads.find(dest);return p==heads.end()||starts.count(dest)?-1:p->second;
        };
        for(auto& r:routes)steps[r.first].next=route(r.second);
        for(int i=0;i<storyCount;++i)if(steps[i].next<0)steps[i].next=route(resume);
        start=heads[cue.first];
    }
};

struct Reader {
    const AssetSet& base;
    const AssetSet* local=nullptr;
    string resource(const string& key)const{
        if(local){auto s=local->find(key);if(!s.empty())return s;}
        return base.find(key);
    }
    string alias(const string& key,Dict AssetSet::*member,const string& fallback="")const{
        if(local){
            auto& d=local->*member;auto i=d.find(key);if(i!=d.end())return i->second;
        }
        return lookup(base.*member,key,fallback);
    }
    const J& meta(const string& id,J AssetSet::*member)const{
        if(local&&((local->*member).contains(id)))return get(local->*member,id);
        return get(base.*member,id);
    }
    void music(Frame& f,string id)const{
        f.music=id.empty()||id=="0"?"":resource("music/"+id);
        auto& t=meta(lower(id),&AssetSet::tracks);
        f.musicStart=std::max(0.f,coord(t,0));f.musicEnd=std::max(0.f,coord(t,1));
        f.musicVolume=std::clamp(coord(t,2,1),0.f,1.f);
    }
    void audio(Frame& f,const string& id)const{
        if(id.empty())return;
        string se=resource("se/"+id);if(se.empty())return;
        if(f.sound.empty())f.sound=se;
        f.sounds.push_back(std::move(se));
    }
    void voice(Frame& f,const string& id)const{
        if(id.empty())return;
        f.voice=resource("voices/"+id);
        if(f.voice.empty())f.voice=resource("se/"+id);
    }
    static float x(int slot){
        static const float xs[]={.5f,5.f/24,1.f/3,.5f,2.f/3,19.f/24};
        return xs[slot<1||slot>5?3:slot];
    }
    void actor(Frame& f,const J& a,bool graph,int nearSlot)const{
        Actor v;
        auto key=lower(graph?field(a,"key"):item(a,1));
        if(key.empty())return;
        v.key=graph?alias(key,&AssetSet::aliases,key):key;
        v.face=graph?field(a,"face","01"):item(a,2,"01");
        int slot=integer(graph?get(a,"slot"):at(a,3),3);
        int index=integer(graph?get(a,"index"):at(a,0),slot);
        v.x=x(slot);v.fromX=x(integer(graph?get(a,"from"):at(a,10),slot));
        v.order=std::clamp(integer(graph?get(a,"order"):at(a,9),1),1,20)*10-std::min(std::abs(slot-3),5);
        v.shape=graph?field(a,"shape"):item(a,4);
        if(nearSlot&&index==nearSlot&&v.shape.empty())v.shape="near";
        v.enter=graph?field(a,"enter"):item(a,5);v.action=graph?field(a,"action"):item(a,6);
        if(v.enter=="al")v.enter="left";
        if(v.enter=="ar")v.enter="right";
        v.action=lower(v.action);
        v.exit=graph?lower(field(a,"exit")):"";
        if(!v.exit.empty()&&!fallDirection(v.action)){f.exits.emplace_back(v.key,v.exit);return;}
        v.emote=graph?field(a,"emote"):item(a,7);
        v.slot=index;
        if(graph)v.hit=std::clamp(integer(get(a,"effect")),0,3);
        if(!v.emote.empty())v.emoteImage=resource("ui/emotions.png");
        if(graph&&!v.emote.empty())audio(f,"SFX_Emoticon_Motion_"+v.emote);
        v.lit=graph?(a.contains("lit")?truth(get(a,"lit")):alias(key,&AssetSet::names,key)==f.speaker):truth(at(a,8));
        v.image=resource("cast/"+v.key+"@"+v.face);
        bool custom=!v.image.empty();
        if(!custom)v.image=resource("cast/"+v.key);
        if(v.image.empty())return;
        const auto& face=meta(v.key,&AssetSet::faces);
        const auto& box=get(face,"box");
        const float width=std::max(1.f,coord(box,2,800)),height=std::max(1.f,coord(box,3,1400));
        v.widthPx=width;v.heightPx=height;
        if(!custom&&truth(get(face,"motion"))){
            v.rig=resource("rig/"+v.key+".json");v.base=field(face,"base","01");
        }
        constexpr float scale=.34f/550.f;
        v.height=std::clamp(height*scale,.72f,.955f);
        v.lift=std::clamp((-coord(box,1,-height)-height)*scale,-.02f,.035f);
        v.origin=std::clamp(coord(box,0,-width/2)/width+.5f,-.09f,.09f);
        // Use the same face centre on every expression, including the unpatched base.
        const auto& parts=get(face,"parts");
        const auto& ref=get(parts,parts.contains("99")?"99":"02");
        bool compact=!custom&&coord(ref,2)>0&&coord(ref,2)<.75f*width&&coord(ref,3)>0&&coord(ref,3)<.35f*height;
        v.headX=std::clamp((compact?coord(ref,0)+coord(ref,2)*.5f:-coord(box,0,-width/2))/width,.12f,.88f);
        if(compact)v.headY=std::clamp((coord(ref,1)+coord(ref,3)*.5f)/height,.14f,.55f);
        v.emoteY=std::clamp((-coord(box,1,-height)-1268.f/1.11f)/height,v.headY-.2f,v.headY-.08f);
        const auto& patch=get(parts,v.face);
        if(!custom&&patch.is_array()&&patch.size()>=4){
            v.patch=resource("face/"+v.key+"-"+v.face);
            v.px=coord(patch,0)/width;v.py=coord(patch,1)/height;
            v.pw=coord(patch,2)/width;v.ph=coord(patch,3)/height;
            if(!v.patch.empty()&&v.px==0&&v.py==0&&v.pw==1&&v.ph==1){
                v.image=std::move(v.patch);v.patch.clear();
            }
        }
        f.actors.push_back(std::move(v));
    }
    static void zoom(Frame& f,float x,float y,float size,int ms){
        if(size<=0)return;
        f.zoom=std::clamp(2960.f/std::max(200.f,size),1.f,6.f);
        f.zoomX=std::clamp(-x/2960.f*f.zoom,-1.f,1.f);
        f.zoomY=std::clamp(y/2960.f*f.zoom,-1.f,1.f);
        f.zoomMs=std::clamp(ms,0,60000);
    }
    static std::pair<float,float> position(string p){
        p.erase(std::remove_if(p.begin(),p.end(),[](char a){return a=='['||a==']'||a==' ';}),p.end());
        auto comma=p.find(',');
        return {float(std::clamp(num(p.substr(0,comma)),-10000.,10000.)),comma==string::npos?0:float(std::clamp(num(p.substr(comma+1)),-10000.,10000.))};
    }
    static void screen(Frame& f,const string& s,const string& align,float x,float y,float size,const string& speed){
        if(s.empty()||f.screen.size()>8192||f.captions.size()>=100)return;
        auto value=plain(s.substr(0,8192));
        f.captions.push_back({value,x,y,std::clamp(size,10.f,400.f),align=="st"?0:align=="str"?2:1,speed=="instant",speed=="serial"});
        if(!f.screen.empty())f.screen+='\n';
        f.screen+=value;
    }
    static int hits(const J& k){
        string s=str(k);
        if(s.empty()||s=="0")return 0;
        return s.back()=='3'?3:s.back()=='2'?2:1;
    }
    static void commands(Frame& f,const J& cues,const Frame& previous){
        for(const auto& c:cues){
            auto k=item(c,0);
            if(k=="wait")f.waitMs=std::clamp(std::max(f.waitMs,0)+integer(at(c,1)),0,600000);
            else if(k=="bgshake")f.shake=true;
            else if(k=="fall"&&f.exits.size()<32){
                int slot=integer(at(c,1));auto action=lower(item(c,2));
                if(fallDirection(action))for(auto& a:previous.actors)if(a.slot==slot){f.exits.emplace_back(a.key,action);break;}
            }
            else if(k=="clearst"){f.screen.clear();f.captions.clear();}
            else if(k=="hidemenu"||k=="showmenu")f.menu=k=="showmenu";
            else if(k=="fx")f.touch=lower(item(c,1))=="aronatouch";
            else if(k=="st"||k=="stm"||k=="str"){
                auto pos=position(item(c,1));screen(f,item(c,4),k,pos.first,pos.second,coord(c,3,64),item(c,2));
            }
            else if(k=="zmc"){
                auto pos=position(item(c,2));auto mode=lower(item(c,1));
                zoom(f,pos.first,pos.second,coord(c,3),mode=="smooth"||mode=="move"?integer(at(c,4)):0);
            }
        }
    }
    void enact(Frame& f,const J& line,bool graph,const Frame& prev)const{
        const auto& fx=graph?line:at(line,7);
        if(graph){
            f.markup=field(line,"text");f.text=plain(f.markup);
            auto mode=field(line,"mode");
            f.kind=f.text.empty()?"fx":mode=="caption"?"s":mode=="place"?"p":"d";
            string name=field(line,"speaker");
            f.speaker=alias(lower(name),&AssetSet::names,name);
            if(!line.contains("background"))f.bg=prev.bg;
            else{
                f.bg=resource("bg/"+field(line,"background"));
                if(f.bg.empty()&&line.contains("hash"))f.bg=resource("bg/"+field(line,"hash"));
            }
            if(line.contains("music"))music(f,field(line,"music"));
            else{f.music=prev.music;f.musicStart=prev.musicStart;f.musicEnd=prev.musicEnd;f.musicVolume=prev.musicVolume;}
            f.screen=prev.screen;f.captions=prev.captions;f.menu=prev.menu;
            for(auto& c:f.captions)c.instant=true;
            if(f.bg==prev.bg){f.zoom=prev.zoom;f.zoomX=prev.zoomX;f.zoomY=prev.zoomY;}
            audio(f,field(line,"sound"));voice(f,field(line,"voice"));if(f.voice.empty())voice(f,field(line,"lineId"));
            f.instant=field(line,"speed")=="instant";
            f.transition=field(line,"transition");
            if(f.transition.empty()){
                const auto& tr=meta(field(line,"transitionId"),&AssetSet::transitions);
                f.transition=item(tr,0);f.transitionMs=integer(at(tr,1),500);
            }else if(f.transition!="blend"&&f.transition!="fade"&&f.transition!="fade_white")f.transitionMs=1000;
        }else{
            f.kind=item(line,0);if(f.kind=="n")f.kind="d";
            if(f.kind!="q"){f.markup=item(line,1);f.text=plain(f.markup);}
            f.speaker=item(line,2);f.bg=resource("bg/"+item(line,3));
            music(f,item(line,5));
            if(f.kind=="d"&&f.text.empty()&&!item(line,6).empty())f.text="（"+item(line,6)+"）";
            f.instant=field(fx,"text")=="instant";
            auto& tr=get(fx,"t");f.transition=item(tr,0);f.transitionMs=integer(at(tr,1),500);
            for(const auto& e:list(get(fx,"se")))audio(f,item(e,0));
            voice(f,field(fx,"voice"));
            f.menu=get(fx,"menu")!=false;
            for(auto& s:list(get(fx,"screens")))screen(f,field(s,"text"),field(s,"align"),float(num(get(s,"x"))),float(num(get(s,"y"))),float(num(get(s,"size"),64)),field(s,"speed"));
        }
        if(f.transition.empty())f.transition="blend";
        f.transitionMs=std::clamp(f.transitionMs,0,60000);
        f.shake=truth(get(fx,"shake"));f.touch=truth(get(fx,"touch"));
        if(fx.contains("wait"))f.waitMs=std::clamp(integer(get(fx,"wait")),0,600000);
        auto& z=get(fx,"zoom");if(z.is_array())zoom(f,coord(z,0),coord(z,1),coord(z,2),integer(at(z,3)));
        if(graph)commands(f,get(line,"cues"),prev);
        if(truth(get(fx,"popup")))f.popup=resource("popups/"+field(fx,"popup"));
        if(truth(get(fx,"bgEffect"))){
            auto id=field(fx,"bgEffect");f.effect=alias(id,&AssetSet::effects,id);
            f.overlay=resource("effects/"+id);
            auto& pan=meta(id,&AssetSet::pans);
            if(pan.is_object()){
                f.panY=field(pan,"Scroll")!="Horizontal";
                f.panFrom=float(std::clamp(num(get(pan,"ScrollFrom"))/2960.,-.12,.12));
                f.panTo=float(std::clamp(num(get(pan,"ScrollTo"))/2960.,-.12,.12));
                f.panSec=float(std::clamp(num(get(pan,"ScrollTime"))*.001,.001,60.));
            }
        }
        if(!graph){
            const auto& exits=get(fx,"exit");
            if(exits.is_object())for(auto it=exits.begin();it!=exits.end();++it)
                if(it->is_string()&&f.exits.size()<32)f.exits.emplace_back(it.key(),lower(str(*it)));
        }
        auto& actors=get(fx,graph?"actors":"slots");
        require(actors.size()<=32,"人物数量超限");
        for(const auto& a:list(actors))actor(f,a,graph,integer(get(fx,"near")));
        if(f.kind=="fx"&&f.waitMs<0&&f.screen.empty()&&f.popup.empty()&&!f.touch){
            f.waitMs=std::max({80,f.zoomMs,f.shake?380:0,fx.contains("t")?f.transitionMs:0});
            for(const auto& exit:f.exits)if(fallDirection(exit.second))f.waitMs=std::max(f.waitMs,fallMs);
            for(const auto& a:f.actors)if(fallDirection(a.action))f.waitMs=std::max(f.waitMs,fallMs);
        }
        bool lit=std::any_of(f.actors.begin(),f.actors.end(),[](const Actor& a){return a.lit;});
        for(auto& a:f.actors){
            a.lit|=!lit;a.order+=a.lit?6:3;
            if(graph){
                for(const auto& c:list(get(line,"cues")))if(item(c,0)=="hit"&&integer(at(c,1))==a.slot)a.hit=hits(at(c,2));
            }else a.hit=hits(get(get(fx,"hit"),to_string(a.slot)));
        }
        std::stable_sort(f.actors.begin(),f.actors.end(),[](const auto& a,const auto& b){return a.order<b.order;});
    }
    Frame render(const Program& program,int id,const Frame& previous)const{
        Frame f;
        if(id<0){f.progress=1;return f;}
        auto& s=program.steps.at(id);
        f.choices=s.labels;f.defaultChoice=s.choice;
        f.progress=std::min(1.f,float(id+1)/float(program.storyCount>0?program.storyCount:int(program.steps.size())));
        switch(s.type){
        case Step::Chat:
        case Step::TalkChoice:
        case Step::Bond:
            f.kind="chat";f.speaker=program.contact;f.bondCard=s.type==Step::Bond;
            if(s.type==Step::Chat){
                Message m;m.text=plain(str(s.raw));m.mine=s.mine;
                if(m.text.rfind("@mo_",0)==0){
                    m.image=resource("momo/"+m.text.substr(1));if(!m.image.empty())m.text.clear();
                }
                f.waitMs=m.mine?400:std::min(1450,int(520+utf16(m.text)*34));
                if(!m.text.empty()||!m.image.empty())f.messages.push_back(std::move(m));
            }
            return f;
        case Step::Choice:case Step::Reply:
            f.bg=previous.bg;f.music=previous.music;f.musicStart=previous.musicStart;
            f.musicEnd=previous.musicEnd;f.musicVolume=previous.musicVolume;
            f.actors=previous.actors;f.screen=previous.screen;f.popup=previous.popup;f.effect=previous.effect;
            f.actors.erase(std::remove_if(f.actors.begin(),f.actors.end(),[](const auto& a){return fallDirection(a.action)!=0;}),f.actors.end());
            f.zoom=previous.zoom;f.zoomX=previous.zoomX;f.zoomY=previous.zoomY;
            f.captions=previous.captions;f.menu=previous.menu;f.overlay=previous.overlay;
            for(auto& c:f.captions)c.instant=true;
            for(auto& a:f.actors){a.action.clear();a.enter.clear();a.emote.clear();a.hit=0;a.fromX=a.x;a.lit=true;}
            if(s.type==Step::Choice)f.kind="q";
            else{f.kind="d";f.text=str(s.raw);f.speaker=program.reader;}
            break;
        case Step::Delay:
            f.kind="fx";f.bg=previous.bg;f.music=previous.music;f.waitMs=0;break;
        case Step::Graph:case Step::Story: enact(f,s.raw,s.type==Step::Graph,previous);break;
        }
        if(!s.clip.empty()){
            f.memorial=program.memorial;f.clip=s.clip;
            f.timedMs=s.ms;
            f.continuesClip=s.next>=0&&size_t(s.next)<program.steps.size()&&program.steps[s.next].clip==s.clip;
            if(!program.music.empty()&&!s.holdMusic)music(f,program.music);
            if(s.join&&!previous.text.empty()&&!f.text.empty()&&previous.text.size()<8192)f.text=previous.text+"\n"+f.text;
        }
        return f;
    }
};
} // namespace


struct Data::Impl {
    AssetSet assets;
    std::unordered_map<string,AssetSet> overrides;
    vector<Package> packs;
    vector<Entry> entries;
    J index;
    Program program;
    int active=-1,pos=-1;
    struct History{int id;Frame frame;size_t log;};
    std::deque<History> undo;
    vector<Message> messages;
    Reader reader(int p)const{
        auto i=overrides.find(p<0?string():lower(packs.at(p).project));
        return {assets,i!=overrides.end()?&i->second:nullptr};
    }
    void loadAssets(const Strings& paths,Data& out){
        Set projects,roots;
        for(const auto& path:paths){
            auto suffix=ext(path);
            if(suffix=="aap"||suffix=="aap2"||suffix=="slstory")projects.insert(lower(stem(path)));
            auto name=lower(fname(path));
            if(name=="resources.json"||name=="manifest.json")roots.insert(dir(path));
            if(name=="memorial-index.json"&&sl::size(path)<=2*1024*1024){
                try{
                    auto d=readJson(path);
                    if(integer(get(d,"version"))==1&&get(d,"episodes").is_object())index=std::move(d["episodes"]);
                }catch(const std::exception&){out.error="记忆大厅索引读取失败";}
            }
        }
        std::map<string,Dict> sets;
        static const Set groups={"bg","bgs","cast","face","rig","music","bgms","se","sounds","voices","effects","popups","ui","momo"};
        for(const auto& path:paths){
            auto slash=path.rfind('/');
            string root;bool found=false;
            while(slash!=string::npos){
                auto prefix=path.substr(0,slash+1);
                if(roots.count(prefix)){root=prefix;found=true;break;}
                auto start=slash==0?string::npos:path.rfind('/',slash-1);
                if(groups.count(lower(path.substr(start+1,slash-start-1)))){root=prefix.substr(0,start+1);found=true;}
                slash=start;
            }
            if(!found&&!(roots.count("")&&path.find('/')==string::npos))continue;
            sets[root][lower(path.substr(root.size()))]=path;
        }
        for(auto& kv:sets){
            auto& local=kv.second;J res,manifest;
            try{
                if(local.count("resources.json"))res=readJson(local["resources.json"]);
                if(local.count("manifest.json"))manifest=readJson(local["manifest.json"]);
                auto folder=kv.first.empty()?"":lower(fname(kv.first.substr(0,kv.first.size()-1)));
                auto scope=lower(field(res,"scope",projects.count(folder)?folder:""));
                auto& dest=scope.empty()?assets:overrides[scope];
                if(scope.empty()&&lower(kv.first).find("memorial/")==string::npos)out.resources+=local.size();
                for(const auto& p:local)dest.add(p.first,p.second);
                dest.merge(res,local);dest.merge(manifest,local);
            }catch(const std::exception&){out.error="部分资源索引读取失败";}
        }
    }
    void embedded(const Package& p,const J& meta){
        Dict local;
        for(auto& kv:p.index){
            auto& r=kv.second;
            local[kv.first]="@sls:"+to_string(r.offset)+":"+to_string(r.bytes)+":"+p.file+":"+ext(kv.first);
        }
        auto& a=field(meta,"kind")=="fan"?overrides[lower(p.project)]:assets;
        for(auto& kv:local)a.add(kv.first,kv.second);
        a.merge(meta,local);
    }
    void scan(Data& out){
        auto paths=sl::files();
        out.resources=0;loadAssets(paths,out);
        out.indexedEpisodes=int(index.size());

        vector<std::pair<Entry,Book>> table;
        for(auto& path:paths){
            auto type=ext(path);if(type!="slstory"&&type!="aap"&&type!="aap2")continue;
            try{
                Package pack;auto d=pack.open(path);
                if(pack.version==1)embedded(pack,d);
                if(field(d,"kind")=="resources")continue;
                int pi=int(packs.size());
                vector<std::pair<Entry,Book>> group;
                auto chapter=[&](const J& v,int category,int order){
                    require(category>=0&&category<=2&&get(v,"items").is_array()&&!get(v,"items").empty());
                    Book book;book.category=category;book.key=field(v,"key");book.title=field(v,"name");
                    require(!book.key.empty()&&!book.title.empty());
                    book.subtitle=field(v,"group",category==0&&book.key!="0"?"Vol."+book.key:"");
                    if(category==1)book.image="momo/"+book.key+".webp";
                    else if(!field(v,"art").empty())book.image="ui/"+field(v,"art")+(category==2?".webp":".jpg");
                    Entry e;e.pack=pi;e.order=order;e.nickname=field(v,"short",book.title);e.volume=true;
                    book.volume=true;book.shortName=e.nickname;
                    if(!field(v,"logo").empty())book.logo="ui/"+field(v,"logo")+".webp";
                    const auto& art=get(get(d,"art"),book.key);
                    if(!item(art,0).empty())book.mapImage="bg/bg_"+item(art,0)+".jpg";
                    for(auto& row:get(v,"items")){
                        Episode ep;ep.id=item(row,0);ep.title=item(row,2);ep.subtitle=item(row,1);
                        ep.section=item(row,3);
                        if(book.chapters.empty()||book.chapters.back().title!=ep.section){
                            auto& pic=at(art,int(book.chapters.size())+1);
                            Chapter c{ep.section,{},item(pic,1),int(book.episodes.size()),0};
                            if(!item(pic,0).empty())c.image="bg/bg_"+item(pic,0)+".jpg";
                            book.chapters.push_back(std::move(c));
                        }
                        ++book.chapters.back().count;
                        require(pack.index.count("story/"+ep.id+".json")>0,"章节缺少剧情块");
                        auto& chat=at(row,4);
                        e.chat.emplace_back(item(chat,0),item(chat,1));
                        if(category==1){
                            auto& info=get(index,ep.id);
                            if(field(info,"character")==book.key&&(item(chat,1).empty()||field(info,"schedule")==item(chat,1)))
                                ep.memorial=lower(field(info,"key"));
                        }
                        book.episodes.push_back(std::move(ep));
                    }
                    group.emplace_back(std::move(e),std::move(book));
                };
                if(get(d,"catalog").is_array()){
                    for(int c=0;c<3;++c){
                        int n=0;for(auto& v:at(get(d,"catalog"),c))chapter(v,c,c?0:n++);
                    }
                }else if(d.contains("section")){
                    require(get(d,"volumes").is_array());
                    for(auto& v:get(d,"volumes"))chapter(v,integer(get(d,"section")),integer(get(d,"order")));
                }else{
                    Book b;b.category=field(d,"kind")=="official"?0:3;b.key=pack.project;
                    Entry e;e.pack=pi;e.order=10000;
                    if(!pack.version){
                        string entryTitle;
                        for(auto& n:list(get(d,"nodes")))if(!field(n,"Title").empty()){entryTitle=field(n,"Title");break;}
                        b.title=field(d,"PreviewTitle");
                        if(b.title.empty())b.title=entryTitle.empty()?pack.project:entryTitle;
                        b.subtitle=type=="aap2"?"AAP2":"AAP";
                        b.episodes.push_back({"0",b.title,b.subtitle,""});
                    }else{
                        b.title=field(d,"title");b.subtitle=pack.version==2?"SLStory 2":"SLStory 1";
                        require(get(d,"episodes").is_array()&&!get(d,"episodes").empty());
                        int n=0;
                        for(auto& ep:get(d,"episodes")){
                            auto id=to_string(n++);
                            if(pack.version==2)require(pack.index.count("episode/"+id)>0);
                            b.episodes.push_back({id,field(ep,"title"),"第"+to_string(n)+"话",""});
                        }
                        if(pack.version==1)pack.episodes=std::move(d["episodes"]);
                    }
                    group.emplace_back(std::move(e),std::move(b));
                }
                packs.push_back(std::move(pack));
                for(auto& p:group){p.second.source=path;table.push_back(std::move(p));}
            }catch(const std::exception&){out.error="无法读取 "+fname(path);}
        }
        std::stable_sort(table.begin(),table.end(),[](const auto& a,const auto& b){
            return a.second.category==b.second.category?a.first.order<b.first.order:a.second.category<b.second.category;
        });
        for(auto& row:table){
            auto& b=row.second;
            if(b.category==0&&b.image.rfind("ui/",0)==0)b.cover=assets.find("bg/"+b.image.substr(3));
            if(!b.image.empty())b.image=assets.find(b.image);
            if(!b.logo.empty())b.logo=assets.find(b.logo);
            if(!b.mapImage.empty())b.mapImage=assets.find(b.mapImage);
            if(b.mapImage.empty())b.mapImage=b.cover.empty()?b.image:b.cover;
            for(auto& chapter:b.chapters){
                if(!chapter.image.empty())chapter.image=assets.find(chapter.image);
                if(chapter.image.empty())chapter.image=b.mapImage;
            }
            if(b.cover.empty())b.cover=b.image.empty()?b.mapImage:b.image;
            if(b.cover.empty())for(auto& c:b.chapters)if(!c.image.empty()){b.cover=c.image;break;}
            if(b.shortName.empty())b.shortName=b.title;
            out.books.push_back(std::move(b));entries.push_back(std::move(row.first));
        }
        out.lobbyMusic=assets.find("music/12");
        if(out.lobbyMusic.empty())out.lobbyMusic=assets.find("music/shooting stars");
        if(out.lobbyMusic.empty())out.lobbyMusic=assets.find("music/shooting_stars");
        out.clickSound=assets.find("se/"+(assets.click.empty()?"SE_Confirm_02":assets.click));
    }
    Program load(const Book& book,int bi,int ei,bool full,bool linked=true)const{
        auto& ep=book.episodes.at(ei);auto& entry=entries.at(bi);auto& pack=packs.at(entry.pack);
        Program p;p.contact=entry.nickname;p.reader=entry.volume?"老师":pack.reader;
        if(entry.volume){
            p.story(pack.block("story/"+ep.id+".json"),full&&linked&&!ep.memorial.empty()?get(index,ep.id):nil,ep.id);
            auto& cue=entry.chat.at(ei);
            if(full&&!cue.first.empty()){
                try{p.chat(pack.block("momo/"+book.key+".json"),cue,ep.title);}
                catch(const std::exception&){ /* The episode remains playable without its chat. */ }
            }
            // Empty branches fall through to the next story step or the
            // resumed conversation, both of which are now resolved.
            for(int i=0;i<p.storyCount;++i)
                for(int& dest:p.steps[i].links)if(dest<0)dest=p.steps[i].next;
        }else if(pack.version==2)p.graph(pack.block("episode/"+ep.id));
        else if(pack.version==1)p.graph(convertGraph(at(pack.episodes,ei),false));
        else p.graph(convertGraph(readJson(pack.file,true),true));
        return p;
    }
    void show(Frame& dst,int id,bool remember){
        Frame f=reader(active).render(program,id,dst);
        if(remember){
            if(undo.size()>=256)undo.pop_front();
            vector<Message>().swap(dst.messages);
            undo.push_back({pos,std::move(dst),messages.size()});
        }
        if(f.kind=="chat"){
            if(!f.messages.empty()&&messages.size()<8192)messages.push_back(std::move(f.messages.back()));
            f.messages.assign(messages.begin()+std::max(0,int(messages.size())-160),messages.end());
        }
        pos=id;dst=std::move(f);
    }
};

void Data::scan(){
    books.clear();error.clear();lobbyMusic.clear();clickSound.clear();frame=Frame{};
    impl=std::make_shared<Impl>();
    try{impl->scan(*this);}catch(const std::exception&){error="目录读取失败，请检查文件夹";}
}
bool Data::start(int b,int ep,bool linked){
    error.clear();
    if(!impl||size_t(b)>=books.size()||size_t(ep)>=books[b].episodes.size())return false;
    try{
        impl->program=impl->load(books[b],b,ep,true,linked);
        impl->active=impl->entries[b].pack;impl->undo.clear();impl->messages.clear();
        frame=Frame{};impl->show(frame,impl->program.start,false);return true;
    }catch(const std::exception& e){
        frame=Frame{};impl->pos=-1;error="无法读取本话";
        if(auto msg=dynamic_cast<const std::runtime_error*>(&e))error+=" · "+string(msg->what());
        return false;
    }
}
bool Data::next(int choice){
    if(!impl||impl->pos<0)return false;
    try{
        auto& s=impl->program.steps.at(impl->pos);
        if((s.links.empty()&&choice!=-1)||(!s.links.empty()&&size_t(choice)>=s.links.size()))return false;
        impl->show(frame,choice<0?s.next:s.links[choice],true);return true;
    }catch(const std::exception&){error="剧情节点读取失败";return false;}
}
bool Data::back(){
    if(!impl||impl->undo.empty())return false;
    do{
        auto& h=impl->undo.back();
        frame=std::move(h.frame);impl->pos=h.id;impl->messages.resize(h.log);impl->undo.pop_back();
    }while(frame.kind=="fx"&&frame.waitMs>=0&&!impl->undo.empty());
    if(frame.kind=="chat")frame.messages.assign(impl->messages.begin()+std::max(0,int(impl->messages.size())-160),impl->messages.end());
    return true;
}
string Data::resource(const string& key)const{return impl?impl->assets.find(key):"";}
const Emote* Data::emote(const string& key)const{
    if(!impl)return nullptr;
    auto r=impl->reader(impl->active);
    if(r.local){
        auto i=r.local->emotes.find(key);
        if(i!=r.local->emotes.end())return &i->second;
    }
    auto i=r.base.emotes.find(key);
    return i==r.base.emotes.end()?nullptr:&i->second;
}
Strings Data::preload()const{
    Strings paths;
    if(!impl||impl->pos<0)return paths;
    try{
        auto& p=impl->program;
        auto& s=p.steps.at(impl->pos);
        int id=s.next;
        auto append=[&](const string& path){
            if(!path.empty()&&std::find(paths.begin(),paths.end(),path)==paths.end()&&paths.size()<6)paths.push_back(path);
        };
        auto read=impl->reader(impl->active);
        auto preview=[&](int i){
            if(i<0)return;
            if(p.steps.at(i).type==Step::Reply)i=p.steps[i].next;
            if(i<0)return;
            auto f=read.render(p,i,frame);
            if(f.bg!=frame.bg)append(f.bg);
            if(f.popup!=frame.popup)append(f.popup);
            for(auto& a:f.actors){append(a.image);append(a.patch);append(a.emoteImage);}
            append(f.overlay);
            for(auto& m:f.messages)append(m.image);
        };
        if(!s.links.empty()){for(size_t i=0;i<s.links.size()&&i<3;++i)preview(s.links[i]);}
        else for(int n=0;n<3&&id>=0&&paths.size()<4;++n){preview(id);id=p.steps.at(id).next;}
    }catch(const std::exception&){}
    return paths;
}


// Legacy cast identity hints, aligned with the existing player.
static constexpr char hints[]=R"CAST(阿露 10000 aru aru_newyear ch0240
艾米 10001 ch0219 eimi
晴奈 10002 ch0191 ch0193 haruna
日富美 10003 ch0058 hihumi np0005 np0006
日奈 10004 ch0063 ch0230 hina np0009 np0017
星野 10005 ch0241 ch0258 ch0258_01 ch0258_02 hoshino hoshino_swimsuit np0045 np0063 np0167 np0173 np0204
伊织 10006 ch0064 iori
真纪 10007 ch0235 maki np0050
妮禄 10008 ch0101 ch0280 neru np0088 np0089
泉 10009 ch0197 izumi np0051
白子 10010 ch0188 np0046 np0064 np0124 np0172 shiroko
瞬 10011 ch0066 shun
堇 10012 sumire
鹤城 10013 ch0060 np0058 tsurugi
泉奈 10014 ch0179 izuna np0052
爱丽丝 10015 aris ch0200
绿 10016 ch0202 midori
切里诺 10017 ch0164 cherino
柚子 10018 ch0203 np0126 yuzu
梓 10019 azusa np0002 np0020
小春 10020 ch0205 koharu np0007 np0008
花凛 10027 ch0100 ch0282 karin np0082
明日奈 10028 asuna ch0098 ch0281 np0081
夏 10029 ch0155 np0057
千夏 10030 ch0163 chinatsu
睦月 10032 mutsuki mutsuki_newyear
若藻 10033 ch0175 np0014 wakamo
弥守 10034 ch0183 mimori
忧 10035 ch0169 ch0204
日向 10036 ch0210 hinata
玛丽娜 10037 ch0270 marina
宫子 10038 ch0215 miyako np0070
美游 10039 ch0145 ch0218
月咏 10040 ch0114 np0056
美咲 10041 misaki
亚津子 10042 atsuko ch0267 np0021 np0077
野宫 10044 ch0092 nonomi np0044 np0067 np0171 np0195
千世 10047 ch0178 chise np0055
纱织 10048 ch0266 np0012 np0103 saori
和纱 10049 ch0250 kazusa
心奈 10050 ch0137
歌原 10051 ch0182 utaha
诺亚 10052 ch0095 ch0285 np0043
优香 10053 ch0184 ch0284 np0109 yuuka
玛丽 10054 ch0186 ch0273 mari
时雨 10055 ch0123 shigure
芹娜 10056 ch0194 np0075 serina
美弥 10058 ch0152 ch0275
未花 10059 ch0069 ch0294 np0010 np0041 np0100 np0102
惠 10060 ch0088
樱子 10061 ch0274 np0090 sakurako
时 10062 ch0187 ch0211 np0078 np0079 np0080 np0123
小雪 10063 ch0198
佳代子 10064 ch0086 ch0239 kayoko np0118
果穗 10065 ch0107
玲纱 10068 ch0167
留美 10069 ch0135
南 10070 ch0138
咲 10072 ch0144 ch0217 np0072
花子 10074 ch0209 hanako np0001 np0003 np0004 np0110 np0151
梅露 10075 ch0124 ch0125
小鸟 10076 ch0185 kotori np0069
一花 10077 ch0071
霞 10078 ch0089
御坂美琴 10079 ch9998 np0168
食蜂操祈 10080 ch9997 np0169
紫 10081 ch0161 np0147 np0148
莲华 10082 ch0224
桔梗 10083 ch0225
小玉 10084 ch0232 kotama
晴 10085 ch0233 hare
亚子 10087 ako ch0231 np0059 np0111
海夏 10090 ch0110
好美 10092 ch0220 yoshimi
绮良 10093 kirara
桃井 10094 ch0201 momoi
叶渚 10096 ch0170 ch0260
萌绘 10097 ch0216 moe np0071 np0073
白子＊恐怖 10100 ch0199 ch0263 np0125
日和 10102 ch0269 hiyori
丽情 10104 reizyo
千明 10107 ch0238
圣娅 10110 ch0070
濑名 10113 ch0081 ch0082
朱莉 10114 ch0286 juri
茜 13000 akane ch0099
明里 13002 akari ch0196 np0068
莲见 13003 ch0190 hasumi
纯子 13007 ch0192 np0049 zunko
芹香 13008 ch0189 np0047 np0065 np0175 serika serika_newyear
椿 13009 ch0255 tusbaki
桐乃 13012 ch0262 kirino
红叶 13013 momiji
遥香 16000 ch0087 haruka
铃美 16003 suzumi
菲娜 16004 pina
智惠 16007 ch0271 tomoe
吹雪 16008 ch0141 ch0261
满 16009 ch0113
响 16010 ch0181 hibiki
伊吹 16014 ch0077
爱莉 16015 airi ch0251
纱绫 20002 saya saya_casual
真白 20003 ch0061 mashiro np0062
初音未来 20007 ch9999
和香 20010 ch0165 nodoka
千寻 20013 ch0160
枫 20015 kaede np0054
伊吕波 20016 ch0156
日鞠 20020 ch0159 np0112 np0161
花江 20021 ch0195 hanae
枫香 20022 ch0177 fuuka
渚 20024 nagisa
实梨 20026 ch0214
真琴 20033 ch0079
妃咲 20039 ch0139
皋月 20040 ch0080
莉音 20041 ch0158
绫音 23005 ayane ch0176 np0048 np0108 np0174
静子 23006 ch0180 np0053 shizuko
志美子 26004 shimiko
佐天泪子 26011 ch9996 np0170
名草 0 ch0222 np0162
橘光 0 ch0242
橘望 0 ch0243
尼娅 0 ch0109
凛 - rin np0097
桃可 - momoka np0098
步 - np0013 np0099
葵 - np0032
花耶 - np0015
联邦学生会长 - np0040
灰音 - np0033
空 - sora
诗音 - shinon
麻衣 - mai
绘里香 - erika
梦 - ch0157 np0166
雪乃 - ch0171
仁子 - ch0172
胡桃 - ch0173 np0140
御伽 - ch0174 np0141
良舞 - ch0166
八云 - ch0228
贵音 - ch0229
虞美人 - ch0226
周防 - ch0244
木乃香 - ch0264
葛叶 - np0038
慈爱的怪盗 - ch0212
菖蒲 -
音羽 -
蓟 -
昴 -
迈亚 -
棕榈 - ch0227
新 - ch0236
䌷 -
白兔 - ch0162
诫 - ch0213
妮可 - np0139
阿洛娜 . arona
普拉娜 . np0035
黑服 . blacksuit np0113
巨匠 . maestro np0114
笛卡尔 . np0031 np0142
戈尔孔达 . np0011
贝缇丽彩 . np0029
弗朗西斯 . np0115)CAST";

Strings Data::cast(int book,int ep,bool npc)const{
    Strings list;
    for(auto& p:people(book,ep))if(npc||p.group!="npc")list.push_back(p.name);
    return list;
}
vector<CastItem> Data::people(int book,int ep,int count)const{
    vector<CastItem> names;
    if(!impl||size_t(book)>=books.size()||ep<-1||(ep>=0&&size_t(ep)>=books[book].episodes.size()))return names;
    struct Person {string name,icon,type;};
    static const auto roster=[]{
        std::unordered_map<string,Person> students;
        std::istringstream all(hints);string line;
        while(std::getline(all,line)){
            std::istringstream in(line);string name,icon,key;in>>name>>icon;
            if(name.empty())continue;
            Person p{name,icon,icon=="."?"npc":icon=="-"?"satellite":"student"};
            students[name]=p;while(in>>key)students[lower(key)]=p;
        }
        const Dict aliases={{"尼禄","妮禄"},{"妮露","妮禄"},{"爱露","阿露"},{"春香","遥香"},{"芹奈","芹娜"},{"三森","弥守"},{"瑠美","留美"},{"实里","实梨"},{"花绘","花江"},{"康娜","叶渚"},{"弥奈","南"},{"千秋","千明"},{"朱音","茜"},{"白子恐怖","白子＊恐怖"},{"小瞬","瞬"},{"蒙面白子","白子"},{"蒙面野宫","野宫"},{"蒙面绫音","绫音"},{"蒙面星野","星野"},{"蒙面芹香","芹香"},{"风香","枫香"},{"美祢","美弥"},{"咏叶","歌原"},{"沙耶","纱绫"},{"琴里","小鸟"},{"玛利娜","玛丽娜"},{"桃香","桃可"},{"御坂","御坂美琴"},{"食蜂","食蜂操祈"},{"佐天","佐天泪子"},{"琳","凛"},{"sena","濑名"},{"ibuki","伊吹"},{"tsubaki","椿"},{"hifumi","日富美"}};
        for(auto& kv:aliases)if(students.count(kv.second))students[kv.first]=students.at(kv.second);
        return students;
    }();
    std::unordered_map<string,Person> contacts;
    for(auto& contact:books)if(contact.category==1){
        auto name=contact.shortName.substr(0,contact.shortName.find("（"));
        auto it=roster.find(name);
        Person p=it==roster.end()?Person{name,contact.key,"student"}:it->second;
        contacts[name]=contacts[contact.shortName]=contacts[contact.title]=p;
    }
    auto& b=books[book];auto& entry=impl->entries[book];
    auto reader=impl->reader(entry.pack);
    std::unordered_map<string,size_t> result;
    Set seen;
    static const Set ignore={"","?","???","？？？","…","老师","老師","先生","선생님","我","旁白","系统","sensei","teacher","narrator","全员","众人","沙勒","未知","未命名","无","无所属","通信","通讯","广播","广告","声音","尖锐的声音","监视器","通知广播","全体","所有人"};
    auto add=[&](string key,string spoken,string type){
        key=lower(key);
        auto alias=reader.alias(key,&AssetSet::aliases,key);
        alias=alias.substr(0,alias.find('@'));
        if(alias=="np0095")return;
        if(type.empty())type=reader.alias(alias,&AssetSet::types);
        auto name=reader.alias(key,&AssetSet::names,spoken);
        if(name.empty())name=reader.alias(alias,&AssetSet::labels,key);
        if(ignore.count(lower(name))||name.size()>400)return;
        auto base=alias.substr(0,alias.find('_'));
        const Person* known=nullptr;
        for(const auto& k:{name,alias,base,name.substr(0,name.find("（"))}){
            auto c=contacts.find(k);if(c!=contacts.end()){known=&c->second;break;}
            auto it=roster.find(k);if(it!=roster.end()){known=&it->second;break;}
        }
        if(!known&&spoken.empty()&&type.empty()&&entry.volume&&(name==key||name==alias))return;
        string pic;
        if(known&&(type.empty()||name==known->name||name==alias)){
            name=known->name;
            if(known->type=="student")pic=resource("momo/"+known->icon);
        }
        if(!seen.insert(name).second)return;
        if(type.empty())type=known?known->type:entry.volume?"npc":"other";
        auto pos=result.emplace(name,names.size());
        if(pos.second)names.push_back({name,type,pic,1});
        else ++names[pos.first->second].count;
    };
    int end=ep<0?int(b.episodes.size()):ep+std::clamp(count,1,int(b.episodes.size()));
    for(int e=std::max(0,ep);e<end&&e<int(b.episodes.size());++e){
        seen.clear();
        try{
            auto program=impl->load(b,book,e,false);
            vector<int> pending={program.start};vector<bool> visited(program.steps.size());
            while(!pending.empty()){
                int i=pending.back();pending.pop_back();
                if(i<0||size_t(i)>=visited.size()||visited[i])continue;
                visited[i]=true;
                auto& step=program.steps[i];auto& row=step.raw;
                if(step.type==Step::Story){
                    auto& fx=at(row,7);auto& slots=get(fx,"slots");
                    string key=item(row,4);
                    if(key.empty())for(auto& a:slots)if(at(a,0)==get(fx,"who")){key=item(a,1);break;}
                    if(!item(row,2).empty())add(key,item(row,2),"");
                    for(auto& a:slots)add(item(a,1),"","");
                }else if(step.type==Step::Graph){
                    add(field(row,"speaker"),field(row,"speaker"),"");
                    for(auto& a:get(row,"actors"))add(field(a,"key"),"",field(a,"castType"));
                }
                if(step.links.empty())pending.push_back(step.next);
                else pending.insert(pending.end(),step.links.rbegin(),step.links.rend());
            }
        }catch(const std::exception&){}
    }
    std::stable_sort(names.begin(),names.end(),[](const CastItem& a,const CastItem& b){return a.count>b.count;});
    return names;
}
} // namespace sl


// AA export uses the same parser and graph as playback. Only reachable scripted
// nodes survive. Byte ranges in the SLS2 directory start after the JSON header.
namespace sl {
namespace {
void checkScriptValue(const J& value){
    if(value.is_string()){
        auto& s=value.get_ref<const string&>();
        auto at=s.find_first_not_of(" \t\r\n\v\f");
        if(at!=string::npos){
            auto pre=lower(s.substr(at,8));
            require(pre.rfind("data:",0)!=0&&pre.rfind("http://",0)!=0&&pre.rfind("https://",0)!=0);
        }
    }else if(value.is_object()){
        static const Set forbidden={"files","image","base64","bytes","audioData","dataUrl","assets"};
        for(auto i=value.begin();i!=value.end();++i){
            require(!forbidden.count(i.key()));checkScriptValue(*i);
        }
    }else if(value.is_array())for(auto& v:value)checkScriptValue(v);
}
void compactGraph(J& graph){
    auto& nodes=graph.at(1);
    auto first=graph.at(0).get<int>();
    vector<int> todo={first},mapping(nodes.size(),-1);
    while(!todo.empty()){
        int id=todo.back();todo.pop_back();
        require(id>=0&&size_t(id)<nodes.size());
        if(mapping[id]>=0)continue;
        mapping[id]=0;
        auto& node=nodes.at(id);
        int next=node.at(1).get<int>();
        if(next>=0)todo.push_back(next);
        int defaults=0;
        for(auto& option:node.at(2)){
            require(!trim(item(option,0)).empty());
            todo.push_back(option.at(1).get<int>());
            defaults+=truth(option.at(2));
        }
        require(defaults<=1);
        for(auto& line:node.at(0)){
            // No opaque AA objects are copied to an export, even for optional fields.
            for(auto it=line.begin();it!=line.end();){
                if(it->is_null()){it=line.erase(it);continue;}
                require(it.key()=="actors"||it.key()=="cues"||it->is_primitive());++it;
            }
            require(utf16(field(line,"text"))<=65536);
            if(line.contains("actors"))for(auto& actor:line.at("actors")){
                require(!trim(field(actor,"key")).empty());
                for(const auto& field:actor)require(field.is_primitive());
                int slot=integer(get(actor,"slot"),3);
                if(slot<1||slot>5)actor["slot"]=3;
            }
        }
    }
    J kept=J::array();
    for(size_t i=0;i<nodes.size();++i)if(mapping[i]>=0){
        mapping[i]=int(kept.size());kept.push_back(std::move(nodes[i]));
    }
    for(auto& node:kept){
        int next=node[1].get<int>();if(next>=0)node[1]=mapping.at(next);
        for(auto& choice:node[2])choice[1]=mapping.at(choice[1].get<int>());
    }
    graph[0]=mapping.at(first);nodes=std::move(kept);
}
Bytes gzipBlock(const string& contents){
    require(!contents.empty()&&contents.size()<=limit);
    z_stream z{};
    require(deflateInit2(&z,Z_DEFAULT_COMPRESSION,Z_DEFLATED,31,8,Z_DEFAULT_STRATEGY)==Z_OK);
    struct Finalize{z_stream* stream;~Finalize(){deflateEnd(stream);}} guard{&z};
    Bytes data(deflateBound(&z,uLong(contents.size())));
    z.next_in=reinterpret_cast<Bytef*>(const_cast<char*>(contents.data()));
    z.avail_in=uInt(contents.size());z.next_out=data.data();z.avail_out=uInt(data.size());
    require(deflate(&z,Z_FINISH)==Z_STREAM_END&&z.total_in==contents.size()&&z.total_out<=limit+65536);
    data.resize(z.total_out);return data;
}
} // namespace

Bytes Data::compile(int book)const{
    if(!impl||size_t(book)>=books.size())return {};
    try{
        const auto& b=books.at(book);
        const auto& src=impl->packs.at(impl->entries.at(book).pack);
        if(src.version!=0||b.category!=3||b.episodes.size()!=1||trim(b.title).empty())return {};
        auto graph=convertGraph(readJson(src.file,true),true);
        compactGraph(graph);checkScriptValue(graph);
        auto contents=graph.dump();
        // Resolve the same branches and reject unconditional cycles before export.
        {Program validator;validator.graph(std::move(graph));}
        auto gz=gzipBlock(contents);
        J head={{"version",2},{"kind","fan"},{"title",b.title},{"reader",src.reader},{"project",src.project}};
        head["episodes"]=J::array({J{{"title",b.episodes.front().title},{"key","episode/0"}}});
        head["blocks"]["episode/0"]=J::array({0,gz.size(),contents.size()});
        checkScriptValue(head);
        auto json=head.dump();require(json.size()<=limit);
        Bytes result;result.reserve(8+json.size()+gz.size());
        result.insert(result.end(),{'S','L','S','2'});
        for(int shift=0;shift<32;shift+=8)result.push_back(static_cast<unsigned char>(json.size()>>shift));
        result.insert(result.end(),json.begin(),json.end());result.insert(result.end(),gz.begin(),gz.end());
        return result;
    }catch(const std::exception&){return {};}
}
} // namespace sl
