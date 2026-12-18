#include "fx.h"
#include "draw.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>
namespace sl {
namespace {
constexpr float tau=6.28318530718f;
float unit(float n){return std::clamp(n,0.f,1.f);}
float ease(float x){x=unit(x);return x*x*(3-2*x);}
float fract(float x){return x-std::floor(x);}
float oscillate(float t){return .5f-.5f*std::cos(t*tau);}
bool has(std::string_view text,std::string_view pattern){
    auto cmp=[](char a,char b){return (a>='A'&&a<='Z'?a+32:a)==b;};
    return std::search(text.begin(),text.end(),pattern.begin(),pattern.end(),cmp)!=text.end();
}
void sprite(Image t,const Emote::Part& part,float x,float y,float scale,float tick,float opacity){
    auto& keys=part.keys;
    if(keys.empty()||tick<keys.front().tick)return;
    auto b=std::upper_bound(keys.begin(),keys.end(),tick,[](float n,const Emote::Key& k){return n<k.tick;});
    const auto& from=*(b-1);const auto& to=b==keys.end()?from:*b;
    float p=unit((tick-from.tick)/std::max(.001f,to.tick-from.tick));
    auto lerp=[&](float v,float w){return v+p*(w-v);};
    float alpha=lerp(from.alpha,to.alpha)*opacity;if(alpha<=.003f)return;
    x+=scale*lerp(from.x,to.x);y+=scale*lerp(from.y,to.y);
    float a=lerp(from.degrees,to.degrees)*tau/360,cs=std::cos(a),sn=std::sin(a);
    float w=.5f*scale*part.width*lerp(from.sx,to.sx),h=.5f*scale*part.height*lerp(from.sy,to.sy);
    float l=part.u/t.w,r=(part.u+part.w)/t.w,top=part.v/t.h,bot=(part.v+part.h)/t.h;
    auto corner=[&](float dx,float dy,float u,float v){
        return Vertex{x+cs*dx-sn*dy,y+sn*dx+cs*dy,u,v,255,255,255,static_cast<unsigned char>(alpha*255)};
    };
    Vertex v[]={corner(-w,-h,l,top),corner(w,-h,r,top),corner(w,h,r,bot),corner(-w,h,l,bot)};
    static const unsigned short indices[]={0,1,2,2,3,0};
    mesh(t.id,0,false,v,4,indices,6);
}
void fallback(const std::string& mark,float x,float y,float age,float size,float opacity){
    if(age>=1.1f)return;
    static const char* const symbols[][2]={
        {"Angry","#"},{"Chat","…"},{"Dot","…"},{"Exclaim","!"},{"Heart","♥"},{"Music","♪"},{"Question","?"},
        {"Respond","!!"},{"Shy","///"},{"Surprise","?!"},{"Sweat","〃"},{"Twinkle","✧"},{"Upset","…"},
        {"Think","?"},{"Bulb","☆"},{"Sad","|||"},{"Sigh","~"},{"Steam","♨"},{"Tear","〃"},{"Zzz","Zzz"}
    };
    for(auto& pair:symbols)if(mark==pair[0]){
        float p=unit(age/.3f)-1;
        size*=.8f*(1+p*p*(2.7f*p+1.7f));
        float a=unit((1.1f-age)/.22f)*opacity;
        if(size>0){
            label(pair[1],x+1,y-.5f*size+2,size,fade(0x162445cc,a),1,0,true);
            label(pair[1],x,y-.5f*size,size,fade(mark=="Heart"?0xff8caeff:yellow,a),1,0,true);
        }
        return;
    }
}
void burst(float x,float y,float r,Color col){
    for(int i=0;i<4;++i){
        float c=i%2==0?(i==0?1.f:-1.f):0.f,s=i%2?(i==1?1.f:-1.f):0.f;
        tri(x+r*.17f*s,y-r*.17f*c,x-r*.17f*s,y+r*.17f*c,x+r*c,y+r*s,col);
    }
}
void hit(const Actor& a,float age){
    if(a.hit<1||age<0||age>=a.hit*.31f)return;
    float t=fract(age/.31f),x=W*a.x,y=H*(1-a.height*.62f-a.lift);
    float r=H*.105f*(.14f+1.1f*t);
    float alpha=unit(t*8)*unit((1-t)*1.3f);
    for(int i=0;i<9;++i){
        float angle=i*tau/9,c=std::cos(angle),s=std::sin(angle),len=i%2?r*.85f:r*1.16f;
        tri(x+r*.2f*s,y-r*.2f*c,x-r*.2f*s,y+r*.2f*c,x+len*c,y+len*s,fade(0xffcf55ff,alpha));
    }
    burst(x,y,r*.83f,fade(white,alpha));
    disc(x,y,r*.44f,fade(0xfff7daff,alpha),r*.035f);
}
void fingerprint(float time){
    float x=W*.5f,y=H*.5f,r=std::min(W*.13f,H*.16f),a=.44f+.56f*oscillate(time/3.2f);
    rect(0,0,W,H,0x0c3457a8);
    // Span pairs are baked once. Draw through the same untextured batch as other UI geometry.
    struct Point{float x,y;};
    static const auto ridges=[]{
        std::vector<Point> pts;
        for(int n=1;n<=12;++n){
            float size=n/12.f;
            auto pos=[size](float angle){
                float u=size*std::cos(angle),v=size*1.23f*std::sin(angle);
                u*=1-.11f*v;v+=.08f*std::sin(2*u);
                return Point{u*.97f-v*.24f,u*.24f+v*.97f};
            };
            int count=18+3*n;
            for(int i=0;i<count;++i){
                if(((i+3*n)%count==0&&n>3)||(i>count*.14f&&i<count*.27f&&n%3==0))continue;
                pts.push_back(pos(i*tau/count));pts.push_back(pos((i+1)*tau/count));
            }
        }
        return pts;
    }();
    for(size_t i=0;i<ridges.size();i+=2){
        auto u=ridges[i],v=ridges[i+1];
        line(x+u.x*r,y+u.y*r,x+v.x*r,y+v.y*r,r*.019f,fade(0x80edffff,a));
    }
    float top=y+H*.36f*(oscillate(time/3.6f)-.5f);
    gradient(x-r*1.43f,top-11,r*2.86f,11,0x7effff00,0x7effff66);
    gradient(x-r*1.43f,top+1,r*2.86f,11,0x7effff66,0x7effff00);
    rect(x-r*1.43f,top,r*2.86f,2,0xdbffffff);
}
void popup(const std::string& path,float age){
    auto t=image(path);if(!t.id)return;
    float u=unit(age/.3f)-1;
    float scale=std::min({.84f*W/t.w,.66f*H/t.h,1.f})*(1+.13f*u*u*(2.7f*u+1.7f));
    float w=t.w*scale,h=t.h*scale,x=(W-w)*.5f,y=H*.425f-h*.5f;
    auto opacity=ease(age/.16f);
    rect(0,0,W,H,fade(0x0e223738,opacity));
    rect(x,y+6,w,h,fade(0x00000036,opacity));paint(t,x,y,w,h,fade(white,opacity));
}
void subtitles(const Overlay& c,float age){
    auto sz=std::clamp(c.size*W/2960.f,12.f,H*.12f);
    auto lines=wrap(c.text,sz,W*.96f);
    float x=W*(.5f+c.x/2960.f),y=H*.5f-c.y*W/2960.f;
    float a=c.instant||c.serial?1.f:ease(age/.45f);
    int count=c.serial&&!c.instant?int(unit(age/12.f)*375):100000;
    if(age>=12)count=100000;
    y-=.5f*sz+(lines.empty()?0:(lines.size()-1)*.675f*sz);
    for(const auto& row:lines){
        if(count<=0||y>H)break;
        if(y+sz>=0){
            auto width=length(row,sz);
            float left=c.align==1?x-width*.5f:c.align==2?x-width:x;
            auto text=count>=100000?row:slice(row,count);
            label(text,left+1,y+2,sz,fade(0x08152ddb,a));
            label(text,left,y,sz,fade(white,a));
        }
        if(count<100000)count-=chars(row);
        y+=sz*1.35f;
    }
}
void particles(const std::string& name,float t){
    bool rain=has(name,"rain"),snow=has(name,"snow"),cherry=has(name,"cherry"),dust=has(name,"dust");
    bool love=has(name,"love"),flash=has(name,"fireworks"),spark=has(name,"shining"),ash=has(name,"ash");
    if(!rain&&!snow&&!cherry&&!dust&&!love&&!flash&&!spark&&!ash)return;
    bool up=dust||love||ash||flash;
    int n=rain?48:has(name,"storm")?43:25;
    Color color=cherry||love?0xffbcd3ff:has(name,"ash_red")?0xffa050ff:has(name,"black")?0x333333ff:white;
    for(int i=0;i<n;++i){
        float p=fract((t+std::fmod(1.73f*i,5.f))/(rain?.6f+i%4/14.f:4.f+i%5));
        float k=up?1-p:p,s=std::sin(t*1.6f+i*4.13f);
        float x=W*(fract(i*.378617f)*1.1f+.04f-.14f*k+(rain?0:.027f*s));
        float y=H*(1.23f*k-.1f);
        if(x<0||x>W||y<-.06f*H||y>H)continue;
        float l=H*.011f*(1+i%3*.28f);
        Color c=fade(color,(.63f+.27f*s)*unit(p*10)*unit((1-p)*8));
        if(rain)line(x,y,x-H*.011f,y+H*.06f,1.1f,0xbfe9ffb3);
        else if(flash||spark)burst(x,y,l,c);
        else if(cherry){
            float dx=l*.55f*std::cos(i+t),dy=l*.55f*std::sin(i+t);
            tri(x-dx,y-dy,x+dx,y+dy,x-dy*.58f,y+dx*.58f,c);
            tri(x-dx,y-dy,x+dx,y+dy,x+dy*.58f,y-dx*.58f,c);
        }else if(love){
            label("♥",x,y,l*1.8f,c,1);
        }else rect(x,y,l*.29f,l*.29f,c,l*.06f);
    }
}
void weather(const Frame& f,float age,float t){
    auto& n=f.effect;
    if(!f.overlay.empty()){cover(f.overlay,0,0,W,H);return;}
    if(n.empty())return;
    if(has(n,"filter_red"))rect(0,0,W,H,0xf0000044);
    else if(has(n,"filter_gray"))rect(0,0,W,H,0x65718466);
    else if(has(n,"focusline")){
        float a=.4f+.55f*oscillate(t/.52f);
        for(int i=0;i<90;++i){
            float phi=i*tau/90,dx=std::cos(phi)*W*.72f,dy=std::sin(phi)*H*.72f;
            float x=W*.5f,y=H*.5f,ratio=.31f+fract(i*.618f)*.17f;
            tri(x+dx+dy*.002f,y+dy-dx*.002f,x+dx-dy*.002f,y+dy+dx*.002f,
                x+dx*ratio,y+dy*ratio,fade(0xffffffa0,a));
        }
    }else if(has(n,"flash")||has(n,"teleport")||has(n,"underfire")||has(n,"scatterfire")){
        auto p=unit(age/.55f);
        if(p<1){
            auto opacity=std::max(unit(1-p*4),unit(1-std::abs(p-.55f)/(p<.55f?.3f:.45f)));
            rect(0,0,W,H,fade(0xffffff99,opacity));
        }
    }else if(has(n,"noise")){
        float pitch=std::max(4.f,H/190);
        for(float y=std::fmod(t*80,pitch)-pitch;y<H;y+=pitch)rect(0,y,W,pitch*.5f,0xdfe6f438);
    }else if(has(n,"mist")||has(n,"sandstorm")){
        gradient(0,0,W,H,0xe5e2de00,fade(has(n,"sandstorm")?0xe2c591bb:0xdcd4bfcc,.68f+.31f*oscillate(t/6.f)));
    }else if(n=="BG_Fire"||n=="bg_fire"){
        float a=.44f+.5f*oscillate(t/.83f);
        gradient(0,H*.32f,W,H*.68f,0xf9491900,fade(0xf94919cb,a));
        gradient(0,H*.75f,W,H*.25f,0xfff68400,fade(0xfff684c4,a));
    }else particles(n,t);
}
} // namespace

// Match web/emotion-layout.js. The library recentred each foreground clip at
// frame 38. Restore the clip's local centre and the AA Emoticon-to-Char_Pos
// offset (-224,-1268) before applying the current portrait transform.
struct EmotePlacement {float x,y,size;};
static EmotePlacement placeEmotion(const EmotionAnchor& p,const std::vector<EmotionAnchor>& anchors){
    static constexpr struct {const char* name;int x,y;} centres[]={
        {"Angry",74,-13},{"Bulb",0,-5},{"Chat",-16,209},{"Dot",-106,32},{"Exclaim",26,-36},
        {"Heart",-106,34},{"Music",44,-59},{"Question",26,-33},{"Respond",-2,-25},{"Sad",42,62},
        {"Shy",-106,29},{"Sigh",-40,302},{"Steam",-141,-14},{"Surprise",-9,2},{"Sweat",115,-14},
        {"Tear",-25,21},{"Think",-104,25},{"Twinkle",-4,-20},{"Upset",-104,32},{"Zzz",59,-16}
    };
    const auto& actor=*p.actor;
    int dx=0,dy=0;
    for(const auto& c:centres)if(actor.emote==c.name){dx=c.x;dy=c.y;break;}
    float scale=std::min(p.height/(1.11f*std::clamp(actor.heightPx,1165.f,1545.f)),W*.00072f);
    float size=200*scale,x=p.left+actor.headX*p.width,head=p.top+actor.headY*p.height;
    float room=x-size*.75f,right=W-x-size*.75f;
    for(const auto& q:anchors){
        float gap=x-(q.left+q.actor->headX*q.width);
        if(gap>0)room=std::min({room,gap*.43f,gap-size*.87f});
        else if(gap<0)right=std::min(right,-gap*.43f);
    }
    float reach=(224-dx)*scale,shift=std::clamp(std::max(room,-right),-reach,reach);
    float lift=size?unit((reach-shift)/(.55f*size)):0,y=p.top+actor.emoteY*p.height+dy*scale;
    x=std::min(x-shift,std::max(W-.75f*size,x-size));
    y=std::max(size,y-lift*std::max(0.f,y-head+1.55f*size));
    if(p.angle){
        float a=p.angle*tau/360,c=std::cos(a),s=std::sin(a);
        float cx=p.left+p.width*.5f,cy=p.top+p.height*.5f,u=x-cx,v=y-cy;
        x=cx+c*u-s*v;y=cy+s*u+c*v;
    }
    return {x,y,size};
}

void emotions(const Data& db,const std::vector<EmotionAnchor>& anchors){
    for(const auto& p:anchors){
        const auto& actor=*p.actor;
        if(actor.emote.empty()||p.age<0||p.alpha<=0)continue;
        const auto* anim=db.emote(actor.emote);
        float tick=p.age*60.f;
        if(anim?tick>=anim->ticks:p.age>=1.1f)continue;
        auto [x,y,size]=placeEmotion(p,anchors);
        auto t=anim&&!actor.emoteImage.empty()?image(actor.emoteImage):Image{};
        if(!t.id){
            if(!anim||actor.emoteImage.empty()||p.age>.12f)fallback(actor.emote,x,y,p.age,size,p.alpha);
            continue;
        }
        for(const auto& part:anim->parts)sprite(t,part,x,y,size/200.f,tick,p.alpha);
    }
}

void screenFX(const Frame& f,float age,float time,bool particles){
    if(particles)weather(f,age,time);
    for(const auto& a:f.actors)if(a.hit)hit(a,age);
    if(!f.popup.empty())popup(f.popup,age);
    for(const auto& c:f.captions)subtitles(c,age);
    if(f.touch)fingerprint(time);
}

void moveBackground(const Frame& f,float age,float& zoom,float& dx,float& dy,float& skew){
    auto& n=f.effect;
    if(f.panSec>0){
        float amount=f.panFrom+(f.panTo-f.panFrom)*ease(age/f.panSec);
        zoom*=1.35f;if(f.panY)dy+=H*amount;else dx+=W*amount;
    }else if(has(n,"scroll")){
        auto end=n.rfind('_');
        if(end==std::string::npos||end==0)return;
        auto speed=std::clamp(std::strtof(n.c_str()+end+1,nullptr),.01f,5.f);
        auto phase=fract(age*speed*.1f);float p=.08f*(1-std::abs(phase*2-1));
        zoom*=1.2f;
        switch(n[end-1]){
        case 'l':case 'L':dx-=W*p;break;
        case 'r':case 'R':dx+=W*p;break;
        case 'b':case 'B':dy+=H*p;break;
        case 't':case 'T':dy-=H*p;break;
        }
    }else if(has(n,"wave")&&(!has(n,"short")||age<1.45f)){
        float d=std::cos(tau*age/1.45f);
        zoom*=1.05f+.01f*d;skew-=H*.0262f*d;dx+=H*.0131f*d;
    }
}
} // namespace sl


