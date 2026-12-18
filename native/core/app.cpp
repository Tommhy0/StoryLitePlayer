#include "app.h"
#include "clickfx.h"
#include "draw.h"
#include "audio.h"
#include "fx.h"
#include "rich.h"
#include "data.h"
#include "memorial.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <future>
#include <thread>
#include <fstream>
#include <filesystem>
#include <functional>
#include <sstream>
#include <map>
namespace sl {
using namespace std;
using J=nlohmann::json;
using Clock=chrono::steady_clock;
static Data db;
static Memorial hall;
static Strings roots,castList;
static string warning,hero,brand,oldBG,clipName,lookKey;
static int slider=-1;
static float inertia=0;
static bool paused=false,started=false,loading=false,queued=false;
static future<void> scan;
static int tab=0,book=-1,episode=-1,currentMem=-1,modal=0;
static bool playing=false,viewer=false,autoRun=false,hideUI=false,down=false,drag=false,pat=false,skip=false;
static float scroll=0,limit=0,savedScroll=0,pX=-1,pY=-1,downX=0,downY=0,moveStart=0,timer=0,fx=0,age=0,tipTime=0,arrival=0;
static float trans=1;
static int fps=60,speed=31,choice=-1;
static float pickTime=0;
static bool silent=false,npc=false,cn=false,light=false,landingMusic=true,animated=true,particles=true,tapFx=true;
static bool reduced=false;
static bool touchEnabled(){return tapFx&&!light&&!reduced&&!paused;}
static float vol[]={.30f,.54f,1.f,.30f};

static J history=J::object();
static vector<int> visible;
static Strings logLines;
static const char* names[]={"主线剧情","好感剧情","活动剧情","二创剧情","记忆大厅"};
static const char* en[]={"MAIN STORY","RELATIONSHIP","EVENT STORY","FAN STORIES","MEMORIAL"};
static constexpr Color muted=0x69859eff;
bool dirty=true;
void invalidate(){dirty=true;}
static void notify(const string& s){tipTime=3;warning=s;trace(s);dirty=true;}
static float unit(float n){return clamp(n,0.f,1.f);}
static float ease(float n){n=1-unit(n);return 1-n*n*n;}
#include "ui/state.inc"
#include "ui/graphics.inc"
static string savedPreferences;
static void savePreferences(const string& target,const string& data){
 if(data==savedPreferences)return;
 const auto path=filesystem::u8path(target);
 const auto temp=filesystem::u8path(target+".tmp-"+to_string(Clock::now().time_since_epoch().count()));
 ofstream out(temp,ios::binary|ios::trunc);
 out.write(data.data(),data.size());
 out.close();
 error_code ec;
 if(out)filesystem::rename(temp,path,ec);
 if(out&&!ec){savedPreferences=data;return;}
 filesystem::remove(temp,ec);
 notify("无法保存进度，请检查目录权限和剩余空间");
}
static void config(bool write){
 try{
  string target=configPath();
  if(write){
   J j={{"animated",animated},{"particles",particles},{"tapFx",tapFx},{"lobbyVol",vol[3]},{"folders",roots},{"fps",fps},{"speed",speed},{"silent",silent},{"light",light},{"npc",npc},{"cn",cn},{"lobby",landingMusic},
    {"music",vol[0]},{"fx",vol[1]},{"voice",vol[2]},{"tab",tab},{"history",history},{"read",completed},{"language",language},{"map",mapMode},
    {"instant",instantText},{"actions",actions},{"answerFx",answerFx},{"cameraFx",cameraFx},{"fadeBG",fadeBG},{"rigInstall",rigInstall},{"reverse",reverseOrder},{"order",order}};
   savePreferences(target,j.dump(1));
  }else{
   savedPreferences.clear();light=lowMemoryDevice();
   auto b=localFile(target,2097152);
   if(b.empty())return;
   auto j=J::parse(b);roots=j.value("folders",Strings{});if(roots.size()>128)roots.resize(128);
   fps=j.value("fps",60)==30?30:60;speed=clamp(j.value("speed",31),8,90);
   silent=j.value("silent",false);light=j.value("light",light);npc=j.value("npc",false);cn=j.value("cn",false);landingMusic=j.value("lobby",true);
   animated=j.value("animated",true);particles=j.value("particles",true);tapFx=j.value("tapFx",true);vol[3]=unit(j.value("lobbyVol",vol[3]));
   vol[0]=unit(j.value("music",vol[0]));vol[1]=unit(j.value("fx",vol[1]));vol[2]=unit(j.value("voice",vol[2]));
   tab=clamp(j.value("tab",0),0,4);if(j.contains("history")&&j["history"].is_object())history=j["history"];
   if(j.contains("read")&&j["read"].is_object())completed=j["read"];
   language=clamp(j.value("language",j.contains("cn")&&!cn?0:1),0,2);cn=language==1;
   mapMode=j.value("map",false);instantText=j.value("instant",false);actions=j.value("actions",true);
   answerFx=j.value("answerFx",true);cameraFx=j.value("cameraFx",true);fadeBG=j.value("fadeBG",true);
   rigInstall=j.value("rigInstall",true);reverseOrder=j.value("reverse",false);
   order=clamp(j.value("order",0),0,2);
  }
 }catch(...){trace("Invalid preferences");}
}
static string track(){return landingMusic?db.lobbyMusic:"";}
static string tag(int b){auto& k=db.books[b];return to_string(k.category)+"-"+k.key+"-"+k.title;}
static void homeMusic(){audio::volume(vol[3],vol[1],vol[2]);audio::music(track());}
static void syncAudio(){
 cacheLimit(light);
 audio::volume(playing?vol[0]:(landingMusic?vol[3]:0.f),vol[1],vol[2]);
 audio::mute(silent);
}
static void modelMusic(const MemItem& item,bool main){
 string music=item.music;
 if(music.empty()&&item.bgm)music=db.resource("music/"+to_string(item.bgm));
 if(main||!music.empty())audio::music(main&&!landingMusic?"":music);
}
static void filter(){
 lastOrder=-1;studentSortKeys.clear();matchingStudents.clear();
 visible.clear();if(tab==4){for(int i=0;i<(int)hall.items().size();i++)visible.push_back(i);}
 else for(int i=0;i<(int)db.books.size();i++)if(db.books[i].category==tab)visible.push_back(i);
}
static void resetView(){
 memTarget=-1;chapter=0;inertia=0;
 playing=viewer=hideUI=autoRun=false;modal=0;scroll=limit=savedScroll=0;book=episode=currentMem=-1;
 oldBG.clear();lookKey.clear();clipName.clear();arrival=0;choice=-1;logLines.clear();
}
static void reload(){
 if(loading){queued=true;return;}
 stopCast();loading=true;dirty=true;audio::stop();clearPortraits();hall.close();clearImages();resetView();visible.clear();
 auto list=roots;scan=async(launch::async,[list]{
  auto t=Clock::now();mount(list);db.scan();hall.scan();
  trace("Indexed "+to_string(fileCount())+" files, "+to_string(db.books.size())+" books, "+to_string(hall.items().size())+" models in "+
   to_string(chrono::duration_cast<chrono::milliseconds>(Clock::now()-t).count())+" ms");
 });
}
static void finishScan(){
 try{scan.get();}catch(const exception& e){trace(e.what());notify("目录读取失败，请检查文件");}
 loading=false;
 if(queued){queued=false;reload();return;}
 for(size_t i=0;i<14;i++)media[i]=db.resource(uiFiles[i]);
 hero=db.resource("bg/bg_cs_arona2_01.jpg");brand=db.resource("ui/title.png");
 if(!db.error.empty())notify(db.error);
 filter();refreshSelection();homeMusic();arrival=0;dirty=true;
}
void init(const Strings& sources){
 config(false);
 #ifdef __ANDROID__
 for(const auto& src:sources)if(find(roots.begin(),roots.end(),src)==roots.end())roots.insert(roots.begin(),src);
#else
 if(!sources.empty()){roots=sources;tab=0;}
#endif
 started=true;paused=false;
 if(!audio::init())notify("未找到音频输出设备");syncAudio();reload();
}
void stop(){
 if(loading){scan.wait();loading=false;}if(!started)return;
 stopCast();config(true);clearPortraits();hall.close();audio::shutdown();started=false;
}
void pause(bool value){if(!started)return;paused=value;if(value)clearPointerFX();audio::pause(value);invalidate();}
void surfaceLost(){down=pat=drag=false;slider=-1;clearPortraits();if(!loading)hall.close();}
void surfaceRestored(){
 if(!loading&&currentMem>=0){hall.open(currentMem,language,false);if(!clipName.empty())hall.play(clipName);}invalidate();
}
void directories(const Strings& paths,bool mem){
 if(paths.empty()){notify("请选择本地文件或文件夹");return;}
 for(auto& p:paths){
  if(p.empty())continue;
  auto key=(mem?"mem:":"")+p;
  if(find(roots.begin(),roots.end(),key)!=roots.end())continue;
  if(roots.size()>=128){notify("已达 128 个来源，请合并为文件夹导入");break;}
  roots.push_back(key);
 }
 config(true);reload();
}
void directory(const string& p,bool mem){
 if(p.empty()){notify("请选择本地 Library 或记忆大厅文件夹");return;}
 directories({p},mem);
}
static void leave(){
 if(playing&&book>=0&&(tab==1||db.books[book].episodes.size()==1)){
  if(tab==1)chosen=book;
  book=-1;scroll=savedScroll;
 }
 episode=-1;inertia=0;contentScroll=0;
 clearPortraits();hall.close();currentMem=-1;playing=viewer=hideUI=false;modal=0;autoRun=false;
 lookKey.clear();clipName.clear();oldBG.clear();logLines.clear();audio::stop();homeMusic();config(true);arrival=0;invalidate();
}
static void selectTab(int id){
 if(tab!=1&&tab!=4)originTab=tab;
 tab=id;inShelf=false;resetView();filter();refreshSelection();config(true);dirty=true;
}
static bool openModel(int i,bool main){
 if(i<0||i>=(int)hall.items().size())return false;
 clearPortraits();clearImages();
 if(!hall.open(i,language,main)){notify(hall.error().empty()?"无法打开当前模型":hall.error());return false;}
 currentMem=i;viewer=main;syncAudio();const auto& item=hall.items()[i];
 modelMusic(item,main);
 return true;
}
static vector<Actor> leaving;
static int oldCount=0;
static void frame(const Frame& last,bool rewind=false){
 float oldAge=age;
 const auto& f=db.frame;age=0;pickTime=0;choice=-1;skip=f.instant||rewind;hideUI=false;
 leaving.clear();oldCount=int(last.actors.size());
 auto& actors=db.frame.actors;
 for(auto& a:actors){a.enterDelay=0;if(rewind)a.emote.clear();}
 if(rewind)actors.erase(remove_if(actors.begin(),actors.end(),[](auto& a){return fallDirection(a.action)!=0;}),actors.end());
 if((f.kind=="chat"&&last.kind!="chat")||(f.kind!="chat"&&!f.choices.empty()))contentScroll=0;
 if(!rewind&&actions&&!light&&f.memorial.empty()&&f.kind!="chat"){
  for(auto a:last.actors){
   if(fallDirection(a.action)||oldAge<a.enterDelay)continue;
   a.exit="fade";
   for(auto& target:f.exits)if(target.first==a.key)a.exit=target.second;
   auto found=find_if(actors.begin(),actors.end(),[&](const Actor& item){return a.key==item.key;});
   if(found!=actors.end()&&(!fallDirection(a.exit)||fallDirection(found->action))){
    // A fall snapshot can place several copies of one portrait in different slots.
    if(found->enter.empty()&&!fallDirection(found->action)&&a.x!=found->x)found->fromX=a.x;
    continue;
   }
   if(leaving.size()>=5)break;
   a.action.clear();a.emote.clear();a.fromX=a.x;
   if(a.exit!="hide")leaving.push_back(std::move(a));
  }
  for(auto& a:actors){
   // Compressed rows can contain both an exit and the next arrival.
   bool replaced=any_of(leaving.begin(),leaving.end(),[&](auto& old){return old.key==a.key&&fallDirection(old.exit);});
   bool fresh=replaced||none_of(last.actors.begin(),last.actors.end(),[&](auto& old){return a.key==old.key&&!fallDirection(old.action)&&oldAge>=old.enterDelay;});
   if(!fresh)continue;
   if(!fallDirection(a.action)&&(replaced||any_of(leaving.begin(),leaving.end(),[&](auto& old){return old.x==a.x&&fallDirection(old.exit);})))a.enterDelay=1.3f;
   if(a.enter.empty()&&a.x==a.fromX)a.enter="fade";
  }
 }
 if(last.bg!=f.bg){oldBG=last.bg;trans=0;}
 if(f.kind=="end"){if(book>=0&&episode>=0&&db.error.empty())completed[episodeKey(book,episode)]=true;leave();notify(db.error.empty()?"本话结束":db.error);return;}
 if(f.memorial!=lookKey){
  if(hall.active())hall.close();
  currentMem=-1;lookKey=f.memorial;clipName.clear();audio::voice("");
  if(!lookKey.empty())openModel(hall.find(lookKey),false);
 }
 if(hall.active()&&!f.clip.empty()&&(clipName!=f.clip||rewind)){
  clipName=f.clip;hall.play(f.clip);
 }
 if(!hall.active()||!f.music.empty())audio::music(f.music,f.musicVolume,f.musicStart,f.musicEnd);
 if(!rewind){
  if(!f.sound.empty())audio::effect(f.sound);
  for(auto& p:f.sounds)if(p!=f.sound)audio::effect(p);
  if(!f.voice.empty())audio::voice(f.voice);
 }
 if(!rewind&&f.kind=="d"&&!f.text.empty())
  logLines.push_back((f.speaker.empty()?"":f.speaker+"    ")+f.text);
 if(!hall.active()){image(f.bg);for(auto& a:f.actors){image(a.image);image(a.patch);image(a.emoteImage);}image(f.popup);}
 if(!light&&!hall.active())warm(db.preload());
 if(f.kind=="s"&&f.bg.empty())uiImage(6);
 invalidate();
}
static void start(int i){
 if(book<0||i<0||i>=(int)db.books[book].episodes.size())return;
 if(!db.start(book,i,hall.find(db.books[book].episodes[i].memorial)>=0)){notify(db.error.empty()?"剧情读取失败":db.error);return;}
 contentScroll=0;inertia=0;searchActive=false;
 int model=hall.find(db.books[book].episodes[i].memorial);
 if(model>=0)hall.prepare(model,language,false);
 episode=i;history[tag(book)]=i;config(true);playing=true;modal=0;autoRun=false;choice=-1;logLines.clear();
 audio::stop();syncAudio();frame(Frame{});
}
static void next(int i=-1){
 if(!playing||choice>=0)return;
 auto old=db.frame;
 if(!db.next(i)){if(i<0&&!old.choices.empty())return;leave();notify(db.error.empty()?"本话结束":db.error);return;}
 if(old.kind=="q"&&db.books[book].volume&&i>=0&&i<int(old.choices.size()))
  logLines.push_back("老师    "+old.choices[i]);
 frame(old);
}
static void previous(){
 if(!playing)return;auto old=db.frame;autoRun=false;
 if(!db.back())return;
 if(old.kind=="d"&&!old.text.empty()&&!logLines.empty())logLines.pop_back();
 // Do not get stuck replaying an automatic motion just before the dialogue.
 while(db.frame.kind=="fx"&&db.frame.waitMs>=0&&db.frame.timedMs<0&&!db.frame.touch)
  if(!db.back())break;
 if(db.frame.kind=="q"&&db.books[book].volume&&!logLines.empty())logLines.pop_back();
 frame(old,true);
}
static float duration(){return db.frame.kind=="d"&&!hall.active()&&!skip&&!instantText?chars(db.frame.text)/float(speed):0;}
static void advance(){
 if(viewer){if(hideUI)hideUI=false;else hall.tap();return;}
 if(!playing)return;
 if(hideUI){hideUI=false;return;}
 if(age<duration()){skip=true;return;}
 if(db.frame.choices.empty())next();
}
#include "ui/input.inc"
static void exportBook(int book){
 try{
  auto bytes=db.compile(book);
  if(bytes.empty()){notify("工程编译失败");return;}
  string stem=db.books[book].key;
  if(stem.empty()||stem.size()>120)stem="StoryLite";
  for(char& c:stem)if((unsigned char)c<32||string("<>:/|?*").find(c)!=string::npos||c==92||c==34)c='_';
  namespace fs=std::filesystem;
  fs::path dir=fs::u8path(exportDir());fs::create_directories(dir);
  for(int i=0;i<=999;i++){
   auto name=stem+(i?"-"+to_string(i):"")+".slstory";
   auto path=dir/fs::u8path(name);if(fs::exists(path))continue;
   ofstream file(path,ios::binary);
   file.write((const char*)bytes.data(),bytes.size());file.close();
   notify(file?"已保存至 Compiled/"+name:"导出失败，请检查可用空间");return;
  }
  notify("存在过多同名文件");
 }catch(...){notify("无法写入编译目录");}
}
#include "ui/library.inc"
#include "ui/map.inc"
#include "ui/panels.inc"
#include "ui/bond.inc"
#include "ui/viewer.inc"
#include "ui/stage.inc"
#include "ui/touch.inc"
int draw(float dt){
 dirty=false;hits.clear();faders.clear();hotTop=0;hotBottom=H;timer+=dt;
 sinceScroll+=dt;optionAge+=dt;switchAge+=dt;pressAge+=dt;releaseAge+=dt;
 if(fabsf(inertia)>9&&!down){
  dragArea.set(*dragArea.pos+inertia*dt);inertia*=expf(-9*dt);
 }else inertia=0;
 arrival+=dt;tipTime-=dt;
 clickfx::enable(touchEnabled());
 if(loading&&scan.wait_for(chrono::milliseconds(0))==future_status::ready)finishScan();
 if(loading){
  label("正在读取本地目录",W*.5f,H*.5f-38,25,navy,1,0,true);
  label(to_string(fileCount()),W*.5f,H*.5f+14,20,muted,1);
  rect(W*.5f-180,H*.5f+4,360,3,white);rect(W*.5f-40+135*sinf(timer*4),H*.5f+4,80,3,cyan);
  touch();
  return 32;
 }
 if(loadingCast&&castTask.valid()&&castTask.wait_for(chrono::milliseconds(0))==future_status::ready){
  try{people=castTask.get();}catch(...){notify("出场名单读取失败");}
  loadingCast=false;
 }
 int interval=(light||fps==30)?33:16;
 bool prepared=hall.pump();
 if(memTarget>=0&&prepared){
  int i=memTarget;memTarget=-1;
  if(openModel(i,true))arrival=0;
 }

 if(playing&&!modal){
  age+=dt;
  auto& f=db.frame;
  if(choice>=0){
   pickTime+=dt;
   if(pickTime>=(light||!answerFx?.025f:.205f)){int i=choice;choice=-1;next(i);}
  }else if(!f.choices.empty()){
   if(autoRun&&f.defaultChoice>=0&&age>1.9f)selectAnswer(f.defaultChoice);
  }else{
   int ms=f.timedMs>=0?f.timedMs:f.waitMs;
   bool waitVoice=hall.active()&&!f.continuesClip&&!f.clip.empty()&&audio::speaking()&&age<18;
   if(ms>=0&&age*1000>=ms&&!waitVoice){next();}
   else if(ms<0&&autoRun&&!audio::speaking()&&age>max(duration()+1.55f,hall.active()?3.f:1.8f))next();
  }
 }
 if(playing||viewer)playView(modal?0:dt);else shelf();
 if(modal){
  hits.clear();faders.clear();options();
 }
 if(memTarget>=0){
  hits.clear();rect(0,0,W,H,0x0e283b55);panel(W*.5f-135,H*.5f-32,270,64,white,10);
  textAt("正在载入记忆大厅…",W*.5f,H*.5f,19,navy,1);
 }

 if(tipTime>0&&!warning.empty()){
  float w=min(W-120,length(warning,20)+76);rect((W-w)/2,H-154,w,48,0x162e49ed,7);label(warning,W/2,H-143,20,white,1,w-36);
 }
 touch();
 if(searchActive||loadingCast||hall.preparing()||memTarget>=0||inertia||pumping()||(!light&&(releaseAge<.17f||optionAge<.3f||sinceScroll<.9f))||clickfx::active()||!bursts.empty()||!trail.empty()||arrival<.5f)return interval;
 if(modal)return tipTime>0?120:-1;
 if(viewer||playing){
  if(playing&&db.frame.kind!="chat"&&(light||!animated||db.frame.actors.empty())&&age>2.5f&&!hall.active()&&!autoRun&&db.frame.effect.empty()&&db.frame.waitMs<0&&db.frame.timedMs<0&&age>duration()&&choice<0)return 66;
  return interval;
 }
 return tipTime>0?100:(!light&&!inShelf&&tab!=1&&tab!=4&&!visible.empty()?50:-1);
}

#ifdef _WIN32
bool automate(const string& out,int& stage){
 static int n=0,runs=0;
 static Clock::time_point begin;
 static bool entered=false;
 if(loading)return false;
 n++;
 if(stage<10&&(n<8||pumping()||arrival<.48f))return false;
 auto save=[&](string name){
  capture(out+"/"+name+".bmp");
  trace("capture "+name+" images="+to_string(gpuMB())+" MiB");
  n=0;
 };
 auto profile=[&](string tag,int frames){
  if(n==1){begin=Clock::now();return false;}
  if(n<=frames)return false;
  float ms=chrono::duration<float,milli>(Clock::now()-begin).count();
  trace(tag+" render "+to_string(frames)+" frames "+to_string(ms)+" ms, "+to_string(frames*1000/ms)+" fps (uncapped)");
  n=0;return true;
 };
 switch(stage){
 case 0:
  save("01-library");if(db.books.empty()){trace("EMPTY");return true;}
  trace("hero="+hero+" brand="+brand);
  book=visible.empty()?0:visible.front();stage=1;break;
 case 1:
  save("02-episodes");start(0);stage=2;break;
 case 2:
  if(playing&&runs++<180&&(db.frame.actors.empty()||db.frame.text.empty()||db.frame.bg.empty())){
   next(db.frame.choices.empty()?-1:0);n=0;return false;
  }
  skip=true;age=2.2f;trans=1;stage=3;break;
 case 3:
  trace("actors="+to_string(db.frame.actors.size())+" bg="+db.frame.bg+" type="+db.frame.kind);
  save("03-story");stage=10;break;
 case 10:
  if(!profile("story",90))return false;
  previous();if(playing)leave();selectTab(1);stage=4;break;
 case 4:
  save("04-bond");
  for(auto b:visible){
   auto& eps=db.books[b].episodes;
   for(int i=0;i<(int)eps.size();i++)if(!eps[i].memorial.empty()&&hall.find(eps[i].memorial)>=0){book=b;start(i);break;}
   if(playing)break;
  }
  if(!playing&&!visible.empty()){book=visible.front();start(0);}
  stage=5;runs=0;break;
 case 5:
  save("05-chat");stage=6;break;
 case 6:
  if(playing&&!hall.active()&&runs++<500){
   if(!db.frame.choices.empty()&&!entered){save("06-choice");entered=true;}
   next(db.frame.choices.empty()?-1:0);n=0;return false;
  }
  if(hall.active()){
   if(db.frame.text.empty()&&runs++<500){next(db.frame.choices.empty()?-1:0);n=0;return false;}
   save("07-inline");trace("inline "+lookKey+" "+clipName+" text="+to_string(chars(db.frame.text)));
  }
  leave();selectTab(4);stage=7;break;
 case 7:
  save("08-memorial");
  if(!visible.empty()&&openModel(visible.front(),true)){stage=8;return false;}
  stage=9;selectTab(2);break;
 case 8:
  if(n<65||(hall.talking()&&n<1600))return false;
  save("09-viewer");pointer(0,W*.51f,H*.48f);pointer(2,W*.51f,H*.48f);stage=12;break;
 case 12:
  if(hall.subtitle().empty()&&n<600){this_thread::sleep_for(chrono::milliseconds(5));return false;}
  save("10-voice");trace("tap "+string(hall.mode())+" subtitle="+to_string(chars(hall.subtitle())));stage=11;break;
 case 11:
  if(!profile("memorial",90))return false;
  trace("viewer "+string(hall.mode())+" subtitle chars "+to_string(chars(hall.subtitle())));
  pointer(0,W*.36f,H*.095f);pointer(1,W*.43f,H*.125f);stage=13;break;
 case 13:
  if(n<60){this_thread::sleep_for(chrono::milliseconds(7));return false;}
  trace("drag "+string(hall.mode()));pointer(2,W*.43f,H*.125f);leave();stage=9;selectTab(2);break;
 case 9:
  save("11-events");openPanel(1);stage=14;break;
 case 14:
  if(n<3)return false;
  save("12-settings");modal=0;selectTab(3);stage=15;break;
 case 15:
  if(n<18||pumping())return false;
  save("13-fan");trace("FINISHED");return true;
 }
 return false;
}
#endif
}
