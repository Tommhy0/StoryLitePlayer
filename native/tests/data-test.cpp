#include "data.h"
#include "io.h"
#include <array>
#include <cstdio>
#include <unordered_map>
#include <chrono>
#include <iostream>
#include <filesystem>
using namespace sl;
using namespace std;
uint64_t now(){return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count();}
int wmain(int argc,wchar_t** argv){
    if(argc<2)return 2;
    bool quick=false,last=false,linked=true;
    Strings paths;for(int i=1;i<argc;++i){
        if(wstring(argv[i])==L"--quick")quick=true;
        else if(wstring(argv[i])==L"--last")last=true;
        else if(wstring(argv[i])==L"--unlinked")linked=false;
        else paths.push_back(filesystem::path(argv[i]).u8string());
    }
    const auto start=now();mount(paths);
    Data d;d.scan();
    cout<<"index ms "<<now()-start<<" books "<<d.books.size()<<" files "<<fileCount()<<" error "<<d.error<<" music "<<d.lobbyMusic<<" click "<<d.clickSound<<endl;
    if(d.books.empty())return 3;
    if(!d.lobbyMusic.empty()&&sl::read(d.lobbyMusic,0,4).size()!=4)return 4;
    array<int,4> cnt{},done{},cast{};
    int errors=0,animated=0,emotes=0,storyChoices=0,oneChoice=0;
    long long pages=0,talk=0,chatStories=0,marked=0,live=0,animations=0,voice=0,images=0,background=0,sound=0,face=0,music=0,choices=0,retried=0;
    for(int b=0;b<int(d.books.size());++b){
        auto& book=d.books[b];
        if(quick&&cnt[book.category])continue;
        if(!cnt[book.category]){
            auto names=d.cast(b,0,false);cast[book.category]+=int(names.size());
            cout<<"section "<<book.category<<" first "<<book.title<<" cover "<<book.image<<" names "<<names.size()<<endl;
        }
        for(int e=0;e<int(book.episodes.size());++e){
            auto& ep=book.episodes[e];
            ++cnt[book.category];
            if(!d.start(b,e,linked)){cerr<<"start failed "<<ep.id<<" "<<d.error<<endl;++errors;continue;}
            bool seen=false,sawChat=false,sawScene=false;
            int n=0;
            if(!ep.memorial.empty())++marked;
            for(;n<3000&&d.frame.kind!="end";++n){
                auto& f=d.frame;
                ++pages;if(!f.choices.empty())++choices;
                if(book.volume&&f.kind=="q"){
                    ++storyChoices;if(f.choices.size()==1)++oneChoice;
                    if(f.choices.empty()||d.next()||d.next(int(f.choices.size()))){
                        cerr<<"invalid choice gate "<<ep.id<<endl;++errors;break;
                    }
                }
                if(f.kind=="chat"){++talk;sawChat=true;}else sawScene=true;
                if(!f.memorial.empty()){seen=true;++animations;if(f.clip.empty()){cerr<<"missing clip "<<ep.id<<endl;++errors;}}
                if(!f.voice.empty())++voice;
                if(!f.sound.empty())++sound;
                if(!f.bg.empty())++background;
                if(!f.music.empty())++music;
                for(auto& a:f.actors){
                    ++images;if(!a.patch.empty())++face;
                    if(!a.rig.empty())++animated;
                    if(!a.emote.empty()&&d.emote(a.emote)&&!a.emoteImage.empty())++emotes;
                }
                if(n<=3)d.preload();
                int pick=f.choices.empty()?-1:last?int(f.choices.size()-1):f.defaultChoice>=0?f.defaultChoice:0;
                auto text=f.text;auto kind=f.kind;
                auto labels=f.choices;
                bool check=(n==1&&kind!="fx")||kind=="q";
                if(!d.next(pick)){cerr<<"next failed "<<ep.id<<" "<<d.error<<endl;++errors;break;}
                if(check){
                    if(book.volume&&kind=="q"&&d.frame.kind=="d"&&d.frame.speaker=="老师"&&d.frame.text==labels.at(pick)){
                        cerr<<"duplicate teacher line "<<ep.id<<endl;++errors;break;
                    }
                    auto target=d.frame;
                    if(!d.back()||d.frame.text!=text||d.frame.kind!=kind||d.frame.choices!=labels||!d.next(pick)||
                       d.frame.kind!=target.kind||d.frame.text!=target.text||d.frame.choices!=target.choices){
                        cerr<<"back failed "<<ep.id<<endl;++errors;break;
                    }
                    ++retried;
                }
            }
            if(seen)++live;
            if(sawChat&&sawScene)++chatStories;
            if(!sawScene||n>=3000||(linked&&!ep.memorial.empty()&&!seen)||(!linked&&seen)){
                ++errors;cerr<<"incomplete "<<ep.id<<" chat "<<sawChat<<" scene "<<sawScene<<" live "<<seen<<" pages "<<n<<endl;
            }else ++done[book.category];
            if(quick)break;
        }
    }
    for(int k=0;k<4;++k)cout<<k<<" complete "<<done[k]<<"/"<<cnt[k]<<endl;
    cout<<"animated actors "<<animated<<" emote clips "<<emotes<<endl;
    cout<<"volume choices "<<storyChoices<<" singleton "<<oneChoice<<endl;
    cout<<"ms "<<now()-start<<" pages "<<pages<<" back "<<retried<<" chat "<<talk<<" chats with story "<<chatStories<<" marked "<<marked<<" memorial "<<live<<" animated "<<animations<<" choices "<<choices<<" images "<<images<<" faces "<<face<<" bg "<<background<<" music "<<music<<" sounds "<<sound<<" voice "<<voice<<" errors "<<errors<<endl;
    return errors?1:0;
}
