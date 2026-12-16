struct Hit {
 float x,y,w,h;
 function<void()> run;
 bool has(float a,float b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}
};
static vector<Hit> hits;
static int locate(float x,float y){
 for(int i=int(hits.size())-1;i>=0;i--)if(hits[i].has(x,y))return i;
 return -1;
}
static float hotTop=0,hotBottom=100000;
static bool hit(float x,float y,float w,float h,function<void()> run){
 float t=max(hotTop,y),b=min(hotBottom,y+h);
 if(b<=t||x>W||x+w<0)return false;
 hits.push_back({x,t,w,b-t,std::move(run)});return !drag&&hits.back().has(pX,pY);
}
static void viewport(float x=0,float y=0,float w=0,float h=0){
 clip(x,y,w,h);hotTop=h>0?y:0;hotBottom=h>0?y+h:H;
}
static void openPanel(int n){
 modal=n;optionAge=0;overlayScroll=overlayLimit=0;settingPage=0;searchActive=false;dirty=true;
}
static void roster(int b,int e,int count=1){
 if(b<0||b>=(int)db.books.size()||loadingCast)return;
 auto& v=db.books[b];
 castHeading=e<0?v.title:count>1?v.episodes[e].section:v.episodes[e].subtitle+"  "+v.episodes[e].title;
 castEpisodes=e<0?(int)v.episodes.size():count;
 people.clear();loadingCast=true;openPanel(3);
 try{castTask=async(launch::async,[b,e,count]{return db.people(b,e,count);});}
 catch(...){loadingCast=false;notify("暂时无法读取出场名单");}
}
static void openViewer(int i){
 if(i<0||i>=(int)hall.items().size())return;
 searchActive=false;hall.prepare(i,language,true);memTarget=i;dirty=true;
}
static void back(){
 if(searchActive){searchActive=false;return;}
 if(memTarget>=0){hall.close();memTarget=-1;return;}
 if(modal){closePopup();return;}
 if(playing||viewer){if(hideUI)hideUI=false;else leave();return;}
 if(inShelf){inShelf=false;scroll=savedLibrary;arrival=0;return;}
 if(book!=-1){
  book=episode=-1;scroll=savedScroll;arrival=0;chapter=0;contentScroll=0;
 }else if(tab==1||tab==4)selectTab(originTab);
 else requestExit();
}
struct SliderArea{float x,y,w;int id;};
static vector<SliderArea> faders;
static float sliderLeft=0,sliderWidth=1;
static void adjustSlider(float x){
 float v=unit((x-sliderLeft)/max(1.f,sliderWidth));
 if(slider==4){speed=clamp(int(1000.f/(65-54*v)+.5f),15,90);instantText=v>.985f;}
 else if(slider>=0&&slider<4){vol[slider]=v;syncAudio();}
}
struct Scroller{
 float* pos;
 float* bound;
 bool across=false;
 void set(float v)const{*pos=clamp(v,0.f,*bound);sinceScroll=0;dirty=true;}
};
static Scroller dragArea{&scroll,&limit};
static Scroller areaAt(float x,float y){
 if(modal)return {&overlayScroll,&overlayLimit};
 if(playing&&db.frame.kind!="chat"&&!db.frame.choices.empty())return {&contentScroll,&contentLimit};
 if(!viewer&&!inShelf&&tab==1){
  if(x>=W*.469f)return {&contentScroll,&contentLimit};
  return {&sideScroll,&sideLimit};
 }
 return {&scroll,&limit,!inShelf&&!playing&&!viewer&&mapped()&&book<0};
}
static float activeX=-1,activeY=-1,rippleX=-1,rippleY=-1;
struct Burst{float x,y,t,seed;};
static vector<Burst> bursts;
struct TrailPoint{float x,y,t;};
static vector<TrailPoint> trail;
void clearPointerFX(){
 clickfx::clear();bursts.clear();trail.clear();invalidate();
}
void reducedMotion(bool value){
 if(reduced==value)return;
 reduced=value;clearPointerFX();
}
static void pointerFX(int type,float x,float y){
 if(type==3){clearPointerFX();return;}
 if(type==4||!touchEnabled())return;
 if(clickfx::ready()){clickfx::input(type,x,y,W,H);return;}
 // Older GL contexts use only the original lightweight geometry path.
 if(type==0){
  if(bursts.size()>=6)bursts.erase(bursts.begin());
  bursts.push_back({x,y,timer,fmodf(x*.073f+y*.13f+timer*4.f,6.2831853f)});
  trail.clear();trail.push_back({x,y,timer});
 }else if(type==1&&down){
  if(trail.size()>=42)trail.erase(trail.begin());
  if(trail.empty()||hypotf(x-trail.back().x,y-trail.back().y)>3)trail.push_back({x,y,timer});
 }
}
static void pressFX(float x,float y){
 activeX=x;activeY=y;pressAge=0;releaseAge=10;
 if(!db.clickSound.empty()&&!viewer)audio::effect(db.clickSound,.5f);
}
static void response(float x,float y,float w,float h){
 if(light||reduced||drag)return;
 bool held=down&&activeX>=x&&activeX<x+w&&activeY>=y&&activeY<y+h;
 bool released=!down&&releaseAge<.167f&&rippleX>=x&&rippleX<x+w&&rippleY>=y&&rippleY<y+h;
 if(held||released)scaleUI(x+w*.5f,y+h*.5f,1-.05f*(held?ease(pressAge/.167f):1-ease(releaseAge/.167f)));
}
static float dragSpeed=0,dragStamp=0;
void pointer(int type,float x,float y){
 pointerFX(type,x,y);
 if(loading||paused||memTarget>=0)return;
 int old=locate(pX,pY);pX=x;pY=y;
 if(type==4){if(old!=locate(x,y))invalidate();return;}
 invalidate();
 if(type==0){
  down=true;drag=false;downX=x;downY=y;dragArea=areaAt(x,y);
  inertia=dragSpeed=0;dragStamp=timer;moveStart=*dragArea.pos;
  pat=viewer&&!modal&&!hideUI&&locate(x,y)<0;
  for(auto a:faders)if(x>=a.x-16&&x<=a.x+a.w+16&&fabsf(y-a.y)<=21){
   slider=a.id;sliderLeft=a.x;sliderWidth=a.w;adjustSlider(x);return;
  }
  if(searchActive&&locate(x,y)<0)searchActive=false;
  if(pat)hall.press(x,y);
  pressFX(x,y);
  return;
 }
 if(!down)return;
 if(slider>=0){
  if(type!=3)adjustSlider(x);
  if(type!=1){config(true);slider=-1;down=false;}
  return;
 }
 if(hypotf(x-downX,y-downY)>9)drag=true;
 if(type==1){
  if(pat)hall.move(x,y);
  else if(drag&&(modal||(!viewer&&(!playing||db.frame.kind=="chat"||!db.frame.choices.empty())))){
   auto before=*dragArea.pos;
   dragArea.set(moveStart+(dragArea.across?downX-x:downY-y));
   float delta=max(1/120.f,timer-dragStamp);
   dragSpeed=.5f*dragSpeed+.5f*(*dragArea.pos-before)/delta;dragStamp=timer;
  }
  return;
 }
 down=false;bool wasDrag=drag;drag=false;
 if(pat){hall.release(type==3);pat=false;return;}
 if(type==3||wasDrag){
  if(type==2&&timer-dragStamp<.09f)inertia=clamp(dragSpeed,-2300.f,2300.f);
  return;
 }
 releaseAge=0;rippleX=x;rippleY=y;
 int i=locate(x,y);
 if(i>=0){
  if(!hits[i].has(downX,downY))return;
  auto action=hits[i].run;
  if(action)action();
 }else if(!modal)advance();
}
void wheel(float dy){
 if(modal==4)dy=-dy;
 if(loading||memTarget>=0)return;
 if(modal||(!viewer&&(!playing||db.frame.kind=="chat"||!db.frame.choices.empty()))){
  auto area=areaAt(pX,pY);area.set(*area.pos+dy*(area.across?1.8f:1.f));
 }
 inertia=0;invalidate();
}
bool typing(){return searchActive;}
void replaceSearch(const string& s){
 query=slice(s,60);searchActive=false;
 sideScroll=0;if(tab==4)scroll=0;dirty=true;
}
static void focusSearch(){
 searchActive=true;dirty=true;
#ifdef __ANDROID__
 if(!askSearch(query))openPanel(5);else searchActive=false;
#endif
}
void inputText(const string& s){
 if(loading||!searchActive)return;
 if(s=="\b")query=slice(query,max(0,chars(query)-1));
 else if(!s.empty()&&(unsigned char)s[0]>=32&&chars(query)<60)query+=slice(s,60-chars(query));
 sideScroll=scroll=0;dirty=true;
}
void key(int code){
 if(code==27)clearPointerFX();
 if(loading){if(code==27)requestExit();return;}
 invalidate();
 if(searchActive){
  if(code==27||code==13)searchActive=false;
  if(code==8)inputText("\b");
  return;
 }
 if(code==27||code==8){back();return;}
 if((code==191||code==47)&&!modal&&!playing&&!viewer&&!inShelf&&(tab==1||tab==4))focusSearch();
 if(memTarget>=0)return;
 if(code=='F'){fullscreen();return;}
 if(code=='M'){silent=!silent;syncAudio();config(true);return;}
 if(modal)return;
 if(code=='A'&&playing)autoRun=!autoRun;
 if((code=='H'||code==9)&&(playing||viewer))hideUI=!hideUI;
 if(code==256)previous();
 if(code=='L'&&playing)openPanel(4);
 if(code==32||code==13||code==257)advance();
 if(playing&&code>='1'&&code<='9'&&code-'1'<(int)db.frame.choices.size())selectAnswer(code-'1');
 if(!playing&&!viewer&&(code==256||code==257))wheel(code==256?-160.f:160.f);
}