// Optional sampled portrait meshes. The background worker only reads and decodes
// data. Texture ownership stays on the GL thread, including context loss.
#include <nlohmann/json.hpp>
#include <webp/decode.h>
#include <array>
#include <chrono>
#include <future>
#include <unordered_map>
#include <unordered_set>

namespace sl {
namespace {
using JSON=nlohmann::json;
#include "rig-rotation.inc"
struct RigPart {
    std::vector<int16_t> uv,positions;
    std::vector<unsigned short> indices;
    unsigned alpha=255;
};
struct Rig {
    std::vector<RigPart> parts;
    std::unordered_map<std::string,std::vector<int>> faces;
    Bytes pixels;
    unsigned id=0;
    int w=0,h=0,count=0;
    float duration=1,seed=0,last=0;
    bool repaired=false;
};
Bytes unpack(const std::string& src){
    static const auto alphabet=[]{
        std::array<unsigned char,256> t{};t.fill(255);
        unsigned char n=0;
        for(char c:std::string_view("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"))
            t[(unsigned char)c]=n++;
        return t;
    }();
    Bytes out;out.reserve(src.size()*3/4);
    unsigned acc=0,bits=0;
    for(unsigned char c:src){
        if(c=='=')break;
        auto k=alphabet[c];
        if(k>63)return {};
        acc=(acc<<6)|k;bits+=6;
        if(bits>=8){bits-=8;out.push_back((unsigned char)(acc>>bits));}
    }
    return out;
}
std::vector<int16_t> coords(const JSON& data){
    auto raw=unpack(data.get_ref<const std::string&>());
    std::vector<int16_t> result;
    if(raw.size()%4)return result;
    result.reserve(raw.size()/2);
    for(size_t i=0;i<raw.size();i+=2)result.push_back(int16_t(raw[i]|(raw[i+1]<<8)));
    return result;
}
std::unique_ptr<Rig> decodeRig(const std::string& path,const std::string& name){
    try{
        auto n=sl::size(path);
        if(n<48||n>8*1024*1024)return {};
        auto bytes=sl::read(path,0,n);
        size_t count=0;
        auto src=JSON::parse(bytes.begin(),bytes.end(),[&](int depth,JSON::parse_event_t,JSON&){
            if(depth>16||++count>300000)throw std::runtime_error("rig");
            return true;
        });
        if(!src.is_array()||src.size()!=3||src.at(0)!=name)return {};
        const auto& data=src.at(1);
        if(!data.is_array()||data.size()!=4||!data.at(2).is_object()||!data.at(3).is_array())return {};
        auto out=std::make_unique<Rig>();
        out->duration=data.at(0).get<float>()*.001f;out->count=data.at(1).get<int>();
        if(!(out->duration>=.1f&&out->duration<=120.f)||out->count<1||out->count>256||data.at(3).size()>512)return {};
        size_t memory=0;
        for(const auto& part:data.at(3)){
            RigPart p;
            if(!part.is_array()||part.size()!=4||!part.at(1).is_array())return {};
            p.uv=coords(part.at(0));p.positions=coords(part.at(3));
            if(p.uv.size()<6||p.uv.size()>32768||
               (p.positions.size()!=p.uv.size()&&p.positions.size()!=p.uv.size()*out->count))return {};
            out->repaired|=compatibility::repair(name,part.at(0).get_ref<const std::string&>(),p.uv);
            p.alpha=std::clamp(part.at(2).get<int>(),0,255);
            for(const auto& i:part.at(1)){
                auto k=i.get<unsigned>();
                if(k>=p.uv.size()/2)return {};
                p.indices.push_back((unsigned short)k);
            }
            if(p.indices.size()%3!=0)return {};
            memory+=p.uv.size()+p.positions.size()+p.indices.size();
            if(memory>1024*1024)return {};
            out->parts.push_back(std::move(p));
        }
        const auto& choices=data.at(2);
        for(auto it=choices.begin();it!=choices.end();++it){
            auto& active=out->faces[it.key()];size_t geometry=0;
            if(!it->is_array()||it->size()>128)return {};
            for(auto& k:*it){
                unsigned i=k.get<unsigned>();if(i>=out->parts.size())return {};
                geometry+=out->parts[i].indices.size()+out->parts[i].uv.size();if(geometry>150000)return {};
                active.push_back(int(i));
            }
        }
        const auto& atlas=src.at(2).get_ref<const std::string&>();
        constexpr std::string_view prefix="data:image/webp;base64,";
        if(atlas.compare(0,prefix.size(),prefix.data()))return {};
        auto encoded=unpack(atlas.substr(prefix.size()));
        WebPDecoderConfig config{};
        if(!WebPInitDecoderConfig(&config)||
           WebPGetFeatures(encoded.data(),encoded.size(),&config.input)!=VP8_STATUS_OK)return {};
        auto w=config.input.width,h=config.input.height;
        if(w<=0||w>4096||h<=0||h>4096)return {};
        // Preserve atlas aspect and normalized UVs. Bound GPU cost to 4 MiB per actor.
        float scale=std::min(1.f,1024.f/std::max(w,h));
        out->w=std::max(1,int(w*scale));out->h=std::max(1,int(h*scale));
        config.options.use_scaling=scale<1;
        config.options.scaled_width=out->w;config.options.scaled_height=out->h;
        out->pixels.resize(out->w*out->h*4);
        config.output.colorspace=MODE_RGBA;config.output.is_external_memory=1;
        config.output.u.RGBA.rgba=out->pixels.data();
        config.output.u.RGBA.size=out->pixels.size();
        config.output.u.RGBA.stride=out->w*4;
        auto status=WebPDecode(encoded.data(),encoded.size(),&config);WebPFreeDecBuffer(&config.output);
        if(status!=VP8_STATUS_OK)return {};
        out->seed=float(std::hash<std::string>{}(name)%1009)/1009;
        return out;
    }catch(const std::exception&){return {};}
}
struct Rigs {
    std::unordered_map<std::string,std::unique_ptr<Rig>> cache;
    std::unordered_set<std::string> bad;
    std::future<std::unique_ptr<Rig>> task;
    std::string requested;
    std::vector<Vertex> vertices;
    void clear(){
        requested.clear();bad.clear();
        for(auto& pair:cache)releaseTexture(pair.second->id);
        cache.clear();
    }
    Rig* acquire(const Actor& a,float now){
        if(task.valid()&&task.wait_for(std::chrono::seconds(0))==std::future_status::ready){
            auto loaded=task.get();
            if(!requested.empty()){
                if(loaded){
                    loaded->id=rgbaTexture(loaded->w,loaded->h,loaded->pixels.data());
                    Bytes().swap(loaded->pixels);
                    loaded->last=now;
                }
                if(loaded&&loaded->id)cache[requested]=std::move(loaded);
                else bad.insert(requested);
            }
            requested.clear();
        }
        auto it=cache.find(a.rig);
        if(it!=cache.end()){it->second->last=now;return it->second.get();}
        if(task.valid()||bad.count(a.rig))return nullptr;
        if(cache.size()>=3){
            auto old=std::min_element(cache.begin(),cache.end(),[](auto& x,auto& y){return x.second->last<y.second->last;});
            // Do not thrash if a scene contains more than three simultaneous actors.
            if(now>=old->second->last&&now-old->second->last<.18f)return nullptr;
            releaseTexture(old->second->id);cache.erase(old);
        }
        requested=a.rig;
        try{task=std::async(std::launch::async,decodeRig,a.rig,a.key);}
        catch(const std::exception&){bad.insert(a.rig);requested.clear();}
        return nullptr;
    }
};
Rigs rigs;
} // namespace
void clearPortraits(){rigs.clear();}
bool portrait(const Actor& actor,float x,float y,float w,float h,unsigned tint,float time,bool freeze){
    if(freeze&&!compatibility::candidate(actor.key))return false;
    if(actor.rig.empty()||w<=0||h<=0)return false;
    auto* rig=rigs.acquire(actor,time);if(!rig||(freeze&&!rig->repaired))return false;
    bool blink=!freeze&&actor.face!="99"&&std::fmod(time+rig->seed*4.f,3.45f+1.51f*rig->seed)<.145f;
    auto it=rig->faces.find(blink?"blink":actor.face);
    if(it==rig->faces.end()&&blink)it=rig->faces.find(actor.face);
    if(it==rig->faces.end())it=rig->faces.find(actor.base);
    if(it==rig->faces.end()||it->second.empty())return false;
    float phase=freeze?0:fract(time/rig->duration+rig->seed)*rig->count;
    int prev=std::min(rig->count-1,int(phase)),next=(prev+1)%rig->count;
    float blend=phase-prev,dx=w/(8.f*actor.widthPx),dy=h/(8.f*actor.heightPx);
    for(auto index:it->second){
        auto& p=rig->parts[index];auto n=p.uv.size();
        bool fixed=p.positions.size()==n;
        const int16_t* a=p.positions.data()+(fixed?0:prev*n);
        const int16_t* b=p.positions.data()+(fixed?0:next*n);
        auto alpha=(unsigned char)((tint&255)*p.alpha/255);if(!alpha)continue;
        auto& v=rigs.vertices;v.resize(n/2);
        for(size_t i=0;i<n;i+=2){
            auto X=x+(a[i]+(b[i]-a[i])*blend)*dx;
            auto Y=y+(a[i+1]+(b[i+1]-a[i+1])*blend)*dy;
            v[i/2]={X,Y,p.uv[i]/16384.f,p.uv[i+1]/16384.f,
                (unsigned char)(tint>>24),(unsigned char)(tint>>16),(unsigned char)(tint>>8),alpha};
        }
        mesh(rig->id,0,false,v.data(),int(v.size()),p.indices.data(),int(p.indices.size()));
    }
    return true;
}
} // namespace sl
