// Legacy official volume adapter. Never applied to AA, standalone story graphs
// or MomoTalk. Keep in sync with web/story-rows.js.
namespace legacy {
string cleanText(string s){
    if(s.find('[')==string::npos)return s;
    string out;size_t from=0;
    for(size_t i=0;i<s.size();++i){
        if(s[i]!='[')continue;
        const auto tag=lower(s.substr(i,10));
        size_t n=0;
        if(tag=="[/tooltip]")n=10;
        else if(tag.rfind("[/i]",0)==0)n=4;
        else if(tag.rfind("[i]",0)==0)n=3;
        else if(tag.rfind("[ruby＝",0)==0)n=8;
        if(!n)continue;
        out.append(s,from,i-from);if(n==8)out+="[ruby=";
        from=i+n;i=from-1;
    }
    if(!from)return s;
    out.append(s,from);return out;
}
string label(string t){
    if(t.size()>4&&lower(t.substr(0,3))=="[ns"){
        auto end=t.find_first_not_of("0123456789",3);
        if(end!=string::npos&&end>3){
            end=t.find_first_not_of(" \t",end);
            if(end!=string::npos&&t[end]==']')return trim(t.substr(end+1));
        }
    }
    return t;
}
void select(J& r,J options){
    r[0]="q";r[1]=std::move(options);r[2]=r[4]=r[6]="";
}
void restoreSelections(J& rows,const string& episode){
    // Same verified [s]/[ns] runs as StoryRows. Preserve the original indices
    // while using the first row as the stage snapshot for a grouped choice.
    struct Run {int id;size_t start,n;uint32_t hash;};
    static constexpr Run runs[]={
    {73,55,1,2895240445u}, {558,65,2,2944632086u}, {562,41,2,1645158197u},
    {562,45,2,1470328015u}, {562,53,2,4162720577u}, {563,10,1,2459033409u},
    {573,3,1,2307112316u}, {573,5,1,2664606299u}, {573,17,1,2466247020u},
    {573,21,2,1249381779u}, {574,24,1,3151761744u}, {597,10,1,3057378u},
    {597,15,1,2732852902u}, {609,47,2,715612041u}, {642,50,2,214648355u},
    {653,32,2,2606296304u}, {653,36,1,1913846479u}, {653,39,1,1684741458u},
    {653,42,1,2721277531u}, {662,41,1,1406585244u}, {666,28,1,2249160555u},
    {723,44,1,345203487u}, {723,50,1,1723754504u}, {726,41,1,4166610704u},
    {726,48,1,2920862091u}, {726,50,1,1171394746u}, {726,52,1,2181284498u},
    {726,63,1,692363780u}, {726,65,1,687337967u}, {726,68,1,1449579965u},
    {726,70,1,2111446856u}, {726,72,1,1588523184u}, {726,74,3,2815613697u},
    {726,79,3,470073498u}, {726,83,1,4166610704u}, {726,87,1,4004473610u},
    {745,49,1,3331295955u}, {745,53,1,4068285085u}, {746,109,1,294901587u},
    {747,27,2,1715923478u}, {747,139,1,521501520u}, {748,11,1,2512545790u},
    {748,34,1,1105045203u}, {748,38,1,2571467184u}, {786,3,1,2183363719u},
    {794,48,1,2562784545u}, {794,60,1,2067943057u}, {794,63,2,437886712u},
    {809,12,2,2509220892u}, {843,29,1,1639142693u}, {843,33,2,3165600991u},
    {859,17,2,116776712u}, {859,32,2,3332892675u}, {859,39,2,973232031u},
    {859,65,1,2170039607u}, {859,67,1,2639647577u}, {859,70,1,3679101147u},
    {859,74,1,2925410825u}, {859,76,1,616094368u}, {859,78,1,212316920u},
    {915,59,1,941655071u}, {1007,66,1,1751339639u}, {1007,67,1,2102447866u},
    {1088,57,1,4166610704u}, {1097,37,1,1045277367u}, {1097,49,1,885569615u},
    {1097,52,1,2200543464u}, {1104,5,1,2071562774u}, {1122,13,1,2332169238u},
    {1166,18,1,2918429700u}, {1166,22,1,2764508404u}, {1319,4,1,239328035u},
    {1356,10,1,3490869562u}, {1359,81,1,2149335440u}, {1365,13,1,402980023u},
    {1372,29,1,4075964876u}, {1382,17,1,436494618u}, {1382,21,1,1802583866u},
    {1382,25,1,358347475u}, {1382,32,2,1158572496u}, {1385,36,1,2148324942u},
    {1399,50,1,3379998637u}, {1963,19,2,1451848034u},
    };
    const int id=integer(episode,-1);
    for(const auto& run:runs){
        if(id!=run.id||run.start+run.n>rows.size())continue;
        J triples=J::array();
        for(size_t i=0;i<run.n;++i){
            const auto& r=rows[run.start+i];
            if(!at(r,1).is_string()||item(r,1).size()>32768)break;
            triples.push_back(J::array({at(r,0),at(r,1),at(r,2)}));
        }
        if(triples.size()!=run.n)continue;
        uint32_t hash=2166136261u;
        for(unsigned char b:triples.dump())hash=(hash^b)*16777619u;
        if(hash!=run.hash)continue;
        J options=J::array();
        for(size_t i=0;i<run.n;++i){
            auto& r=rows[run.start+i];
            options.push_back(J::array({label(cleanText(item(r,1))),J::array()}));
            if(i)r=J::array({"merged",""});
        }
        select(rows[run.start],std::move(options));
    }
}
// A default centre portrait supplied for an off-screen speaker must not
// resurrect a character that has just fallen out of the shot.
void removeFallPlaceholder(J& row){
    const auto& fx=at(row,7);
    if(item(row,0)!="d"||!fx.contains("exit")||truth(get(fx,"who"))||get(fx,"slots").size()!=1)return;
    const auto& a=at(get(fx,"slots"),0);
    if(integer(at(a,0))==3&&integer(at(a,3))==3&&truth(at(a,8))&&item(a,5).empty()&&item(a,6).empty()
        &&item(row,4)==item(a,1)&&fallDirection(lower(field(get(fx,"exit"),item(a,1)))))
        row[7]["slots"].clear();
}
void adapt(J& r){
    removeFallPlaceholder(r);
    const auto k=item(r,0);
    if(k=="q"||k=="fx"||!at(r,1).is_string())return;
    auto t=cleanText(item(r,1));
    if(k!="d"&&k!="n"){r[1]=std::move(t);return;}
    const auto& fx=at(r,7);
    bool teacher=k=="d"&&item(r,2)=="老师"&&item(r,4).empty()&&item(r,6).empty()&&!truth(get(fx,"who"));
    if(teacher||(k=="n"&&label(t)!=t)){
        auto value=teacher?t:label(t);
        if(!trim(value).empty()){
            select(r,J::array({J::array({value,J::array()})}));return;
        }
    }
    if(k=="d"){
        if(t.size()>1&&t[0]==';')t.erase(0,1);
        else if(t.size()>3&&t[2]==';'&&t.find_first_not_of("0123456789")==2)t.erase(0,3);
    }
    const auto& slots=get(fx,"slots");
    if(t.rfind("[神态",0)==0){
        auto end=t.find(']');
        if(end!=string::npos&&(t.compare(7,3,"：")==0||t[7]==':')){
            static const Dict emotes={{"眼前一亮","Twinkle"},{"汗","Sweat"},{"反应（惊）","Respond"},
                {"灵光一闪","Bulb"},{"!","Exclaim"},{"?","Question"},{"?!","Surprise"},{"音符♪","Music"},
                {"叽叽喳喳","Chat"},{"……","Dot"},{"脸红","Shy"},{"沮丧","Upset"}};
            Strings ids;bool valid=slots.is_array();
            for(size_t p=t[7]==':'?8:10;p<end;){
                auto q=std::min(end,t.find("、",p));
                auto name=lookup(emotes,t.substr(p,q-p));
                if(name.empty()||ids.size()>=slots.size()){valid=false;break;}
                ids.push_back(name);p=q+3;
            }
            for(auto& s:slots)if(!s.is_array()||!item(s,7).empty())valid=false;
            if(valid&&ids.size()==slots.size())
                for(size_t i=0;i<ids.size();++i)r[7]["slots"][i][7]=ids[i];
            t=trim(t.substr(end+1));
        }
    }
    static const Set camera={"画面震动","画面摇晃","画面晃动","屏幕震动","屏幕摇晃","屏幕晃动"};
    bool shake=k=="n"&&(camera.count(t)||(t.size()>=6&&t.rfind("（",0)==0&&t.compare(t.size()-3,3,"）")==0&&camera.count(t.substr(3,t.size()-6))));
    if(shake||t=="#clearST"||t=="#st;[0,0];instant;1;")t.clear();
    else if(t.find("（")!=string::npos){
        static const Dict moves={{"点头","greeting"},{"点点头","greeting"},{"点头点头","greeting"},{"鞠躬","greeting"},
            {"摇头","shake"},{"摇摇头","shake"},{"摇头摇头","shake"},{"发抖","stiff"},{"颤抖","stiff"},
            {"抖","stiff"},{"抖抖","stiff"},{"抽动","stiff"},{"跳","jump"},{"跳起","jump"},{"跳跃","jump"}};
        static const Set performed={"踉跄","气得发抖","哆哆嗦嗦","突然起身","惊吓"};
        const int who=integer(get(fx,"who"));
        const string key=item(r,4);
        J* target=nullptr;
        if(slots.is_array())for(size_t i=0;i<slots.size();++i){
            const J& slot=slots[i];
            if(slot.is_array()&&(who?integer(at(slot,0))==who:!key.empty()?item(slot,1)==key:slots.size()==1)){
                target=&r[7]["slots"][i];break;
            }
        }
        const bool animated=target&&!item(*target,6).empty();
        bool falls=animated;
        for(const auto& v:get(fx,"exit"))if(str(v)=="d"||fallDirection(str(v)))falls=true;
        string out;size_t from=0;
        for(size_t i=0;(i=t.find("（",i))!=string::npos;){
            auto j=t.find("）",i+3);
            if(j==string::npos)break;
            if(j-i>18){i+=3;continue;}
            auto tag=t.substr(i+3,j-i-3),motion=lookup(moves,tag);
            if(target&&!motion.empty()){
                if(item(*target,6).empty())(*target)[6]=motion;
            }else if(!(animated&&performed.count(tag))&&!(falls&&(tag=="倒下"||tag=="晕倒"))){i+=3;continue;}
            out.append(t,from,i-from);from=i=j+3;
        }
        if(from){out.append(t,from);t=std::move(out);}
    }
    if(trim(t).empty()){
        bool motion=false,fall=false;
        for(auto& s:slots){motion|=!item(s,6).empty()||!item(s,7).empty();fall|=fallDirection(item(s,6))!=0;}
        for(const auto& v:get(fx,"exit")){motion=true;fall|=fallDirection(str(v))!=0;}
        int wait=std::max({900,integer(at(get(fx,"t"),1)),integer(at(get(fx,"zoom"),3))});
        bool hold=!fx.contains("wait")&&motion&&!fall;
        r[0]="fx";r[1]=r[2]=r[4]=r[6]="";
        if(shake)r[7]["shake"]=1;
        if(hold)r[7]["wait"]=wait;
    }else r[1]=std::move(t);
}
} // namespace legacy
