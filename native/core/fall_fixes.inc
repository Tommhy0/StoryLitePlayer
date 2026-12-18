// Legacy official volumes only. See web/fall-fixes.js for matching rules.
namespace legacy {
struct FallLead {int index=-1; J row;};
FallLead restoreFall(J& rows,const string& episode){
    struct Target {int slot,key; const char* face; int position;};
    // Signed position encodes left/right. Keys index the sorted falling exits.
    struct Record {
        int episode,index; uint32_t hash; bool changed; int music,sounds;
        Target cast[3];
    };
    static constexpr Record records[]={
  {169,99,2126802193u,true,-1,8,{{3,0,"00",-3}}},
  {182,57,2561608846u,false,-1,4,{{1,0,"default",-1},{3,0,"default",-3},{5,0,"default",5}}},
  {183,71,1099033687u,false,-1,3,{{1,0,"default",-1},{3,0,"default",-3},{5,0,"default",5}}},
  {190,63,432344532u,false,-1,1,{{3,0,"06",-3}}},
  {193,29,1856531876u,false,-1,1,{{3,0,"99",-3}}},
  {203,51,2579425038u,false,-1,2,{{1,0,"default",-1},{5,0,"default",5}}},
  {207,91,1382373588u,true,-1,4,{{1,0,"default",-1},{5,0,"default",5}}},
  {254,15,2415007945u,false,-1,1,{{3,0,"06",-3}}},
  {285,26,1208744532u,true,-1,9,{{1,1,"default",-1},{5,1,"default",-5},{3,0,"default",3}}},
  {292,48,3909690935u,false,0,7,{{3,0,"06",3}}},
  {688,13,893302336u,false,0,2,{{2,0,"00",-2},{4,1,"00",4}}},
  {749,72,21731491u,true,-1,5,{{2,1,"06",-2},{4,0,"06",4}}},
  {1236,80,2747859684u,false,-1,3,{{5,0,"09",4}}},
  {1389,38,1523898925u,false,-1,4,{{5,0,"08",3}}},
  {1417,13,1937332776u,false,0,3,{{3,0,"04",-3}}},
  {1418,2,2376872919u,false,-1,2,{{1,0,"06",-1},{5,0,"01",5}}},
  {1497,8,4043581483u,false,-1,1,{{2,0,"00",-2},{4,0,"00",4}}},
  {1514,46,1546559675u,false,-1,2,{{2,0,"08",-2},{4,0,"04",4}}},
  {1643,26,1930838230u,false,0,2,{{2,0,"04",-2},{4,0,"04",4}}},
  {1724,60,3758952032u,false,-1,2,{{1,2,"04",1},{3,1,"06",-3},{5,0,"11",-5}}},
  {1796,30,2190416913u,false,-1,4,{{4,0,"06",-4},{2,0,"04",2}}},
  {1797,28,529882457u,false,-1,3,{{1,0,"default",1},{3,0,"default",-3},{5,0,"default",5}}},
  {1811,2,2031547117u,false,-1,1,{{2,0,"07",-2},{4,1,"99",-4}}},
  {1834,108,372192814u,false,-1,1,{{5,0,"21",3}}},
  {1840,46,1505968601u,false,-1,2,{{3,0,"10",-3}}},
  {1865,0,346862952u,true,-1,4,{{1,0,"05",1},{3,1,"06",-3},{5,0,"07",5}}},
    };
    const int id=integer(episode,-1);
    for(auto& r:records){
        if(id!=r.episode||size_t(r.index)>=rows.size())continue;
        auto& row=rows[r.index];
        const auto& prev=r.index?at(rows,r.index-1):nil;
        const auto& src=at(row,7);const auto& prior=at(prev,7);
        const auto& exits=get(src,"exit");
        if(!exits.is_object()||!get(src,"se").is_array())return {};
        J head=J::array(),pairs=J::array();vector<string> keys;
        for(size_t i=0;i<7;i++)head.push_back(at(row,i));
        for(auto it=exits.begin();it!=exits.end();++it){
            pairs.push_back(J::array({it.key(),*it}));
            if(fallDirection(str(*it)))keys.push_back(it.key());
        }
        auto signature=J::array({head,pairs,src.contains("slots")?get(src,"slots"):J::array(),get(src,"se"),
            item(prev,3),integer(at(prev,5)),prior.contains("slots")?get(prior,"slots"):J::array()}).dump();
        if(signature.size()>65536)return {};
        uint32_t hash=2166136261u;
        for(unsigned char c:signature)hash=(hash^c)*16777619u;
        if(hash!=r.hash)return {};
        J slots=J::array();
        for(auto& t:r.cast){
            if(!t.slot)break;
            if(size_t(t.key)>=keys.size())return {};
            slots.push_back(J::array({t.slot,keys[t.key],t.face,std::abs(t.position),"","",
                                      t.position<0?"falldownl":"falldownr","",1}));
        }
        const auto& base=r.changed||!r.index?row:prev;
        int music=r.music==0?0:integer(at(r.index?prev:row,5));
        J lead={{"slots",slots},{"wait",fallMs},{"se",J::array()}};
        for(auto k:{"bgEffect","zoom"})if(at(base,7).contains(k))lead[k]=get(at(base,7),k);
        // Apply placeholder removal before consuming the original exits.
        adapt(row);
        auto& fx=row[7];
        J keep=J::array();int i=0;
        for(auto& s:fx["se"]){
            if(i++<r.sounds&&item(s,0).rfind("SFX_Emoticon_",0)!=0)lead["se"].push_back(s);
            else keep.push_back(s);
        }
        fx["se"]=std::move(keep);
        for(auto& key:keys)fx["exit"].erase(key);
        if(fx.contains("shake")){lead["shake"]=fx["shake"];fx.erase("shake");}
        return {r.index,J::array({"fx","","",item(base,3),"",music,"",lead})};
    }
    return {};
}
}
